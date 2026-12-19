#include "plugin/UserFileLevel.h"

#include <algorithm>
#include <cmath>
#include <map>

#include <juce_events/juce_events.h>

#include "synth/v3/FileNoteNames.h"
#include "synth/v3/PitchFinder.h"
#include "synth/v3/UserLibrary.h"

namespace coolsynth::samples
{
    namespace
    {
        constexpr int framesPerRead = 65536;

        struct Kept
        {
            juce::CriticalSection lock;
            std::map<juce::String, Measure> measures; // by what the file was when measured (fingerprint)
            std::atomic<int> filesRead { 0 };
        };

        Kept& kept()
        {
            static Kept k;
            return k;
        }

        juce::String describe(const juce::File& file)
        {
            return juce::String(file.getSize()) + "|" + juce::String(file.getLastModificationTime().toMilliseconds());
        }

        /** What the file or kit is now: its path, the form, and each file's size and time. */
        juce::String fingerprint(const juce::File& fileOrKit, Form form)
        {
            auto text = fileOrKit.getFullPathName() + (form == Form::grain ? "|grain" : "|sample");
            if (fileOrKit.isDirectory())
            {
                for (const auto& member : coolsynth::synth::v3::UserLibrary::kitFiles(fileOrKit))
                    text << "|" << member.getFileName() << "|" << describe(member);
                return text;
            }
            return text + "|" + describe(fileOrKit);
        }

        /** One file as a slot of the form plays it. */
        Measure measureFile(const juce::File& file, Form form, juce::AudioFormatManager& formats, bool findNote)
        {
            Measure result;
            std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
            if (reader == nullptr)
            {
                result.problem = "not an audio file CoolSynth can read: " + file.getFileName();
                return result;
            }
            const double rate = reader->sampleRate;
            if (reader->lengthInSamples <= 0 || rate <= 0.0)
            {
                result.problem = "the file holds no audio: " + file.getFileName();
                return result;
            }
            if (static_cast<double>(reader->lengthInSamples) > longestSampleSeconds * rate)
            {
                result.problem = "longer than five minutes: " + file.getFileName();
                return result;
            }
            ++kept().filesRead;

            auto frames = reader->lengthInSamples;
            if (form == Form::grain)
                frames = std::min(frames, static_cast<juce::int64>(std::ceil(grainSeconds * rate)));

            LoudnessMeter meter(rate, 2);
            juce::AudioBuffer<float> chunk(2, framesPerRead);
            std::vector<float> mono(form == Form::grain ? static_cast<std::size_t>(framesPerRead) : 0u);
            // The note's audio, read with the rest (0.26.0): the first 20 seconds in mono, as the pitch finder wants it.
            const auto noteFrames = findNote ? static_cast<std::size_t>(std::min<juce::int64>(frames, static_cast<juce::int64>(std::ceil(20.0 * rate)))) : 0u;
            std::vector<float> forNote;
            forNote.reserve(noteFrames);
            for (juce::int64 at = 0; at < frames;)
            {
                const int n = static_cast<int>(std::min<juce::int64>(framesPerRead, frames - at));
                chunk.clear();
                reader->read(&chunk, 0, n, at, true, true);
                const float* left = chunk.getReadPointer(0);
                const float* right = chunk.getReadPointer(reader->numChannels > 1 ? 1 : 0); // mono: the same on both sides
                for (int i = 0; i < n && forNote.size() < noteFrames; ++i)
                    forNote.push_back(0.5f * (left[i] + right[i]));
                if (form == Form::grain)
                {
                    for (int i = 0; i < n; ++i)
                        mono[static_cast<std::size_t>(i)] = 0.5f * (left[i] + right[i]);
                    const float* both[] { mono.data(), mono.data() };
                    meter.add(both, n);
                }
                else
                {
                    const float* both[] { left, right };
                    meter.add(both, n);
                }
                at += n;
            }
            result.read = true;
            result.lufs = meter.loudestLufs();
            result.gainDb = gainForLoudness(result.lufs);
            if (findNote)
            {
                result.pitch = coolsynth::synth::v3::PitchFinder::find(forNote.data(), static_cast<int>(forNote.size()), rate);
                if (result.pitch.found())
                    result.note = std::round(result.pitch.note * 10000.0) / 10000.0;
                else if (const int named = coolsynth::synth::v3::fileNames::noteIn(file.getFileNameWithoutExtension()); named >= 0)
                {
                    result.note = named;
                    result.noteByName = true;
                }
            }
            return result;
        }
    }

