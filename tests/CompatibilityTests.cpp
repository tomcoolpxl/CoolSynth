// The 1.0 promise, made checkable (docs/release-1.0-plan.md, "The compatibility promise from 1.0 on"; the rule in
// docs/architecture.md, "What 1.0 keeps"). Everything saved by 1.0.0 or later loads and plays the same, and a DAW's
// automation keeps pointing at the same settings. Five groups, "Compatibility 1.0: ...":
//   - the reference files in tests/data/v1.0.0: projects (the bytes getStateInformation gives a DAW, *.state) and saved
//     sounds (the files My Sounds writes, *.cspatch), each loaded and compared with the values written beside it
//     (*.expected.txt): every parameter, the names, the layers' sounds, the macros, pins, locks, files and instruments;
//     a few also played and compared with a short fingerprint of their sound (*.render.txt);
//   - the host's list (host-parameters.txt): every parameter's ID, place, range, steps and default, its VST3, CLAP and
//     AU numbers, each choice's words, each slot type's settings, the programs; new settings only at its end, every
//     choice list its length for good (a spare taken in place, through renames.txt);
//   - a project or a sound from a newer version: loaded as far as this version knows where it says this version may
//     read it (readableFrom), else refused without harm; a project kept as it came until an edit either way;
//   - the spares of the lists that will grow: offered nowhere, a DAW's lane on one playing the list's safe choice;
//   - the plugin's identity: the codes and IDs a host finds the plugin by.
// COOLSYNTH_WRITE_V1_FILES=1 writes the set again from this build (tests/data/v1.0.0, then nothing is compared). The set
// is written once more at the 1.0.0 commit and frozen there: after it, only added to, never written again.
// Group "Plugin"; processors on the heap (MSVC Debug frames).

#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "HostList.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/PatchState.h"

#if JUCE_MSVC
 #define COMPAT_TEST_APART __declspec(noinline)
#else
 #define COMPAT_TEST_APART
#endif

namespace
{
    namespace pv3 = coolsynth::parameters::v3;

