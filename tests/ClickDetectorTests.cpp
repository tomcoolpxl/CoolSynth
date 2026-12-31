// The click detector (D171): what a player does that must never click, on the factory presets, through the whole
// processor. A click is a burst of roughness (the largest second difference, |x[n] - 2x[n-1] + x[n-2]|) right
// after the event that is higher than the sound's own, both before the event and once it has settled. Where the
// sound may have its own sharp moments (an arpeggio, a new note's attack), the same render without the event, or
// the new note started fresh, says what the sound's own roughness is there.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <tuple>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

#include "diagnostics/Shard.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "interface/Levels.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/LiveTap.h"

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 256;

    std::size_t samplesFor(double seconds) { return static_cast<std::size_t>(std::lround(seconds * sampleRate)); }

    /** A processor whose output is kept, block after block. */
    struct Recorder
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        juce::AudioBuffer<float> buffer { 2, blockSize };
        juce::MidiBuffer midi;
        std::vector<float> left, right;

        Recorder()
        {
            synth->setPlayConfigDetails(0, 2, sampleRate, blockSize);
            synth->prepareToPlay(sampleRate, blockSize);
            left.reserve(samplesFor(4.0));
            right.reserve(samplesFor(4.0));
        }

        void play(double seconds)
        {
            const auto blocks = (samplesFor(seconds) + blockSize - 1) / blockSize;
            for (std::size_t b = 0; b < blocks; ++b)
            {
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
                left.insert(left.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
                right.insert(right.end(), buffer.getReadPointer(1), buffer.getReadPointer(1) + blockSize);
            }
        }

        /** Where the next block starts. */
        [[nodiscard]] std::size_t now() const noexcept { return left.size(); }

        void loadPreset(int index)
        {
            synth->setCurrentProgram(index);
            synth->loadSampledInstrumentsNow();
        }

        void set(const char* id, float plainValue)
        {
            if (auto* parameter = synth->getValueTreeState().getParameter(id))
                parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
        }

        void chord(bool on)
        {
            for (const int note : { 57, 60, 64, 69 })
                midi.addEvent(on ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, note), 0);
        }

        void note(int number, bool on)
        {
            midi.addEvent(on ? juce::MidiMessage::noteOn(1, number, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, number), 0);
        }

        /** The largest second difference in [from, to), both channels. */
        [[nodiscard]] float roughness(std::size_t from, std::size_t to) const noexcept
        {
            from = std::max<std::size_t>(from, 2);
            to = std::min(to, left.size());
            float worst = 0.0f;
            for (const auto* channel : { &left, &right })
                for (std::size_t i = from; i < to; ++i)
                    worst = std::max(worst, std::abs((*channel)[i] - 2.0f * (*channel)[i - 1] + (*channel)[i - 2]));
            return worst;
        }
    };

    /** What the detector found at one event. */
    struct Finding
    {
        float during = 0.0f; // roughness right after the event
        float own = 0.0f;    // the sound's own: before, settled after, and the reference render's at the same place
        [[nodiscard]] float ratio() const noexcept { return during / std::max(own, 1.0e-4f); }
    };

    constexpr float clickRatio = 1.5f;  // half again as rough as the sound itself
    constexpr float audibleFloor = 1.0e-3f; // below -60 dB of second difference, nothing to hear

    [[nodiscard]] bool clicks(const Finding& f) noexcept { return f.during > audibleFloor && f.ratio() > clickRatio; }

    /** The sound's own roughness around an event at `at`, whose effect lasts `length`. */
    float ownRoughness(const Recorder& r, std::size_t at, std::size_t length)
    {
        return std::max(r.roughness(at - samplesFor(0.2), at), r.roughness(at + length + samplesFor(0.05), at + length + samplesFor(0.25)));
    }

    juce::String presetName(int index) { return coolsynth::presets::getFactoryPreset(index).name; }

    /** COOLSYNTH_CLICK_ONLY=part of a preset's name: only those presets (to study one finding); several parts apart
        by "|" take each (the sounds a levelling moved, D697). */
    bool byName(int index)
    {
        const auto only = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLICK_ONLY", {});
        if (only.isEmpty())
            return true;
        for (const auto& part : juce::StringArray::fromTokens(only, "|", {}))
            if (part.isNotEmpty() && presetName(index).containsIgnoreCase(part))
                return true;
        return false;
    }

    /** As byName, and in this run's shard of the bank (COOLSYNTH_SOUND_SHARD, GitHub's "Sound runs"; unset, every one). */
    bool wanted(int index)
    {
        // a place kept for a sound that left (D590) plays nothing of its own
        return ! coolsynth::presets::getFactoryPreset(index).retired && byName(index) && coolsynth::diag::Shard::ofSounds().takes(index);
    }

    /** The sweeps that sample the bank take every third preset; COOLSYNTH_CLICK_ALL (now, at every release and after
        every big feature, D261) or COOLSYNTH_CLICK_ONLY takes every one, so a new preset cannot shift a fault out of view. */
    int sampleStep()
    {
        return juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLICK_ALL", {}).isNotEmpty()
                       || juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLICK_ONLY", {}).isNotEmpty()
                   ? 1
                   : 3;
    }

    /** With COOLSYNTH_CLICK_PROFILE set: the roughness and the peak level in 2 ms frames from 10 ms before an event
        to 80 ms after, for the event's render and the reference, to tell a click from the sound's own change. */
    juce::String profile(const Recorder& event, std::size_t at, const Recorder& reference, std::size_t referenceAt)
    {
        if (juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLICK_PROFILE", {}).isEmpty())
            return {};
        const auto frame = samplesFor(0.002);
        const auto level = [&](const Recorder& r, std::size_t from)
        {
            float peak = 0.0f;
            for (std::size_t i = from; i < std::min(from + frame, r.left.size()); ++i)
                peak = std::max({ peak, std::abs(r.left[i]), std::abs(r.right[i]) });
            return peak;
        };
        juce::String s = "\n  ms   rough(event) peak(event)  rough(ref) peak(ref)";
        for (int k = -5; k < 40; ++k)
        {
            const auto e = at + static_cast<std::size_t>(k) * frame, f = referenceAt + static_cast<std::size_t>(k) * frame;
            s << "\n  " << juce::String(2 * k).paddedLeft(' ', 3) << "  " << juce::String(event.roughness(e, e + frame), 5).paddedLeft(' ', 10)
              << " " << juce::String(level(event, e), 4).paddedLeft(' ', 10) << "  " << juce::String(reference.roughness(f, f + frame), 5).paddedLeft(' ', 10)
              << " " << juce::String(level(reference, f), 4).paddedLeft(' ', 9);
        }
        return s;
    }

    /** Collects the presets that clicked and the worst ratio. */
    struct Tally
    {
        juce::StringArray clicked;
        float worst = 0.0f;
        juce::String worstName;

        void add(const Finding& f, const juce::String& name)
        {
            if (f.ratio() > worst && f.during > audibleFloor)
            {
                worst = f.ratio();
                worstName = name;
            }
            if (clicks(f))
                clicked.add(name + " (" + juce::String(f.ratio(), 2) + "x)");
        }

        /** As add, if the reference is the same render up to the event; a random arpeggio plays differently each
            time (D168), so its reference cannot tell its own notes from a click: it is named, not judged. */
        void add(const Finding& f, const juce::String& name, const Recorder& event, const Recorder& reference, std::size_t at)
        {
            for (std::size_t i = 0; i < std::min({ at, event.left.size(), reference.left.size() }); ++i)
                if (event.left[i] != reference.left[i])
                {
                    varies.add(name.upToFirstOccurrenceOf("\n", false, false));
                    return;
                }
            add(f, name);
        }

        [[nodiscard]] juce::String note() const
        {
            return "worst " + juce::String(worst, 2) + "x at " + worstName
                   + (varies.isEmpty() ? juce::String() : "; varies from run to run, not judged: " + varies.joinIntoString(", "));
        }

        juce::StringArray varies;
    };
}

class ClickDetectorTests final : public juce::UnitTest
{
public:
    ClickDetectorTests() : juce::UnitTest("Click detector: switches, effect changes, steals", "Audio") {}

