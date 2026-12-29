#include "BankFile.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <utility>

#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "synth/v3/Voice.h"

namespace coolsynth::presets
{
    namespace
    {
        namespace ids = coolsynth::parameters::ids;
        namespace pv3 = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;

        struct Section
        {
            const char* enabledId;                      // set by a bare "on" or "off", or null
            std::map<juce::String, juce::String> keys;  // bank key to parameter ID
        };

        const std::map<juce::String, Section>& globalSections()
        {
            static const std::map<juce::String, Section> sections {
                { "arp", { ids::arpEnabled, {
                    { "layers", ids::arpLayers }, // 0.31.0: a, b or a+b
                    { "tempo", ids::arpInternalTempoBpm }, { "rate", ids::arpRateDivision }, { "pattern", ids::arpPattern },
                    { "octaves", ids::arpOctaveRange }, { "gate", ids::arpGate }, { "swing", ids::arpSwing },
                    { "chance", ids::arpChance }, { "offset", ids::arpOffset }, { "euclid", ids::arpRhythm },
                    { "steps", ids::arpEuclideanSteps }, { "pulses", ids::arpEuclideanPulses },
                    { "noteSteps", ids::arpNoteSteps }, { "notePulses", ids::arpNotePulses }, { "hold", ids::arpLatch } } } },
            };
            return sections;
        }

        /** The fixed master effects of old, now effect slots f1 to f6 (decision D135): named in an error. */
        const juce::StringArray& fixedEffectKeys()
        {
            static const juce::StringArray keys { "drive", "lofi", "phaser", "flanger", "chorus", "delay", "reverb",
                                                  "compressor", "eq", "pump" };
            return keys;
        }

        const juce::StringArray& envelopeKeys()
        {
            static const juce::StringArray keys { "delay", "attack", "hold", "decay", "sustain", "release", "attackCurve",
                                                  "decayCurve", "releaseCurve", "velocity", "keyTime", "loop", "oneShot",
                                                  "times" }; // D382
            return keys;
        }

        const juce::StringArray& voiceKeys()
        {
            static const juce::StringArray keys { "env2ToP1", "velToP1", "glide", "drift", "wheelToLfo1", "glideMode", "glideDown",
                                                  "env2Target", "wheelToGlfo1", // D582
                                                  "accent", "accentThreshold", "slide" }; // D588
            return keys;
        }

        const juce::StringArray& playKeys()
        {
            static const juce::StringArray keys { "mode", "priority", "voices", "unison", "unisonDetune", "unisonSpread",
                                                  "bendRange", "glideLegato", "voiceSpread" };
            return keys;
        }

        const juce::StringArray& chordKeys()
        {
            // Custom 1's notes n1 to n5, Custom 2's c2n1 to c2n5, Custom 3's c3n1 to c3n5 (0.29.0)
            static const juce::StringArray keys { "type", "strum", "n1", "n2", "n3", "n4", "n5", "c2n1", "c2n2", "c2n3", "c2n4", "c2n5",
                                                  "c3n1", "c3n2", "c3n3", "c3n4", "c3n5" };
            return keys;
        }

        const juce::StringArray& partModeWords()
        {
            static const juce::StringArray words { "stack", "split", "velocity" }; // D190; older words below
            return words;
        }

        const juce::StringArray& generatorFixedKeys()
        {
            static const juce::StringArray keys { "level", "pan", "oct", "semi", "fine", "key", "combine", "amount", "norm", "tune", "files", "end" }; // end: 0.28.0
            return keys;
        }

        /** "1".."3" from "g1", "p3", "env2" with the given letters; 0 when the key is not of that form. */
        int slotNumber(const juce::String& key, const char* prefix, int count)
        {
            if (! key.startsWith(prefix))
                return 0;
            const auto rest = key.substring(static_cast<int>(std::strlen(prefix)));
            if (rest.length() != 1 || ! juce::CharacterFunctions::isDigit(rest[0]))
                return 0;
            const int n = rest.getIntValue();
            return n >= 1 && n <= count ? n : 0;
        }

        /** n from "s12" or "slide3" with the given prefix, 1..count; 0 when the key is not of that form. */
        int indexedKey(const juce::String& key, const char* prefix, int count)
        {
            if (! key.startsWith(prefix))
                return 0;
            const auto rest = key.substring(static_cast<int>(std::strlen(prefix)));
            if (rest.isEmpty() || ! rest.containsOnly("0123456789"))
                return 0;
            const int n = rest.getIntValue();
            return n >= 1 && n <= count ? n : 0;
        }