    // COOLSYNTH_V1_FOLDER: another set's folder, a whole path (a set written by an earlier build, to show it still loads)
    juce::File referenceFolder()
    {
        if (const auto other = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_V1_FOLDER", {}); other.isNotEmpty())
            return juce::File(other);
        return juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/v1.0.0");
    }

    bool writingReferences() { return juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WRITE_V1_FILES", {}) == "1"; }

    // A choice list never grows, not even at its end: a DAW's lane keeps the normalised value, and one more choice moves
    // every value but the first (Steinberg forum topic 201754). The lists that will grow carry spares from 1.0 on
    // ("Reserved 1", SparedChoice.h); a later entry takes a spare's place, its words given in renames.txt for that list
    // ("pA.g1.type: Reserved 1 => Wavefolder", the ID with * and ? for many). One named exception, the owner's for 1.0:
    // the Sample's instrument list (a source's P1 on the Sample type) may grow at its end; a saved file keeps the
    // instrument's name beside its value.
    bool sampleInstrumentsMayGrow(const juce::StringArray& keptSlotLine) { return keptSlotLine[4] == "Sample" && keptSlotLine[3] == "p1"; }

    juce::StringArray linesOf(const juce::File& file)
    {
        juce::StringArray lines;
        lines.addLines(file.loadFileAsString());
        lines.removeEmptyStrings();
        juce::StringArray kept;
        for (const auto& l : lines)
            if (! l.startsWithChar('#'))
                kept.add(l);
        return kept;
    }

    bool writeLines(const juce::File& file, const juce::StringArray& lines, const juce::String& header = {})
    {
        file.getParentDirectory().createDirectory();
        return file.replaceWithText((header.isNotEmpty() ? header + "\n" : juce::String()) + lines.joinIntoString("\n") + "\n", false, false, "\n");
    }

    // ---- building the reference sounds --------------------------------------------------------------------------

    /** A fixed value in [0, 1] for a setting, from its ID and a seed: every setting somewhere else than its default. */
    float scrambled(const juce::String& id, juce::uint32 seed)
    {
        juce::uint32 h = 2166136261u ^ seed;
        for (auto c : id)
            h = (h ^ static_cast<juce::uint32>(c)) * 16777619u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return static_cast<float>(h % 10007u) / 10006.0f;
    }

    void setNormalised(SynthAudioProcessor& synth, const juce::String& id, float value)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, value))));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    juce::AudioParameterChoice* choiceOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        return dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id));
    }

    /** The types a slot offers today, Off and the removed stand-ins left out. */
    juce::StringArray liveTypes(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        juce::StringArray out;
        if (auto* type = choiceOf(synth, prefix + ".type"))
            for (int i = 0; i < type->choices.size(); ++i)
                if (pv3::offersType(*type, i) && type->choices[i] != "Off") // not the retired sources nor the spares
                    out.add(type->choices[i]);
        return out;
    }

    void setType(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& name)
    {
        if (auto* type = choiceOf(synth, prefix + ".type"))
            if (const int at = type->choices.indexOf(name); at >= 0)
                setPlain(synth, prefix + ".type", static_cast<float>(at));
    }

    juce::StringArray generatorSlots() { return { "pA.g1", "pA.g2", "pA.g3", "pB.g1", "pB.g2", "pB.g3" }; }
    juce::StringArray processorSlots() { return { "pA.p1", "pA.p2", "pA.p3", "pB.p1", "pB.p2", "pB.p3" }; }
    juce::StringArray effectSlots()
    {
        juce::StringArray out;
        for (const auto* layer : { "pA", "pB" })
            for (int i = 1; i <= pv3::partInsertSlots; ++i)
                out.add(juce::String(layer) + ".i" + juce::String(i));
        for (int i = 1; i <= pv3::masterEffectSlots; ++i)
            out.add("f" + juce::String(i));
        return out;
    }

    /** Every setting whose ID passes `take` at a scrambled value: slot types, switches and the eight knobs are left. */
    void scrambleWhere(SynthAudioProcessor& synth, juce::uint32 seed, const std::function<bool(const juce::String&)>& take)
    {
        for (auto* p : synth.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
            {
                const auto& id = withId->paramID;
                if (id.endsWith(".type") || id.endsWith(".on") || id.startsWith("macro") || id == "chord.learn" || ! take(id))
                    continue;
                // a spared choice over its offered entries, never on a spare (1.0): every list's real places in use
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                    setNormalised(synth, id, coolsynth::parameters::fractionOfTravel(*ranged, scrambled(id, seed)));
            }
    }

    /** Each slot kind's live types spread over the slots, from type `first` on, then every slot's settings scrambled. */
    void everyType(SynthAudioProcessor& synth, int first, juce::uint32 seed)
    {
        const auto fill = [&](const juce::StringArray& slots)
        {
            const auto types = liveTypes(synth, slots[0]);
            for (int i = 0; i < slots.size(); ++i)
            {
                setType(synth, slots[i], types[(first + i) % types.size()]);
                setPlain(synth, slots[i] + ".on", 1.0f);
            }
        };
        fill(generatorSlots());
        fill(processorSlots());
        fill(effectSlots());
        scrambleWhere(synth, seed, [](const juce::String& id)
        {
            return id.startsWith("pA.g") || id.startsWith("pB.g") || id.startsWith("pA.p") || id.startsWith("pB.p")
                   || id.startsWith("pA.i") || id.startsWith("pB.i") || (id.startsWith("f") && id.containsChar('.'));
        });
    }

    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name && ! coolsynth::presets::getFactoryPreset(i).retired)
                return i;
        return -1;
    }

    /** The first source slot of `layer` ("pA") holding the type named. */
    juce::String slotOfType(SynthAudioProcessor& synth, const juce::String& layer, const juce::String& typeName)
    {
        for (int i = 1; i <= pv3::partGeneratorSlots; ++i)
            if (auto* type = choiceOf(synth, layer + ".g" + juce::String(i) + ".type"); type != nullptr && type->getCurrentChoiceName() == typeName)
                return layer + ".g" + juce::String(i);
        return {};
    }

    struct Reference
    {
        juce::String name;
        bool savedSound = false; // a My Sounds file beside the project
        bool played = false;     // a fingerprint of its sound beside it
        std::function<void(SynthAudioProcessor&)> build;
    };

    std::vector<Reference> references()
    {
        std::vector<Reference> out;
        out.push_back({ "types-1", true, false, [](SynthAudioProcessor& s) { everyType(s, 0, 11u); } });
        out.push_back({ "types-2", true, false, [](SynthAudioProcessor& s) { everyType(s, 4, 23u); } });
        out.push_back({ "everything", true, false, [](SynthAudioProcessor& s)
        {
            // Both layers busy, then every setting of the sound scrambled: the arp and its step lanes, the chords, every
            // Matrix row and effect route, the envelopes, the LFOs' drawn shapes, the step sequencers, the layers.
            setType(s, "pA.g1", "Wavetable");
            setType(s, "pA.p1", "Ladder");
            setType(s, "pA.i1", "Reverb");
            setType(s, "pB.g1", "FM");
            setType(s, "pB.p1", "SVF");
            setType(s, "f1", "Delay");
            scrambleWhere(s, 37u, [](const juce::String&) { return true; });
            setPlain(s, "arpEnabled", 1.0f);
            setPlain(s, "arpRhythm", 1.0f); // Euclid on
            setPlain(s, "chord.on", 1.0f);
            if (auto* chord = choiceOf(s, "chord.type"))
                for (int i = 0; i < chord->choices.size(); ++i)
                    if (chord->choices[i].containsIgnoreCase("Custom 2"))
                        setPlain(s, "chord.type", static_cast<float>(i));
            s.renameMacro(0, "Swirl");
            s.renameMacro(2, "Air and Grit");
            s.pinToKnob("pA.p1.p1", 4);  // a slot's own setting, on its type
            s.pinToKnob("pB.env1.attack", 5);
            s.setLocked("pA.mix.level", true);
            s.setLocked("pA.p1.p2", true); // locked on its type
            s.setSoundKind("Pad");
        } });
        out.push_back({ "samples-factory", true, true, [](SynthAudioProcessor& s)
        {
            // A Sample and a Grain naming factory instruments (the tests' stand-in library plays them)
            s.setCurrentProgram(presetNamed("Basic Sample"));
            s.loadSoundIntoLayer(presetNamed("Basic Grain"), 1);
        } });
        out.push_back({ "own-file-missing", true, true, [](SynthAudioProcessor& s)
        {
            // A Sample and a Grain naming the player's own files, which are not here
            s.setCurrentProgram(presetNamed("Basic Sample"));
            s.loadSoundIntoLayer(presetNamed("Basic Grain"), 1);
            const auto sample = slotOfType(s, "pA", "Sample");
            const auto grain = slotOfType(s, "pB", "Grain");
            if (sample.isNotEmpty())
                s.setUserFile(0, sample.getTrailingIntValue(), "Golden/missing own sample.wav");
            if (grain.isNotEmpty())
                s.setUserFile(1, grain.getTrailingIntValue(), "Golden/missing own grain.wav");
        } });
        for (const auto& [file, preset] : { std::pair { "factory-acid", "Acid" },
                                            std::pair { "factory-dx7-epiano", "DX7 E.PIANO 1" }, std::pair { "factory-basic-arp", "Basic Arp" } })
        {
            const juce::String presetName = preset;
            out.push_back({ file, false, true, [presetName](SynthAudioProcessor& s) { s.setCurrentProgram(presetNamed(presetName)); } });
        }
        out.push_back({ "two-layers-edited", false, true, [](SynthAudioProcessor& s)
        {
            s.setCurrentProgram(presetNamed("Reese"));
            s.loadSoundIntoLayer(presetNamed("Glass Bell"), 1);
            setNormalised(s, "pA.p1.p1", 0.3f);
            setNormalised(s, "pB.mix.level", 0.6f);
        } });
        return out;
    }

    // ---- what a loaded sound holds --------------------------------------------------------------------------------

    juce::String fileNameOf(const juce::String& path) { return path.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false); }

    /** Everything a loaded sound holds that a later version must give back: one line per item, "kind|key|value". */
    juce::StringArray holdings(SynthAudioProcessor& synth)
    {
        juce::StringArray lines;
        // each setting's value in its own units, a choice's by its index: what it means, whatever its list's length
        for (auto* p : synth.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
            {
                auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p);
                lines.add("param|" + withId->paramID + "|" + juce::String(ranged != nullptr ? ranged->convertFrom0to1(p->getValue()) : p->getValue(), 7));
            }
        lines.add("patch|" + synth.getPatchName() + "|" + juce::String(synth.isPatchDirty() ? 1 : 0));
        for (int layer = 0; layer < 2; ++layer)
        {
            const auto& sound = synth.layerSound(layer);
            lines.add("layer|" + juce::String(layer) + "|" + sound.name + "|" + juce::String(sound.program) + "|" + sound.mySound.getFileName() + "|"
                      + fileNameOf(sound.missingFile) + "|" + juce::String(sound.combination ? 1 : 0));
            const auto& loaded = synth.loadedSound(layer);
            lines.add("loaded|" + juce::String(layer) + "|" + loaded.name + "|" + juce::String(loaded.program));
            for (int m = 0; m < 8; ++m)
                if (const float held = synth.heldMacro(layer, m); ! std::isnan(held))
                    lines.add("held|" + juce::String(layer) + "|" + juce::String(m) + "|" + juce::String(held, 7));
            for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
                if (const auto file = synth.getUserFile(layer, slot); file.isNotEmpty())
                    lines.add("file|" + juce::String(layer) + "|" + juce::String(slot) + "|" + file + "|" + juce::String(synth.getUserFileGain(layer, slot), 4)
                              + "|" + juce::String(synth.getUserFileNote(layer, slot), 4));
        }
        juce::StringArray macros;
        for (const auto& n : synth.macroNames())
            macros.add(n);
        lines.add("macros|" + macros.joinIntoString(","));
        lines.add("kind|" + synth.soundKind());
        for (int k = 0; k < 8; ++k)
            if (const auto& pin = synth.pinOf(k); ! pin.empty())
                lines.add("pin|" + juce::String(k) + "|" + pin.parameterId + "|" + pin.slotType);
        auto locked = synth.lockedSettings();
        locked.sort(false);
        for (const auto& id : locked)
            lines.add("lock|" + id + "|" + synth.lockedOnType(id));
        // a Sample's or a Grain's instrument by its name in the catalogue, which never changes
        for (const auto& slot : generatorSlots())
            if (auto* type = choiceOf(synth, slot + ".type"))
                if (const auto t = type->getCurrentChoiceName(); t == "Sample" || t == "Grain")
                    if (auto* first = synth.getValueTreeState().getParameter(slot + ".p1"))
                        lines.add("instrument|" + slot + "|" + juce::String(type->getIndex()) + "|" + first->getCurrentValueAsText());
        return lines;
    }

    /** The differences of two holdings, at most `most` lines; a parameter's value within 1e-6. Items the expected list
        does not name (a setting added since) are left to the render: they must play as they did, at their defaults. */
    juce::StringArray differences(const juce::StringArray& expected, const juce::StringArray& actual, int most = 12)
    {
        std::map<juce::String, juce::String> now;
        for (const auto& l : actual)
            now[l.upToLastOccurrenceOf("|", false, false)] = l;
        std::map<juce::String, float> nowParams;
        for (const auto& l : actual)
            if (l.startsWith("param|"))
                nowParams[l.fromFirstOccurrenceOf("|", false, false).upToLastOccurrenceOf("|", false, false)] = l.fromLastOccurrenceOf("|", false, false).getFloatValue();
        juce::StringArray out;
        const std::set<juce::String> actualSet(actual.begin(), actual.end());
        for (const auto& l : expected)
        {
            bool same = actualSet.count(l) > 0;
            if (! same && l.startsWith("param|"))
            {
                const auto id = l.fromFirstOccurrenceOf("|", false, false).upToLastOccurrenceOf("|", false, false);
                const auto at = nowParams.find(id);
                const float want = l.fromLastOccurrenceOf("|", false, false).getFloatValue();
                same = at != nowParams.end() && std::abs(at->second - want) <= 1.0e-6f * juce::jmax(1.0f, std::abs(want));
            }
            if (! same && out.size() < most)
            {
                const auto key = l.upToLastOccurrenceOf("|", false, false);
                const auto at = now.find(key);
                out.add("wanted \"" + l + "\", " + (at != now.end() ? "got \"" + at->second + "\"" : juce::String("not there")));
            }
        }
        // what is there now and was not (a line of a kind the expected list holds, other than a new parameter)
        const std::set<juce::String> expectedSet(expected.begin(), expected.end());
        std::set<juce::String> expectedKeys;
        for (const auto& l : expected)
            expectedKeys.insert(l.upToLastOccurrenceOf("|", false, false));
        for (const auto& l : actual)
            if (! l.startsWith("param|") && expectedSet.count(l) == 0 && expectedKeys.count(l.upToLastOccurrenceOf("|", false, false)) == 0
                && out.size() < most)
                out.add("not wanted \"" + l + "\"");
        return out;
    }

    /** A sound's holdings as their difference from a fresh CoolSynth's (start.expected.txt): "+" a line it has and the
        start has not, "-" a line of the start it has not. */
    juce::StringArray againstStart(const juce::StringArray& start, const juce::StringArray& held)
    {
        const std::set<juce::String> startSet(start.begin(), start.end()), heldSet(held.begin(), held.end());
        juce::StringArray out;
        for (const auto& l : start)
            if (heldSet.count(l) == 0 && ! l.startsWith("param|")) // a parameter's "+" line replaces the start's
                out.add("-" + l);
        for (const auto& l : held)
            if (startSet.count(l) == 0)
                out.add("+" + l);
        return out;
    }

    /** The whole holdings again from the start's and a file of differences. */
    juce::StringArray fromStart(const juce::StringArray& start, const juce::StringArray& changes)
    {
        std::set<juce::String> removed, replacedParams;
        juce::StringArray out;
        for (const auto& l : changes)
        {
            if (l.startsWithChar('-'))
                removed.insert(l.substring(1));
            if (l.startsWith("+param|"))
                replacedParams.insert(l.substring(1).upToLastOccurrenceOf("|", false, false));
        }
        for (const auto& l : start)
            if (removed.count(l) == 0 && replacedParams.count(l.upToLastOccurrenceOf("|", false, false)) == 0)
                out.add(l);
        for (const auto& l : changes)
            if (l.startsWithChar('+'))
                out.add(l.substring(1));
        return out;
    }

    // ---- loading and playing --------------------------------------------------------------------------------------

    constexpr double renderRate = 48000.0;
    constexpr int renderBlock = 256;
    constexpr int windowSamples = 2400; // 50 ms

    std::unique_ptr<SynthAudioProcessor> freshSynth()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setNonRealtime(true);
        synth->ignoreLoadForTesting(true);
        synth->setPlayConfigDetails(0, 2, renderRate, renderBlock);
        synth->prepareToPlay(renderRate, renderBlock);
        return synth;
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    void restore(SynthAudioProcessor& synth, const juce::MemoryBlock& block)
    {
        synth.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    }

    /** A chord held 0.75 s, let go for 0.5 s, both channels, as DeterminismTests plays a preset. */
    std::vector<float> play(SynthAudioProcessor& synth)
    {
        synth.loadSampledInstrumentsNow();
        synth.loadUserSoundsNow(5000);
        synth.reset();
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(2, renderBlock);
        juce::MidiBuffer midi;
        const int blocks = static_cast<int>(1.25 * renderRate / renderBlock);
        const int release = static_cast<int>(0.75 * renderRate / renderBlock);
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            for (const int note : { 48, 55, 60, 63 })
            {
                if (b == 0)
                    midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 17);
                else if (b == release)
                    midi.addEvent(juce::MidiMessage::noteOff(1, note), 5);
            }
            buffer.clear();
            synth.processBlock(buffer, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.insert(out.end(), buffer.getReadPointer(ch), buffer.getReadPointer(ch) + renderBlock);
        }
        return out;
    }

    /** Per 50 ms and channel: the level and the level of the sample-to-sample change (a brightness), in dB. A few
        hundred numbers: the same on every computer within a hundredth of a dB, where the bits may differ. */
    juce::StringArray fingerprint(const std::vector<float>& played)
    {
        juce::StringArray lines;
        const int blocks = static_cast<int>(played.size()) / (2 * renderBlock);
        std::vector<float> channel[2];
        for (int b = 0; b < blocks; ++b)
            for (int ch = 0; ch < 2; ++ch)
                channel[ch].insert(channel[ch].end(), played.begin() + (b * 2 + ch) * renderBlock, played.begin() + (b * 2 + ch + 1) * renderBlock);
        const auto db = [](double meanSquare) { return meanSquare > 1.0e-14 ? 10.0 * std::log10(meanSquare) : -140.0; };
        const int windows = static_cast<int>(channel[0].size()) / windowSamples;
        for (int w = 0; w < windows; ++w)
        {
            juce::String line = "w|" + juce::String(w);
            for (int ch = 0; ch < 2; ++ch)
            {
                double level = 0.0, change = 0.0;
                for (int i = w * windowSamples; i < (w + 1) * windowSamples; ++i)
                {
                    const double v = channel[ch][static_cast<std::size_t>(i)];
                    const double d = i > 0 ? v - channel[ch][static_cast<std::size_t>(i - 1)] : v;
                    level += v * v;
                    change += d * d;
                }
                line << "|" << juce::String(db(level / windowSamples), 2) << "|" << juce::String(db(change / windowSamples), 2);
            }
            lines.add(line);
        }
        return lines;
    }

    juce::String bitsHash(const std::vector<float>& played)
    {
        juce::uint64 h = 14695981039346656037ull;
        const auto* bytes = reinterpret_cast<const unsigned char*>(played.data());
        for (std::size_t i = 0; i < played.size() * sizeof(float); ++i)
            h = (h ^ bytes[i]) * 1099511628211ull;
        return juce::String::toHexString(static_cast<juce::int64>(h));
    }

    /** Windows where the sound differs by more than half a dB (both under -70 dB counts as the same silence). */
    juce::StringArray soundDifferences(const juce::StringArray& expected, const juce::StringArray& actual)
    {
        juce::StringArray out;
        if (expected.size() != actual.size())
            out.add(juce::String(actual.size()) + " windows, " + juce::String(expected.size()) + " wanted");
        for (int i = 0; i < juce::jmin(expected.size(), actual.size()) && out.size() < 8; ++i)
        {
            const auto e = juce::StringArray::fromTokens(expected[i], "|", "");
            const auto a = juce::StringArray::fromTokens(actual[i], "|", "");
            for (int f = 2; f < juce::jmin(e.size(), a.size()); ++f)
            {
                const double want = e[f].getDoubleValue(), got = a[f].getDoubleValue();
                if ((want > -70.0 || got > -70.0) && std::abs(want - got) > 0.5)
                {
                    out.add("window " + e[1] + ", measure " + juce::String(f - 1) + ": " + a[f] + " dB, " + e[f] + " wanted");
                    break;
                }
            }
        }
        return out;
    }
}