    void runTest() override
    {
        const int presets = coolsynth::presets::getFactoryPresetCount();

        beginTest("The detector hears a step, and not a sine's own roughness");
        {
            Recorder r;
            r.left.resize(samplesFor(1.0));
            r.right.resize(samplesFor(1.0));
            for (std::size_t i = 0; i < r.left.size(); ++i)
                r.left[i] = r.right[i] = 0.3f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 220.0 * static_cast<double>(i) / sampleRate));
            const std::size_t at = samplesFor(0.5);
            const Finding smooth { r.roughness(at, at + samplesFor(0.02)), ownRoughness(r, at, samplesFor(0.02)) };
            expect(! clicks(smooth), "a steady sine: " + juce::String(smooth.ratio(), 2));
            for (std::size_t i = at; i < r.left.size(); ++i)
                r.left[i] += 0.02f; // a step of -34 dB
            const Finding step { r.roughness(at, at + samplesFor(0.02)), ownRoughness(r, at, samplesFor(0.02)) };
            expect(clicks(step), "a step: " + juce::String(step.ratio(), 2));
        }

        beginTest("A preset change while a chord rings does not click, on every preset");
        {
            Tally tally;
            for (int i = 0; i < presets; ++i)
            {
                if (! wanted(i))
                    continue;
                const auto render = [&](bool change)
                {
                    auto r = std::make_unique<Recorder>();
                    r->loadPreset(i);
                    r->play(0.05);
                    r->chord(true);
                    r->play(0.7);
                    const auto at = r->now();
                    if (change)
                        r->loadPreset((i + 1) % presets);
                    r->play(0.6);
                    return std::make_pair(std::move(r), at);
                };
                const auto [changed, at] = render(true);
                const auto [kept, keptAt] = render(false);
                juce::ignoreUnused(keptAt);
                const auto window = samplesFor(0.03);
                const Finding f { changed->roughness(at, at + window),
                                  std::max(ownRoughness(*changed, at, window), kept->roughness(at, at + window)) };
                tally.add(f, presetName(i) + " -> " + presetName((i + 1) % presets), *changed, *kept, at);
            }
            logMessage(tally.note());
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }

        beginTest("An effect type change while a chord rings does not click (part insert and master slot)");
        {
            Tally tally;
            int step = 0;
            for (int i = 0; i < presets; i += 6)
                for (const char* slot : { "pA.i1.type", "f1.type" })
                {
                    // Each preset tries another type: over the presets, every type in both slots.
                    const int type = 1 + (step++ % (coolsynth::synth::v3::insertType::count - 1));
                    if (! wanted(i))
                        continue;
                    const auto render = [&](bool change)
                    {
                        auto r = std::make_unique<Recorder>();
                        r->loadPreset(i);
                        r->play(0.05);
                        r->chord(true);
                        r->play(0.7);
                        const auto at = r->now();
                        if (change)
                            r->set(slot, static_cast<float>(type));
                        r->play(0.6);
                        return std::make_pair(std::move(r), at);
                    };
                    const auto [changed, at] = render(true);
                    const auto [kept, keptAt] = render(false);
                    juce::ignoreUnused(keptAt);
                    const auto window = samplesFor(0.03);
                    const Finding f { changed->roughness(at, at + window),
                                      std::max(ownRoughness(*changed, at, window), kept->roughness(at, at + window)) };
                    tally.add(f, presetName(i) + " " + slot + " -> " + coolsynth::synth::v3::insertDescriptor(type).name
                                     + (clicks(f) ? profile(*changed, at, *kept, at) : juce::String()), *changed, *kept, at);
                }
            logMessage(tally.note());
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }

        beginTest("Brightness and Space swept end to end at once while a chord rings do not click (D176)");
        {
            Tally tally;
            for (int i = 0; i < presets; i += sampleStep())
                for (const char* knob : { coolsynth::parameters::ids::brightness, coolsynth::parameters::ids::space })
                {
                    if (! wanted(i))
                        continue;
                    const auto render = [&](bool sweep)
                    {
                        auto r = std::make_unique<Recorder>();
                        r->loadPreset(i);
                        r->set(knob, -1.0f);
                        r->play(0.05);
                        r->chord(true);
                        r->play(0.7);
                        const auto at = r->now();
                        if (sweep)
                            r->set(knob, 1.0f);
                        r->play(0.6);
                        return std::make_pair(std::move(r), at);
                    };
                    const auto [swept, at] = render(true);
                    const auto [kept, keptAt] = render(false);
                    juce::ignoreUnused(keptAt);
                    const auto window = samplesFor(0.03);
                    // As the macros' test (D224): a sound the sweep makes brighter stays rougher for as long as it
                    // sounds, while a click comes and goes, so the reference also holds its roughness just after the
                    // sweep at the level it has during it. Polyrhythm Pad, first checked when Succession 808 moved the
                    // every-third choice (D232), brightens without a spike.
                    const auto peakOf = [](const Recorder& r, std::size_t from, std::size_t to)
                    {
                        float peak = 0.0f;
                        for (std::size_t s = from; s < std::min(to, r.left.size()); ++s)
                            peak = std::max({ peak, std::abs(r.left[s]), std::abs(r.right[s]) });
                        return peak;
                    };
                    const float afterLevel = peakOf(*swept, at + window, at + 2 * window);
                    const float forItsLevel = afterLevel > 0.0f ? swept->roughness(at + window, at + 2 * window) / afterLevel * peakOf(*swept, at, at + window)
                                                                : 0.0f;
                    const Finding f { swept->roughness(at, at + window),
                                      std::max({ ownRoughness(*swept, at, window), kept->roughness(at, at + window), forItsLevel }) };
                    tally.add(f, presetName(i) + " " + knob + (clicks(f) ? profile(*swept, at, *kept, at) : juce::String()), *swept, *kept, at);
                }
            logMessage(tally.note());
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }

        beginTest("All the sound's macros turned full up at once while a chord rings do not click, on every preset (D177)");
        {
            Tally tally;
            for (int i = 0; i < presets; ++i)
            {
                if (! wanted(i))
                    continue;
                const auto render = [&](bool turn)
                {
                    auto r = std::make_unique<Recorder>();
                    r->loadPreset(i);
                    r->play(0.05);
                    r->chord(true);
                    r->play(0.7);
                    const auto at = r->now();
                    if (turn)
                        for (int m = 1; m <= coolsynth::synth::v3::macroCount; ++m) // the sound's 8 (D380)
                            r->set(("macro" + juce::String(m)).toRawUTF8(), 1.0f);
                    r->play(0.6);
                    return std::make_pair(std::move(r), at);
                };
                const auto [turned, at] = render(true);
                const auto [kept, keptAt] = render(false);
                juce::ignoreUnused(keptAt);
                const auto window = samplesFor(0.03);
                // Also the sound's own roughness for its level just after the turn, at the level it has during it
                // (D224): a decaying note the macros make brighter stays rougher for as long as it sounds, as Satellite
                // Ping's ping does, while a click comes and goes. A click hidden in a large brightening needs a spike.
                const auto peakOf = [](const Recorder& r, std::size_t from, std::size_t to)
                {
                    float peak = 0.0f;
                    for (std::size_t s = from; s < std::min(to, r.left.size()); ++s)
                        peak = std::max({ peak, std::abs(r.left[s]), std::abs(r.right[s]) });
                    return peak;
                };
                const float afterLevel = peakOf(*turned, at + window, at + 2 * window);
                const float forItsLevel = afterLevel > 0.0f ? turned->roughness(at + window, at + 2 * window) / afterLevel * peakOf(*turned, at, at + window)
                                                            : 0.0f;
                const Finding f { turned->roughness(at, at + window),
                                  std::max({ ownRoughness(*turned, at, window), kept->roughness(at, at + window), forItsLevel }) };
                tally.add(f, presetName(i) + (clicks(f) ? profile(*turned, at, *kept, at) : juce::String()), *turned, *kept, at);
            }
            logMessage(tally.note());
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }

        beginTest("A note's start with the Time macro full up is no rougher than the sound's own, on every preset (D177)");
        {
            // The Time macro scales an envelope's times, its attack too: a very short attack must not click.
            Tally tally;
            for (int i = 0; i < presets; ++i)
            {
                if (! wanted(i))
                    continue;
                const auto render = [&](float time)
                {
                    auto r = std::make_unique<Recorder>();
                    r->loadPreset(i);
                    r->set("macro3", time); // the sound's, both layers' (D380)
                    r->play(0.05);
                    const auto at = r->now();
                    r->note(60, true);
                    r->play(0.4);
                    return std::make_pair(std::move(r), at);
                };
                const auto [quick, at] = render(1.0f);
                const auto [asDesigned, restAt] = render(0.0f);
                juce::ignoreUnused(restAt);
                const auto window = samplesFor(0.01);
                const Finding f { quick->roughness(at, at + window),
                                  std::max(asDesigned->roughness(at, at + window),
                                           quick->roughness(at + samplesFor(0.06), at + samplesFor(0.26))) };
                // A sampled instrument plays the stand-in here, which rises over its first 2 ms as a recording starts
                // (TODO 48: a bare sine at full level from its first frame was named, not judged; the installed
                // recordings measured 0.11 to 1.04 times their own).
                tally.add(f, presetName(i) + (clicks(f) ? profile(*quick, at, *asDesigned, at) : juce::String()), *quick, *asDesigned, at);
            }
            logMessage(tally.note());
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }

        beginTest("An instrument read in the background while the sound before fades out does not click");
        {
            // Sampled presets in pairs: the first rings a chord, the second is chosen without waiting for its
            // instrument, and the blocks go on near real time while the loader reads it in. The reference is the
            // same render without the change. The pairs are the bank's first sampled sounds, so with a shard of the
            // bank it runs whole in the first shard and not in the others. Since 0.10.4 the sound before fades out
            // over 10 ms at the change, so the loader mostly works after it has ended.
            const bool here = coolsynth::diag::Shard::ofSounds().first();
            if (! here)
                logMessage("not in this shard: it runs whole in the first");
            std::vector<int> sampled;
            for (int i = 0; here && i < presets && sampled.size() < 9; ++i)
            {
                if (! byName(i))
                    continue;
                Recorder probe;
                probe.loadPreset(i);
                int low = 0, high = 0;
                if (probe.synth->sampledInstrumentRange(low, high))
                    sampled.push_back(i);
            }
            auto& library = coolsynth::synth::v3::SampleLibrary::instance();
            Tally tally;
            int loadsSeen = 0;
            for (std::size_t k = 0; k + 1 < sampled.size(); ++k)
            {
                const int first = sampled[k], second = sampled[k + 1];
                const auto render = [&](bool change, int blocksAfter)
                {
                    library.setRoot(library.root()); // nothing in memory: the second instrument must be read
                    auto r = std::make_unique<Recorder>();
                    r->loadPreset(first);
                    r->play(0.05);
                    r->chord(true);
                    r->play(0.1); // the stand-in recordings last 0.25 s: still sounding
                    const auto at = r->now();
                    if (change)
                        r->synth->setCurrentProgram(second);
                    int blocks = 0, loadingBlocks = 0;
                    for (; blocksAfter > 0 ? blocks < blocksAfter : blocks < 2000; ++blocks)
                    {
                        r->play(1.0 / sampleRate); // one block
                        juce::Thread::sleep(1);
                        loadingBlocks += r->synth->isLoadingInstrument() ? 1 : 0;
                        if (blocksAfter == 0 && blocks > 8 && ! r->synth->isLoadingInstrument())
                            break;
                    }
                    if (blocksAfter == 0)
                        r->play(0.3);
                    return std::make_tuple(std::move(r), at, blocks, loadingBlocks);
                };
                auto [changed, at, blocks, loadingBlocks] = render(true, 0);
                // Everything wanted from the change's render is taken before the reference empties the library: its
                // notes hold the instrument they read, and emptying the library under them freed it while they still
                // counted on it (D208: an intermittent crash in Release builds).
                const auto end = changed->now();
                const auto changedRoughness = changed->roughness(at, end);
                const auto ownRoughnessThere = ownRoughness(*changed, at, 0);
                // It counts only if the earlier sound was still sounding while the loader worked: over the load, and at
                // least 50 ms, since an instrument in Windows' file cache is read in two blocks, too short to measure.
                const auto minimumWindow = static_cast<std::size_t>(0.05 * sampleRate);
                const auto loadEnd = at + std::max(static_cast<std::size_t>(loadingBlocks) * blockSize, minimumWindow);
                loadsSeen += loadingBlocks > 0 && changed->roughness(at, loadEnd) > audibleFloor ? 1 : 0;
                changed.reset();

                auto [kept, keptAt, keptBlocks, keptLoading] = render(false, blocks);
                juce::ignoreUnused(keptAt, keptBlocks, keptLoading);
                kept->play(0.3);
                const Finding f { changedRoughness, std::max(kept->roughness(at, end), ownRoughnessThere) };
                kept.reset();
                tally.add(f, presetName(first) + " -> " + presetName(second) + " (read in over " + juce::String(loadingBlocks) + " blocks)");
            }
            library.setRoot(library.root());
            logMessage("worst " + juce::String(tally.worst, 2) + "x at " + tally.worstName + "; " + juce::String(loadsSeen) + " loads while it sounded");
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }

        beginTest("A stolen voice does not click, on every preset (one voice, a second key)");
        {
            // The reference is the same render with a second voice free: the same effect tails, the same new note,
            // only the old note goes on instead of fading out in 5 ms.
            Tally tally;
            const auto render = [](int preset, int voices)
            {
                auto r = std::make_unique<Recorder>();
                r->loadPreset(preset);
                for (const char* part : { "pA", "pB" })
                {
                    r->set((juce::String(part) + ".play.mode").toRawUTF8(), 0.0f); // Poly
                    r->set((juce::String(part) + ".play.voices").toRawUTF8(), static_cast<float>(voices));
                }
                // the sound's arp and chord off (0.29.0: the only ones, both layers play them)
                r->set(coolsynth::parameters::ids::arpEnabled, 0.0f);
                r->set("chord.on", 0.0f); // 0.31.0: the Chord's own switch
                r->play(0.05);
                r->note(57, true);
                r->play(0.7);
                const auto at = r->now();
                r->note(64, true);
                r->play(0.6);
                return std::make_pair(std::move(r), at);
            };
            for (int i = 0; i < presets; ++i)
            {
                if (! wanted(i))
                    continue;
                const auto [stolen, at] = render(i, 1);
                const auto [both, bothAt] = render(i, 2);
                juce::ignoreUnused(bothAt);
                const auto window = samplesFor(0.02); // the 5 ms fade, the new note's start, and some
                const Finding f { stolen->roughness(at, at + window),
                                  std::max(ownRoughness(*stolen, at, window), both->roughness(at, at + window)) };
                tally.add(f, presetName(i) + (clicks(f) ? profile(*stolen, at, *both, at) : juce::String()), *stolen, *both, at);
            }
            logMessage(tally.note());
            expect(tally.clicked.isEmpty(), "clicked: " + tally.clicked.joinIntoString(", "));
        }
    }
};

static ClickDetectorTests clickDetectorTests;

/** A key struck again while its recording still rings (the user's listening pass, 2026-11-21: Vibraphone and Granular
    Sky clicked): the sounding recording fades out under the new start instead of jumping to it. Judged against the
    same strike on a silent voice. The test program holds only each recording's first quarter second, so all of it
    happens inside that. */
class RepeatedKeyClickTests final : public juce::UnitTest
{
public:
    RepeatedKeyClickTests() : juce::UnitTest("Click detector: a repeated key on a sampled instrument", "Audio") {}

