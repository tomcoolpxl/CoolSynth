// Renders a preset playing given notes to a WAV file, through the real plugin signal path.
//
//   CoolSynthRender --preset "Marimba" --notes "60:0:1.5,64:0.5:1.5:80" --seconds 6 --out marimba.wav
//                   [--bank some.csbank] [--style N] [--no-fx [--keep-inserts]] [--tune CENTS]
//                   [--cc time:number:value,...] [--set id=value,...] [--list]
//
// --preset  a preset's name, or "Room: Name" where two rooms have a preset of that name
// --notes   comma-separated note:start:length[:velocity], times in seconds, velocity 1..127 (100)
// --bank    take the preset from this bank file instead of the built-in bank
// --style   the Nth style, from 0, of the sampled instrument in the first generator slot
// --no-fx   switch every effect off, to hear the voices alone
// --keep-inserts  with --no-fx: leave the parts' own effect slots on, for a sound whose character is in one of them
// --tune    play this many cents sharp (a reference recording's instrument is rarely at 440 Hz); a held pitch bend
// --cc      controller moves, time in seconds, value 0..127: 0.7:1:127 pushes the modulation wheel up at 0.7 s, as a
//           player brings in a vibrato
// --set     settings over the sound in their own units, e.g. masterBoost=12,pA.mix.level=6
// --trim    the sound's own Master Gain moved by this many dB (-30: what comes into the output's limiter, unclipped)
// --list    print the built-in preset names and exit
// --raw     write the float samples raw, interleaved, with no header, for a bit-for-bit comparison
// --live    render with the live record wanted, the scope asked for each stage in turn (WP32): the sound must not move
//
// Used to put a preset next to a reference recording, and a change next to what it replaces. It renders offline, as a
// DAW's bounce does: no sound gives way to the CPU load (D258); --background-load keeps a live device's rules.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <fstream>
#include <iostream>

#include "diagnostics/QuietFailures.h"
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "synth/v3/SampleLibrary.h"
#include "screen/WebEditor.h"

// The renderer opens no window: the processor's editor is never asked for here, and the web editor's sources are the
// plugin's, not this program's.
juce::AudioProcessorEditor* coolsynth::screen::makeEditor(SynthAudioProcessor&) { return nullptr; }

namespace
{
    // --rate and --block change these, to render as a live audio device runs (e.g. 44100 and 480)
    double kSampleRate = 48000.0;
    int kBlockSize = 256;
    int backgroundInstrument = -1; // --background-load

    struct NoteEvent
    {
        std::int64_t sample = 0;
        bool on = false;
        int note = 60;
        int velocity = 100;
    };

    /** "60:0:1.5:100,64:0.5:1.5" into on and off events, in time order (offs before ons at one sample). */
    std::vector<NoteEvent> parseNotes(const juce::String& text)
    {
        std::vector<NoteEvent> events;
        for (const auto& item : juce::StringArray::fromTokens(text, ",", ""))
        {
            const auto fields = juce::StringArray::fromTokens(item.trim(), ":", "");
            if (fields.size() < 3)
                continue;
            const int note = juce::jlimit(0, 127, fields[0].getIntValue());
            const double start = std::max(0.0, fields[1].getDoubleValue());
            const double length = std::max(0.001, fields[2].getDoubleValue());
            const int velocity = fields.size() > 3 ? juce::jlimit(1, 127, fields[3].getIntValue()) : 100;
            events.push_back({ static_cast<std::int64_t>(std::llround(start * kSampleRate)), true, note, velocity });
            events.push_back({ static_cast<std::int64_t>(std::llround((start + length) * kSampleRate)), false, note, 0 });
        }
        std::stable_sort(events.begin(), events.end(), [](const NoteEvent& a, const NoteEvent& b)
        {
            return a.sample != b.sample ? a.sample < b.sample : (! a.on && b.on);
        });
        return events;
    }