/** The reference files: each project and saved sound of 1.0.0 loads with every value and name as written beside it,
    and a few play as they did. */
class CompatibilityFilesTests final : public juce::UnitTest
{
public:
    CompatibilityFilesTests() : juce::UnitTest("Compatibility 1.0: the reference projects and saved sounds load and play as 1.0.0", "Plugin") {}

    void runTest() override
    {
        // the saved sounds' own folder, apart from the player's and from other groups'
        const auto soundsFolder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth tests v1 sounds");
        (void) soundsFolder.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(soundsFolder);
        if (writingReferences())
            writeAll();
        else
            for (const auto& reference : references())
                check(reference);
        (void) soundsFolder.deleteRecursively();
    }

private:
    static juce::File fileOf(const juce::String& name, const juce::String& extension) { return referenceFolder().getChildFile(name + extension); }

    COMPAT_TEST_APART void writeAll()
    {
        beginTest("COOLSYNTH_WRITE_V1_FILES=1: the reference files written again from this build");
        juce::int64 bytes = 0;
        std::map<juce::String, std::set<juce::String>> typesMade; // each slot kind's types the two type files hold
        expect(referenceFolder().createDirectory().wasOk(), referenceFolder().getFullPathName());
        auto fresh = freshSynth();
        const auto start = holdings(*fresh);
        expect(writeLines(fileOf("start", ".expected.txt"), start, "# What a fresh CoolSynth 1.0.0 holds; each *.expected.txt lists its differences from it."));
        for (const auto& reference : references())
        {
            auto source = freshSynth();
            reference.build(*source);
            const auto state = stateOf(*source);
            expect(fileOf(reference.name, ".state").replaceWithData(state.getData(), state.getSize()), reference.name);
            // what a fresh CoolSynth holds after loading it; compared with the sound as it was made, for the record
            auto loaded = freshSynth();
            restore(*loaded, state);
            const auto held = holdings(*loaded);
            for (const auto& d : differences(holdings(*source), held))
                logMessage(reference.name + ", made against loaded: " + d);
            if (reference.name == "own-file-missing")
                expect(held.joinIntoString("\n").indexOf("\nfile|1|") > 0 && held.joinIntoString("\n").indexOf("\nfile|0|") > 0, "both own files named");
            if (reference.name.startsWith("types-"))
                for (const auto& slots : { generatorSlots(), processorSlots(), effectSlots() })
                    for (const auto& slot : slots)
                        if (auto* type = choiceOf(*loaded, slot + ".type"))
                            typesMade[slots[0]].insert(type->getCurrentChoiceName());
            expect(writeLines(fileOf(reference.name, ".expected.txt"), againstStart(start, held),
                              "# What " + reference.name + ".state holds once loaded, as differences from start.expected.txt (CompatibilityTests)."));
            if (reference.savedSound)
            {
                expect(source->saveMySound(reference.name, true) == SynthAudioProcessor::SaveResult::saved, reference.name + " saved");
                const auto saved = coolsynth::presets::MySounds::fileFor(reference.name);
                expect(saved.copyFileTo(fileOf(reference.name, ".cspatch")), reference.name + ".cspatch");
                auto opened = freshSynth();
                expect(opened->loadMySound(fileOf(reference.name, ".cspatch")), reference.name + ".cspatch loads");
                const auto openedHeld = holdings(*opened);
                for (const auto& d : differences(held, openedHeld))
                    logMessage(reference.name + ", project against saved sound: " + d);
                expect(writeLines(fileOf(reference.name, ".sound-expected.txt"), againstStart(start, openedHeld),
                                  "# What " + reference.name + ".cspatch holds once loaded as a saved sound, as differences from start.expected.txt."));
            }
            if (reference.played)
            {
                auto player = freshSynth();
                restore(*player, state);
                const auto played = play(*player);
                expect(writeLines(fileOf(reference.name, ".render.txt"), fingerprint(played),
                                  "# " + reference.name + ".state played: per 50 ms, left level, left change, right level, right change (dB). Bits "
                                      + bitsHash(played) + " on the computer that wrote it."));
            }
        }
        for (const auto& [kind, made] : typesMade)
            for (const auto& t : liveTypes(*fresh, kind))
                expect(made.count(t) > 0, "types-1 or types-2 holds " + t + " in a slot like " + kind);
        for (const auto& f : referenceFolder().findChildFiles(juce::File::findFiles, false))
            bytes += f.getSize();
        logMessage("the reference files: " + juce::String(bytes) + " bytes in " + referenceFolder().getFullPathName());
    }