    void runTest() override
    {
        if (! coolsynth::diag::Shard::ofSounds().first())
        {
            // four sounds of its own, not a shard of the bank: the first shard runs it. The group still names a test,
            // or the supervisor fails it as one that named none (0.23.0's sound runs).
            beginTest("not in this shard: the first sound shard plays the four sounds");
            // plain words: scripts/ci/Common.ps1 reads a "sound shard k/n: X of N sounds" line as the shard's count
            logMessage("not in this shard: the four sounds play in the first");
            return;
        }
        for (const char* nameText : { "Vibraphone", "Granular Sky", "Steinway Grand", "Glockenspiel" })
        {
            int index = -1;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && index < 0; ++i)
                if (presetName(i) == nameText)
                    index = i;
            beginTest(juce::String(nameText) + ": struck again while it rings, no click");
            expect(index >= 0, "no preset " + juce::String(nameText));
            if (index < 0)
                continue;
            const auto render = [index](bool first)
            {
                auto r = std::make_unique<Recorder>();
                r->loadPreset(index);
                r->play(0.05);
                if (first)
                    r->note(67, true);
                r->play(0.06);
                if (first)
                    r->note(67, false);
                r->play(0.04);
                const auto at = r->now();
                r->note(67, true);
                r->play(0.08);
                return std::make_pair(std::move(r), at);
            };
            const auto [again, at] = render(true);
            const auto [fresh, freshAt] = render(false);
            juce::ignoreUnused(freshAt);
            const auto window = samplesFor(0.012); // the 5 ms fade, the new strike's start, and some
            const Finding f { again->roughness(at, at + window),
                              std::max(again->roughness(at - samplesFor(0.03), at), fresh->roughness(at, at + window)) };
            expect(! clicks(f), "roughness " + juce::String(f.during, 4) + " against its own " + juce::String(f.own, 4)
                                    + " (" + juce::String(f.ratio(), 2) + "x)");
        }
    }
};

static RepeatedKeyClickTests repeatedKeyClickTests;

/** D696: "3-chord tubular bells has a lot of crackling". The owner had the Boost at +12 dB and the layer's volume at
    +6 dB, 21 dB over the sound, and every chord went through the output's soft clip. Chords piled up on Tubular Bells'
    20 s release, faster than the voices free (they steal), driven as far past the knee as his bells were, against the
    same chords quiet enough to stay under it: the safety limiter before the clip only turns the level down, so the turned-up take
    is no rougher. Roughness: per 10 ms, the second difference's share of the energy (a clip's harmonics raise it, a gain
    does not). With the soft clip alone the stand-in recordings' sines came out several dB rougher. */
class OutputLimiterTests final : public juce::UnitTest
{
public:
    OutputLimiterTests() : juce::UnitTest("Output limiter: chords piled up and turned up past their room (D696)", "Audio") {}

    void runTest() override
    {
        if (! coolsynth::diag::Shard::ofSounds().first())
        {
            beginTest("not in this shard: the first sound shard plays it");
            logMessage("not in this shard: Tubular Bells plays in the first");
            return;
        }
        int index = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && index < 0; ++i)
            if (presetName(i) == "Tubular Bells")
                index = i;
        beginTest("Tubular Bells, chords every 50 ms on its long release driven 12.8 dB past the output's knee: "
                  "no 10 ms more than 1 dB rougher than under the knee");
        expect(index >= 0, "no preset Tubular Bells");
        if (index < 0)
            return;
        const auto render = [index](bool turnedUp)
        {
            auto r = std::make_unique<Recorder>();
            r->loadPreset(index);
            // The stand-in recordings' sines are 8 dB louder against the knee than the bells: at the sound's own -3 dB
            // the chords reach 0.88, so the Boost's +12 dB alone drives them 12.8 dB past the knee, as the owner's +21 dB
            // drove the bells 12.3 dB past it. The plain take 18 dB under the sound's level stays under the knee.
            r->set(coolsynth::parameters::ids::masterBoost, turnedUp ? 12.0f : 0.0f);
            r->set("pA.mix.level", turnedUp ? -3.0f : -21.0f);
            r->set(coolsynth::parameters::ids::masterGainDb, 0.0f); // as levelled when this was written (D697 moves it to +2)
            r->play(0.02);
            // 24 three-note chords walking up and down, 50 ms apart and held 40 ms: 72 notes on 16 voices; the stand-in
            // recordings last 0.25 s, so five chords ring at once and the voices steal from the third chord on
            static constexpr int roots[] { 0, 2, 4, 5, 7, 9, 11, 12, 10, 8, 6, 3 };
            for (int c = 0; c < 24; ++c)
            {
                const int root = 60 + roots[c % 12];
                for (const int interval : { 0, 4, 7 })
                    r->midi.addEvent(juce::MidiMessage::noteOn(1, root + interval, static_cast<juce::uint8>(60)), 0);
                r->play(0.04);
                for (const int interval : { 0, 4, 7 })
                    r->midi.addEvent(juce::MidiMessage::noteOff(1, root + interval), 0);
                r->play(0.01);
            }
            r->play(0.5);
            return r;
        };
        const auto plain = render(false);
        const auto loud = render(true);

        float plainPeak = 0.0f, loudPeak = 0.0f;
        for (std::size_t i = 0; i < plain->left.size(); ++i)
        {
            plainPeak = std::max({ plainPeak, std::abs(plain->left[i]), std::abs(plain->right[i]) });
            loudPeak = std::max({ loudPeak, std::abs(loud->left[i]), std::abs(loud->right[i]) });
        }
        expect(plainPeak < 0.8f, "the sound's own level stays under the knee: peak " + juce::String(plainPeak, 3));
        expect(loudPeak > 0.75f, "turned up, it reaches the limiter: peak " + juce::String(loudPeak, 3));

        const auto share = [](const Recorder& r, std::size_t from, std::size_t to, double& energy)
        {
            double rough = 0.0;
            energy = 0.0;
            for (const auto* channel : { &r.left, &r.right })
                for (std::size_t i = std::max<std::size_t>(from, 2); i < to; ++i)
                {
                    const double d2 = (*channel)[i] - 2.0 * (*channel)[i - 1] + (*channel)[i - 2];
                    rough += d2 * d2;
                    energy += static_cast<double>((*channel)[i]) * (*channel)[i];
                }
            return rough / std::max(energy, 1.0e-30);
        };
        const auto frame = samplesFor(0.01);
        double worst = -100.0, worstAt = 0.0;
        for (std::size_t from = 0; from + frame <= std::min(plain->left.size(), loud->left.size()); from += frame)
        {
            double plainEnergy = 0.0, loudEnergy = 0.0;
            const double p = share(*plain, from, from + frame, plainEnergy);
            const double l = share(*loud, from, from + frame, loudEnergy);
            if (plainEnergy / static_cast<double>(2 * frame) < 1.0e-6) // under -60 dBFS: nothing to hear
                continue;
            if (const double excess = 10.0 * std::log10(l / p); excess > worst)
            {
                worst = excess;
                worstAt = static_cast<double>(from) / sampleRate;
            }
        }
        logMessage("worst 10 ms: " + juce::String(worst, 2) + " dB rougher at " + juce::String(worstAt, 2) + " s");
        expect(worst < 1.0, "a 10 ms " + juce::String(worst, 2) + " dB rougher than at the sound's own level, at "
                                + juce::String(worstAt, 2) + " s (a clip's harmonics)");
    }
};

static OutputLimiterTests outputLimiterTests;

// ---- The bank-wide guard (ENGINE-CLICK-FIXES.md, "The bank-wide guard") ---------------------------------------------
namespace
{
    /** The sweep's click detector (`build/click-sweep/detect.py`, the crackle paper's thresholds), its step and click
        parts: a sample the signal's own recent past cannot predict (a 16th-order linear predictor fitted per 256-sample
        hop on a Hann-windowed 1024-sample frame) standing 12 times over the residual just before and after it and 3 times
        over its neighbours' largest, is a click where its loudest millisecond above 3 kHz stands 20 dB over the sound's
        own there, has fallen 15 dB 2 to 8 ms later, and is at least -90 dBFS. The start of a very high note is none
        (highNoteStart, D715). */
    namespace crackle
    {
        constexpr int order = 16, hop = 256, frame = 1024;
        constexpr double stepOver = 12.0, stepFloor = 1.0e-4, overNeighbours = 3.0;
        constexpr double clickProminenceDb = 20.0, clickTailDb = 15.0, clickHighDb = -90.0, prominenceFloorDb = -110.0;
        constexpr double silentDb = -80.0, highOnlyDb = 1.0, slowestFallDb = 3.0, fastestFallDb = 25.0; // highNoteStart

        /** The predictor's error, sample by sample. */
        std::vector<double> residual(const std::vector<float>& s)
        {
            const auto n = s.size();
            const std::size_t hops = std::max<std::size_t>(1, (n + hop - 1) / hop);
            std::vector<std::array<double, order + 1>> coefficients(hops);
            std::vector<double> window(frame), framed(frame);
            for (int i = 0; i < frame; ++i)
                window[static_cast<std::size_t>(i)] = 0.5 - 0.5 * std::cos(2.0 * juce::MathConstants<double>::pi * i / (frame - 1));
            for (std::size_t h = 0; h < hops; ++h)
            {
                const auto start = static_cast<std::ptrdiff_t>(h * hop + hop / 2) - frame / 2;
                for (int i = 0; i < frame; ++i)
                {
                    const auto at = start + i;
                    framed[static_cast<std::size_t>(i)] = (at >= 0 && at < static_cast<std::ptrdiff_t>(n) ? s[static_cast<std::size_t>(at)] : 0.0)
                                                          * window[static_cast<std::size_t>(i)];
                }
                std::array<double, order + 1> r {};
                for (int k = 0; k <= order; ++k)
                    for (int i = 0; i + k < frame; ++i)
                        r[static_cast<std::size_t>(k)] += framed[static_cast<std::size_t>(i)] * framed[static_cast<std::size_t>(i + k)];
                auto& a = coefficients[h];
                a.fill(0.0);
                a[0] = 1.0;
                if (r[0] <= 1.0e-20)
                    continue;
                r[0] = r[0] * (1.0 + 1.0e-9) + 1.0e-14;
                double err = r[0];
                for (int i = 1; i <= order; ++i) // Levinson-Durbin
                {
                    double acc = r[static_cast<std::size_t>(i)];
                    for (int j = 1; j < i; ++j)
                        acc += a[static_cast<std::size_t>(j)] * r[static_cast<std::size_t>(i - j)];
                    const double k = -acc / err;
                    const auto before = a;
                    for (int j = 1; j <= i; ++j)
                        a[static_cast<std::size_t>(j)] = before[static_cast<std::size_t>(j)] + k * before[static_cast<std::size_t>(i - j)];
                    err = std::max(err * (1.0 - k * k), 1.0e-30);
                }
            }
            std::vector<double> e(n);
            for (std::size_t t = 0; t < n; ++t)
            {
                const auto& a = coefficients[std::min(t / hop, hops - 1)];
                double sum = 0.0;
                for (std::size_t j = 0; j <= static_cast<std::size_t>(order) && j <= t; ++j)
                    sum += a[j] * s[t - j];
                e[t] = sum;
            }
            return e;
        }