        /** A global envelope time: milliseconds, or bars and beats as at 120 BPM ("8bars", "2beats"). */
        juce::String envelopeTimeText(const juce::String& value)
        {
            const auto v = value.toLowerCase();
            for (const auto& [suffix, ms] : { std::pair<const char*, double> { "bars", 2000.0 }, { "bar", 2000.0 },
                                              { "beats", 500.0 }, { "beat", 500.0 } })
                if (v.endsWith(suffix))
                {
                    const auto number = v.dropLastCharacters(static_cast<int>(std::strlen(suffix))).trim();
                    if (number.isEmpty() || ! number.containsOnly("0123456789."))
                        return {};
                    const double total = number.getDoubleValue() * ms;
                    return std::floor(total) == total ? juce::String(static_cast<juce::int64>(total)) : juce::String(total, 3);
                }
            return value;
        }

        /** What a preset has set so far that later lines depend on. */
        struct PresetContext
        {
            std::array<int, pv3::partGeneratorSlots> generatorTypes { sv3::generatorType::va, sv3::generatorType::off, sv3::generatorType::off };
            std::array<int, pv3::partProcessorSlots> processorTypes { sv3::processorType::ladder, sv3::processorType::off, sv3::processorType::off };
            int nextMod = 1;
            std::array<int, pv3::partInsertSlots> insertTypes {};    // the part's inserts, Off until named (D179)
            std::array<int, pv3::masterEffectSlots> masterTypes {};  // the master slots, kept in part A's context
            int nextFx = 1;
        };

        /**
            An effect route's destination as the bank writes it (D179), to its choice name, or empty: a setting of
            an insert or master slot by the key of the slot's type in this preset ("i1.mix", "f2.feedback") or by
            number ("f2.p3"). The setting must be one the type lets move.
        */
        juce::String effectDestinationText(const juce::String& token, const PresetContext& context, const PresetContext& patch)
        {
            namespace d = sv3::effectDestination;
            const auto t = token.toLowerCase();
            const int dot = t.indexOfChar('.');
            if (dot <= 0)
                return {};
            const auto slotName = t.substring(0, dot);
            const auto field = t.substring(dot + 1);
            const int insert = slotNumber(slotName, "i", d::insertSlots);
            const int master = insert == 0 ? slotNumber(slotName, "f", d::masterSlots) : 0;
            if (insert == 0 && master == 0)
                return {};
            const int type = insert != 0 ? context.insertTypes[static_cast<std::size_t>(insert - 1)]
                                         : patch.masterTypes[static_cast<std::size_t>(master - 1)];
            const auto& descriptor = sv3::insertDescriptor(type);
            int index = -1;
            if (field.length() >= 2 && field.length() <= 3 && field[0] == 'p' && field.substring(1).containsOnly("0123456789"))
                index = field.substring(1).getIntValue() - 1;
            else
                for (int i = 0; i < descriptor.usedParams; ++i)
                    if (pv3::normaliseOptionName(descriptor.params[static_cast<std::size_t>(i)].id) == pv3::normaliseOptionName(field))
                        index = i;
            if (index < 0 || index >= descriptor.usedParams || ! descriptor.params[static_cast<std::size_t>(index)].modulatable)
                return {};
            return pv3::effectDestinationNames()[insert != 0 ? d::insert(insert - 1, index) : d::master(master - 1, index)];
        }

        /** CoolSynth 0.35.0: an EQ line written before the four bands ("EQ low=-1 tilt=0 high=2.5") as the bands that play
            it the same (EqInsert::oldEqAsBands); a line without those words is left as it is. */
        void convertOldEqLine(juce::StringArray& tokens)
        {
            float low = 0.0f, tilt = 0.0f, high = 0.0f;
            bool old = false;
            juce::StringArray kept;
            for (const auto& token : tokens)
            {
                const auto k = token.upToFirstOccurrenceOf("=", false, false).toLowerCase();
                const auto v = token.fromFirstOccurrenceOf("=", false, false).unquoted();
                if (token.containsChar('=') && (k == "low" || k == "tilt" || k == "high"))
                {
                    old = true;
                    (k == "low" ? low : k == "tilt" ? tilt : high) = v.getFloatValue();
                }
                else
                    kept.add(token);
            }
            if (! old)
                return;
            const auto s = sv3::EqInsert::oldEqAsBands(low, tilt, high);
            for (int b = 0; b < sv3::EqInsert::bandCount; ++b)
            {
                const auto& band = s.bands[static_cast<std::size_t>(b)];
                const auto n = juce::String(b + 1);
                kept.add("type" + n + "=" + (band.type == sv3::EqInsert::lowShelf ? "lowshelf" : "highshelf"));
                kept.add("freq" + n + "=" + juce::String(band.hz, 3));
                kept.add("gain" + n + "=" + juce::String(band.gainDb, 6));
                kept.add("q" + n + "=" + juce::String(band.q, 8));
            }
            tokens = kept;
        }

