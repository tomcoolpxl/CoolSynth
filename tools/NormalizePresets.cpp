// Offline loudness levelling for the factory presets (decision D153).
//
// Renders each factory preset through the real plugin signal path and gives every preset one loudness, its test chord
// struck at velocity 100 and held 4 s, judged by the whole note (D697, after EBU R 128 s1's integrated loudness for
// short programmes): the lower of its loudest 400 ms (BS.1770 momentary, K-weighted) and its integrated loudness over
// the 4 s (gated at -70 LUFS absolute and -10 LU relative) plus 2.5 LU. A held sound's whole chord lies within 2.5 LU
// of its loudest 400 ms, so it is judged as before; a struck one whose ring falls away is judged by strike and ring
// together, not its strike alone. Its loudest 3 s (maximum short-term loudness) stay no more than 5 LU over the
// target. A kit (the Kit play mode) plays its downbeat instead, the bass drum, snare and closed hat at once, and every
// drum key alone at full velocity for the ceiling (D258).
// The peak rule on top: a chord at full velocity anywhere in the preset's range, and a chord followed by a 16-note
// run at full velocity, stay 0.5 dB under the output limiter's threshold (the soft clip's knee, D696). A sound already
// within 0.5 dB of the target and under that ceiling keeps its master gain; without --apply (the check) the peak may lie
// up to 0.25 dB over it, so a sound just set does not flip on another machine. Every render is a bounce (non-real-time),
// so the numbers repeat on any machine and any --threads.
// Writes a CSV; with --apply it also writes each corrected master line back into the bank files in
// resources/presets. --target <LUFS> tries another common loudness.

#if defined(_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h> // GlobalMemoryStatusEx: the commit free for the jobs
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>

#include "diagnostics/QuietFailures.h"
#include "diagnostics/Shard.h"
#include <map>
#include <tuple>
#include <sstream>
#include <string>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "parameters/ParameterIDs.h"
#include "synth/v3/Modulation.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "screen/WebEditor.h"

// The levelling opens no window: the processor's editor is never asked for here (the web editor's sources are the
// plugin's, not this program's).
juce::AudioProcessorEditor* coolsynth::screen::makeEditor(SynthAudioProcessor&) { return nullptr; }

namespace
{
    constexpr double kSampleRate         = 48000.0;
    constexpr int    kBlockSize          = 256;
    constexpr double kRenderSeconds      = 4.0;
    double           kTargetLufs         = -20.0; // the one loudness: the test chord's integrated (--target); D153, D697
    int              kThreads            = 0;     // --threads: 0 is all cores but two, as the free memory allows

    // Each job holds a prepared processor: about 0.7 GB of committed memory at its peak (every insert and master slot
    // prepares every effect type; a Pitch slot alone holds 1.5 MB of FFT tables). At all cores but two, a machine
    // with little commit free ran out: JUCE's FFT then wrote through a null table (its HeapBlock does not throw) and
    // the tool crashed, and every other failed allocation was swallowed by the pool and printed as a silent preset
    // (TODO 49). So the default takes as many jobs as the free commit holds, 2 GB kept back.
    constexpr double kCommitPerJobGb = 0.8;

    int defaultThreads()
    {
        int threads = std::max(1, juce::SystemStats::getNumCpus() - 2);
       #if defined(_WIN32)
        MEMORYSTATUSEX status {};
        status.dwLength = sizeof(status);
        if (GlobalMemoryStatusEx(&status) != 0)
        {
            const double freeGb = static_cast<double>(status.ullAvailPageFile) / (1024.0 * 1024.0 * 1024.0) - 2.0;
            threads = std::clamp(static_cast<int>(freeGb / kCommitPerJobGb), 1, threads);
        }
       #endif
        return threads;
    }
    juce::String     kOnly;                   // --only: measure only the presets whose names contain this
    coolsynth::diag::Shard kShard;            // --shard k/n: only every n-th preset from the k-th (GitHub's "Sound runs")

    /** The presets this run measures: --only's and --shard's (with neither, every one). */
    bool selected(int index)
    {
        if (coolsynth::presets::getFactoryPreset(index).retired)
            return false; // a place kept for a sound that left (D590): nothing to measure
        return (kOnly.isEmpty() || coolsynth::presets::getFactoryPreset(index).name.containsIgnoreCase(kOnly)) && kShard.takes(index);
    }

    // The output's limiter and soft clipper start at 0.8 (-1.9 dBFS, D696). A four-note chord at full velocity anywhere
    // in the preset's range, and a chord and run at full velocity, stay 0.5 dB under it (D697: room for another rate,
    // block size and an arp's chance, which moved the same phrase's peak up to 0.4 dB between this tool at 48 kHz and
    // the renderer at 44.1; until then 0.06 dB, and the test chord at velocity 100 kept 6 dB under the knee too, which
    // held the struck sounds under the target; its peak is now only reported).
    constexpr double kClipperKneeDb      = -1.94;
    constexpr double kRangeCeilingDb     = kClipperKneeDb - 0.5;
    // D697, as EBU R 128 s1: the loudest 3 s at most 5 LU over the target; a sound within 0.5 dB of the target keeps
    // its master gain (the measure's own spread over five takes and the 0.5 dB steps the bank writes)
    constexpr double kShortTermOverLu    = 5.0;
    constexpr double kKeepWithinDb       = 0.5;
    // A check (a run without --apply, as GitHub's levelling shards make) lets a peak lie this far over the ceiling: the
    // band between applying and checking, so a sound the tool just set does not flip on the next run
    constexpr double kPeakBandDb         = 0.25;
    // A held sound's whole chord lies at most this far under its loudest 400 ms (148 of the bank's 219 at 0 to 2.5 LU;
    // the struck and decaying ones at 3 to 12): the loudness judged is the lower of the loudest 400 ms and the whole
    // chord's integrated plus this, so a held sound keeps the level it had and a struck one is judged by its ring too.
    constexpr double kHeldGapLu          = 2.5;