        double median(std::vector<double> v)
        {
            if (v.empty())
                return 0.0;
            const auto mid = v.size() / 2;
            std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid), v.end());
            const double upper = v[mid];
            if (v.size() % 2 != 0)
                return upper;
            return 0.5 * (upper + *std::max_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid)));
        }

        /** The level of each millisecond, in dBFS. */
        std::vector<double> levelDb(const std::vector<double>& y, double rate)
        {
            const auto length = static_cast<std::size_t>(0.001 * rate);
            std::vector<double> db(y.size() / length);
            for (std::size_t k = 0; k < db.size(); ++k)
            {
                double sum = 0.0;
                for (std::size_t i = k * length; i < (k + 1) * length; ++i)
                    sum += y[i] * y[i];
                db[k] = 10.0 * std::log10(sum / static_cast<double>(length) + 1.0e-30);
            }
            return db;
        }

        std::vector<double> mean(const std::vector<float>& left, const std::vector<float>& right)
        {
            std::vector<double> y(std::min(left.size(), right.size()));
            for (std::size_t i = 0; i < y.size(); ++i)
                y[i] = 0.5 * (static_cast<double>(left[i]) + static_cast<double>(right[i]));
            return y;
        }

        /** The channels' mean through an 8th-order Butterworth high-pass at 3 kHz (detect.py's butter(8, 3000, "hp")),
            in dBFS per millisecond. */
        std::vector<double> highBandDb(const std::vector<float>& left, const std::vector<float>& right, double rate)
        {
            static constexpr double qs[] { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
            const double w0 = 2.0 * juce::MathConstants<double>::pi * 3000.0 / rate, c = std::cos(w0);
            auto y = mean(left, right);
            for (const double q : qs)
            {
                const double alpha = std::sin(w0) / (2.0 * q), a0 = 1.0 + alpha;
                const double b0 = (1.0 + c) / 2.0 / a0, b1 = -(1.0 + c) / a0, b2 = b0, a1 = -2.0 * c / a0, a2 = (1.0 - alpha) / a0;
                double z1 = 0.0, z2 = 0.0;
                for (auto& x : y)
                {
                    const double out = b0 * x + z1;
                    z1 = b1 * x - a1 * out + z2;
                    z2 = b2 * x - a2 * out;
                    x = out;
                }
            }
            return levelDb(y, rate);
        }

        /** Whether millisecond k is where a very high note starts: a plucked string at key 120 is all above 3 kHz and falls
            5 dB a millisecond, 15 dB at key 127, so its start stands out and is gone as a click's is (D715). Silence before
            it, then a sound with nothing below 3 kHz that falls steadily. A tick leaves nothing behind but the
            high-pass's own ringing, 31 dB a millisecond; a step into a note leaves the note, below 3 kHz; a tick's
            reverb falls slower. */
        bool highNoteStart(const std::vector<double>& whole, const std::vector<double>& high, std::size_t k)
        {
            if (k + 3 >= high.size())
                return false;
            for (std::size_t j = k > 5 ? k - 5 : 0; j + 2 <= k; ++j)
                if (whole[j] > silentDb)
                    return false;
            const auto steady = [&](std::size_t j) { const double fall = high[j] - high[j + 1]; return fall >= slowestFallDb && fall <= fastestFallDb; };
            return std::abs(whole[k + 1] - high[k + 1]) <= highOnlyDb && steady(k + 1) && steady(k + 2);
        }

        struct Flag
        {
            std::size_t at = 0;
            double size = 0.0, prominence = 0.0, tail = 0.0, high = -300.0;
            bool onset = false, click = false;
        };

        std::vector<Flag> detect(const std::vector<float>& left, const std::vector<float>& right, double rate)
        {
            const auto n = std::min(left.size(), right.size());
            const auto near = static_cast<std::size_t>(0.001 * rate), far = static_cast<std::size_t>(0.020 * rate);
            const auto neighbours = static_cast<std::size_t>(0.065 * rate), running = static_cast<std::size_t>(0.031 * rate);
            std::vector<std::pair<std::size_t, double>> found;
            for (const auto* channel : { &left, &right })
            {
                const auto e = residual(*channel);
                std::vector<double> sums(n + 1, 0.0);
                for (std::size_t i = 0; i < n; ++i)
                    sums[i + 1] = sums[i] + e[i] * e[i];
                const auto rms = [&](std::ptrdiff_t a, std::ptrdiff_t b)
                {
                    a = std::max<std::ptrdiff_t>(0, a);
                    b = std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(n), b);
                    return b > a ? std::sqrt((sums[static_cast<std::size_t>(b)] - sums[static_cast<std::size_t>(a)]) / static_cast<double>(b - a)) : 0.0;
                };
                for (std::size_t i = 0; i < n; ++i)
                {
                    const double size = std::abs(e[i]);
                    const auto at = static_cast<std::ptrdiff_t>(i);
                    if (size <= stepFloor || size <= stepOver * 0.5 * rms(at - static_cast<std::ptrdiff_t>(running / 2), at + static_cast<std::ptrdiff_t>(running / 2)))
                        continue;
                    const double around = std::max(rms(at - static_cast<std::ptrdiff_t>(far), at - static_cast<std::ptrdiff_t>(near)),
                                                   rms(at + static_cast<std::ptrdiff_t>(near), at + static_cast<std::ptrdiff_t>(far)));
                    if (size <= stepOver * around)
                        continue;
                    // a waveform's own hard edges repeat every period; a click stands over its neighbours' largest
                    double largest = 0.0;
                    for (std::size_t j = i > neighbours ? i - neighbours : 0; j < (i > near ? i - near : 0); ++j)
                        largest = std::max(largest, std::abs(e[j]));
                    for (std::size_t j = i + near; j < std::min(n, i + neighbours); ++j)
                        largest = std::max(largest, std::abs(e[j]));
                    if (size > overNeighbours * largest)
                        found.emplace_back(i, size);
                }
            }
            std::sort(found.begin(), found.end());
            std::vector<Flag> flags;
            std::size_t lastEnd = 0;
            for (const auto& [at, size] : found)
            {
                if (! flags.empty() && at - lastEnd <= static_cast<std::size_t>(0.002 * rate))
                {
                    if (size > flags.back().size)
                    {
                        flags.back().at = at;
                        flags.back().size = size;
                    }
                }
                else
                    flags.push_back({ at, size });
                lastEnd = at;
            }
            if (flags.empty())
                return flags;
            const auto db = highBandDb(left, right, rate), whole = levelDb(mean(left, right), rate);
            const auto ms = static_cast<std::size_t>(0.001 * rate);
            for (auto& f : flags)
            {
                const auto k = std::min(db.size() - 1, f.at / ms);
                double own = -300.0;
                for (std::size_t j = k > 0 ? k - 1 : 0; j < std::min(db.size(), k + 2); ++j)
                    own = std::max(own, db[j]);
                std::vector<double> side, tail;
                for (std::size_t j = k > 50 ? k - 50 : 0; j + 5 <= k; ++j)
                    side.push_back(db[j]);
                for (std::size_t j = k + 5; j < std::min(db.size(), k + 50); ++j)
                    side.push_back(db[j]);
                for (std::size_t j = k + 2; j < std::min(db.size(), k + 9); ++j)
                    tail.push_back(db[j]);
                f.high = own;
                f.prominence = own - std::max(prominenceFloorDb, side.empty() ? own : median(side));
                f.tail = own - std::max(prominenceFloorDb, tail.empty() ? own : median(tail));
                f.click = f.prominence >= clickProminenceDb && f.tail >= clickTailDb && own >= clickHighDb && ! highNoteStart(whole, db, k);
                double before = 0.0;
                std::size_t counted = 0;
                for (std::size_t j = f.at > static_cast<std::size_t>(0.005 * rate) ? f.at - static_cast<std::size_t>(0.005 * rate) : 0; j + 2 < f.at; ++j, ++counted)
                    before += static_cast<double>(left[j]) * left[j] + static_cast<double>(right[j]) * right[j];
                f.onset = counted == 0 || std::sqrt(before / (2.0 * static_cast<double>(counted))) < 1.0e-4;
            }
            return flags;
        }

        /** The clicks among the flags from `from` on: how many and the loudest's level above 3 kHz. */
        std::pair<int, double> clicksFrom(const std::vector<Flag>& flags, std::size_t from = 0, std::size_t to = SIZE_MAX)
        {
            int count = 0;
            double loudest = -300.0;
            for (const auto& f : flags)
                if (f.click && f.at >= from && f.at < to)
                {
                    ++count;
                    loudest = std::max(loudest, f.high);
                }
            return { count, loudest };
        }
    }

    /** A host's transport: playing from the first block (so every random number starts from its seed, D222), at a tempo
        the test may change between blocks. */
    struct HostTransport final : juce::AudioPlayHead
    {
        double bpm = 120.0, ppq = 0.0;

        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo position;
            position.setBpm(bpm);
            position.setPpqPosition(ppq);
            position.setIsPlaying(true);
            return position;
        }
    };

    struct Played
    {
        int note;
        double at, length;
        int velocity = 100;
    };

    /** The processor as a host plays it: blocks of any length up to 512, the transport running. */
    struct HostRig
    {
        static constexpr int largestBlock = 512;
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        HostTransport transport;
        juce::AudioBuffer<float> buffer { 2, largestBlock };
        std::vector<float> left, right;

        HostRig()
        {
            synth->setPlayConfigDetails(0, 2, sampleRate, largestBlock);
            synth->prepareToPlay(sampleRate, largestBlock);
            synth->setPlayHead(&transport);
            // The sound, not how busy the computer is: live, a block that took most of its time lets a released voice go
            // (D222's emergency). At blocks of 1 a Debug block's fixed work sits near that line, and on a busy computer
            // the held key's release was cut short at 0.78 s, -89 dB above 3 kHz (the 0.23.0 whole run, D597).
            synth->ignoreLoadForTesting(true);
        }

        ~HostRig() { synth->setPlayHead(nullptr); }

        HostRig(const HostRig&) = delete;
        HostRig& operator=(const HostRig&) = delete;

        /** A sound written as a bank file writes it; the problems found, if any. */
        juce::StringArray load(const juce::String& bankText)
        {
            const auto parsed = coolsynth::presets::parseBankFile(bankText, "guard");
            if (! parsed.errors.isEmpty() || parsed.presets.empty())
                return parsed.errors.isEmpty() ? juce::StringArray("no sound in the text") : parsed.errors;
            auto problems = coolsynth::presets::applyFactoryPreset(synth->getValueTreeState(), parsed.presets.front());
            synth->loadSampledInstrumentsNow();
            return problems;
        }

        /** `seconds` in host blocks taking their lengths from `blocks` in turn, each key on its own sample;
            `beforeBlock` (the block's first sample) moves what a host moves between blocks. */
        void play(double seconds, const std::vector<int>& blocks, const std::vector<Played>& keys, const std::function<void(std::size_t)>& beforeBlock = {})
        {
            const auto total = samplesFor(seconds);
            std::size_t done = 0, which = 0;
            left.reserve(total);
            right.reserve(total);
            while (done < total)
            {
                const auto length = std::min<std::size_t>(static_cast<std::size_t>(blocks[which++ % blocks.size()]), total - done);
                if (beforeBlock)
                    beforeBlock(done);
                juce::MidiBuffer midi;
                for (const auto& k : keys)
                {
                    const auto on = samplesFor(k.at), off = samplesFor(k.at + k.length);
                    if (off >= done && off < done + length)
                        midi.addEvent(juce::MidiMessage::noteOff(1, k.note), static_cast<int>(off - done));
                    if (on >= done && on < done + length)
                        midi.addEvent(juce::MidiMessage::noteOn(1, k.note, static_cast<juce::uint8>(k.velocity)), static_cast<int>(on - done));
                }
                juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(), 2, static_cast<int>(length));
                view.clear();
                synth->processBlock(view, midi);
                left.insert(left.end(), view.getReadPointer(0), view.getReadPointer(0) + length);
                right.insert(right.end(), view.getReadPointer(1), view.getReadPointer(1) + length);
                transport.ppq += static_cast<double>(length) / sampleRate * transport.bpm / 60.0;
                done += length;
            }
        }
    };

    /** A test sound in bank text, as the sweep wrote its own (`build/click-sweep/matrix.py`): a soft envelope, poly, the
        layer at -10 dB. */
    juce::String guardSound(const juce::String& lines)
    {
        return "[Guard]\n" + lines + "\nenv1 = attack=100 decay=300 sustain=1 release=300\nvoice = env2ToP1=0\nplay = mode=poly\nmix = level=-10\nmaster = 0\n";
    }
}

class BankGuardTests final : public juce::UnitTest
{
public:
    BankGuardTests() : juce::UnitTest("Click detector: the bank-wide guard", "Audio") {}