    COMPAT_TEST_APART void check(const Reference& reference)
    {
        beginTest(reference.name + ": the project loads with every setting, name, pin, lock and file it had");
        juce::MemoryBlock state;
        expect(fileOf(reference.name, ".state").loadFileAsData(state) && state.getSize() > 0, "the reference file is there: " + reference.name + ".state");
        auto loaded = freshSynth();
        restore(*loaded, state);
        expectEquals(loaded->takeStateNotice(), juce::String(), "nothing to say on loading it");
        const auto start = linesOf(fileOf("start", ".expected.txt"));
        expect(start.size() > 1000, "1.0.0's start is there");
        const auto wanted = fromStart(start, linesOf(fileOf(reference.name, ".expected.txt")));
        const auto found = differences(wanted, holdings(*loaded));
        for (const auto& d : found)
            expect(false, reference.name + ".state: " + d);
        expectEquals(found.size(), 0, reference.name + ".state: items that differ from 1.0.0 (a changed meaning needs a format step and a conversion)");

        if (reference.savedSound)
        {
            beginTest(reference.name + ": the saved sound loads with every setting and name it had");
            auto opened = freshSynth();
            expect(opened->loadMySound(fileOf(reference.name, ".cspatch")), reference.name + ".cspatch loads");
            const auto soundFound = differences(fromStart(start, linesOf(fileOf(reference.name, ".sound-expected.txt"))), holdings(*opened));
            for (const auto& d : soundFound)
                expect(false, reference.name + ".cspatch: " + d);
            expectEquals(soundFound.size(), 0, reference.name + ".cspatch: items that differ from 1.0.0");
        }

        if (reference.played)
        {
            beginTest(reference.name + ": plays as 1.0.0 did, within half a dB in every 50 ms");
            const auto played = play(*loaded);
            const auto heard = soundDifferences(linesOf(fileOf(reference.name, ".render.txt")), fingerprint(played));
            for (const auto& d : heard)
                expect(false, reference.name + ": " + d);
            expectEquals(heard.size(), 0, reference.name + ": windows that sound different (a sound may change only on purpose, with a release note)");
        }
    }
};

static CompatibilityFilesTests compatibilityFilesTests;

/** The host's list as 1.0.0 had it: what a DAW's automation and project point at. */
class CompatibilityHostListTests final : public juce::UnitTest
{
public:
    CompatibilityHostListTests() : juce::UnitTest("Compatibility 1.0: the host's list keeps 1.0.0's and grows only at its end", "Plugin") {}