    // Every render plays at this master gain, far under the clipper, so peaks and loudness are measured
    // without its bend; the preset's own master gain is added back afterwards (master gain is the last
    // linear stage before the clipper).
    constexpr float  kProbeMasterDb      = -40.0f;

    // ITU-R BS.1770-4 K-weighting biquads, tuned for 48 kHz sample rate.
    // Stage 1: high-shelf (~+4 dB above 1.68 kHz). Stage 2: high-pass (~38 Hz).
    struct Biquad
    {
        double b0 = 0.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        double process(double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void reset() noexcept { z1 = z2 = 0.0; }
    };

    Biquad makeKWeightStage1()
    {
        Biquad b;
        b.b0 =  1.53512485958697;
        b.b1 = -2.69169618940638;
        b.b2 =  1.19839281085285;
        b.a1 = -1.69065929318241;
        b.a2 =  0.73248077421585;
        return b;
    }

    Biquad makeKWeightStage2()
    {
        Biquad b;
        b.b0 =  1.0;
        b.b1 = -2.0;
        b.b2 =  1.0;
        b.a1 = -1.99004745483398;
        b.a2 =  0.99007225036621;
        return b;
    }

    struct LoudnessResult
    {
        double integratedLufs = -120.0;
        double peakDb         = -120.0;
        double momentaryMaxLufs = -120.0; // the loudest 400 ms block
        double shortTermMaxLufs = -120.0; // the loudest 3 s (D697)
        bool sampled = false;             // the preset plays a sampled instrument
    };

    /** The one loudness a sound is levelled by (D697): its loudest 400 ms, or its whole chord's integrated plus
        kHeldGapLu where that is lower (a struck sound whose ring falls away). */
    double wholeNoteLufs(const LoudnessResult& r)
    {
        return std::min(r.momentaryMaxLufs, r.integratedLufs + kHeldGapLu);
    }

    /** Shifts every level of a measurement by `db` (the render's gain was linear). */
    LoudnessResult lifted(LoudnessResult r, double db)
    {
        r.integratedLufs += db;
        r.peakDb += db;
        r.momentaryMaxLufs += db;
        r.shortTermMaxLufs += db;
        return r;
    }

    // BS.1770 gated integrated loudness: 400 ms blocks with 75% overlap,
    // absolute gate at -70 LUFS, then relative gate at -10 LU below the
    // absolute-gated mean. `liftDb` is what the render lies under the preset's own level (kProbeMasterDb): the
    // absolute gate is at -70 LUFS of the sound as played, not of the quiet probe (D697: at the probe's -40 dB a
    // sound at -25 LUFS fell under it whole and read -74).
    LoudnessResult measureLoudness(const juce::AudioBuffer<float>& buffer, double liftDb)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();

        std::vector<Biquad> s1(numChannels);
        std::vector<Biquad> s2(numChannels);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            s1[ch] = makeKWeightStage1();
            s2[ch] = makeKWeightStage2();
        }

        std::vector<std::vector<double>> kSquared(numChannels);
        for (auto& v : kSquared) v.resize(numSamples);