    std::pair<Biquad, Biquad> kWeighting(double rate)
    {
        // libebur128's filter design (ebur128.c, ebur128_init_filter): BS.1770's two stages from their analogue
        // prototypes, so any rate gets the curve the standard's 48 kHz coefficients describe.
        std::pair<Biquad, Biquad> stages;
        {
            constexpr double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan(juce::MathConstants<double>::pi * f0 / rate);
            const double vh = std::pow(10.0, gainDb / 20.0);
            const double vb = std::pow(vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            auto& shelf = stages.first;
            shelf.b0 = (vh + vb * k / q + k * k) / a0;
            shelf.b1 = 2.0 * (k * k - vh) / a0;
            shelf.b2 = (vh - vb * k / q + k * k) / a0;
            shelf.a1 = 2.0 * (k * k - 1.0) / a0;
            shelf.a2 = (1.0 - k / q + k * k) / a0;
        }
        {
            constexpr double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan(juce::MathConstants<double>::pi * f0 / rate);
            const double a0 = 1.0 + k / q + k * k;
            auto& highPass = stages.second;
            highPass.b0 = 1.0;
            highPass.b1 = -2.0;
            highPass.b2 = 1.0;
            highPass.a1 = 2.0 * (k * k - 1.0) / a0;
            highPass.a2 = (1.0 - k / q + k * k) / a0;
        }
        return stages;
    }

    LoudnessMeter::LoudnessMeter(double rate, int channels)
        : hop(std::max(1, static_cast<int>(std::lround(0.1 * rate)))),
          filters(static_cast<std::size_t>(std::max(1, channels)), kWeighting(rate))
    {
    }

    void LoudnessMeter::add(const float* const* channels, int frames)
    {
        for (int i = 0; i < frames; ++i)
        {
            double energy = 0.0;
            for (std::size_t c = 0; c < filters.size(); ++c)
            {
                auto& [shelf, highPass] = filters[c];
                const double y = highPass.process(shelf.process(static_cast<double>(channels[c][i])));
                energy += y * y;
            }
            if (inHop == 0)
                energyPerHop.push_back(0.0);
            energyPerHop.back() += energy;
            if (++inHop == hop)
                inHop = 0;
        }
    }

    double LoudnessMeter::loudestLufs() const
    {
        // A block is four hops, 400 ms, one starting at every hop: 75 % overlap, as D153's measure.
        constexpr std::size_t hopsPerBlock = 4;
        double loudest = 0.0;
        for (std::size_t start = 0; start < energyPerHop.size(); ++start)
        {
            double sum = 0.0;
            for (std::size_t h = start; h < std::min(energyPerHop.size(), start + hopsPerBlock); ++h)
                sum += energyPerHop[h];
            loudest = std::max(loudest, sum);
            if (start + hopsPerBlock >= energyPerHop.size())
                break; // the later blocks hold only part of this one and silence
        }
        const double meanSquare = loudest / static_cast<double>(hopsPerBlock * static_cast<std::size_t>(hop));
        return meanSquare > 0.0 ? -0.691 + 10.0 * std::log10(meanSquare) : -200.0;
    }

    float gainForLoudness(double lufs) noexcept
    {
        if (! (lufs >= silentBelowLufs))
            return 0.0f;
        return juce::jlimit(-maxGainDb, maxGainDb, static_cast<float>(targetLufs - lufs));
    }

    double loudestLufs(const juce::AudioBuffer<float>& audio, double rate)
    {
        LoudnessMeter meter(rate, audio.getNumChannels());
        meter.add(audio.getArrayOfReadPointers(), audio.getNumSamples());
        return meter.loudestLufs();
    }

    Measure measure(const juce::File& fileOrKit, Form form)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        if (! fileOrKit.isDirectory())
        {
            if (! fileOrKit.existsAsFile())
            {
                Measure missing;
                missing.problem = "not found: " + fileOrKit.getFullPathName();
                return missing;
            }
            return measureFile(fileOrKit, form, formats, true);
        }

        Measure result;
        if (form == Form::grain)
        {
            result.problem = "a kit has no grains: " + fileOrKit.getFileName();
            return result;
        }
        // A kit plays one file a key: its loudest file sets the level, so no key is louder than one file would be.
        for (const auto& member : coolsynth::synth::v3::UserLibrary::kitFiles(fileOrKit))
        {
            const auto one = measureFile(member, Form::sample, formats, false);
            if (one.read && (! result.read || one.lufs > result.lufs))
            {
                result.read = true;
                result.lufs = one.lufs;
            }
        }
        if (! result.read)
            result.problem = "no audio files CoolSynth can read in the folder " + fileOrKit.getFileName();
        result.gainDb = result.read ? gainForLoudness(result.lufs) : 0.0f;
        return result;
    }

    // ---- Leveller ------------------------------------------------------------------------------------------------

    Leveller::Leveller()
        : pool(juce::ThreadPoolOptions {}
                   .withThreadName("CoolSynth levelling")
                   .withNumberOfThreads(1)
                   .withDesiredThreadPriority(juce::Thread::Priority::low)),
          generation(std::make_shared<std::atomic<int>>(0))
    {
    }

    Leveller::~Leveller()
    {
        forget();
        pool.removeAllJobs(true, 4000);
    }

    void Leveller::measure(const juce::File& fileOrKit, Form form, Done done)
    {
        const int asked = generation->load();
        pool.addJob([fileOrKit, form, done = std::move(done), asked, current = generation]
        {
            const auto result = measureKept(fileOrKit, form);
            if (current->load() != asked)
                return;
            juce::MessageManager::callAsync([done, result, asked, current]
            {
                if (current->load() == asked && done)
                    done(result);
            });
        });
    }

    void Leveller::forget()
    {
        generation->fetch_add(1);
    }

    Measure Leveller::measureKept(const juce::File& fileOrKit, Form form)
    {
        const auto key = fingerprint(fileOrKit, form);
        {
            const juce::ScopedLock lock(kept().lock);
            if (const auto found = kept().measures.find(key); found != kept().measures.end())
                return found->second;
        }
        const auto result = coolsynth::samples::measure(fileOrKit, form);
        const juce::ScopedLock lock(kept().lock);
        if (kept().measures.size() > 256)
            kept().measures.clear(); // a long session's files: measured again when taken again
        kept().measures[key] = result;
        return result;
    }

    int Leveller::filesMeasured() noexcept
    {
        return kept().filesRead.load();
    }

    void Leveller::forgetKeptForTesting()
    {
        const juce::ScopedLock lock(kept().lock);
        kept().measures.clear();
    }
}