    void runTest() override
    {
        const int presets = coolsynth::presets::getFactoryPresetCount();

        beginTest("The sweep's detector hears a step on a sine, and not the sine");
        {
            std::vector<float> l(samplesFor(1.0)), r;
            for (std::size_t i = 0; i < l.size(); ++i)
                l[i] = 0.3f * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * 220.0 * static_cast<double>(i) / sampleRate));
            r = l;
            // its start from silence is an onset; the steady part from 0.1 s on
            const auto from = samplesFor(0.1), to = samplesFor(0.95);
            expectEquals(crackle::clicksFrom(crackle::detect(l, r, sampleRate), from, to).first, 0, "a steady sine");
            for (std::size_t i = samplesFor(0.5); i < l.size(); ++i)
                l[i] += 0.02f;
            r = l;
            const auto [count, loudest] = crackle::clicksFrom(crackle::detect(l, r, sampleRate), from, to);
            expectEquals(count, 1, "a step of -34 dB, above 3 kHz at " + juce::String(loudest, 1));
        }

        beginTest("A very high note's start is no click, and a tick or a step out of silence still is (D715)");
        {
            // each at several places in the detector's millisecond
            const auto clicksOf = [](const std::function<double(double)>& at, int offset) // `at`: the sound, ms from its start
            {
                std::vector<float> l(samplesFor(0.4), 0.0f);
                const auto start = samplesFor(0.2) + static_cast<std::size_t>(offset);
                for (std::size_t i = start; i < l.size(); ++i)
                    l[i] = static_cast<float>(at(1000.0 * static_cast<double>(i - start) / sampleRate));
                return crackle::clicksFrom(crackle::detect(l, l, sampleRate)).first;
            };
            const auto tone = [](double hz, double fall)
            {
                return [=](double ms) { return 0.1 * std::min(1.0, 10.0 * ms) * std::sin(juce::MathConstants<double>::twoPi * hz * 0.001 * ms) * std::pow(10.0, -0.05 * fall * ms); };
            };
            juce::Random random(712);
            for (int offset = 0; offset < 48; offset += 5)
            {
                const auto where = " at sample " + juce::String(offset);
                expectEquals(clicksOf(tone(8372.0, 5.0), offset), 0, "key 120's tone, falling 5 dB a millisecond" + where);
                expectEquals(clicksOf(tone(12543.0, 15.0), offset), 0, "key 127's tone, falling 15 dB a millisecond" + where);
                for (const int length : { 1, 2, 4 })
                    expectEquals(clicksOf([length](double ms) { return ms * 0.001 * sampleRate < length - 0.5 ? 0.05 : 0.0; }, offset), 1,
                                 "a tick of " + juce::String(length) + " samples" + where);
                expectEquals(clicksOf([](double ms) { return 0.1 * std::cos(juce::MathConstants<double>::twoPi * 0.22 * ms); }, offset), 1, "a step into a 220 Hz note" + where);
                expectEquals(clicksOf([&random](double ms) { return ms < 0.01 ? 0.1 : 0.001 * (random.nextDouble() - 0.5) * std::pow(10.0, -0.006 * ms); }, offset), 1,
                             "a tick with a reverb behind it" + where);
            }
            for (int i = 0; i < presets; ++i)
                if (presetName(i) == "Basic String")
                {
                    HostRig rig;
                    rig.synth->setCurrentProgram(i);
                    rig.play(3.0, { blockSize }, { { 120, 0.1, 0.5 }, { 127, 0.8, 0.5 }, { 120, 1.5, 0.5 }, { 127, 2.2, 0.5 } });
                    const auto flags = crackle::detect(rig.left, rig.right, sampleRate);
                    logMessage("Basic String at keys 120 and 127: " + juce::String(flags.size()) + " sharp starts");
                    expect(! flags.empty(), "the starts are seen");
                    expectEquals(crackle::clicksFrom(flags).first, 0, "Basic String at keys 120 and 127");
                }
        }

        beginTest("Every factory sound through the sweep's detector on its line, and the low band at its first note (the bank-wide guard)");
        {
            // The flags each sound has of its own, from this test's own run on the engine after the click fixes
            // (`docs/research/engine-click-sweep.md`, "The sweep again": fast attacks on bright sources, pure tones'
            // starts, LoFi crackle, square gates). Basic FM, Basic Sine, DX7 BASS 1 and TX81Z LatelyBass tick at their
            // near-zero attacks (D432), the bank's work. The sampled instruments play the test program's stand-in (sines
            // rising over 2 ms), whose starts flag at -79 to -89 dBFS. The low band's 2 % is the paper's: the first note
            // is a 110 Hz A, whose first 20 ms hold 2.2 periods, so a plain sine reads about 2 % on its own (the sweep's
            // 1.9 %). Anything more than written here fails: a click more, one louder by 3 dB, or the first note's first
            // 20 ms a point further off centre. The Folder's fresh-note start reworked (TODO 49) moved the four sounds
            // with a Folder at Symmetry off 0: Folded Wood 3.0 to 4.4 %, Folded Voice 4.0 to 4.1, Reed Bark 17.3 to
            // 15.5, Rust Bass's one click -86.3 to -85.8 dBFS. The levelling by the whole note (D697) moved 31 entries by
            // their sound's level change alone (each loudest flag by the master's change, the same flags; a raised
            // sound's faintest flag over the floor, a lowered one's under it): Vibraphone, 3.5 dB down, has none left.
            struct Own
            {
                const char* name;
                int clicks;
                double loudestDb;  // above 3 kHz
                double lowPercent; // the first 20 ms' mean against the first note's peak, where over 2 %
            };
            static const Own own[] {
                { "Basic Pulse", 0, -300.0, 2.9 },
                { "Basic Sine", 0, -300.0, 5.4 },
                { "Basic Arp", 1, -26.7, 0.0 },
                // the Workshop's inits (D454): the stand-in grand's starts as Steinway Grand's, a saw and a square
                // starting together
                { "Basic Sample", 2, -82.4, 0.0 },
                { "Basic Layers", 0, -300.0, 2.2 },
                // Grain's cloud starting full (0.9.4): its first 20 ms are no longer near silence, and read as a saw's
                // start does (under 20 Hz -36.9 dB of the first 100 ms, Basic Saw's -37.1)
                { "Basic Grain", 0, -300.0, 2.7 },
                { "Chip Bounce", 0, -300.0, 3.2 },
                { "Pressure Reese", 0, -300.0, 3.3 },
                { "SID Squelch", 0, -300.0, 4.4 },
                { "Slap String", 7, -39.3, 0.0 },
                { "Table Reese", 0, -300.0, 2.6 },
                { "FM Scream", 5, -69.1, 0.0 },
                { "Folded Voice", 0, -300.0, 4.1 },
                { "Glass Throat", 1, -79.0, 0.0 },
                { "Vowel Whistle", 0, -300.0, 5.1 },
                { "Bells Over Reeds", 0, -300.0, 3.3 },
                { "Choir Bellows", 0, -300.0, 3.4 },
                { "Glass Stops", 3, -72.7, 12.8 },
                { "Hammered Grand", 1, -58.1, 0.0 },
                { "Quill Tines", 7, -72.2, 2.9 },
                { "Reed Bark", 0, -300.0, 15.5 },
                { "Suitcase Circuit", 0, -300.0, 5.1 },
                { "Sympathetic Ghost", 1, -85.3, 2.2 },
                { "Taped Grand", 0, -300.0, 12.5 },
                { "Tin Lantern", 0, -300.0, 13.1 },
                { "Tine Weather", 0, -300.0, 7.2 },
                { "Wire Hymn", 1, -85.0, 3.4 },
                { "Cartridge Balafon", 0, -300.0, 5.7 },
                { "Folded Wood", 0, -300.0, 4.4 },
                { "Melting Carillon", 0, -300.0, 2.2 },
                { "Looping Plectrum", 1, -45.1, 0.0 },
                { "Mandola Haze", 14, -72.9, 0.0 },
                { "Mallet Clocks", 4, -77.8, 0.0 },
                { "Cassette Keys", 0, -300.0, 5.3 },
                { "Bedroom Bass", 0, -300.0, 19.9 },
                { "Dusty Mallet", 2, -42.6, 7.7 },
                { "Coin Pulse", 0, -300.0, 2.3 },
                { "Boss Bass", 0, -300.0, 3.5 },
                { "Static Hit", 0, -300.0, 22.4 },
                { "SCC Lead", 0, -300.0, 2.6 },
                { "Satellite Ping", 2, -46.8, 0.0 },
                { "Kalimba", 0, -300.0, 3.0 },
                { "Harp String", 0, -300.0, 3.3 },
                // 0.21.0 (D590): on the VA saw, the Diode, Accent and Slide; 0.26.0 (D621): a high-pass in P2 brings its
                // first 20 ms nearer the centre, 13.0 to 7.1 %
                { "Acid", 0, -300.0, 7.1 },
                { "Rust Bass", 1, -85.8, 0.0 },
                { "Furnace Drone", 0, -300.0, 2.4 },
                { "Moog Bass", 0, -300.0, 2.2 },
                { "Supersaw", 0, -300.0, 2.9 },
                // 0.26.0 (D621): Pure Sub's sine without a random start and a fresh Drive at its mix: clean, out of the
                // table; 808 Boom's slower attacks: no click, its pitch drop's first 20 ms 10.2 %
                { "808 Boom", 0, -300.0, 10.2 },
                { "Wobble", 0, -300.0, 6.6 },
                { "FM Knock", 2, -64.8, 19.0 },
                { "Donk", 1, -28.8, 5.5 },
                // (Succession 808 left the bank in 0.26.0, D607)
                { "Step Filter", 0, -300.0, 2.0 },
                { "Steinway Grand", 2, -82.8, 0.0 },
                { "Yamaha Upright", 2, -81.8, 0.0 },
                { "Old Upright", 2, -84.8, 0.0 },
                { "Flemish Harpsichord", 2, -83.3, 0.0 },
                { "Italian Harpsichord", 2, -81.8, 0.0 },
                { "FM Keys", 2, -83.8, 0.0 },
                { "Violins", 7, -83.1, 0.0 },
                { "Violas", 7, -83.6, 0.0 },
                { "Cellos", 7, -81.6, 0.0 },
                { "Double Bass", 3, -86.6, 0.0 },
                { "Solo Violin", 7, -84.1, 0.0 },
                { "Folk Harp", 2, -82.6, 0.0 },
                { "Dan Tranh", 2, -80.1, 0.0 },
                { "Kalimba", 2, -83.6, 0.0 },
                { "Horn", 5, -85.9, 0.0 },
                { "Trumpet", 6, -84.4, 0.0 },
                { "Tuba", 7, -82.4, 0.0 },
                { "Trombone", 4, -86.4, 0.0 },
                { "Old Trombone", 8, -78.4, 0.0 },
                { "Flute", 6, -84.7, 0.0 },
                { "Clarinet", 6, -85.7, 0.0 },
                { "Bassoon", 3, -86.7, 0.0 },
                { "Saxello", 7, -83.7, 0.0 },
                { "Tenor Sax", 7, -82.7, 0.0 },
                { "Ocarina", 4, -86.2, 0.0 },
                { "Harmonica", 4, -86.8, 0.0 },
                { "Didgeridoo", 8, -74.7, 0.0 },
                { "Marimba", 2, -81.4, 0.0 },
                { "Xylophone", 2, -80.9, 0.0 },
                { "Balafon", 2, -82.9, 0.0 },
                { "Glockenspiel", 2, -82.9, 0.0 },
                { "Tubular Bells", 2, -81.9, 0.0 },
                { "Tubular Glock", 2, -80.4, 0.0 },
                { "Hand Chimes", 2, -85.9, 0.0 },
                { "Wine Glasses", 7, -80.4, 0.0 },
                { "Timpani", 2, -81.4, 0.0 },
                { "DX7 BASS 1", 0, -300.0, 8.7 },
                { "Prophet-5 Sync II", 0, -300.0, 13.3 },
                { "Prophet-5 Brass", 0, -300.0, 3.2 },
                { "Minimoog Fat Bass", 0, -300.0, 7.0 },
                { "TX81Z LatelyBass", 1, -35.1, 4.0 },
                { "Contact Opening I", 0, -300.0, 2.7 },
                { "Washed Poly", 0, -300.0, 2.1 },
                { "Tine Clav", 0, -300.0, 2.7 },
                { "Buzz Drop", 0, -300.0, 7.0 },
                { "Square Grit", 0, -300.0, 2.1 },
                { "Fizz Melody", 0, -300.0, 8.5 },
                { "Pirate Radio", 0, -300.0, 4.6 },
                { "Cut-Up Chords", 0, -300.0, 3.2 },
                { "Glitch Pad", 1, -79.4, 0.0 },
                // 0.24.0 (D596, D597): the loop's crossfade evened by the windows' likeness. On the test library's
                // stand-in recordings the later notes' 2 ms rise now flags as the first note's did (the loudest within
                // 2 dB of the first note's; nothing at a loop's join), so the looped stand-ins above count every note's start, and
                // these two flag where they did not
                { "Recorders", 2, -87.2, 0.0 },
                { "Pipe Organ", 2, -87.2, 0.0 },
                // 0.24.0: the ARP, Oberheim and Alpha Juno sounds whose first 20 ms sit off centre (their low
                // saws and the hoover's swoop up from an octave below, under a 25 Hz high-pass)
                { "2600 Sample & Hold", 0, -300.0, 2.5 },
                { "2600 Three-VCO Lead", 0, -300.0, 2.8 },
                { "SEM Bass", 0, -300.0, 4.2 },
                // 0.26.0 (D621): Alpha Juno Hoover rebuilt, its swoop and the Vintage Chorus: clean, out of the table
            };
            // two sounds may share a name (Kalimba): the larger of each
            const auto ownOf = [](const juce::String& nameText) -> std::optional<Own>
            {
                std::optional<Own> found;
                for (const auto& o : own)
                    if (nameText == o.name)
                        found = ! found ? o
                                        : Own { o.name, std::max(found->clicks, o.clicks), std::max(found->loudestDb, o.loudestDb),
                                                std::max(found->lowPercent, o.lowPercent) };
                return found;
            };
            // the sweep's bank pass line: gaps, overlaps, a key again (build/click-sweep/bankpass.py)
            const std::vector<Played> line { { 45, 0.1, 0.30 }, { 48, 0.35, 0.20 }, { 52, 0.6, 0.30 },  { 50, 0.85, 0.20 }, { 55, 1.1, 0.30 },
                                             { 53, 1.35, 0.20 }, { 57, 1.6, 0.30 }, { 60, 1.85, 0.20 }, { 57, 2.1, 0.30 },  { 52, 2.35, 0.6 } };
            juce::StringArray failed, named, table;
            int sounds = 0;
            for (int i = 0; i < presets; i += sampleStep())
            {
                if (! wanted(i))
                    continue;
                ++sounds;
                HostRig rig;
                rig.synth->setCurrentProgram(i);
                rig.synth->loadSampledInstrumentsNow();
                if (const auto* tempo = rig.synth->getValueTreeState().getRawParameterValue(coolsynth::parameters::ids::arpInternalTempoBpm))
                    rig.transport.bpm = tempo->load(); // the sound's own tempo, as the bank pass played it
                rig.play(3.2, { blockSize }, line);
                const auto flags = crackle::detect(rig.left, rig.right, sampleRate);
                const auto [clicks, loudest] = crackle::clicksFrom(flags);
                // the low band: the first note's first 20 ms against its peak
                const auto start = samplesFor(0.1);
                double mean = 0.0, peak = 0.0;
                for (std::size_t s = start; s < start + samplesFor(0.02); ++s)
                    mean += 0.5 * (static_cast<double>(rig.left[s]) + rig.right[s]);
                mean /= static_cast<double>(samplesFor(0.02));
                for (std::size_t s = start; s < start + samplesFor(0.25); ++s)
                    peak = std::max(peak, std::abs(0.5 * (static_cast<double>(rig.left[s]) + rig.right[s])));
                const double lowPercent = peak > 1.0e-4 ? 100.0 * std::abs(mean) / peak : 0.0;
                const auto nameText = presetName(i);
                if (clicks > 0 || lowPercent > 2.0)
                    table.add("{ \"" + nameText + "\", " + juce::String(clicks) + ", " + juce::String(clicks > 0 ? loudest : -300.0, 1) + ", "
                              + juce::String(lowPercent > 2.0 ? lowPercent : 0.0, 1) + " },");
                const auto known = ownOf(nameText);
                const int allowedClicks = known ? known->clicks : 0;
                const double allowedLoudest = known ? known->loudestDb + 3.0 : -300.0;
                const double allowedLow = known ? std::max(2.0, known->lowPercent + 1.0) : 2.0;
                const bool tooMany = clicks > allowedClicks || (clicks > 0 && loudest > allowedLoudest);
                if (tooMany || lowPercent > allowedLow)
                {
                    juce::String where;
                    for (const auto& f : flags)
                        if (f.click)
                            where << " " << juce::String(static_cast<double>(f.at) / sampleRate, 3) << " s (" << juce::String(f.high, 1) << ")";
                    failed.add(nameText + ": " + juce::String(clicks) + " clicks, the loudest " + juce::String(loudest, 1) + " dBFS above 3 kHz, at" + where
                               + "; low band " + juce::String(lowPercent, 1) + " %");
                }
                else if (known)
                    named.add(nameText);
            }
            logMessage(juce::String(sounds) + " sounds; their own, as written: " + (named.isEmpty() ? juce::String("none") : named.joinIntoString(", ")));
            if (coolsynth::diag::Shard::ofSounds().set)
                logMessage(coolsynth::diag::Shard::ofSounds().note(sounds, coolsynth::presets::getFactorySoundCount())); // 0.22.0: of the sounds walked, not the program list's stand-ins
            if (! failed.isEmpty() || juce::SystemStats::getEnvironmentVariable("COOLSYNTH_GUARD_TABLE", {}).isNotEmpty())
                logMessage("every sound with a flag of its own, as the table above writes it:\n" + table.joinIntoString("\n"));
            expect(failed.isEmpty(), "more than the sound's own:\n" + failed.joinIntoString("\n"));
        }

        // The two below play test sounds of their own, not the bank: with a shard of the bank, the first shard runs them.
        if (! coolsynth::diag::Shard::ofSounds().first())
            return;

        beginTest("A knob moved as the host moves it, at blocks of 1, 7, 32, 512 and of uneven lengths, flags no more than at 256 and is no louder above 3 kHz by 3 dB");
        {
            // Every setting the sweep moved through a route (build/click-sweep/groups.py and groups2.py), on the sound it
            // moved it on; the slot's moved setting is last on its line.
            struct Moved
            {
                const char* lines;
                const char* slot;
            };
            static const Moved moved[] {
                { "g1 = VA shape=sine level=0.8", "g1" },
                { "g1 = VA shape=sine level=0.8 pan=0", "g1" },
                { "g1 = VA shape=sine level=0.8 fine=0", "g1" },
                { "g1 = VA level=0.8 shape=saw\np1 = Ladder cutoff=800 res=0.1 key=0.5", "g1" },
                { "g1 = VA shape=pulse level=0.8 pw=0.5\np1 = Ladder cutoff=800 res=0.1 key=0.5", "g1" },
                { "g1 = VA shape=saw detune=20 level=0.8 unison=4\np1 = Ladder cutoff=800 res=0.1 key=0.5", "g1" },
                { "g1 = VA shape=saw level=0.8\np1 = Ladder res=0.1 key=0.5 cutoff=800", "p1" },
                { "g1 = VA shape=sine level=0.8\np1 = Drive drive=12 curve=soft mix=1 tone=0.95", "p1" },
                { "g1 = VA shape=sine level=0\ng2 = VA shape=saw oct=1 combine=ring level=0.8 amount=0.5\np1 = Ladder cutoff=800 res=0.1 key=0.5", "g2" },
                { "g1 = Wavetable table=classic level=0.8 pos=0.5", "g1" },
                { "g1 = FM4 ratio2=2 level2=0.5 level=0.8 algo=stack", "g1" },
                { "g1 = Noise type=white level=0.8 tone=0.95\np1 = Ladder cutoff=800 res=0.1 key=0.5", "g1" },
                { "g1 = Modal material=tine decay=10 damp=0 release=1 level=0.9 hard=0.5 pos=0.3", "g1" },
                { "g1 = Modal material=tine decay=10 damp=0 release=1 level=0.9 pos=0.3 hard=0.5", "g1" },
                { "g1 = Modal decay=10 hard=0.5 pos=0.3 damp=0 release=1 level=0.9 material=tine", "g1" },
                { "g1 = String decay=6 damp=0.3 release=0.6 level=0.9 pick=0.7 pos=0.2", "g1" },
                { "g1 = String decay=6 damp=0.3 release=0.6 level=0.9 pos=0.2 pick=0.7", "g1" },
                { "g1 = Sample sample=violins style=sustain loop=on level=0.9 start=0", "g1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Delay feedback=0.5 mix=0.4 time=250", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Delay time=250 mix=0.4 feedback=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Delay time=250 feedback=0.5 mix=0.4", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Reverb damping=0.5 mix=0.4 size=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Reverb size=0.5 damping=0.5 mix=0.4", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Reverb size=0.5 damping=0.5 mix=0.4 predelay=0", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Reverb size=0.5 damping=0.5 mix=0.4 shimmer=0", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Reverb size=0.6 mix=0.5 modulation=0", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Chorus rate=0.6 mix=0.5 depth=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Chorus depth=0.5 mix=0.5 rate=0.6", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Phaser rate=0.5 depth=0.6", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Phaser depth=0.6 rate=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Flanger rate=0.3 feedback=0.5 mix=0.5 depth=0.7", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Flanger rate=0.3 depth=0.7 mix=0.5 feedback=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Flanger rate=0.3 depth=0.7 feedback=0.5 mix=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Drive mix=1 amount=0.3", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Drive amount=0.3 mix=1", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = LoFi flutter=0.1 bandwidth=0.8 wow=0.2", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = LoFi wow=0.2 flutter=0.1 bandwidth=0.8 bits=16", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = LoFi wow=0.2 flutter=0.1 bandwidth=0.8 rate=48000", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = LoFi wow=0.2 flutter=0.1 bandwidth=0.8 mix=1", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = LoFi wow=0 flutter=0 bandwidth=0.95", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Compressor mix=1 amount=0.3", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Compressor amount=0.3 mix=1", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = EQ low=3 tilt=0 high=3", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = EQ high=3 tilt=0 low=3", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Pump division=1/4 release=0.5 depth=0.6", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Pump depth=0.6 division=1/4 release=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Grain size=120 density=20 spray=0.2 mix=0.5 position=250", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Grain size=120 density=20 position=250 spray=0.2 mix=0.5 pitch=0", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Grain size=120 density=20 position=250 spray=0.2 mix=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Grain density=20 position=250 spray=0.2 mix=0.5 size=120", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Room damping=0.5 mix=0.3 size=0.4", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Room size=0.4 damping=0.5 mix=0.3", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Pitch mix=0.5 pitch=12", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Pitch pitch=12 mix=0.5", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Pitch pitch=12 mix=0.5 delay=0", "i1" },
                { "g1 = VA shape=sine level=0.8\ni1 = Pitch pitch=12 mix=0.5 fine=0", "i1" },
            };
            // TODO 49's 18 settings bound by the host's block now glide over a fixed 20 ms, carried across blocks, and
            // 16 meet the plain rule (Flanger Depth at a block of 1 -50.2 dBFS above 3 kHz before, -104.0 now). Three
            // keep one flag at some blocks that 256 lacks, measured in the glide's first run: the rack Drive's Amount
            // (its own sound -73.0 at every block, a flag at -85.5 at blocks of 1, 7 and uneven) and Mix (not among
            // the 18, a new flag at -88.9 at 1 and 7), and the Pitch insert's Mix, whose spectral shifter meets the step at another point of its frame
            // (-76.9 at 1, -78.1 at 512, -88.7 at 256, a flag at each). They may flag once more than at 256 and be up
            // to 3 dB louder than this (TODO 50).
            static const std::pair<const char*, double> blockBound[] {
                { "i1 = Drive mix=1 amount=0.3", -73.0 },
                { "i1 = Drive amount=0.3 mix=1", -88.9 },
                { "i1 = Pitch mix=0.5 pitch=12", -76.9 },
            };
            const std::vector<std::pair<juce::String, std::vector<int>>> patterns {
                { "1", { 1 } }, { "7", { 7 } }, { "32", { 32 } }, { "512", { 512 } }, { "uneven", { 3, 17, 250, 1, 64, 13, 500, 9 } } };
            const std::vector<Played> held { { 57, 0.02, 0.76 } };
            juce::StringArray failed, problems;
            int settings = 0;
            for (const auto& m : moved)
            {
                const auto text = guardSound(m.lines);
                // the moved setting's parameter: the slot's last entry
                juce::String id;
                for (const auto& p : coolsynth::presets::parseBankFile(text, "guard").presets)
                    for (const auto& e : p.entries)
                        if (e.parameterId.startsWith("pA." + juce::String(m.slot) + "."))
                            id = e.parameterId;
                juce::String what;
                for (const auto& l : juce::StringArray::fromLines(m.lines))
                    if (l.startsWith(juce::String(m.slot) + " = "))
                        what = l;
                // Its whole travel: up (or down) over 0.2 s from 0.2 s, held, back in one step at 0.55 s, as a host's
                // automation sends it, once a block.
                const auto render = [&](const std::vector<int>& blocks)
                {
                    auto rig = std::make_unique<HostRig>();
                    for (const auto& problem : rig->load(text))
                        problems.addIfNotAlreadyThere(what + ": " + problem);
                    auto* parameter = rig->synth->getValueTreeState().getParameter(id);
                    if (parameter == nullptr)
                        problems.addIfNotAlreadyThere(what + ": no parameter " + id);
                    const float from = parameter != nullptr ? parameter->getValue() : 0.0f, to = from < 0.5f ? 1.0f : 0.0f;
                    float last = from;
                    rig->play(0.8, blocks, held, [&](std::size_t at)
                    {
                        const double t = static_cast<double>(at) / sampleRate;
                        const float v = t < 0.2 ? from : t < 0.4 ? from + (to - from) * static_cast<float>((t - 0.2) / 0.2) : t < 0.55 ? to : from;
                        if (parameter != nullptr && v != last)
                            parameter->setValueNotifyingHost(v);
                        last = v;
                    });
                    return rig;
                };
                if (id.isEmpty())
                {
                    problems.add(what + ": no setting on its slot");
                    continue;
                }
                ++settings;
                const auto loudestHigh = [](const HostRig& r)
                {
                    const auto db = crackle::highBandDb(r.left, r.right, sampleRate);
                    double most = -300.0;
                    for (std::size_t k = 150; k < db.size(); ++k)
                        most = std::max(most, db[k]);
                    return most;
                };
                const auto reference = render({ blockSize });
                const auto [referenceClicks, referenceLoudest] = crackle::clicksFrom(crackle::detect(reference->left, reference->right, sampleRate), samplesFor(0.15));
                const double referenceHigh = loudestHigh(*reference);
                std::optional<double> bound;
                for (const auto& [l, worst] : blockBound)
                    if (what == l)
                        bound = worst;
                juce::String line = what + " (" + id + "): at 256 " + juce::String(referenceClicks) + " clicks, above 3 kHz " + juce::String(referenceHigh, 1)
                                    + (bound ? " (bound by its block, " + juce::String(*bound, 1) + ")" : juce::String());
                for (const auto& [nameText, blocks] : patterns)
                {
                    const auto r = render(blocks);
                    const auto [count, loudest] = crackle::clicksFrom(crackle::detect(r->left, r->right, sampleRate), samplesFor(0.15));
                    const double high = loudestHigh(*r);
                    line << "; " << nameText << " " << count << ", " << juce::String(high, 1);
                    // under -90 dBFS above 3 kHz nothing counts (the paper's floor)
                    const bool more = bound ? count > referenceClicks + 1 || high > *bound + 3.0
                                            : count > referenceClicks || (high > referenceHigh + 3.0 && high > crackle::clickHighDb);
                    if (more)
                        failed.add(what + " at blocks of " + nameText + ": " + juce::String(count) + " clicks (" + juce::String(loudest, 1) + "), above 3 kHz "
                                   + juce::String(high, 1) + " against " + juce::String(referenceClicks) + " and " + juce::String(referenceHigh, 1) + " at 256");
                }
                logMessage(line);
                juce::ignoreUnused(referenceLoudest);
            }
            expect(problems.isEmpty(), "the sounds as written: " + problems.joinIntoString("; "));
            expect(settings >= 50, "settings moved: " + juce::String(settings));
            expect(failed.isEmpty(), "a block size flags more:\n" + failed.joinIntoString("\n"));
        }

        beginTest("A tempo change while an arp, a synced delay and a synced LFO run flags nothing the same render at either fixed tempo lacks");
        {
            const auto text = guardSound("g1 = VA shape=saw level=0.8\np1 = Ladder cutoff=800 res=0.1 key=0.5\n"
                                         "glfo1 = shape=sine sync=on division=1/8 retrigger=off\nmod = src=glfo1 dst=p1.cutoff amount=0.5\n"
                                         "arp = on rate=1/16 pattern=up octaves=2 gate=0.5\ni1 = Delay sync=on division=1/8. feedback=0.5 mix=0.4")
                                  .replace("attack=100", "attack=5");
            const std::vector<Played> chord { { 48, 0.05, 2.9 }, { 52, 0.05, 2.9 }, { 55, 0.05, 2.9 } };
            const double change = 1.5;
            const auto render = [&](double before, double after)
            {
                auto rig = std::make_unique<HostRig>();
                const auto problems = rig->load(text);
                expect(problems.isEmpty(), "the sound as written: " + problems.joinIntoString("; "));
                rig->transport.bpm = before;
                rig->play(3.2, { blockSize }, chord, [&](std::size_t at) { rig->transport.bpm = static_cast<double>(at) / sampleRate < change ? before : after; });
                return rig;
            };
            const auto window = [&](const HostRig& r)
            {
                return crackle::clicksFrom(crackle::detect(r.left, r.right, sampleRate), samplesFor(change - 0.05), samplesFor(change + 0.25));
            };
            const auto slow = render(120.0, 120.0), fast = render(150.0, 150.0), changing = render(120.0, 150.0);
            const auto [slowClicks, slowLoudest] = window(*slow);
            const auto [fastClicks, fastLoudest] = window(*fast);
            const auto [clicks, loudest] = window(*changing);
            logMessage("around the change: at 120 " + juce::String(slowClicks) + " clicks (" + juce::String(slowLoudest, 1) + "), at 150 " + juce::String(fastClicks)
                       + " (" + juce::String(fastLoudest, 1) + "), 120 to 150 " + juce::String(clicks) + " (" + juce::String(loudest, 1) + ")");
            expect(clicks <= std::max(slowClicks, fastClicks), "the change flags more: " + juce::String(clicks));
            expect(clicks == 0 || loudest <= std::max(slowLoudest, fastLoudest) + 3.0, "the change's loudest " + juce::String(loudest, 1));
        }
    }
};