        double rawPeak = 0.0;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* src = buffer.getReadPointer(ch);
            for (int s = 0; s < numSamples; ++s)
            {
                const double x = static_cast<double>(src[s]);
                rawPeak = std::max(rawPeak, std::abs(x));
                const double y = s2[ch].process(s1[ch].process(x));
                kSquared[ch][s] = y * y;
            }
        }

        const int blockSize = static_cast<int>(std::round(0.400 * kSampleRate));
        const int hopSize   = blockSize / 4; // 75% overlap
        std::vector<double> blockMs;
        blockMs.reserve(static_cast<size_t>(numSamples / hopSize + 1));

        for (int start = 0; start + blockSize <= numSamples; start += hopSize)
        {
            double sum = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto& sq = kSquared[ch];
                for (int s = start; s < start + blockSize; ++s)
                    sum += sq[s];
            }
            blockMs.push_back(sum / static_cast<double>(blockSize));
        }

        const double rawPeakDb = 20.0 * std::log10(std::max(rawPeak, 1e-12));
        if (blockMs.empty())
            return { -120.0, rawPeakDb };
        const double loudestBlock = *std::max_element(blockMs.begin(), blockMs.end());
        const double momentaryMax = -0.691 + 10.0 * std::log10(std::max(loudestBlock, 1e-30));

        // the loudest 3 s (EBU Tech 3341's short-term), in steps of 100 ms; a render shorter than 3 s is one window
        const int shortSize = std::min(numSamples, static_cast<int>(std::round(3.0 * kSampleRate)));
        const int shortHop = static_cast<int>(std::round(0.1 * kSampleRate));
        double loudestShort = 0.0;
        for (int start = 0; start + shortSize <= numSamples; start += shortHop)
        {
            double sum = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
                for (int s = start; s < start + shortSize; ++s)
                    sum += kSquared[ch][s];
            loudestShort = std::max(loudestShort, sum / static_cast<double>(shortSize));
        }
        const double shortTermMax = -0.691 + 10.0 * std::log10(std::max(loudestShort, 1e-30));

        const double absoluteGateMs = std::pow(10.0, (-70.0 - liftDb + 0.691) / 10.0);
        double sumAbs = 0.0;
        int    countAbs = 0;
        for (double ms : blockMs)
        {
            if (ms > absoluteGateMs)
            {
                sumAbs += ms;
                ++countAbs;
            }
        }

        if (countAbs == 0)
            return { -120.0 - liftDb, rawPeakDb, momentaryMax, shortTermMax };

        const double absoluteMean = sumAbs / countAbs;
        const double relativeGateMs = absoluteMean * std::pow(10.0, -10.0 / 10.0);

        double sumRel = 0.0;
        int    countRel = 0;
        for (double ms : blockMs)
        {
            if (ms > absoluteGateMs && ms > relativeGateMs)
            {
                sumRel += ms;
                ++countRel;
            }
        }

        const double finalMs = countRel > 0 ? sumRel / countRel : absoluteMean;
        const double lufs = -0.691 + 10.0 * std::log10(std::max(finalMs, 1e-30));
        return { lufs, rawPeakDb, momentaryMax, shortTermMax };
    }

    const coolsynth::presets::PresetEntry* findEntry(const coolsynth::presets::FactoryPreset& preset, juce::StringRef id)
    {
        for (const auto& entry : preset.entries)
            if (entry.parameterId == id)
                return &entry;
        return nullptr;
    }

    float lookupMasterGainDb(const coolsynth::presets::FactoryPreset& preset)
    {
        const auto* entry = findEntry(preset, coolsynth::parameters::ids::masterGainDb);
        return entry != nullptr ? entry->text.getFloatValue() : -6.0f; // the parameter's default
    }

    /** True unless the preset sets part A to mono, legato or unison. */
    bool lookupPolyMode(const coolsynth::presets::FactoryPreset& preset)
    {
        const auto* entry = findEntry(preset, "pA.play.mode");
        return entry == nullptr || entry->text.trim().equalsIgnoreCase("poly");
    }

    /** True if part A plays in the Kit mode (D252): its keys are drums, not pitches. */
    bool lookupKitMode(const coolsynth::presets::FactoryPreset& preset)
    {
        const auto* entry = findEntry(preset, "pA.play.mode");
        return entry != nullptr && entry->text.trim().equalsIgnoreCase("kit");
    }

    /** A kit's downbeat (D258): the bass drum, the snare and the closed hat at once, General MIDI's 36, 38, 42. */
    const std::vector<int>& kitDownbeat()
    {
        static const std::vector<int> keys { 36, 38, 42 };
        return keys;
    }

    /** Whether the sound's arp plays layer A: Arp on and its layer choice A or A+B (0.31.0, D640; one arp for the sound). */
    bool lookupArpEnabled(const coolsynth::presets::FactoryPreset& preset)
    {
        namespace ids = coolsynth::parameters::ids;
        const auto* on = findEntry(preset, ids::arpEnabled);
        if (on == nullptr || ! on->text.trim().equalsIgnoreCase("on"))
            return false;
        const auto* layers = findEntry(preset, ids::arpLayers);
        return layers == nullptr || ! layers->text.trim().equalsIgnoreCase("b");
    }

    /** True if one key already plays a chord (chord memory on): the sound's, the only one since 0.29.0; its own switch
        since 0.31.0. */
    bool lookupChordMemory(const coolsynth::presets::FactoryPreset& preset)
    {
        const auto* entry = findEntry(preset, "chord.on");
        return entry != nullptr && entry->text.trim().equalsIgnoreCase("on");
    }

    /** Plays the processor at kProbeMasterDb; returns the dB to add to what it measures to get the preset's own level. */
    double setProbeMaster(SynthAudioProcessor& processor, const coolsynth::presets::FactoryPreset& preset)
    {
        auto* master = processor.getValueTreeState().getParameter(coolsynth::parameters::ids::masterGainDb);
        master->setValueNotifyingHost(master->convertTo0to1(kProbeMasterDb));
        return static_cast<double>(lookupMasterGainDb(preset) - kProbeMasterDb);
    }

    /** Sets, or adds after the header, the master line of one preset in a bank file's text. */
    juce::String setMasterLine(const juce::String& text, const juce::String& presetName, double masterDb)
    {
        auto lines = juce::StringArray::fromLines(text);
        // -0.0 (a sound raised from -0.5 by 0.5) is written 0, not "-0"
        const auto value = "master = " + juce::String(masterDb == 0.0 ? 0.0 : masterDb, 1).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
        const int header = lines.indexOf("[" + presetName + "]");
        if (header < 0)
            return text;
        int insertAt = header + 1;
        for (int i = header + 1; i < lines.size() && ! lines[i].trim().startsWithChar('['); ++i)
        {
            const auto key = lines[i].upToFirstOccurrenceOf("=", false, false).trim();
            if (key == "master")
            {
                lines.set(i, value);
                return lines.joinIntoString("\n");
            }
            if (lines[i].trim().isNotEmpty())
                insertAt = i + 1;
        }
        lines.insert(insertAt, value);
        return lines.joinIntoString("\n");
    }

    /**
        Seconds to render before measuring: the global envelope's rise when a matrix slot uses it,
        or a slow amplifier attack (over half a second), whichever is longer; else 0. A swell or a
        riser is judged once it has arrived.
    */
    double globalEnvelopeRiseSeconds(juce::AudioProcessorValueTreeState& state)
    {
        auto value = [&](const juce::String& id) { auto* p = state.getRawParameterValue(id); return p != nullptr ? p->load() : 0.0f; };
        const double ampRise = (value("pA.env1.delay") + value("pA.env1.attack") + value("pA.env1.hold")) / 1000.0;
        const double ampPreroll = ampRise > 0.5 ? std::min(10.0, ampRise) : 0.0;
        constexpr float genvSource = static_cast<float>(coolsynth::synth::v3::ModSource::genv);
        bool used = false;
        for (int slot = 1; slot <= 24; ++slot)
        {
            const juce::String prefix = "pA.mod" + juce::String(slot) + ".";
            used = used || std::abs(value(prefix + "src") - genvSource) < 0.5f || std::abs(value(prefix + "via") - genvSource) < 0.5f;
        }
        if (! used)
            return ampPreroll;
        double ms = value("pA.genv.delay") + value("pA.genv.attack") + value("pA.genv.hold") + value("pA.genv.decay");
        if (value("pA.genv.sync") >= 0.5f)
            ms *= 120.0 / std::max(20.0f, value("arpInternalTempoBpm"));
        return std::max(ampPreroll, std::min(40.0, ms / 1000.0));
    }

    /** `root` is the chord's lowest note: 60 (C4), or for a sampled instrument six below the middle of the notes
        it was recorded at, so a flute is not judged below its lowest note nor a double bass at its top. */
    juce::MidiBuffer buildStimulus(const coolsynth::presets::FactoryPreset& preset, bool firstBlock, int root)
    {
        juce::MidiBuffer midi;
        if (! firstBlock)
            return midi;

        const bool isPoly = lookupPolyMode(preset);
        const bool isArp = lookupArpEnabled(preset);

        // Mono/unison: single sustained note.
        // Poly without arp: 4-note chord (root, minor third, fifth, octave) — covers thirds and fifths.
        // Poly with arp: single held note; arp generates the steps internally.
        // Poly with chord memory: single held note; the key plays the chord.
        const juce::uint8 velocity = 100;
        if (lookupKitMode(preset))
        {
            // A kit: its downbeat, as a played chord is a pitched sound's.
            for (int key : kitDownbeat())
                midi.addEvent(juce::MidiMessage::noteOn(1, key, velocity), 0);
        }
        else if (isPoly && ! isArp && ! lookupChordMemory(preset))
        {
            for (int interval : { 0, 3, 7, 12 })
                midi.addEvent(juce::MidiMessage::noteOn(1, root + interval, velocity), 0);
        }
        else
        {
            midi.addEvent(juce::MidiMessage::noteOn(1, root, velocity), 0);
        }
        return midi;
    }

    /** `style` from 0 switches the sampled instrument in the first generator slot to another of its styles. */
    LoudnessResult renderAndMeasure(const coolsynth::presets::FactoryPreset& preset, int style = -1)
    {
        SynthAudioProcessor processor;
        processor.setPlayConfigDetails(0, 2, kSampleRate, kBlockSize);
        processor.setNonRealtime(true); // a bounce: see worstPeakOverRange
        processor.prepareToPlay(kSampleRate, kBlockSize);

        coolsynth::presets::applyFactoryPreset(processor.getValueTreeState(), preset);
        if (style >= 0)
            if (auto* styleParameter = processor.getValueTreeState().getParameter("pA.g1.p8"))
                styleParameter->setValueNotifyingHost(styleParameter->getValueForText(juce::String(style + 1))); // shown from 1
        const double lift = setProbeMaster(processor, preset);
        processor.loadSampledInstrumentsNow(); // a sampled instrument is read in before the first note
        int stimulusRoot = 60, lowestRecorded = 0, highestRecorded = 0;
        const bool sampled = processor.sampledInstrumentRange(lowestRecorded, highestRecorded);
        if (sampled)
            stimulusRoot = (lowestRecorded + highestRecorded) / 2 - 6;

        // A preset that routes the global envelope is measured once that envelope has risen
        // (a riser is judged at its top, not at its quiet start).
        const int prerollSamples = static_cast<int>(globalEnvelopeRiseSeconds(processor.getValueTreeState()) * kSampleRate);
        const int measuredSamples = static_cast<int>(kRenderSeconds * kSampleRate);
        const int totalSamples = prerollSamples + measuredSamples;
        juce::AudioBuffer<float> collected(2, measuredSamples);
        collected.clear();

        juce::AudioBuffer<float> block(2, kBlockSize);

        int rendered = 0;
        bool firstBlock = true;
        while (rendered < totalSamples)
        {
            const int n = std::min(kBlockSize, totalSamples - rendered);
            block.setSize(2, n, false, false, true);
            block.clear();

            auto midi = buildStimulus(preset, firstBlock, stimulusRoot);
            firstBlock = false;

            juce::AudioBuffer<float> shortBlock(block.getArrayOfWritePointers(), 2, n);
            processor.processBlock(shortBlock, midi);

            for (int i = 0; i < n; ++i)
            {
                const int at = rendered + i - prerollSamples;
                if (at >= 0)
                    for (int ch = 0; ch < 2; ++ch)
                        collected.setSample(ch, at, shortBlock.getSample(ch, i));
            }
            rendered += n;
        }

        processor.releaseResources();

        auto measured = lifted(measureLoudness(collected, lift), lift);
        measured.sampled = sampled;
        return measured;
    }

    /**
        The highest peak, at the preset's own master gain and before the output's clipper, of the test
        stimulus at full velocity (127) played at six places spread over the preset's range: a sampled
        instrument's recorded notes (a chord's top note stays inside them), else C2 to C6. Each place is held
        1.5 seconds (plus a swell's rise) and released for one. `worstRoot` is the lowest note where it peaked.
    */
    double worstPeakOverRange(const coolsynth::presets::FactoryPreset& preset, int& worstRoot)
    {
        SynthAudioProcessor processor;
        processor.setPlayConfigDetails(0, 2, kSampleRate, kBlockSize);
        // A bounce (D697): live, a block slower than its share of real time makes the engine fade out the quietest
        // released voice (D222's overload protection). With several jobs at once on a Debug build that happened in
        // the chord and run, whose released voices pile up: the same sound's peak moved by up to 1.6 dB with the
        // machine and the number of jobs (GitHub's shards against a local run). A bounce reads no load.
        processor.setNonRealtime(true);
        processor.prepareToPlay(kSampleRate, kBlockSize);
        coolsynth::presets::applyFactoryPreset(processor.getValueTreeState(), preset);
        const double lift = setProbeMaster(processor, preset);
        processor.loadSampledInstrumentsNow();

        // Each place: its notes, each struck at full velocity at its own time and let go at its own. A pitched sound: its
        // stimulus at six roots over its range, held 1.5 s (plus a swell's rise); then (D697) a major-seventh chord at C4
        // and in the range's middle and, once it is let go, a run of 16 notes up the major scale from its root, 80 ms apart,
        // each held 70 ms, over the ring of the chord. A kit (D258): its downbeat, then every General MIDI drum key alone.
        struct Struck { int note, on, off; };
        const int holdSamples = static_cast<int>((1.5 + globalEnvelopeRiseSeconds(processor.getValueTreeState())) * kSampleRate);
        const auto at = [](double seconds) { return static_cast<int>(seconds * kSampleRate); };
        std::vector<std::vector<Struck>> places;
        const auto together = [&](const std::vector<int>& notes)
        {
            std::vector<Struck> place;
            for (const int note : notes)
                place.push_back({ note, 0, holdSamples });
            return place;
        };
        if (lookupKitMode(preset))
        {
            places.push_back(together(kitDownbeat()));
            for (int key = 35; key <= 81; ++key)
                places.push_back(together({ key }));
        }
        else
        {
            // D697: an arp's held keys are a chord too (Tremolo Garden's chord pattern played four notes past the knee
            // where one note left 3.5 dB)
            const bool chord = lookupPolyMode(preset) && ! lookupChordMemory(preset);
            const std::vector<int> intervals = chord ? std::vector<int> { 0, 3, 7, 12 } : std::vector<int> { 0 };
            int lowest = 36, highest = 96;
            if (! processor.sampledInstrumentRange(lowest, highest))
            {
                lowest = 36;
                highest = 96;
            }
            const int from = lowest, to = std::max(lowest, highest - intervals.back());
            const auto chordAt = [&](int root)
            {
                std::vector<int> notes;
                for (const int interval : intervals)
                    notes.push_back(root + interval);
                return together(notes);
            };
            for (int k = 0; k < 6; ++k)
            {
                const int root = from + (to - from) * k / 5;
                if (! places.empty() && places.back().front().note == root)
                    continue;
                places.push_back(chordAt(root));
            }
            // the phrase: a major-seventh chord (a pitched sound's chord; one note for a mono sound or chord memory) and
            // the run, at C4 on every sound (the keys a player meets first, recorded or not: Trombone's chord there,
            // above its recorded notes, peaked 2.9 dB over its in-range chords) and in the range's middle
            const std::vector<int> seventh = chord ? std::vector<int> { 0, 4, 7, 11 } : std::vector<int> { 0 };
            std::vector<int> phraseRoots { 60 };
            const int middle = (lowest + std::max(lowest, highest - seventh.back())) / 2;
            if (middle != 60)
                phraseRoots.push_back(middle);
            // Played first, on the freshly loaded sound, and again last: a sampled instrument's round robin picks other
            // recordings as it goes (Hand Chimes' phrase read 1.3 dB apart, fresh and after the six chords).
            static constexpr int major[] = { 0, 2, 4, 5, 7, 9, 11 };
            std::vector<std::vector<Struck>> phrases;
            for (const int root : phraseRoots)
            {
                std::vector<Struck> phrase;
                for (const int interval : seventh)
                    phrase.push_back({ root + interval, 0, holdSamples });
                for (int i = 0; i < 16; ++i)
                {
                    const int note = std::min(127, root + 12 * (i / 7) + major[i % 7]);
                    const int on = holdSamples + at(0.2 + 0.08 * i);
                    phrase.push_back({ note, on, on + at(0.07) });
                }
                phrases.push_back(phrase);
            }
            places.insert(places.begin(), phrases.begin(), phrases.end());
            places.insert(places.end(), phrases.begin(), phrases.end());
        }

        juce::AudioBuffer<float> block(2, kBlockSize);
        double worst = 0.0;
        worstRoot = places.front().front().note;
        for (const auto& notes : places)
        {
            const int root = notes.front().note;
            int lastOff = 0;
            for (const auto& s : notes)
                lastOff = std::max(lastOff, s.off);
            const int segmentSamples = lastOff + at(1.0);
            double peak = 0.0;
            for (int rendered = 0; rendered < segmentSamples; rendered += kBlockSize)
            {
                const int n = std::min(kBlockSize, segmentSamples - rendered);
                juce::MidiBuffer midi;
                for (const auto& s : notes)
                {
                    if (rendered <= s.on && s.on < rendered + n)
                        midi.addEvent(juce::MidiMessage::noteOn(1, s.note, static_cast<juce::uint8>(127)), s.on - rendered);
                    if (rendered <= s.off && s.off < rendered + n)
                        midi.addEvent(juce::MidiMessage::noteOff(1, s.note), s.off - rendered);
                }
                block.setSize(2, n, false, false, true);
                block.clear();
                processor.processBlock(block, midi);
                for (int ch = 0; ch < 2; ++ch)
                    peak = std::max(peak, static_cast<double>(block.getMagnitude(ch, 0, n)));
            }
            if (kOnly.isNotEmpty()) // --only: every place's peak, to compare with a render of the same notes
                std::cout << "  " << preset.name << ": " << notes.size() << " notes from " << root << ", peak "
                          << std::fixed << std::setprecision(2) << 20.0 * std::log10(std::max(peak, 1e-12)) + lift << " dBFS\n";
            if (peak > worst)
            {
                worst = peak;
                worstRoot = root;
            }
        }
        processor.releaseResources();
        return 20.0 * std::log10(std::max(worst, 1e-12)) + lift;
    }
}