    bool writeWav24(const juce::File& file, const juce::AudioBuffer<float>& audio)
    {
        std::ofstream out(file.getFullPathName().toStdString(), std::ios::binary);
        if (! out)
            return false;
        const std::uint32_t channels = static_cast<std::uint32_t>(audio.getNumChannels());
        const std::uint32_t frames = static_cast<std::uint32_t>(audio.getNumSamples());
        const std::uint32_t dataBytes = frames * channels * 3u;
        auto put32 = [&](std::uint32_t v) { const char b[4] { static_cast<char>(v), static_cast<char>(v >> 8), static_cast<char>(v >> 16), static_cast<char>(v >> 24) }; out.write(b, 4); };
        auto put16 = [&](std::uint32_t v) { const char b[2] { static_cast<char>(v), static_cast<char>(v >> 8) }; out.write(b, 2); };
        out.write("RIFF", 4);
        put32(36u + dataBytes);
        out.write("WAVEfmt ", 8);
        put32(16u);
        put16(1u);
        put16(channels);
        put32(static_cast<std::uint32_t>(kSampleRate));
        put32(static_cast<std::uint32_t>(kSampleRate) * channels * 3u);
        put16(channels * 3u);
        put16(24u);
        out.write("data", 4);
        put32(dataBytes);
        for (std::uint32_t i = 0; i < frames; ++i)
            for (std::uint32_t ch = 0; ch < channels; ++ch)
            {
                const double v = juce::jlimit(-1.0, 1.0, static_cast<double>(audio.getSample(static_cast<int>(ch), static_cast<int>(i))));
                const auto s = static_cast<std::int32_t>(std::lround(v * 8388607.0));
                const char b[3] { static_cast<char>(s), static_cast<char>(s >> 8), static_cast<char>(s >> 16) };
                out.write(b, 3);
            }
        return static_cast<bool>(out);
    }
}