static BankGuardTests bankGuardTests;

/** Opt-in, to study a sound the ear flagged: COOLSYNTH_RENDER_PRESET (a factory preset's name) playing
    COOLSYNTH_RENDER_NOTES ("note:at:length:velocity,..." in seconds, as the listening page's phrases) for
    COOLSYNTH_RENDER_SECONDS, written as a 32-bit float stereo WAV to COOLSYNTH_RENDER_OUT, at 48 kHz in 256-sample
    blocks, each key landing on its own sample. */
class PresetRenderTool final : public juce::UnitTest
{
public:
    PresetRenderTool() : juce::UnitTest("Preset render to a file (opt-in)", "Audio") {}

    void runTest() override
    {
        const auto nameText = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_RENDER_PRESET", {});
        const auto out = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_RENDER_OUT", {});
        if (nameText.isEmpty() || out.isEmpty())
        {
            beginTest("not asked for (COOLSYNTH_RENDER_PRESET and COOLSYNTH_RENDER_OUT unset)"); // 0.22.0: a group names a test
            return;
        }
        beginTest("render " + nameText);
        int index = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && index < 0; ++i)
            if (presetName(i).equalsIgnoreCase(nameText))
                index = i;
        expect(index >= 0, "no preset " + nameText);
        if (index < 0)
            return;