namespace
{
    /**
        The change of master gain a measurement asks for, and which rule set it: "loudness" (the preset reaches
        the common loudness), "chord" (the test chord's 6 dB of room) or "range" (a full-velocity chord
        somewhere in its range would reach the clipper). `worstPeakDb` is kNoRangeLimit when not measured.
    */
    double correctionFor(const LoudnessResult& loudness, double worstPeakDb, std::string& limitedBy)
    {
        // D697: "loudness" the whole-note loudness (wholeNoteLufs) at the target, "short-term" its loudest 3 s at
        // most kShortTermOverLu over it, "range" a full-velocity chord or chord and run under the threshold
        const double loudnessDelta = kTargetLufs - wholeNoteLufs(loudness);
        const double shortDelta = kTargetLufs + kShortTermOverLu - loudness.shortTermMaxLufs;
        const double rangeDelta = kRangeCeilingDb - worstPeakDb;
        const double correction = std::min({ loudnessDelta, shortDelta, rangeDelta });
        limitedBy = correction == loudnessDelta ? "loudness" : (correction == shortDelta ? "short-term" : "range");
        return correction;
    }

    constexpr double kNoRangeLimit = -1000.0; // worstPeakDb when the range is not measured

    /** --styles: for every preset that plays a sampled instrument, how much louder or quieter each of the
        instrument's other styles would have to be to need the same master gain as its first. The library builder
        takes these as the styles' trims (the catalogue's trim= option), so one preset level suits every style. */
    int reportStyleTrims()
    {
        namespace sv3 = coolsynth::synth::v3;
        const auto& catalogue = sv3::InstrumentCatalogue::instance();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            const auto& preset = coolsynth::presets::getFactoryPreset(i);
            const auto* type = findEntry(preset, "pA.g1.type");
            const auto* sample = findEntry(preset, "pA.g1.p1");
            const int instrument = type != nullptr && sample != nullptr && type->text.equalsIgnoreCase("Sample")
                                       ? catalogue.find(sample->text.toStdString()) : -1;
            if (instrument < 0)
                continue;
            const auto& styles = catalogue.at(instrument).styles;
            std::string limitedBy;
            const double first = correctionFor(renderAndMeasure(preset, 0), kNoRangeLimit, limitedBy);
            for (int s = 1; s < static_cast<int>(styles.size()); ++s)
            {
                const double other = correctionFor(renderAndMeasure(preset, s), kNoRangeLimit, limitedBy);
                std::cout << "trim | " << catalogue.at(instrument).name << " | " << styles[static_cast<std::size_t>(s)].name << " | "
                          << std::fixed << std::setprecision(1) << (other - first) << "\n" << std::flush;
            }
        }
        return 0;
    }
}