    void runTest() override
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto now = listOf(*synth);
        const auto file = referenceFolder().getChildFile("host-parameters.txt");
        if (writingReferences())
        {
            beginTest("COOLSYNTH_WRITE_V1_FILES=1: the host's list written again from this build");
            expect(writeLines(file, now, "# The host's list of 1.0.0 (CompatibilityTests): param|place|ID|version hint|kind|steps|discrete, boolean|default|category, automatable|range|ids"
                                         "\n# choices|ID|words (or \"as\" an earlier ID's); slot|slot|type index|type|setting|key|min max default|skew|unit|choices; program|number|name"));
            logMessage(juce::String(now.size()) + " lines written to " + file.getFullPathName());
            return;
        }
        const auto kept = linesOf(file);
        const auto renames = renamesOf();

        beginTest("Every parameter of 1.0.0 in its place, with its ID, range, steps, default and VST3, CLAP and AU numbers");
        {
            const auto keptParams = only(kept, "param|"), nowParams = only(now, "param|");
            expect(keptParams.size() > 1000, "1.0.0's list is there: " + file.getFullPathName());
            int wrong = 0, maxHint = 0;
            for (int i = 0; i < keptParams.size(); ++i)
            {
                maxHint = juce::jmax(maxHint, fields(keptParams[i])[3].getIntValue());
                if (i >= nowParams.size())
                {
                    if (++wrong <= 10)
                        expect(false, "gone: " + keptParams[i]);
                    continue;
                }
                if (keptParams[i] != nowParams[i] && ++wrong <= 10)
                    expectEquals(nowParams[i], keptParams[i], "place " + juce::String(i) + ": a setting's ID, place, range or default changed");
            }
            expectEquals(wrong, 0, "parameters of 1.0.0 changed, moved or gone");
            beginTest("A parameter added since 1.0.0: after the list of 1.0.0, with a version hint above its highest (Logic's AU order)");
            int added = 0;
            for (int i = keptParams.size(); i < nowParams.size(); ++i, ++added)
                expect(fields(nowParams[i])[3].getIntValue() > maxHint, "version hint above " + juce::String(maxHint) + ": " + nowParams[i]);
            logMessage(juce::String(keptParams.size()) + " parameters of 1.0.0, " + juce::String(added) + " added since");
            std::set<juce::String> vst3, clap;
            for (const auto& l : nowParams)
            {
                const auto ids = juce::StringArray::fromTokens(l.fromLastOccurrenceOf("|", false, false), " ", "");
                expect(vst3.insert(ids[1]).second && clap.insert(ids[3]).second, "a VST3 or CLAP number twice: " + l);
            }
        }

        beginTest("Every choice of 1.0.0 in its place with its words, the lists their length (a spare or a word renamed only through renames.txt)");
        compareKeyed(resolved(only(kept, "choices|")), resolved(only(now, "choices|")), 2, renames, "choices");

        beginTest("Every slot type of 1.0.0 with its settings' keys, ranges, defaults, units and choices (the Sample's instruments may grow at the end)");
        compareKeyed(only(kept, "slot|"), only(now, "slot|"), 4, renames, "slot");

        beginTest("Every factory program of 1.0.0 at its number with its name; new ones only after them");
        compareKeyed(only(kept, "program|"), only(now, "program|"), 2, renames, "program");

        beginTest("The checks catch what they are for");
        {
            const std::vector<Rename> example { { "", "Ladder", "Ladder LP" }, { "p?.g?.type", "Reserved 1", "Wavefolder" } };
            expect(! renamedSame("x", "Saw", "Sine", renames), "a changed word is caught");
            expect(renamedSame("pA.p1.type", "Ladder", "Ladder LP", example), "a rename in renames.txt passes");
            expect(renamedSame("pB.g3.type", "Reserved 1", "Wavefolder", example), "a spare taken in its list passes");
            expect(! renamedSame("pA.p1.type", "Reserved 1", "Wavefolder", example), "a spare taken in another list is caught");
            expect(! renamedSame("pA.g1.type", "Reserved 1", "Reserved 2", example), "a spare moved is caught");
            expect(! wordsSame("x", "Up;Down;Reserved 1", "Up;Down;Reserved 1;Reserved 2", example, false), "a list grown at its end is caught");
            expect(wordsSame("x", "Glass;Choir", "Glass;Choir;Bells", example, true), "the Sample's instruments may grow at the end");
            expect(! wordsSame("x", "Glass;Choir", "Choir;Glass;Bells", example, true), "but keep their places");
        }
    }

    /** The host's list of this build: parameters with their hosts' numbers, choices' words, slot types, programs. */
    static juce::StringArray listOf(SynthAudioProcessor& synth)
    {
        juce::StringArray out;
        const auto& all = synth.getParameters();
        const auto lines = coolsynth::testing::hostList(synth, false);
        std::map<juce::String, juce::String> firstWithList; // a list many parameters share is written once
        for (int i = 0; i < all.size(); ++i)
        {
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[i]);
            const auto id = withId != nullptr ? withId->paramID : juce::String(i);
            // VST3: JUCE's hash of the ID with its top bit clear (JUCE_USE_STUDIO_ONE_COMPATIBLE_PARAMETERS, on by
            // default); CLAP (clap-juce-extensions): the hash as it is; AU: the hash, top bit clear, as VST3's
            const auto vst3 = juce::VST3ClientExtensions::convertJuceParameterId(id, true);
            const auto clap = static_cast<juce::uint32>(id.hashCode());
            out.add("param|" + lines[i] + "|vst3 " + juce::String(vst3) + " clap " + juce::String(clap));
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(all[i]))
            {
                const auto list = choice->choices.joinIntoString(";");
                if (const auto at = firstWithList.find(list); at != firstWithList.end())
                    out.add("choices|" + id + "|as " + at->second);
                else
                {
                    firstWithList[list] = id;
                    out.add("choices|" + id + "|" + list);
                }
            }
        }
        // each slot kind's types, and each type's settings as the engine reads a normalised value
        for (const juce::String prefix : { "pA.g1", "pA.p1", "pA.i1", "f1" })
        {
            auto* type = choiceOf(synth, prefix + ".type");
            if (type == nullptr)
                continue;
            const int before = type->getIndex();
            for (int t = 0; t < coolsynth::parameters::offeredChoices(*type); ++t) // a spare has no settings
            {
                setPlain(synth, prefix + ".type", static_cast<float>(t));
                for (int k = 1; k <= pv3::effectParameterCount; ++k)
                    if (auto* g = dynamic_cast<pv3::GenericSlotParameter*>(synth.getValueTreeState().getParameter(prefix + ".p" + juce::String(k))))
                    {
                        if (! g->isUsedByCurrentType())
                            continue;
                        const auto& d = g->currentDescriptor().params[static_cast<std::size_t>(k - 1)];
                        const auto options = d.options != nullptr ? juce::String(d.options).replaceCharacter('|', ';') : juce::String();
                        out.add("slot|" + prefix + "|" + juce::String(t) + "|p" + juce::String(k) + "|" + type->choices[t] + "|" + d.id + "|"
                                + coolsynth::testing::hostListNumber(d.min) + " " + coolsynth::testing::hostListNumber(d.max) + " "
                                + coolsynth::testing::hostListNumber(d.def) + "|" + juce::String(static_cast<int>(d.skew)) + "|"
                                + juce::String(static_cast<int>(d.unit)) + "|" + options);
                    }
            }
            setPlain(synth, prefix + ".type", static_cast<float>(before));
        }
        for (int i = 0; i < synth.getNumPrograms(); ++i)
            out.add("program|" + juce::String(i) + "|" + synth.getProgramName(i));
        return out;
    }