        struct Key { std::size_t at; int note; int velocity; bool down; };
        std::vector<Key> keys;
        for (const auto& step : juce::StringArray::fromTokens(juce::SystemStats::getEnvironmentVariable("COOLSYNTH_RENDER_NOTES", "60:0:1:100"), ",", {}))
        {
            const auto parts = juce::StringArray::fromTokens(step, ":", {});
            if (parts.size() < 3)
                continue;
            const auto at = samplesFor(parts[1].getDoubleValue());
            keys.push_back({ at, parts[0].getIntValue(), parts.size() > 3 ? parts[3].getIntValue() : 100, true });
            keys.push_back({ at + samplesFor(parts[2].getDoubleValue()), parts[0].getIntValue(), 0, false });
        }
        std::sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.at < b.at || (a.at == b.at && ! a.down && b.down); });

        auto r = std::make_unique<Recorder>();
        r->loadPreset(index);
        // The sample library may still be finishing in the background: give it the time a player would.
        juce::Thread::sleep(juce::SystemStats::getEnvironmentVariable("COOLSYNTH_RENDER_WAIT_MS", "3000").getIntValue());
        r->play(0.1);
        r->left.clear();
        r->right.clear();
        const auto total = samplesFor(juce::SystemStats::getEnvironmentVariable("COOLSYNTH_RENDER_SECONDS", "6").getDoubleValue());
        std::size_t next = 0;
        while (r->now() < total)
        {
            const auto start = r->now();
            for (; next < keys.size() && keys[next].at < start + blockSize; ++next)
            {
                const auto offset = static_cast<int>(keys[next].at - std::min(keys[next].at, start));
                r->midi.addEvent(keys[next].down ? juce::MidiMessage::noteOn(1, keys[next].note, static_cast<juce::uint8>(keys[next].velocity))
                                                 : juce::MidiMessage::noteOff(1, keys[next].note), offset);
            }
            r->play(static_cast<double>(blockSize) / sampleRate);
        }

        juce::File file(out);
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(sampleRate).withNumChannels(2).withBitsPerSample(32)
                                                      .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        expect(writer != nullptr);
        if (writer == nullptr)
            return;
        const float* channels[] { r->left.data(), r->right.data() };
        writer->writeFromFloatArrays(channels, 2, static_cast<int>(r->left.size()));
        logMessage("wrote " + juce::String(static_cast<int>(r->left.size())) + " samples to " + out);
    }
};

static PresetRenderTool presetRenderTool;

// ---- The levels the meters read (0.10.2, WP32 "The reference levels", bundle 6) -------------------------------------
namespace
{
    namespace sv3 = coolsynth::synth::v3;

    /** Every meter's highest peak over a render, as the live record carries them (held until read). */
    struct MeterPeaks
    {
        std::array<std::array<float, 13>, 2> stage {}; // per layer: G1 to G3, P1 to P3 (voice units), the Amp, I1 to I6
        std::array<std::array<float, 2>, 2> fader {};  // Layer A's and B's faders, left and right
        std::array<float, 6> master {};                // the master effects
        std::array<float, 2> effects {};               // the effects bus's fader
        float output = 0.0f;                           // the main output
        int records = 0;
    };