        /** CoolSynth 0.35.0: a route written to an older EQ's Low, Tilt or High ("dst=i2.tilt amount=-0.3") moved to the
            bands that play it: Low to band 1's Gain and High to band 4's, scaled from their +-12 dB to the bands' +-18; Tilt
            to band 2's Gain, the half that falls, with `second` the route to band 3's, the half that rises. A route to
            anything else is left as it is and `second` empty. */
        void convertOldEqRoute(juce::StringArray& tokens, juce::StringArray& second, const PresetContext& context, const PresetContext& patch)
        {
            second.clear();
            int dstAt = -1;
            for (int t = 0; t < tokens.size(); ++t)
                if (tokens[t].startsWith("dst="))
                    dstAt = t;
            if (dstAt < 0)
                return;
            const auto target = tokens[dstAt].substring(4).toLowerCase();
            const auto slotName = target.upToFirstOccurrenceOf(".", false, false);
            const auto field = target.fromFirstOccurrenceOf(".", false, false);
            const int insert = slotNumber(slotName, "i", sv3::effectDestination::insertSlots);
            const int master = insert == 0 ? slotNumber(slotName, "f", sv3::effectDestination::masterSlots) : 0;
            if ((insert == 0 && master == 0) || (field != "low" && field != "tilt" && field != "high"))
                return;
            const int type = insert != 0 ? context.insertTypes[static_cast<std::size_t>(insert - 1)] : patch.masterTypes[static_cast<std::size_t>(master - 1)];
            if (type != sv3::insertType::eq)
                return;
            const auto scaled = [](juce::StringArray toks, const juce::String& dst, float by)
            {
                for (auto& token : toks)
                    if (token.startsWith("dst="))
                        token = "dst=" + dst;
                    else if (token.startsWith("amount="))
                        token = "amount=" + juce::String(token.substring(7).getFloatValue() * by, 8);
                return toks;
            };
            // the old ranges' spans (24 dB, 12 for Tilt) over the bands' 36
            if (field == "tilt")
            {
                second = scaled(tokens, slotName + ".gain3", 6.0f / 36.0f);
                tokens = scaled(tokens, slotName + ".gain2", -6.0f / 36.0f);
            }
            else
                tokens = scaled(tokens, slotName + (field == "low" ? ".gain1" : ".gain4"), 24.0f / 36.0f);
        }

        /** A source as the bank writes it ("lfo1", "env2", "wheel") to its choice name, or empty. */
        juce::String sourceText(const juce::String& token)
        {
            static const std::map<juce::String, juce::String> aliases {
                { "none", "Off" }, { "wheel", "Mod Wheel" }, { "bend", "Pitch Bend" }, { "genv", "Global Env" },
                { "random", "Note Random" }, { "vel", "Velocity" }, { "at", "Aftertouch" }, { "pressure", "MPE Pressure" },
                { "slide", "MPE Slide" }, { "releasevel", "Release Velocity" }, { "follower", "Env Follower" }, { "follow", "Env Follower" } };
            const auto key = pv3::normaliseOptionName(token);
            if (const auto found = aliases.find(key); found != aliases.end())
                return pv3::modSourceNames()[pv3::modSourceCodes().indexOf(found->second)];
            // the bank's words are the codes before 0.31.0 ("lfo1", "glfo2", "step"); the panel's words read too
            const auto& names = pv3::modSourceNames();
            for (const auto* list : { &pv3::modSourceCodes(), &names })
                for (int i = 0; i < list->size(); ++i)
                    if (pv3::normaliseOptionName((*list)[i]) == key)
                        return names[i];
            return {};
        }