int main(int argc, char* argv[])
{
    coolsynth::diag::keepFailuresOffTheScreen(); // no dialog on the desktop when a run goes wrong
    juce::ScopedJuceInitialiser_GUI juceInit;

    for (int a = 1; a < argc; ++a)
        if (juce::String(argv[a]) == "--styles")
            return reportStyleTrims();

    // --apply [bank directory]: write the corrected master gains into the bank files. --target <LUFS>.
    bool apply = false;
    auto bankDirectory = juce::File::getCurrentWorkingDirectory().getChildFile("../resources/presets");
    for (int a = 1; a < argc; ++a)
    {
        const juce::String arg(argv[a]);
        if (arg == "--apply")
            apply = true;
        else if (arg == "--only" && a + 1 < argc)
            kOnly = juce::String(argv[++a]);
        else if (arg == "--threads" && a + 1 < argc)
            kThreads = juce::String(argv[++a]).getIntValue();
        else if (arg == "--target" && a + 1 < argc)
            kTargetLufs = juce::String(argv[++a]).getDoubleValue();
        else if (arg == "--shard" && a + 1 < argc)
            kShard = coolsynth::diag::Shard::parse(juce::String(argv[++a]));
        else
            bankDirectory = juce::File::getCurrentWorkingDirectory().getChildFile(arg);
    }
    if (! kShard.valid)
    {
        std::cout << "--shard takes k/n, 1 <= k <= n, not '" << kShard.text << "'.\n";
        return 1;
    }
    std::vector<std::tuple<juce::String, juce::String, double>> corrections; // file, preset, master dB

    if (! coolsynth::presets::getFactoryBankErrors().isEmpty())
    {
        std::cout << "The bank has errors:\n" << coolsynth::presets::getFactoryBankErrors().joinIntoString("\n") << "\n";
        return 1;
    }

    const int presetCount = coolsynth::presets::getFactoryPresetCount();
    std::cout << "Levelling " << coolsynth::presets::getFactorySoundCount() << " factory presets to " << kTargetLufs
              << " LUFS (the lower of the loudest 400 ms and the whole chord integrated plus " << kHeldGapLu << " LU), its loudest 3 s at most " << kTargetLufs + kShortTermOverLu
              << " LUFS; full-velocity chords over the range and a chord and run at most " << kRangeCeilingDb
              << " dBFS; within " << kKeepWithinDb << " dB of the target kept.\n\n";

    std::ostringstream csv;
    csv << "preset,old_master_db,new_master_db,delta_db,integrated_lufs,momentary_max_lufs,chord_peak_db,"
           "range_peak_db,range_peak_root,loudest_possible_lufs,limited_by,wanted_master_db,short_term_max_lufs\n";

    int adjusted = 0;
    std::vector<std::pair<double, juce::String>> loudestPossible; // how loud each preset can be under both limits
    // Every preset measured at once, on all cores but two (D164): each its own processor; only the sample memory is
    // shared (D162). The results are printed and written in bank order afterwards.
    struct Measured
    {
        LoudnessResult loudness;
        double worstPeakDb = 0.0;
        int worstRoot = 0;
        bool done = false; // measured to the end; a job that threw (out of memory) leaves it false
    };
    std::vector<Measured> measured(static_cast<std::size_t>(presetCount));
    {
        const int threads = kThreads > 0 ? kThreads : defaultThreads();
        std::cout << "Measuring on " << threads << " threads.\n\n" << std::flush;
        juce::ThreadPool pool(juce::ThreadPoolOptions {}.withNumberOfThreads(threads));
        for (int i = 0; i < presetCount; ++i)
            if (selected(i))
            pool.addJob([i, &measured]
            {
              try
              {
                const auto& preset = coolsynth::presets::getFactoryPreset(i);
                // Five takes: a preset that plays random notes (a random arp, chance, a random walk) measured up to 5 dB
                // apart from one 4-second take to the next. The median loudness, the highest chord peak.
                std::vector<LoudnessResult> takes;
                for (int take = 0; take < 5; ++take)
                    takes.push_back(renderAndMeasure(preset));
                std::sort(takes.begin(), takes.end(), [](const auto& x, const auto& y) { return wholeNoteLufs(x) < wholeNoteLufs(y); });
                auto& m = measured[static_cast<std::size_t>(i)];
                m.loudness = takes[2];
                for (const auto& t : takes)
                    m.loudness.peakDb = std::max(m.loudness.peakDb, t.peakDb);
                m.worstPeakDb = worstPeakOverRange(preset, m.worstRoot);
                m.done = true;
              }
              catch (...)
              {
                  // out of memory or another failure: left not done, reported below
              }
            });
        while (pool.getNumJobs() > 0)
            juce::Thread::sleep(20);
    }

    // A preset not measured to the end would be printed as silent and levelled to nonsense: nothing is printed or
    // written then.
    juce::StringArray notMeasured;
    for (int i = 0; i < presetCount; ++i)
        if (selected(i) && ! measured[static_cast<std::size_t>(i)].done)
            notMeasured.add(coolsynth::presets::getFactoryPreset(i).name);
    if (! notMeasured.isEmpty())
    {
        std::cout << notMeasured.size() << " presets could not be measured (out of memory? try fewer --threads): "
                  << notMeasured.joinIntoString(", ") << "\nNothing written.\n";
        return 1;
    }

    for (int i = 0; i < presetCount; ++i)
    {
        const auto& preset = coolsynth::presets::getFactoryPreset(i);
        if (! selected(i))
            continue; // not measured this run: nothing printed, nothing written
        const float oldMasterDb = lookupMasterGainDb(preset);
        const auto& loudness = measured[static_cast<std::size_t>(i)].loudness;
        const int worstRoot = measured[static_cast<std::size_t>(i)].worstRoot;
        const double worstPeakDb = measured[static_cast<std::size_t>(i)].worstPeakDb;

        std::string limitedBy;
        const double correction = correctionFor(loudness, worstPeakDb, limitedBy);
        const double rangeRoom = kRangeCeilingDb - worstPeakDb;
        const double possible = wholeNoteLufs(loudness) + std::min(kTargetLufs + kShortTermOverLu - loudness.shortTermMaxLufs, rangeRoom);
        loudestPossible.emplace_back(possible, preset.name);

        // Within kKeepWithinDb of the target and under the ceiling: kept as it is (D697). Else to 0.5 dB, so the written
        // value reads cleanly in source, never above what the peak rule leaves. A run without --apply (the check
        // GitHub's levelling shards make) lets the peak lie up to kPeakBandDb over the ceiling: a sound --apply just
        // set does not flip on another machine. The loudness has its band already: --apply leaves a sound within
        // 0.25 dB of the target (its 0.5 dB steps), the check moves it past 0.5.
        double newMasterDb = oldMasterDb;
        if (std::abs(correction) >= kKeepWithinDb || rangeRoom < (apply ? 0.0 : -kPeakBandDb))
            newMasterDb = std::min(std::round((oldMasterDb + correction) * 2.0) / 2.0, std::floor((oldMasterDb + rangeRoom) * 2.0) / 2.0);
        // 0.25.0: the master's range is -36 to +6 dB; an ask past it is limited, and the line and the CSV say so with
        // what the sound would have needed (0.24.0's four Museum sounds read a plain "6.0" where they needed 10.6 to 13.5)
        const double wantedMasterDb = newMasterDb;
        newMasterDb = std::clamp(newMasterDb, -36.0, 6.0);
        const bool masterLimited = newMasterDb != wantedMasterDb;
        const double appliedDelta = newMasterDb - oldMasterDb;

        std::cout << std::left << std::setw(28) << preset.name
                  << "  master " << std::setw(7) << std::right << std::fixed << std::setprecision(1)
                  << oldMasterDb << " -> " << std::setw(6) << newMasterDb << " dB"
                  << "  (whole " << std::setw(6) << std::setprecision(1) << loudness.integratedLufs
                  << " LUFS, loudest 3 s " << std::setw(6) << loudness.shortTermMaxLufs
                  << ", loudest 400 ms " << std::setw(6) << loudness.momentaryMaxLufs
                  << ", chord peak " << std::setw(5) << loudness.peakDb
                  << ", range peak " << std::setw(5) << worstPeakDb << " at " << worstRoot
                  << ", could be " << std::setw(6) << possible << ", limit=" << limitedBy << ")";
        if (masterLimited)
            std::cout << "  LIMITED: the master stops at " << (wantedMasterDb > 0.0 ? "+6.0" : "-36.0") << " dB; the sound needed "
                      << (wantedMasterDb > 0.0 ? "+" : "") << wantedMasterDb << " dB, "
                      << std::abs(wantedMasterDb - newMasterDb) << " dB more than the master gives (its mix level can take the rest)";
        std::cout << "\n" << std::flush;

        csv << "\"" << preset.name << "\","
            << oldMasterDb << ","
            << newMasterDb << ","
            << appliedDelta << ","
            << loudness.integratedLufs << ","
            << loudness.momentaryMaxLufs << ","
            << loudness.peakDb << ","
            << worstPeakDb << ","
            << worstRoot << ","
            << possible << ","
            << limitedBy << ","
            << wantedMasterDb << "," // 0.25.0: the master the sound needed, past the -36 to +6 dB range when limited
            << loudness.shortTermMaxLufs << "\n";

        if (std::abs(appliedDelta) > 0.25)
            ++adjusted;
        corrections.emplace_back(preset.sourceFile, preset.name, newMasterDb);
    }

    const auto csvPath = juce::File::getCurrentWorkingDirectory().getChildFile("preset_loudness.csv");
    csvPath.replaceWithText(csv.str());

    std::cout << "\nWrote " << csvPath.getFullPathName() << "\n";
    std::cout << adjusted << " of " << coolsynth::presets::getFactorySoundCount() << " presets need a non-trivial adjustment.\n";
    if (kShard.set)
    {
        int taken = 0;
        for (int i = 0; i < presetCount; ++i)
            taken += selected(i) ? 1 : 0;
        std::cout << kShard.note(taken, coolsynth::presets::getFactorySoundCount()) << "\n"; // 0.22.0: the sounds walked, as click and determinism
    }

    // How many presets can reach each common loudness, and the ones that hold it lowest.
    std::sort(loudestPossible.begin(), loudestPossible.end());
    std::cout << "\nCommon loudness and how many presets reach it:\n";
    for (int target = -12; target >= -24; --target)
    {
        const auto reach = std::count_if(loudestPossible.begin(), loudestPossible.end(),
                                         [&](const auto& p) { return p.first >= target; });
        std::cout << "  " << target << " LUFS: " << reach << " of " << coolsynth::presets::getFactorySoundCount() << "\n";
    }
    std::cout << "Lowest ceilings:\n";
    for (std::size_t k = 0; k < std::min<std::size_t>(15, loudestPossible.size()); ++k)
        std::cout << "  " << std::setw(6) << std::setprecision(1) << loudestPossible[k].first << "  " << loudestPossible[k].second << "\n";

    if (apply)
    {
        std::map<juce::String, juce::String> files;
        for (const auto& [file, name, db] : corrections)
        {
            auto source = bankDirectory.getChildFile(file);
            if (! source.existsAsFile())
            {
                std::cout << "Missing bank file " << source.getFullPathName() << "\n";
                return 1;
            }
            if (files.find(file) == files.end())
                files[file] = source.loadFileAsString();
            files[file] = setMasterLine(files[file], name, db);
        }
        for (const auto& [file, text] : files)
        {
            bankDirectory.getChildFile(file).replaceWithText(text.endsWith("\n") ? text : text + "\n");
            std::cout << "Updated " << bankDirectory.getChildFile(file).getFullPathName() << "\n";
        }
    }
    return 0;
}