private:
    static juce::StringArray only(const juce::StringArray& lines, const juce::String& start)
    {
        juce::StringArray out;
        for (const auto& l : lines)
            if (l.startsWith(start))
                out.add(l);
        return out;
    }

    static juce::StringArray fields(const juce::String& line) { return juce::StringArray::fromTokens(line, "|", ""); }

    /** "choices|id|as other" written out as the other's list. */
    static juce::StringArray resolved(const juce::StringArray& lines)
    {
        std::map<juce::String, juce::String> listOfId;
        juce::StringArray out;
        for (const auto& l : lines)
        {
            const auto f = fields(l);
            const auto list = f[2].startsWith("as ") ? listOfId[f[2].substring(3)] : f[2];
            listOfId[f[1]] = list;
            out.add(f[0] + "|" + f[1] + "|" + list);
        }
        return out;
    }

    /** A line of renames.txt: "old words => new words" for a rename that keeps its meaning, anywhere; "ID: old => new"
        for that list alone (the ID with * and ?), the only way a spare ("Reserved 1") becomes a real entry. */
    struct Rename
    {
        juce::String scope, was, now;
    };

    static std::vector<Rename> renamesOf()
    {
        std::vector<Rename> out;
        for (const auto& l : linesOf(referenceFolder().getChildFile("renames.txt")))
            if (! l.startsWith("#") && l.contains(" => "))
            {
                const auto left = l.upToFirstOccurrenceOf(" => ", false, false);
                const bool scoped = left.contains(": ");
                out.push_back({ scoped ? left.upToFirstOccurrenceOf(": ", false, false).trim() : juce::String(),
                                (scoped ? left.fromFirstOccurrenceOf(": ", false, false) : left).trim(),
                                l.fromFirstOccurrenceOf(" => ", false, false).trim() });
            }
        return out;
    }

    /** `was` in the list `id` as 1.0.0 had it, `now` as it is: the same, or renamed in renames.txt; a spare only for its
        own list. */
    static bool renamedSame(const juce::String& id, const juce::String& was, const juce::String& now, const std::vector<Rename>& renames)
    {
        if (was == now)
            return true;
        for (const auto& r : renames)
            if (r.was == was && r.now == now)
                if (r.scope.isNotEmpty() ? id.matchesWildcard(r.scope, false) : ! was.startsWith("Reserved "))
                    return true;
        return false;
    }

    /** Two lists of words (";" between them) the same, place by place; `mayGrowAtEnd`: more words after them. */
    static bool wordsSame(const juce::String& id, const juce::String& kept, const juce::String& now, const std::vector<Rename>& renames, bool mayGrowAtEnd)
    {
        const auto was = juce::StringArray::fromTokens(kept, ";", ""), is = juce::StringArray::fromTokens(now, ";", "");
        if (! (was.size() == is.size() || (mayGrowAtEnd && is.size() > was.size())))
            return false;
        for (int w = 0; w < was.size(); ++w)
            if (! renamedSame(id, was[w], is[w], renames))
                return false;
        return true;
    }

    /** Lines "kind|key...|words|rest": the first `keyFields` fields name the item; the next field is its words (renames
        allowed), the rest must be the same. An item of 1.0.0 must still be there; new ones may be added. */
    void compareKeyed(const juce::StringArray& kept, const juce::StringArray& now, int keyFields, const std::vector<Rename>& renames,
                      const juce::String& what)
    {
        std::map<juce::String, juce::StringArray> byKey;
        for (const auto& l : now)
        {
            const auto f = fields(l);
            juce::StringArray key;
            for (int i = 0; i < keyFields; ++i)
                key.add(f[i]);
            byKey[key.joinIntoString("|")] = f;
        }
        expect(kept.size() > 0, "1.0.0's " + what + " lines are there");
        int wrong = 0;
        for (const auto& l : kept)
        {
            const auto f = fields(l);
            juce::StringArray key;
            for (int i = 0; i < keyFields; ++i)
                key.add(f[i]);
            const auto at = byKey.find(key.joinIntoString("|"));
            bool same = at != byKey.end() && at->second.size() == f.size();
            // the list a word belongs to, for a rename for that list: a choice's ID, a slot setting's ("pA.g1.p1"), "program"
            const auto id = what == "choices" ? f[1] : what == "slot" ? f[1] + "." + f[3] : what;
            const bool sample = what == "slot" && sampleInstrumentsMayGrow(f);
            if (same)
                for (int i = keyFields; i < f.size(); ++i)
                {
                    // the words: the item's name or its choices, and a slot setting's choices ("Sine;Saw": each a word)
                    const bool words = i == keyFields || (what == "slot" && i == f.size() - 1);
                    if (words)
                        same = same && wordsSame(id, f[i], at->second[i], renames, sample && i == f.size() - 1);
                    else if (sample && i == 6)
                    {
                        // the Sample's instruments: the same start and default, the list's end where it is or further
                        const auto was = juce::StringArray::fromTokens(f[i], " ", ""), is = juce::StringArray::fromTokens(at->second[i], " ", "");
                        same = same && was.size() == 3 && is.size() == 3 && was[0] == is[0] && was[2] == is[2]
                            && is[1].getDoubleValue() >= was[1].getDoubleValue();
                    }
                    else
                        same = same && f[i] == at->second[i];
                }
            if (! same && ++wrong <= 10)
                expect(false, "1.0.0's \"" + l + "\", now " + (at != byKey.end() ? "\"" + at->second.joinIntoString("|") + "\"" : juce::String("gone")));
        }
        expectEquals(wrong, 0, what + " lines of 1.0.0 changed or gone");
    }
};

static CompatibilityHostListTests compatibilityHostListTests;

/** A project or a saved sound from a later version: 1.x players will swap projects across versions. */
class CompatibilityNewerTests final : public juce::UnitTest
{
public:
    CompatibilityNewerTests() : juce::UnitTest("Compatibility 1.0: a newer version's project or sound loads what it knows, or is refused without harm", "Plugin") {}