        /**
            A destination as the bank writes it to its choice name, or empty: "pitch", "vca", "pan",
            "lfo1.rate", "accent", "slide", "g2.pitch", "g1.level", "g1.pan", "g1.amount", a slot parameter by its key
            for the slot's type in this preset ("g1.pw", "p1.cutoff") or by number ("p1.p3").
        */
        juce::String destinationText(const juce::String& token, const PresetContext& context)
        {
            namespace d = sv3::modDestination;
            const auto& names = pv3::modDestinationNames();
            const auto t = token.toLowerCase();
            if (t == "off" || t == "none") return names[d::none];
            if (t == "pitch") return names[d::pitch];
            if (t == "vca") return names[d::vca];
            if (t == "pan") return names[d::pan];
            if (t == "lfo1.rate") return names[d::lfo1Rate];
            if (t == "lfo2.rate") return names[d::lfo2Rate];
            if (t == "accent") return names[d::accent]; // 0.23.0
            if (t == "slide") return names[d::slide];   // 0.23.0
            for (int e = 1; e <= d::envelopeTimes; ++e)
                if (t == "env" + juce::String(e) + ".time")
                    return names[d::envelopeTimeBase + e - 1];

            const int dot = t.indexOfChar('.');
            if (dot <= 0)
                return {};
            const auto slotName = t.substring(0, dot);
            const auto field = t.substring(dot + 1);
            const int generator = slotNumber(slotName, "g", d::generatorSlots);
            const int processor = generator == 0 ? slotNumber(slotName, "p", d::processorSlots) : 0;
            if (generator == 0 && processor == 0)
                return {};

            if (generator != 0)
            {
                const juce::StringArray fixed { "pitch", "level", "pan", "amount" };
                if (const int f = fixed.indexOf(field); f >= 0)
                    return names[d::generator(generator - 1, f)];
            }

            int index = -1;
            if (field.length() >= 2 && field.length() <= 3 && field[0] == 'p' && field.substring(1).containsOnly("0123456789"))
            {
                const int number = field.substring(1).getIntValue();
                if (number >= 1 && number <= sv3::maxSlotParameters)
                    index = number - 1;
            }
            else
            {
                const auto& descriptor = generator != 0
                    ? sv3::GeneratorSlot::typeTable().descriptor(context.generatorTypes[static_cast<std::size_t>(generator - 1)])
                    : sv3::ProcessorSlot::typeTable().descriptor(context.processorTypes[static_cast<std::size_t>(processor - 1)]);
                for (int i = 0; i < descriptor.usedParams; ++i)
                    if (pv3::normaliseOptionName(descriptor.params[static_cast<std::size_t>(i)].id) == pv3::normaliseOptionName(field))
                        index = i;
            }
            if (index < 0)
                return {};
            return names[generator != 0 ? d::generatorParameter(generator - 1, index) : d::processorParameter(processor - 1, index)];
        }
    }

    const juce::StringArray& soundKinds()
    {
        static const juce::StringArray kinds { "Bass", "Lead", "Pad", "Keys", "Pluck & Bell", "Strings", "Brass & Winds",
                                               "Drums & Hits", "Arp & Sequence", "Texture & FX" };
        return kinds;
    }