int main(int argc, char* argv[])
{
    coolsynth::diag::keepFailuresOffTheScreen(); // no dialog on the desktop when a run goes wrong
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::StringArray args(argv + 1, argc - 1);
    auto value = [&](const char* flag, const juce::String& fallback = {})
    {
        const int i = args.indexOf(flag);
        return i >= 0 && i + 1 < args.size() ? args[i + 1] : fallback;
    };

    if (args.contains("--list"))
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (! coolsynth::presets::getFactoryPreset(i).retired) // a place kept for a sound that left (D590)
            std::cout << coolsynth::presets::getFactoryPreset(i).category << ": " << coolsynth::presets::getFactoryPreset(i).name << "\n";
        return 0;
    }

    kSampleRate = juce::jlimit(22050.0, 192000.0, value("--rate", "48000").getDoubleValue());
    kBlockSize = juce::jlimit(16, 4096, value("--block", "256").getIntValue());
    const auto presetName = value("--preset");
    const auto outPath = value("--out");
    const double seconds = juce::jlimit(0.1, 600.0, value("--seconds", "4").getDoubleValue());
    const auto events = parseNotes(value("--notes", "60:0:2"));
    if (presetName.isEmpty() || outPath.isEmpty() || events.empty())
    {
        std::cerr << "usage: CoolSynthRender --preset NAME --notes note:start:length[:velocity],... --seconds N --out FILE [--bank FILE] [--no-fx]\n";
        return 2;
    }

    coolsynth::presets::FactoryPreset preset;
    bool found = false;
    if (const auto bankPath = value("--bank"); bankPath.isNotEmpty())
    {
        const juce::File bankFile(juce::File::getCurrentWorkingDirectory().getChildFile(bankPath));
        const auto parsed = coolsynth::presets::parseBankFile(bankFile.loadFileAsString(), bankFile.getFileName());
        for (const auto& error : parsed.errors)
            std::cerr << error << "\n";
        for (const auto& candidate : parsed.presets)
            if (candidate.name.equalsIgnoreCase(presetName))
            {
                preset = candidate;
                found = true;
            }
    }
    else
    {
        // "Name" takes the first preset of that name; "Room: Name" tells two rooms' presets of one name apart.
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && ! found; ++i)
        {
            const auto& candidate = coolsynth::presets::getFactoryPreset(i);
            if (! candidate.retired && (candidate.name.equalsIgnoreCase(presetName) || (candidate.category + ": " + candidate.name).equalsIgnoreCase(presetName)))
            {
                preset = candidate;
                found = true;
            }
        }
    }
    if (! found)
    {
        std::cerr << "no preset named '" << presetName << "'\n";
        return 1;
    }

    // --background-load NAME: the library starts reading this instrument (its first style) in the background just
    // before the render starts, without waiting: does reading it disturb the audio blocks?
    if (const auto loadName = value("--background-load"); loadName.isNotEmpty())
    {
        const int instrument = coolsynth::synth::v3::InstrumentCatalogue::instance().find(loadName.toStdString());
        if (instrument < 0)
            std::cerr << "--background-load: no instrument named '" << loadName << "'\n";
        else
            backgroundInstrument = instrument;
    }

    // --dirty-heap: memory filled with a pattern and given back before the processor is made, so whatever the engine
    // reads before it writes shows up as a different render (an uninitialised value).
    if (args.contains("--dirty-heap"))
    {
        std::vector<std::unique_ptr<std::uint8_t[]>> blocks;
        for (std::size_t size = 16; size <= (std::size_t { 8 } << 20); size = size * 3 / 2 + 8)
            for (int copies = 0; copies < 6; ++copies)
            {
                blocks.push_back(std::make_unique<std::uint8_t[]>(size));
                std::memset(blocks.back().get(), 0x5A + copies, size);
            }
        blocks.clear();
    }

    SynthAudioProcessor processor;
    processor.setPlayConfigDetails(0, 2, kSampleRate, kBlockSize);
    // Offline, as a DAW's bounce (D258): no sound gives way to the load, so a render is the same on a busy machine.
    // --background-load measures what a live device's blocks see, so it keeps the live rules.
    processor.setNonRealtime(backgroundInstrument < 0);
    processor.prepareToPlay(kSampleRate, kBlockSize);

    // --history "A;B;C": play these presets first through the same running engine (a chord held, then let go),
    // as a player does before switching to the preset under test; what they leave behind is then heard.
    for (const auto& earlierName : juce::StringArray::fromTokens(value("--history"), ";", ""))
    {
        const coolsynth::presets::FactoryPreset* earlier = nullptr;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && earlier == nullptr; ++i)
            if (! coolsynth::presets::getFactoryPreset(i).retired && coolsynth::presets::getFactoryPreset(i).name.equalsIgnoreCase(earlierName.trim()))
                earlier = &coolsynth::presets::getFactoryPreset(i);
        if (earlier == nullptr)
        {
            std::cerr << "--history: no preset named '" << earlierName << "'\n";
            continue;
        }
        coolsynth::presets::applyFactoryPreset(processor.getValueTreeState(), *earlier);
        processor.loadSampledInstrumentsNow();
        // Many four-note chords, one after another, as the user played them: --history-chords per preset (default
        // 12), each held for 0.4 s and followed by 0.1 s before the next.
        juce::AudioBuffer<float> scratch(2, kBlockSize);
        const int chords = juce::jlimit(1, 200, value("--history-chords", "12").getIntValue());
        // --history-period: seconds from one chord to the next (default 0.5); held for 80 % of it
        const double period = juce::jlimit(0.03, 5.0, value("--history-period", "0.5").getDoubleValue());
        const int perChord = juce::jmax(2, static_cast<int>(period * kSampleRate / kBlockSize));
        const int held = juce::jmax(1, perChord * 4 / 5);
        static constexpr int roots[] { 48, 53, 55, 57, 60, 62, 64, 65 };
        for (int c = 0; c < chords; ++c)
        {
            const int root = roots[c % 8];
            for (int b = 0; b < perChord; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    for (int interval : { 0, 4, 7, 12 })
                        midi.addEvent(juce::MidiMessage::noteOn(1, root + interval, static_cast<juce::uint8>(105)), 0);
                if (b == held)
                    for (int interval : { 0, 4, 7, 12 })
                        midi.addEvent(juce::MidiMessage::noteOff(1, root + interval), 0);
                scratch.clear();
                processor.processBlock(scratch, midi);
            }
        }
    }

    for (const auto& problem : coolsynth::presets::applyFactoryPreset(processor.getValueTreeState(), preset))
        std::cerr << problem << "\n";
    // --style N: the Nth style (from 0) of the sampled instrument in the first generator slot.
    if (const auto styleText = value("--style"); styleText.isNotEmpty())
        if (auto* styleParameter = processor.getValueTreeState().getParameter("pA.g1.p8"))
            styleParameter->setValueNotifyingHost(styleParameter->getValueForText(juce::String(styleText.getIntValue() + 1))); // the parameter shows styles from 1
    if (! processor.loadSampledInstrumentsNow())
        for (const auto& problem : processor.sampledInstrumentProblems()) // the library's own reason (TODO 43)
            std::cerr << "a sampled instrument of this preset will be silent: " << problem << "\n";
    if (! processor.loadUserSoundsNow())
        std::cerr << "a file of the user's this preset names is missing or unreadable: its slot will be silent\n";

    if (args.contains("--no-fx"))
    {
        // The master effect slots: their first type is Off.
        for (int slot = 1; slot <= coolsynth::parameters::v3::masterEffectSlots; ++slot)
            if (auto* parameter = processor.getValueTreeState().getParameter("f" + juce::String(slot) + ".type"))
                parameter->setValueNotifyingHost(0.0f);
        // The parts' insert slots too (their first type is Off), unless they are part of the sound under test.
        if (! args.contains("--keep-inserts"))
            for (const char* part : { "pA", "pB" })
                for (int slot = 1; slot <= 3; ++slot)
                    if (auto* parameter = processor.getValueTreeState().getParameter(juce::String(part) + ".i" + juce::String(slot) + ".type"))
                        parameter->setValueNotifyingHost(0.0f);
    }

    // --set id=value,...: settings as a player leaves them over the sound, in their own units (masterBoost=12,
    // pA.mix.level=6): the faders and the Boost a sound never moves, or a knob turned after loading.
    for (const auto& item : juce::StringArray::fromTokens(value("--set"), ",", ""))
    {
        const auto id = item.upToFirstOccurrenceOf("=", false, false).trim();
        if (auto* parameter = processor.getValueTreeState().getParameter(id))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(item.fromFirstOccurrenceOf("=", false, false).getFloatValue()));
        else
            std::cerr << "--set: no setting '" << id << "'\n";
    }
    // --trim DB: the sound's own Master Gain moved by DB (e.g. -30), after --set: with it far down nothing reaches the
    // output's limiter and clip, and the render raised by -DB is the level that came into them, which is linear.
    if (const auto trimText = value("--trim"); trimText.isNotEmpty())
        if (auto* gain = dynamic_cast<juce::RangedAudioParameter*>(processor.getValueTreeState().getParameter(coolsynth::parameters::ids::masterGainDb)))
        {
            const float now = gain->convertFrom0to1(gain->getValue());
            if (now + trimText.getFloatValue() < gain->getNormalisableRange().start)
                std::cerr << "--trim: the Master Gain cannot go that far down from " << now << " dB\n";
            gain->setValueNotifyingHost(gain->convertTo0to1(now + trimText.getFloatValue()));
        }

    // --tune CENTS: a pitch bend held for the whole clip, within the preset's bend range.
    int bend = 8192;
    if (const auto tuneText = value("--tune"); tuneText.isNotEmpty())
    {
        float range = 2.0f;
        if (const auto* rangeValue = processor.getValueTreeState().getRawParameterValue("pA.play.bendRange"))
            range = rangeValue->load();
        if (range > 0.0f)
            bend = juce::jlimit(0, 16383, 8192 + static_cast<int>(std::lround(tuneText.getFloatValue() / 100.0f / range * 8191.0f)));
        else
            std::cerr << "--tune needs a bend range above zero in the preset\n";
    }

    // --cc time:number:value,...: controller moves, in time order with the notes.
    struct ControllerMove
    {
        std::int64_t sample = 0;
        int number = 1;
        int value = 0;
    };
    std::vector<ControllerMove> moves;
    for (const auto& item : juce::StringArray::fromTokens(value("--cc"), ",", ""))
    {
        const auto fields = juce::StringArray::fromTokens(item, ":", "");
        if (fields.size() == 3)
            moves.push_back({ static_cast<std::int64_t>(std::llround(fields[0].getDoubleValue() * kSampleRate)), fields[1].getIntValue(),
                              juce::jlimit(0, 127, fields[2].getIntValue()) });
    }
    std::sort(moves.begin(), moves.end(), [](const ControllerMove& a, const ControllerMove& b) { return a.sample < b.sample; });
    std::size_t nextMove = 0;

    const int total = static_cast<int>(std::llround(seconds * kSampleRate));
    juce::AudioBuffer<float> rendered(2, total);
    rendered.clear();
    juce::AudioBuffer<float> block(2, kBlockSize);
    std::size_t next = 0;
    double blockMillisSum = 0.0, blockMillisMax = 0.0;
    int blockCount = 0;
    // --background-load: a sound names the instrument from now on (asked every block, as a loaded sound does), and the
    // blocks come in real time, as from an audio device, so the reading and the playing overlap.
    const double renderStarted = juce::Time::getMillisecondCounterHiRes();
    double loadedAt = 0.0;
    // --live: the live record wanted all through, as with a window showing, and the scope asked for each kind of stage
    // in turn every 20 blocks (WP32); a record read every sixth block, as a panel's frames do. The sound must not move.
    const bool live = args.contains("--live");
    static constexpr int scopeCodes[] = { -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
                                          32, 33, 34, 35, 36, 37, 48 };
    auto& liveState = processor.getLiveState();
    if (live)
        liveState.windowShown();
    auto liveFrame = std::make_unique<coolsynth::synth::v3::LiveFrame>();
    for (int start = 0; start < total; start += kBlockSize)
    {
        const int n = std::min(kBlockSize, total - start);
        if (live)
        {
            const int index = start / kBlockSize;
            if (index % 20 == 0)
            {
                const int code = scopeCodes[(index / 20) % static_cast<int>(std::size(scopeCodes))];
                liveState.askScope(code, (index / 20) % 2);
            }
            if (index % 6 == 5)
                (void) liveState.read(*liveFrame);
        }
        if (backgroundInstrument >= 0)
        {
            if (coolsynth::synth::v3::SampleLibrary::instance().request(backgroundInstrument, 0) != nullptr && loadedAt == 0.0)
                loadedAt = juce::Time::getMillisecondCounterHiRes() - renderStarted;
            const double due = renderStarted + 1000.0 * start / kSampleRate;
            if (const double wait = due - juce::Time::getMillisecondCounterHiRes(); wait > 1.0)
                juce::Thread::sleep(static_cast<int>(wait));
        }
        juce::MidiBuffer midi;
        if (start == 0 && bend != 8192)
            midi.addEvent(juce::MidiMessage::pitchWheel(1, bend), 0);
        while (nextMove < moves.size() && moves[nextMove].sample < start + n)
        {
            const auto& move = moves[nextMove++];
            midi.addEvent(juce::MidiMessage::controllerEvent(1, move.number, move.value),
                          static_cast<int>(std::max<std::int64_t>(0, move.sample - start)));
        }
        while (next < events.size() && events[next].sample < start + n)
        {
            const auto& e = events[next++];
            const int offset = static_cast<int>(std::max<std::int64_t>(0, e.sample - start));
            midi.addEvent(e.on ? juce::MidiMessage::noteOn(1, e.note, static_cast<juce::uint8>(e.velocity)) : juce::MidiMessage::noteOff(1, e.note), offset);
        }
        juce::AudioBuffer<float> span(block.getArrayOfWritePointers(), 2, n);
        span.clear();
        const double began = juce::Time::getMillisecondCounterHiRes();
        processor.processBlock(span, midi);
        const double took = juce::Time::getMillisecondCounterHiRes() - began;
        blockMillisSum += took;
        blockMillisMax = std::max(blockMillisMax, took);
        ++blockCount;
        if (took > 2.0)
            std::cout << "slow block at " << start / kSampleRate << " s: " << took << " ms\n";
        for (int ch = 0; ch < 2; ++ch)
            rendered.copyFrom(ch, start, span, ch, 0, n);
    }
    processor.releaseResources();
    // How long the blocks took against the time they stand for: what a live audio device allows.
    const double budget = 1000.0 * kBlockSize / kSampleRate;
    std::cout << "blocks: mean " << blockMillisSum / std::max(1, blockCount) << " ms, worst " << blockMillisMax
              << " ms, of " << budget << " ms each\n";
    if (backgroundInstrument >= 0)
    {
        if (loadedAt == 0.0 && coolsynth::synth::v3::SampleLibrary::instance().loadNow(backgroundInstrument, 0) != nullptr)
            loadedAt = juce::Time::getMillisecondCounterHiRes() - renderStarted;
        std::cout << "background instrument in memory after " << loadedAt / 1000.0 << " s (sample memory taken first)\n";
    }

    const juce::File outFile(juce::File::getCurrentWorkingDirectory().getChildFile(outPath));
    outFile.getParentDirectory().createDirectory();
    // --raw: the float samples as they are, interleaved, no header: a before-and-after check compares them bit for bit,
    // which 24 bits would round away.
    if (args.contains("--raw"))
    {
        std::ofstream raw(outFile.getFullPathName().toStdString(), std::ios::binary);
        for (int i = 0; i < rendered.getNumSamples() && raw; ++i)
            for (int ch = 0; ch < rendered.getNumChannels(); ++ch)
            {
                const float v = rendered.getSample(ch, i);
                raw.write(reinterpret_cast<const char*>(&v), sizeof(v));
            }
        if (! raw)
        {
            std::cerr << "cannot write " << outFile.getFullPathName() << "\n";
            return 1;
        }
    }
    else if (! writeWav24(outFile, rendered))
    {
        std::cerr << "cannot write " << outFile.getFullPathName() << "\n";
        return 1;
    }
    std::cout << preset.name << " -> " << outFile.getFullPathName() << " (" << seconds << " s, peak "
              << juce::Decibels::gainToDecibels(rendered.getMagnitude(0, total), -120.0f) << " dB)\n";
    return 0;
}