    void runTest() override
    {
        const auto soundsFolder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth tests v1 newer");
        (void) soundsFolder.deleteRecursively();
        soundsFolder.createDirectory();
        coolsynth::presets::MySounds::setFolderForTesting(soundsFolder);
        juce::MemoryBlock reference;
        if (! referenceFolder().getChildFile("everything.state").loadFileAsData(reference))
        {
            beginTest("The reference project is there");
            expect(writingReferences(), "tests/data/v1.0.0/everything.state");
            return;
        }
        const auto xml = juce::AudioProcessor::getXmlFromBinary(reference.getData(), static_cast<int>(reference.getSize()));
        const auto blockOf = [](const juce::XmlElement& e)
        {
            juce::MemoryBlock b;
            juce::AudioProcessor::copyXmlToBinary(e, b);
            return b;
        };
        // a later version's additions: a setting, an attribute and a part of its own this version does not know
        const auto withFuture = [&](int version)
        {
            auto copy = std::make_unique<juce::XmlElement>(*xml);
            copy->setAttribute("formatVersion", version);
            copy->setAttribute("futureAttribute", "kept?");
            copy->createNewChildElement("FUTURE_PART")->setAttribute("value", 1);
            if (auto* state = copy->getChildByName("CoolSynthState"))
            {
                auto* added = state->createNewChildElement("PARAM");
                added->setAttribute("id", "zz.future.setting");
                added->setAttribute("value", 0.5);
            }
            return copy;
        };

        const int now = SynthAudioProcessor::stateFormatVersion();
        beginTest("This version's projects and saved sounds say which version can read them (readableFrom)");
        {
            expectEquals(xml->getIntAttribute("readableFrom"), now, "everything.state");
            const auto sound = juce::parseXML(referenceFolder().getChildFile("everything.cspatch"));
            expect(sound != nullptr && sound->getIntAttribute("readableFrom") == coolsynth::presets::patchFormatVersion, "everything.cspatch");
        }

        beginTest("A newer project this version may not read: not loaded, the sound before plays on, it says so once, and the host's next saves hand it back as it came");
        {
            auto refused = withFuture(now + 1);
            refused->setAttribute("readableFrom", now + 1);
            const auto newer = blockOf(*refused);
            auto synth = freshSynth();
            synth->setCurrentProgram(presetNamed("Reese"));
            const auto before = holdings(*synth);
            restore(*synth, newer);
            const auto said = synth->takeStateNotice();
            expect(said.contains("newer"), "\"" + said + "\"");
            expect(synth->takeStateNotice().isEmpty(), "said once");
            expectEquals(differences(before, holdings(*synth)).size(), 0, "nothing changed");
            expect(synth->keepsRefusedState() && stateOf(*synth) == newer, "the project kept as it came");
            juce::AudioBuffer<float> buffer(2, renderBlock);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
            synth->processBlock(buffer, midi);
            expect(buffer.getMagnitude(0, renderBlock) > 0.0f, "and plays");
        }

        const auto wanted = fromStart(linesOf(referenceFolder().getChildFile("start.expected.txt")),
                                      linesOf(referenceFolder().getChildFile("everything.expected.txt")));
        beginTest("A newer project this version may read: loads what it knows, says so once, and is handed back as it came until an edit");
        {
            const auto newer = blockOf(*withFuture(now + 1)); // readableFrom as this version wrote it
            auto synth = freshSynth();
            synth->setCurrentProgram(presetNamed("Reese"));
            restore(*synth, newer);
            const auto said = synth->takeStateNotice();
            expectEquals(said, juce::String("Project made with a newer CoolSynth version: loaded what this version knows, kept untouched until you edit."));
            expect(synth->takeStateNotice().isEmpty(), "said once");
            const auto found = differences(wanted, holdings(*synth));
            for (const auto& d : found)
                expect(false, d);
            expectEquals(found.size(), 0, "loaded as the reference");
            expect(synth->keepsRefusedState() && stateOf(*synth) == newer, "the host's save hands back the project as it came");
            auto* p = synth->getValueTreeState().getParameter("pA.mix.level");
            p->beginChangeGesture();
            p->setValueNotifyingHost(0.3f);
            p->endChangeGesture();
            const auto edited = stateOf(*synth);
            const auto mine = juce::AudioProcessor::getXmlFromBinary(edited.getData(), static_cast<int>(edited.getSize()));
            expect(! synth->keepsRefusedState() && mine != nullptr && mine->getIntAttribute("formatVersion") == now,
                   "after an edit the host saves this version's project");
        }

        beginTest("This version's project with a later version's additions (no format step): loads what it knows");
        {
            auto synth = freshSynth();
            restore(*synth, blockOf(*withFuture(SynthAudioProcessor::stateFormatVersion())));
            expectEquals(synth->takeStateNotice(), juce::String(), "nothing to say");
            const auto found = differences(wanted, holdings(*synth));
            for (const auto& d : found)
                expect(false, d);
            expectEquals(found.size(), 0, "as the reference");
        }

        beginTest("A newer saved sound this version may read: loads what it knows and says so once");
        {
            const auto sound = juce::parseXML(referenceFolder().getChildFile("everything.cspatch"));
            expect(sound != nullptr, "everything.cspatch");
            if (sound != nullptr)
            {
                sound->setAttribute("formatVersion", coolsynth::presets::patchFormatVersion + 1); // readableFrom as written
                sound->setAttribute("futureAttribute", "kept?");
                if (auto* state = sound->getChildByName("CoolSynthState"))
                    state->createNewChildElement("PARAM")->setAttribute("id", "zz.future.setting");
                const auto file = soundsFolder.getChildFile("everything.cspatch");
                expect(sound->writeTo(file));
                auto synth = freshSynth();
                expect(synth->loadMySound(file), "loads");
                const auto said = synth->takeStateNotice();
                expectEquals(said, juce::String("Saved with a newer CoolSynth version: loaded what this version knows."));
                expect(synth->takeStateNotice().isEmpty(), "said once");
                const auto found = differences(fromStart(linesOf(referenceFolder().getChildFile("start.expected.txt")),
                                                         linesOf(referenceFolder().getChildFile("everything.sound-expected.txt"))),
                                               holdings(*synth));
                for (const auto& d : found)
                    expect(false, d);
                expectEquals(found.size(), 0, "as the reference");
                (void) file.deleteFile();
            }
        }

        beginTest("A newer saved sound this version may not read: not loaded, nothing changed");
        {
            const auto sound = juce::parseXML(referenceFolder().getChildFile("everything.cspatch"));
            expect(sound != nullptr, "everything.cspatch");
            if (sound != nullptr)
            {
                sound->setAttribute("formatVersion", coolsynth::presets::patchFormatVersion + 1);
                sound->setAttribute("readableFrom", coolsynth::presets::patchFormatVersion + 1);
                const auto file = soundsFolder.getChildFile("From a newer version.cspatch");
                expect(sound->writeTo(file));
                auto synth = freshSynth();
                synth->setCurrentProgram(presetNamed("Reese"));
                const auto before = holdings(*synth);
                expect(! synth->loadMySound(file), "refused");
                expectEquals(differences(before, holdings(*synth)).size(), 0, "nothing changed");
                const auto read = coolsynth::presets::readPatchFile(file, synth->getParameterStateTypeName());
                expect(read.message.contains("newer"), "\"" + read.message + "\"");
            }
        }
        (void) soundsFolder.deleteRecursively();
    }
};

static CompatibilityNewerTests compatibilityNewerTests;

/** The lists that will grow carry spares from 1.0 on (SparedChoice.h): offered nowhere, and a DAW's lane set to one
    plays and shows the list's safe choice. */
class CompatibilitySparesTests final : public juce::UnitTest
{
public:
    CompatibilitySparesTests() : juce::UnitTest("Compatibility 1.0: a choice list's spares are offered nowhere and play their safe choice", "Plugin") {}