    BankParseResult parseBankFile(const juce::String& text, const juce::String& sourceFile)
    {
        BankParseResult result;
        const auto lines = juce::StringArray::fromLines(text);
        std::array<PresetContext, 2> contexts; // part A, part B

        for (int lineIndex = 0; lineIndex < lines.size(); ++lineIndex)
        {
            const auto line = lines[lineIndex].upToFirstOccurrenceOf("#", false, false).trim();
            if (line.isEmpty())
                continue;

            auto error = [&](const juce::String& message)
            {
                result.errors.add(sourceFile + ":" + juce::String(lineIndex + 1) + ": " + message);
            };

            if (line.startsWithChar('['))
            {
                if (! line.endsWithChar(']') || line.length() < 3)
                {
                    error("a preset header is [Name]");
                    continue;
                }
                BankPreset preset;
                contexts = {};
                preset.name = line.substring(1, line.length() - 1).trim();
                preset.sourceFile = sourceFile;
                result.presets.push_back(std::move(preset));
                continue;
            }

            if (result.presets.empty())
            {
                error("a setting before the first [Name]");
                continue;
            }
            auto& preset = result.presets.back();

            const int equals = line.indexOfChar('=');
            if (equals <= 0)
            {
                error("expected key = value");
                continue;
            }
            // "b.g1 = ...", "b.mix = ...": the same settings on part B. "a." may be written for part A.
            auto key = line.substring(0, equals).trim();
            auto part = pv3::Part::a;
            bool onPart = false;
            if (key.startsWithIgnoreCase("a.") || key.startsWithIgnoreCase("b."))
            {
                part = key.startsWithIgnoreCase("b.") ? pv3::Part::b : pv3::Part::a;
                key = key.substring(2);
                onPart = true;
            }
            auto& context = contexts[part == pv3::Part::a ? 0u : 1u];
            const auto value = line.substring(equals + 1).trim();
            auto tokens = juce::StringArray::fromTokens(value, " \t", "\""); // a quoted value may hold spaces
            tokens.removeEmptyStrings();

            auto add = [&](const juce::String& id, const juce::String& v) { preset.entries.push_back({ id, v }); };

            // key=value pairs into IDs; bare words go to the handler, or are an error.
            auto readPairs = [&](int firstToken, auto&& idForKey, auto&& bareWord)
            {
                for (int t = firstToken; t < tokens.size(); ++t)
                {
                    const auto& token = tokens[t];
                    const int split = token.indexOfChar('=');
                    if (split < 0)
                    {
                        if (! bareWord(token))
                            error("'" + token + "' needs a key=value form");
                        continue;
                    }
                    const auto k = token.substring(0, split);
                    const auto v = token.substring(split + 1).unquoted();
                    const auto id = idForKey(k);
                    if (id.isEmpty())
                        error("'" + key + "' has no setting '" + k + "'");
                    else if (v.isEmpty())
                        error("'" + k + "' has no value");
                    else
                        add(id, v);
                }
            };
            auto noBareWords = [](const juce::String&) { return false; };

            // Room, master, the part mode, the arp and the master effect slots belong to the patch, not to a part.
            const int masterSlot = slotNumber(key, "f", pv3::masterEffectSlots);
            if (onPart && (key == "room" || key == "family" || key == "master" || key == "parts" || masterSlot != 0))
            {
                error("'" + key + "' belongs to the patch, not to a part");
                continue;
            }

            if (fixedEffectKeys().contains(key))
            {
                error("'" + key + "' is an effect in a slot now: f1 = " + key + " ... (any effect in f1 to f6, in chain order)");
                continue;
            }

            if (key == "room")
            {
                preset.category = value;
                continue;
            }

            if (key == "family")
            {
                preset.section = value;
                continue;
            }

            if (key == "kind")
            {
                if (soundKinds().contains(value))
                    preset.kind = value;
                else
                    error("'" + value + "' is not a kind: " + soundKinds().joinIntoString(", "));
                continue;
            }

            if (key == "master")
            {
                add(ids::masterGainDb, value);
                continue;
            }

            if (key == "parts")
            {
                // "parts = stack | split | velocity [split=<velocity>] [fade=<velocities>]" (D190). Two older words read as
                // before: a (layer B starts empty, so it is left out) and layer are a stack. The old b would need layer A
                // emptied: the file says so instead.
                const auto word = tokens.isEmpty() ? juce::String() : tokens[0].toLowerCase();
                int mode = partModeWords().indexOf(word);
                if (word == "a" || word == "layer")
                    mode = 0;
                if (mode < 0)
                {
                    error(word == "b" ? "parts = b is gone: write stack and leave layer A's slots off"
                                      : "parts is stack, split or velocity");
                    continue;
                }
                add(pv3::partModeParameterId, pv3::partModeNames()[mode]);
                for (int t = 1; t < tokens.size(); ++t)
                {
                    const auto k = tokens[t].upToFirstOccurrenceOf("=", false, false);
                    const auto v = tokens[t].fromFirstOccurrenceOf("=", false, false);
                    if (k == "split" && v.isNotEmpty())
                        add(pv3::velocitySplitParameterId, v);
                    else if (k == "fade" && v.isNotEmpty())
                        add(pv3::velocityFadeParameterId, v);
                    else
                        error("'parts' has no setting '" + tokens[t] + "'");
                }
                continue;
            }

            const int generator = slotNumber(key, "g", pv3::partGeneratorSlots);
            const int processor = generator == 0 ? slotNumber(key, "p", pv3::partProcessorSlots) : 0;
            const int insert = generator == 0 && processor == 0 ? slotNumber(key, "i", pv3::partInsertSlots) : 0;
            if (generator != 0 || processor != 0 || insert != 0 || masterSlot != 0)
            {
                const pv3::SlotPath path { part,
                                           generator != 0 ? pv3::SlotKind::generator
                                                          : (processor != 0 ? pv3::SlotKind::processor
                                                                            : (insert != 0 ? pv3::SlotKind::insert : pv3::SlotKind::master)),
                                           generator != 0 ? generator : (processor != 0 ? processor : (insert != 0 ? insert : masterSlot)) };
                const auto table = generator != 0 ? sv3::GeneratorSlot::typeTable()
                                                  : (processor != 0 ? sv3::ProcessorSlot::typeTable() : sv3::insertTypeTable());
                if (tokens.isEmpty())
                {
                    error("'" + key + "' names a slot type first");
                    continue;
                }

                int typeIndex = -1;
                for (int i = 0; i < table.count; ++i)
                    if (pv3::normaliseOptionName(table.descriptor(i).name) == pv3::normaliseOptionName(tokens[0]))
                        typeIndex = i;
                if (typeIndex < 0)
                {
                    error("'" + tokens[0] + "' is not a type for " + key);
                    continue;
                }

                const auto& descriptor = table.descriptor(typeIndex);
                if (generator != 0 && typeIndex == sv3::generatorType::sample)
                {
                    // A sampled instrument's styles have names of their own ("style=tremolo"): they become the style's number.
                    const auto& catalogue = sv3::InstrumentCatalogue::instance();
                    int instrument = -1;
                    for (const auto& token : tokens)
                        if (token.startsWith("sample="))
                            instrument = catalogue.find(token.fromFirstOccurrenceOf("=", false, false).toStdString());
                    for (auto& token : tokens)
                    {
                        if (! token.startsWith("style="))
                            continue;
                        const auto written = token.fromFirstOccurrenceOf("=", false, false);
                        if (const int named = catalogue.findStyle(instrument, written.toStdString()); named >= 0)
                            token = "style=" + juce::String(named + 1);
                        else if (! written.containsOnly("1234") || written.length() != 1)
                            error("'" + written + "' is not a style of that instrument");
                    }
                }
                if (generator == 0 && processor == 0 && typeIndex == sv3::insertType::eq)
                    convertOldEqLine(tokens); // 0.35.0: an EQ written with Low, Tilt and High
                if (generator != 0)
                    context.generatorTypes[static_cast<std::size_t>(generator - 1)] = typeIndex;
                else if (processor != 0)
                    context.processorTypes[static_cast<std::size_t>(processor - 1)] = typeIndex;
                else if (insert != 0)
                    context.insertTypes[static_cast<std::size_t>(insert - 1)] = typeIndex;
                else
                    contexts[0].masterTypes[static_cast<std::size_t>(masterSlot - 1)] = typeIndex;
                add(pv3::typeParameterId(path), descriptor.name);
                readPairs(1, [&](const juce::String& k) -> juce::String
                {
                    for (int i = 0; i < descriptor.usedParams; ++i)
                        if (k == descriptor.params[static_cast<std::size_t>(i)].id)
                            return pv3::genericParameterId(path, i + 1);
                    if (generator != 0 && generatorFixedKeys().contains(k))
                        return pv3::fixedParameterId(path, k.toRawUTF8());
                    // Every slot's switch (WP10, D390): "on=off" keeps the slot's settings and switches it off; a
                    // sound that does not name it is on.
                    if (k == "on")
                        return pv3::onParameterId(path);
                    // The user's own sound, a file's path inside the User folder (decision D137).
                    if (generator != 0 && k == "file")
                        return pv3::fixedParameterId(path, "file");
                    return {};
                }, noBareWords);
                continue;
            }

            if (const int envelope = slotNumber(key, "env", pv3::partEnvelopes); envelope != 0)
            {
                readPairs(0, [&](const juce::String& k) -> juce::String
                {
                    return envelopeKeys().contains(k) ? pv3::envelopeParameterId(part, envelope, k.toRawUTF8()) : juce::String();
                }, noBareWords);
                continue;
            }

            if (key == "mod" || (key.startsWith("mod") && key.length() > 3 && key.substring(3).containsOnly("0123456789")))
            {
                const int slot = key == "mod" ? context.nextMod : key.substring(3).getIntValue();
                if (slot < 1 || slot > sv3::matrixSlotCount)
                {
                    error(key == "mod" ? juce::String("more than 24 modulation slots") : "'" + key + "' is not a slot from mod1 to mod24");
                    continue;
                }
                context.nextMod = std::max(context.nextMod, slot + 1);
                for (const auto& token : tokens)
                {
                    const int split = token.indexOfChar('=');
                    const auto k = split > 0 ? token.substring(0, split) : token;
                    const auto v = split > 0 ? token.substring(split + 1) : juce::String();
                    if (split <= 0 || v.isEmpty())
                    {
                        error("'" + token + "' needs a key=value form");
                        continue;
                    }
                    juce::String resolved;
                    if (k == "src" || k == "via")
                        resolved = sourceText(v);
                    else if (k == "dst")
                        resolved = destinationText(v, context);
                    else if (k == "amount" || k == "curve")
                        resolved = v;
                    else
                    {
                        error("'" + key + "' has no setting '" + k + "'");
                        continue;
                    }
                    if (resolved.isEmpty())
                        error("'" + v + "' is not a " + (k == "dst" ? "destination of this preset" : "modulation source"));
                    else
                        add(pv3::matrixParameterId(part, slot, k.toRawUTF8()), resolved);
                }
                continue;
            }

            // An effect route (D179): "fx = src=macro2 dst=f2.mix amount=0.3", like a matrix slot, from a part-wide source.
            if (key == "fx" || (key.startsWith("fx") && key.length() > 2 && key.substring(2).containsOnly("0123456789")))
            {
                const int slot = key == "fx" ? context.nextFx : key.substring(2).getIntValue();
                if (slot < 1 || slot > sv3::effectRouteCount)
                {
                    error(key == "fx" ? juce::String("more than 8 effect routes") : "'" + key + "' is not a route from fx1 to fx8");
                    continue;
                }
                context.nextFx = std::max(context.nextFx, slot + 1);
                juce::StringArray tiltRise; // 0.35.0: an older EQ's Tilt moves two bands, so two routes
                convertOldEqRoute(tokens, tiltRise, context, contexts[0]);
                int routeSlot = slot;
                for (int pass = 0; pass < (tiltRise.isEmpty() ? 1 : 2); ++pass)
                {
                if (pass == 1)
                {
                    routeSlot = context.nextFx;
                    if (routeSlot > sv3::effectRouteCount)
                    {
                        error("an older EQ's Tilt needs two effect routes: more than 8");
                        break;
                    }
                    context.nextFx = routeSlot + 1;
                    tokens = tiltRise;
                }
                for (const auto& token : tokens)
                {
                    const int split = token.indexOfChar('=');
                    const auto k = split > 0 ? token.substring(0, split) : token;
                    const auto v = split > 0 ? token.substring(split + 1) : juce::String();
                    if (split <= 0 || v.isEmpty())
                    {
                        error("'" + token + "' needs a key=value form");
                        continue;
                    }
                    juce::String resolved;
                    if (k == "src" || k == "via")
                    {
                        resolved = sourceText(v);
                        const int source = pv3::modSourceNames().indexOf(resolved);
                        if (resolved.isNotEmpty() && resolved != "Off" && ! sv3::isPartWideSource(static_cast<sv3::ModSource>(source)))
                        {
                            error("'" + v + "' belongs to a voice; an effect follows the part: a macro, glfo1, glfo2, genv, step, "
                                  "chaos, follower, wheel, bend, at or expression");
                            continue;
                        }
                    }
                    else if (k == "dst")
                        resolved = effectDestinationText(v, context, contexts[0]);
                    else if (k == "amount" || k == "curve")
                        resolved = v;
                    else
                    {
                        error("'" + key + "' has no setting '" + k + "'");
                        continue;
                    }
                    if (resolved.isEmpty())
                        error("'" + v + "' is not a " + (k == "dst" ? "setting an effect route can move in this preset" : "modulation source"));
                    else
                        add(pv3::effectRouteParameterId(part, routeSlot, k.toRawUTF8()), resolved);
                }
                }
                continue;
            }

            if (key == "macros" && onPart)
            {
                error("a sound has one set of macros, for both layers (D380): write 'macros', not '" + line.substring(0, 2) + "macros'");
                continue;
            }

            if (key == "genv" || key == "step" || key == "macros" || key == "chaos" || key == "follow")
            {
                for (const auto& token : tokens)
                {
                    const int split = token.indexOfChar('=');
                    const auto k = split > 0 ? token.substring(0, split) : token;
                    const auto v = split > 0 ? token.substring(split + 1) : juce::String();
                    if (split <= 0 || v.isEmpty())
                    {
                        error("'" + token + "' needs a key=value form");
                        continue;
                    }

                    if (key == "genv")
                    {
                        if (! pv3::globalEnvelopeFields().contains(k))
                        {
                            error("'genv' has no setting '" + k + "'");
                            continue;
                        }
                        const bool time = k == "delay" || k == "attack" || k == "hold" || k == "decay" || k == "release";
                        const auto timeText = time ? envelopeTimeText(v) : v;
                        if (timeText.isEmpty())
                            error("'" + v + "' is not a time");
                        else
                            add(pv3::globalEnvelopeParameterId(part, k.toRawUTF8()), timeText);
                    }
                    else if (key == "step")
                    {
                        if (k == "values" || k == "slides" || k == "accents")
                        {
                            const auto items = juce::StringArray::fromTokens(v, ",", "");
                            if (items.size() < 1 || items.size() > sv3::stepCount)
                            {
                                error("'" + k + "' takes 1 to 16 comma-separated values");
                                continue;
                            }
                            for (int i = 0; i < items.size(); ++i)
                            {
                                auto item = items[i].trim();
                                if (k != "values")
                                    item = item == "1" ? juce::String("on") : (item == "0" ? juce::String("off") : item);
                                const juce::String stem = k == "values" ? "s" : (k == "slides" ? "slide" : "accent");
                                add(pv3::stepParameterId(part, stem + juce::String(i + 1)), item);
                            }
                        }
                        else if (pv3::stepFields().contains(k) || indexedKey(k, "s", sv3::stepCount) != 0
                                 || indexedKey(k, "slide", sv3::stepCount) != 0 || indexedKey(k, "accent", sv3::stepCount) != 0)
                        {
                            add(pv3::stepParameterId(part, k), v);
                        }
                        else
                        {
                            error("'step' has no setting '" + k + "'");
                        }
                    }
                    else if (key == "macros" && k == "names")
                    {
                        // The sound's macros' names (D177, D380), one to eight: "names=Blare,Thickness,Swell,Shimmer".
                        const auto names = juce::StringArray::fromTokens(v, ",", "");
                        if (names.size() < 1 || names.size() > sv3::macroCount)
                        {
                            error("'names' takes one to eight macros' names, comma-separated, without spaces");
                            continue;
                        }
                        // "-" marks a macro the sound does not use: no name, so a knob nothing reads is free ("+ Free",
                        // SynthAudioProcessor::knobState) and one a route reads is "Macro N" (InterfaceModel::knobName).
                        for (int m = 0; m < names.size(); ++m)
                        {
                            const auto name = names[m].trim().replaceCharacter('_', ' ');
                            preset.macroNames[static_cast<std::size_t>(m)] = name == "-" ? juce::String() : name;
                        }
                    }
                    else if (key == "macros")
                    {
                        const int macro = k.startsWith("macro") && k.length() == 6 ? k.getLastCharacters(1).getIntValue() : 0;
                        if (macro < 1 || macro > sv3::macroCount)
                            error("'macros' has no setting '" + k + "'");
                        else
                            add(pv3::macroParameterId(macro), v);
                    }
                    else if (key == "follow") // 0.27.0: the layer's envelope follower, "follow input=other attack=5 release=300 gain=6"
                    {
                        if (k == "input")
                            add(pv3::followerParameterId(part, "input"), v == "other" ? juce::String("Other layer") : v == "this" ? juce::String("This layer") : v);
                        else if (k == "attack" || k == "release" || k == "gain")
                            add(pv3::followerParameterId(part, k.toRawUTF8()), v);
                        else
                            error("'follow' has no setting '" + k + "'");
                    }
                    else if (k == "rate")
                    {
                        add(pv3::chaosParameterId(part), v);
                    }
                    else
                    {
                        error("'chaos' has no setting '" + k + "'");
                    }
                }
                continue;
            }

            if (key == "lfo1" || key == "lfo2" || key == "glfo1" || key == "glfo2")
            {
                readPairs(0, [&](const juce::String& k) -> juce::String
                {
                    return pv3::lfoFields().contains(k) ? pv3::lfoParameterId(part, key, k.toRawUTF8()) : juce::String();
                }, noBareWords);
                continue;
            }

            if (key == "voice" || key == "play" || key == "chord" || key == "mix")
            {
                // "chord" is the sound's, the only one since 0.29.0: a layer has none.
                if (key == "chord" && onPart)
                {
                    error("a layer has no chord of its own; 'chord' is the sound's");
                    continue;
                }
                const auto firstNew = preset.entries.size();
                readPairs(0, [&](const juce::String& k) -> juce::String
                {
                    if (key == "voice")
                        return voiceKeys().contains(k) ? pv3::voiceParameterId(part, k.toRawUTF8()) : juce::String();
                    if (key == "chord")
                        return ! chordKeys().contains(k) ? juce::String()
                                                         : pv3::soundChordParameterId(k.startsWith("c") ? k.substring(0, 2) + "." + k.substring(2) : k);
                    if (key == "mix")
                        return pv3::mixFields().contains(k) ? pv3::mixParameterId(part, k) : juce::String();
                    return playKeys().contains(k) ? pv3::playParameterId(part, k.toRawUTF8()) : juce::String();
                }, noBareWords);
                // 0.31.0: a chord type turns the Chord switch on; "type=off" (the knob's choice before) turns it off
                if (key == "chord")
                    for (auto i = firstNew; i < preset.entries.size(); ++i)
                        if (preset.entries[i].parameterId == pv3::soundChordParameterId("type"))
                        {
                            const bool off = preset.entries[i].text.equalsIgnoreCase("off");
                            if (off)
                                preset.entries[i].parameterId = pv3::soundChordParameterId("on");
                            else
                                add(pv3::soundChordParameterId("on"), "on");
                            break;
                        }
                continue;
            }

            if (const auto section = globalSections().find(key); section != globalSections().end())
            {
                // "arp" is the sound's (D380), the only arp since 0.29.0; which layers it plays is its "layers=a", "b"
                // or "a+b" (0.31.0; a layer's "a.arp" and "b.arp" before).
                if (onPart)
                {
                    error("a layer has no arp switch of its own; the sound's arp names its layers: arp = on layers=a");
                    continue;
                }
                readPairs(0, [&](const juce::String& k) -> juce::String
                {
                    const auto found = section->second.keys.find(k);
                    return found == section->second.keys.end() ? juce::String() : juce::String(found->second);
                }, [&](const juce::String& word)
                {
                    if (section->second.enabledId == nullptr || (word != "on" && word != "off"))
                        return false;
                    add(section->second.enabledId, word);
                    return true;
                });
                continue;
            }

            error("unknown setting '" + key + "'");
        }

        return result;
    }
}