    void takeMeters(SynthAudioProcessor& synth, MeterPeaks& into)
    {
        sv3::LiveFrame f {};
        if (synth.getLiveState().read(f))
        {
            ++into.records;
            for (std::size_t l = 0; l < 2; ++l)
            {
                for (std::size_t s = 0; s < 13; ++s)
                    into.stage[l][s] = std::max(into.stage[l][s], f.meters.layerStage[l][s]);
                for (std::size_t c = 0; c < 2; ++c)
                    into.fader[l][c] = std::max(into.fader[l][c], f.meters.layerFader[l][c]);
            }
            for (std::size_t s = 0; s < 6; ++s)
                into.master[s] = std::max(into.master[s], f.meters.masterStage[s]);
            for (std::size_t c = 0; c < 2; ++c)
                into.effects[c] = std::max(into.effects[c], f.meters.effects[c]);
            into.output = std::max({ into.output, f.outputPeakLeft, f.outputPeakRight });
        }
        const auto held = synth.getLiveState().takeOutput();
        into.output = std::max({ into.output, held.left, held.right });
    }

    /** C3 E3 G3 C4 at velocity 100, held a second from 0.05 s, 1.6 s rendered as a host plays it (blocks of 256, the
        transport at the sound's tempo); with `tap` the live record wanted as an open window wants it, its meters read
        before every block and at the end. `load` puts the sound in the rig. */
    struct ChordRender
    {
        MeterPeaks peaks;
        std::vector<float> left, right;
    };

    ChordRender renderChord(const std::function<void(HostRig&)>& load, bool tap)
    {
        HostRig rig;
        load(rig);
        if (const auto* tempo = rig.synth->getValueTreeState().getRawParameterValue(coolsynth::parameters::ids::arpInternalTempoBpm))
            rig.transport.bpm = tempo->load();
        ChordRender out;
        if (tap)
            rig.synth->getLiveState().windowShown();
        const std::vector<Played> chord { { 48, 0.05, 1.0 }, { 52, 0.05, 1.0 }, { 55, 0.05, 1.0 }, { 60, 0.05, 1.0 } };
        rig.play(1.6, { blockSize }, chord, [&](std::size_t) { if (tap) takeMeters(*rig.synth, out.peaks); });
        if (tap)
        {
            takeMeters(*rig.synth, out.peaks);
            rig.synth->getLiveState().windowHidden();
        }
        out.left = std::move(rig.left);
        out.right = std::move(rig.right);
        return out;
    }

    float dbOf(float peak, float fullScale) { return peak > 0.0f ? 20.0f * std::log10(peak / fullScale) : -300.0f; }
}

/* WP32's -6 dB rule over the factory bank (0.10.2, bundle 6): each sound plays C3 E3 G3 C4 at velocity 100 for a second,
   the meters read through the processor's live record; per stage kind, how many sounds show amber (a peak over -6 dB
   on its scale: G1 to P3 in voice units, voiceFullScale 0 dB; the Amp, inserts, master effects, effects bus, faders and
   output in dBFS) and which. The targets: a default single oscillator green, two full-level oscillators amber at P1,
   amber on no more than about a quarter of the voice stages that play (if more, voiceFullScale moves, never the -6 dB
   rule). Every render through the click detector too: a click there whose render differs with the live record off
   would be the meters' own, a new click. COOLSYNTH_CLICK_ONLY and the sound shards (COOLSYNTH_SOUND_SHARD) take part
   of the bank; the quarter is held only over the whole of it. */
class MeterLevelsTests final : public juce::UnitTest
{
public:
    MeterLevelsTests() : juce::UnitTest("Levels (0.10.2): the meters' amber over the factory bank", "Audio") {}

    void runTest() override
    {
        using coolsynth::ui::levels::voiceFullScale;
        using coolsynth::ui::levels::busFullScale;
        using coolsynth::ui::levels::hardDb;
        using coolsynth::ui::levels::barLowDb;

        beginTest("The targets: a default single oscillator green; two full-level oscillators amber at P1");
        {
            const auto fromText = [this](const juce::String& text)
            {
                return [this, text](HostRig& rig)
                {
                    const auto problems = rig.load(text);
                    expect(problems.isEmpty(), problems.joinIntoString("; "));
                };
            };
            const auto single = renderChord(fromText(guardSound("g1 = VA shape=saw\np1 = Ladder cutoff=20000 res=0 key=0 bass=0")), true);
            const auto two = renderChord(fromText(guardSound("g1 = VA shape=saw level=1\ng2 = VA shape=saw level=1\np1 = Ladder cutoff=20000 res=0 key=0 bass=0")), true);
            expect(single.peaks.records > 0 && two.peaks.records > 0, "the live record read");
            const float g1 = dbOf(single.peaks.stage[0][0], voiceFullScale), p1 = dbOf(single.peaks.stage[0][3], voiceFullScale);
            const float twoP1 = dbOf(two.peaks.stage[0][3], voiceFullScale);
            logMessage("a default VA saw (level 0.8) into an open Ladder: G1 " + juce::String(g1, 1) + " dB, P1 " + juce::String(p1, 1) + " dB; two VA saws at level 1: P1 "
                       + juce::String(twoP1, 1) + " dB (amber over " + juce::String(hardDb, 0) + " dB, voiceFullScale " + juce::String(voiceFullScale, 2) + ")");
            expect(g1 > barLowDb && g1 <= hardDb && p1 <= hardDb, "the single oscillator green: G1 " + juce::String(g1, 1) + ", P1 " + juce::String(p1, 1));
            expect(twoP1 > hardDb, "two full-level oscillators amber at P1: " + juce::String(twoP1, 1));
        }

        beginTest("Every factory sound: amber per stage kind, the quarter of the voice stages, and the click detector over each render");
        struct Kind
        {
            juce::String name;
            int active = 0, amber = 0;
            juce::StringArray amberSounds;
        };
        static const char* const kindNames[] { "G1", "G2", "G3", "P1", "P2", "P3", "Amp", "inserts", "master effects", "effects bus", "faders", "output" };
        std::vector<Kind> kinds;
        for (const auto* n : kindNames)
            kinds.push_back({ n });
        int voiceActive = 0, voiceAmber = 0, sounds = 0;
        std::vector<float> voicePeaks; // every voice stage that played, its peak in voice units
        juce::StringArray clickLines, newClicks;
        const int presets = coolsynth::presets::getFactoryPresetCount();
        const double started = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < presets; ++i)
        {
            if (! wanted(i))
                continue;
            ++sounds;
            const auto load = [i](HostRig& rig)
            {
                rig.synth->setCurrentProgram(i);
                rig.synth->loadSampledInstrumentsNow();
            };
            const auto r = renderChord(load, true);
            const auto nameText = presetName(i);
            const auto& m = r.peaks;
            // a kind: amber when any of its meters is over -6 dB on its scale, playing when any is over the bar's foot
            const auto count = [&](std::size_t kind, std::initializer_list<float> dbs)
            {
                bool active = false, amber = false;
                for (const float db : dbs)
                {
                    active = active || db > barLowDb;
                    amber = amber || db > hardDb;
                }
                auto& k = kinds[kind];
                k.active += active ? 1 : 0;
                if (amber)
                {
                    ++k.amber;
                    k.amberSounds.add(nameText);
                }
            };
            for (std::size_t s = 0; s < 6; ++s)
            {
                count(s, { dbOf(m.stage[0][s], voiceFullScale), dbOf(m.stage[1][s], voiceFullScale) });
                for (std::size_t l = 0; l < 2; ++l)
                    if (const float db = dbOf(m.stage[l][s], voiceFullScale); db > barLowDb)
                    {
                        ++voiceActive;
                        voiceAmber += db > hardDb ? 1 : 0;
                        voicePeaks.push_back(m.stage[l][s]);
                    }
            }
            count(6, { dbOf(m.stage[0][6], busFullScale), dbOf(m.stage[1][6], busFullScale) });
            {
                std::vector<float> dbs;
                for (std::size_t l = 0; l < 2; ++l)
                    for (std::size_t s = 7; s < 13; ++s)
                        dbs.push_back(dbOf(m.stage[l][s], busFullScale));
                bool active = false, amber = false;
                for (const float db : dbs)
                {
                    active = active || db > barLowDb;
                    amber = amber || db > hardDb;
                }
                kinds[7].active += active ? 1 : 0;
                if (amber)
                {
                    ++kinds[7].amber;
                    kinds[7].amberSounds.add(nameText);
                }
            }
            {
                bool active = false, amber = false;
                for (const float peak : m.master)
                {
                    active = active || dbOf(peak, busFullScale) > barLowDb;
                    amber = amber || dbOf(peak, busFullScale) > hardDb;
                }
                kinds[8].active += active ? 1 : 0;
                if (amber)
                {
                    ++kinds[8].amber;
                    kinds[8].amberSounds.add(nameText);
                }
            }
            count(9, { dbOf(m.effects[0], busFullScale), dbOf(m.effects[1], busFullScale) });
            count(10, { dbOf(m.fader[0][0], busFullScale), dbOf(m.fader[0][1], busFullScale), dbOf(m.fader[1][0], busFullScale), dbOf(m.fader[1][1], busFullScale) });
            count(11, { dbOf(m.output, busFullScale) });

            // the click detector over the render; a click is the meters' own only if the render differs without them
            const auto flags = crackle::detect(r.left, r.right, sampleRate);
            const auto [clicks, loudest] = crackle::clicksFrom(flags);
            if (clicks > 0)
            {
                const auto plain = renderChord(load, false);
                const bool same = plain.left == r.left && plain.right == r.right;
                juce::String where;
                for (const auto& f : flags)
                    if (f.click)
                        where << " " << juce::String(static_cast<double>(f.at) / sampleRate, 3) << " s";
                const auto lineText = nameText + ": " + juce::String(clicks) + (clicks == 1 ? " click" : " clicks") + ", the loudest " + juce::String(loudest, 1)
                                      + " dBFS above 3 kHz, at" + where + (same ? "; the same render bit for bit with the live record off (the sound's own)"
                                                                                : "; DIFFERS with the live record off");
                clickLines.add(lineText);
                if (! same)
                    newClicks.add(lineText);
            }
        }
        const double seconds = (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0;
        logMessage(juce::String(sounds) + " sounds rendered in " + juce::String(seconds, 1) + " s (" + juce::String(seconds / std::max(1, sounds), 2) + " s each, the detector included)");
        for (const auto& k : kinds)
            logMessage("  " + k.name + ": amber in " + juce::String(k.amber) + " of the " + juce::String(k.active) + " sounds where it plays"
                       + (k.amberSounds.isEmpty() ? juce::String() : ": " + k.amberSounds.joinIntoString(", ")));
        const double share = voiceActive > 0 ? static_cast<double>(voiceAmber) / voiceActive : 0.0;
        std::sort(voicePeaks.begin(), voicePeaks.end());
        const float quarterPeak = voicePeaks.empty() ? 0.0f : voicePeaks[static_cast<std::size_t>(0.75 * static_cast<double>(voicePeaks.size() - 1))];
        const float medianPeak = voicePeaks.empty() ? 0.0f : voicePeaks[voicePeaks.size() / 2];
        logMessage("the voice stages (G1 to P3, each layer's) that play: " + juce::String(voiceActive) + ", amber " + juce::String(voiceAmber) + " ("
                   + juce::String(100.0 * share, 1) + " %); their median peak " + juce::String(medianPeak, 3) + " voice units ("
                   + juce::String(dbOf(medianPeak, voiceFullScale), 1) + " dB on the bar), the 75th percentile " + juce::String(quarterPeak, 3)
                   + "; the voiceFullScale that would put the -6 dB line at that percentile: " + juce::String(quarterPeak / std::pow(10.0f, hardDb / 20.0f), 2)
                   + " (now " + juce::String(voiceFullScale, 2) + ")");
        logMessage("the click detector over these renders: " + juce::String(clickLines.size()) + " sounds flag"
                   + (clickLines.isEmpty() ? juce::String() : ":\n" + clickLines.joinIntoString("\n")));
        expect(newClicks.isEmpty(), "a click the live record makes (the render differs without it):\n" + newClicks.joinIntoString("\n"));
        const bool wholeBank = ! coolsynth::diag::Shard::ofSounds().set && juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLICK_ONLY", {}).isEmpty();
        if (wholeBank)
            expect(share <= 0.30, "amber on about a quarter of the voice stages at most: " + juce::String(100.0 * share, 1) + " %");
    }
};

static MeterLevelsTests meterLevelsTests;