    void runTest() override
    {
        namespace cp = coolsynth::parameters;
        namespace totals = pv3::listTotals;
        auto synth = freshSynth();

        beginTest("The lists that will grow have their 1.0 lengths, spares after the real entries");
        {
            const std::map<juce::String, int> wanted {
                { "pA.g1.type", totals::sourceType }, { "pB.g3.type", totals::sourceType }, { "pA.p1.type", totals::processorType },
                { "pA.i1.type", totals::effectType }, { "f6.type", totals::effectType }, { "pA.mod1.src", totals::modSource },
                { "pA.mod1.via", totals::modSource }, { "pA.mod1.dst", totals::modDestination }, { "pA.fx1.src", totals::modSource },
                { "pA.fx1.dst", totals::effectDestination }, { "pA.mod1.curve", totals::modCurve }, { "pA.fx1.curve", totals::modCurve },
                { "pA.lfo1.shape", totals::lfoShape }, { "pA.glfo1.shape", totals::lfoShape }, { "pA.lfo1.division", totals::lfoDivision },
                { "arpRateDivision", totals::arpDivision }, { "arpPattern", totals::arpPattern }, { "chord.type", totals::chordType } };
            for (const auto& [id, total] : wanted)
            {
                auto* spared = dynamic_cast<cp::SparedChoice*>(synth->getValueTreeState().getParameter(id));
                expect(spared != nullptr, id + " has spares");
                if (spared == nullptr)
                    continue;
                expectEquals(spared->choices.size(), total, id + ": the host's list's length");
                expect(spared->offered() < total, id + ": at least one spare");
                for (int i = 0; i < total; ++i)
                    expect(spared->choices[i].startsWith("Reserved ") == (i >= spared->offered()), id + ": " + spared->choices[i] + " at " + juce::String(i));
            }
            int spared = 0;
            for (auto* p : synth->getParameters())
                spared += dynamic_cast<cp::SparedChoice*>(p) != nullptr ? 1 : 0;
            logMessage(juce::String(spared) + " settings with spares");
        }

        beginTest("A spare set from a DAW's lane plays, shows and saves as the list's safe choice; the DAW reads the spare's name");
        {
            for (auto* p : synth->getParameters())
                if (auto* spared = dynamic_cast<cp::SparedChoice*>(p))
                {
                    const auto id = spared->paramID;
                    const int total = spared->choices.size(), last = total - 1;
                    const float spareFraction = static_cast<float>(spared->offered()) / static_cast<float>(last);
                    spared->setValueNotifyingHost(1.0f); // the lane's top: the last spare
                    expectEquals(spared->getIndex(), spared->safe(), id + ": the last spare plays as the safe choice");
                    expectEquals(juce::roundToInt(synth->getValueTreeState().getRawParameterValue(id)->load()), spared->safe(), id + ": the engine reads it");
                    expectEquals(spared->getCurrentValueAsText(), spared->getText(spared->convertTo0to1(static_cast<float>(spared->safe())), 64),
                                 id + ": the screen shows it");
                    expect(spared->getText(1.0f, 64).startsWith("Reserved "), id + ": a DAW reads the spare's own name: " + spared->getText(1.0f, 64));
                    spared->setValueNotifyingHost(spareFraction); // the first spare
                    expectEquals(spared->getIndex(), spared->safe(), id + ": the first spare too");
                    for (int i = spared->offered(); i < total; ++i)
                        expect(! pv3::offersChoice(*spared, i) && ! pv3::offersType(*spared, i), id + ": no menu offers a spare");
                    expectEquals(cp::offeredChoices(*spared), spared->offered());
                    // a control's travel (the page's knob) over the real entries alone, its top the last real one
                    const int n = spared->offered();
                    expectWithinAbsoluteError(cp::fractionOfTravel(*spared, 1.0f), static_cast<float>(n - 1) / static_cast<float>(last), 1.0e-6f,
                                              id + ": a knob's top is the last real entry");
                    for (int i = 0; i < n; ++i)
                    {
                        const float travel = static_cast<float>(i) / static_cast<float>(n - 1);
                        expectWithinAbsoluteError(cp::travelOf(*spared, cp::fractionOfTravel(*spared, travel)), travel, 1.0e-6f, id + ": travel and back");
                    }
                    spared->setValueNotifyingHost(static_cast<juce::AudioProcessorParameter*>(spared)->getDefaultValue());
                }
        }

        beginTest("A project or saved sound naming a spare loads its safe choice");
        {
            const auto saved = stateOf(*synth);
            auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
            auto* parameters = xml != nullptr ? xml->getChildByName(synth->getParameterStateTypeName()) : nullptr;
            expect(parameters != nullptr);
            if (parameters != nullptr)
            {
                for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                    if (child->getStringAttribute("id") == "pA.lfo1.shape")
                        child->setAttribute("value", pv3::listTotals::lfoShape - 1);
                    else if (child->getStringAttribute("id") == "pA.g2.type")
                        child->setAttribute("value", pv3::listTotals::sourceType - 1);
                juce::MemoryBlock block;
                juce::AudioProcessor::copyXmlToBinary(*xml, block);
                auto loaded = freshSynth();
                restore(*loaded, block);
                expectEquals(choiceOf(*loaded, "pA.lfo1.shape")->getIndex(), 0, "LFO Shape: Sine");
                expectEquals(choiceOf(*loaded, "pA.g2.type")->getIndex(), 0, "Source 2: Off");
            }
        }

        beginTest("A source's Type on a spare plays as Off: the same sound as Off");
        {
            const auto played = [&](bool spare)
            {
                auto s = freshSynth();
                s->setCurrentProgram(presetNamed("Reese"));
                auto* type = choiceOf(*s, "pA.g2.type");
                type->setValueNotifyingHost(spare ? 1.0f : 0.0f);
                return fingerprint(play(*s));
            };
            const auto off = played(false), spare = played(true);
            expect(off == spare, "the same fingerprint");
        }
    }
};

static CompatibilitySparesTests compatibilitySparesTests;

/** What a host finds the plugin by. Any change makes every DAW project lose the plugin: never after 1.0. */
class CompatibilityIdentityTests final : public juce::UnitTest
{
public:
    CompatibilityIdentityTests() : juce::UnitTest("Compatibility 1.0: the plugin's identity", "Plugin") {}

    void runTest() override
    {
        beginTest("CMakeLists.txt names the plugin as 1.0.0 does: codes, names, CLAP ID, bundle ID, AU type, the VST3 class");
        const auto cmake = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("CMakeLists.txt").loadFileAsString();
        // Each line as it stands in juce_add_plugin and clap_juce_extensions_plugin. The AU's subtype is the plugin
        // code and its manufacturer the manufacturer code; the VST3 class ID is made of the two (below); the bundle ID
        // is JUCE's from the company and the target when none is given, written out so a renamed target keeps it.
        for (const auto* line : { "COMPANY_NAME \"tomcoolpxl\"", "PRODUCT_NAME \"CoolSynth\"", "PLUGIN_NAME \"CoolSynth\"",
                                  "PLUGIN_MANUFACTURER_CODE Tcpx", "PLUGIN_CODE Csyn", "BUNDLE_ID com.tomcoolpxl.CoolSynth",
                                  "AU_MAIN_TYPE kAudioUnitType_MusicDevice", "IS_SYNTH TRUE", "CLAP_ID \"com.tomcoolpxl.coolsynth\"",
                                  "juce_add_plugin(CoolSynth", "JUCE_VST3_CAN_REPLACE_VST2=0" })
            expect(cmake.contains(line), juce::String("CMakeLists.txt: ") + line);
        // these would give every parameter another number in VST3, AU and CLAP
        for (const auto* never : { "JUCE_FORCE_USE_LEGACY_PARAM_IDS=1", "JUCE_USE_STUDIO_ONE_COMPATIBLE_PARAMETERS=0", "VST3_AUTO_MANIFEST",
                                   "USE_LEGACY_COMPATIBILITY_PLUGIN_CODE" })
            expect(! cmake.contains(never), juce::String("CMakeLists.txt must not set ") + never);

        beginTest("The VST3 class ID JUCE makes of Tcpx and Csyn");
        const auto code = [](const char* four)
        {
            return (static_cast<juce::uint32>(four[0]) << 24) | (static_cast<juce::uint32>(four[1]) << 16) | (static_cast<juce::uint32>(four[2]) << 8)
                   | static_cast<juce::uint32>(four[3]);
        };
        const auto id = juce::VST3Interface::jucePluginId(code("Tcpx"), code("Csyn"), juce::VST3Interface::Type::component);
        auto bytes = id;
       #if JUCE_WINDOWS
        // Windows' order (a COM GUID's first three fields little-endian) back to the order the class ID is written in
        std::swap(bytes[0], bytes[3]);
        std::swap(bytes[1], bytes[2]);
        std::swap(bytes[4], bytes[5]);
        std::swap(bytes[6], bytes[7]);
       #endif
        juce::String hex;
        for (const auto b : bytes)
            hex << juce::String::toHexString(static_cast<int>(b)).paddedLeft('0', 2).toUpperCase();
        expectEquals(hex, juce::String(vst3ComponentClass), "the VST3 component's class ID, which a DAW project names");
        logMessage("VST3 component class " + hex);
    }

    static constexpr const char* vst3ComponentClass = "ABCDEF019182FAEB546370784373796E"; // 0xABCDEF01, 0x9182FAEB, 'Tcpx', 'Csyn'
};

static CompatibilityIdentityTests compatibilityIdentityTests;
