#include "SlotParameters.h"
#include "parameters/TextToValue.h"
#include "synth/v3/FolderPlay.h"

#include <cmath>

namespace coolsynth::parameters::v3
{
    namespace
    {
        using coolsynth::synth::v3::ParameterDescriptor;
        using coolsynth::synth::v3::Unit;

        const char* kindPrefix(SlotKind kind) noexcept
        {
            switch (kind)
            {
                case SlotKind::generator: return "g";
                case SlotKind::processor: return "p";
                case SlotKind::insert:    return "i";
                case SlotKind::master:    return "f";
            }
            return "x";
        }

        juce::ParameterID makeId(const juce::String& id)
        {
            return { id, parameterVersionHint };
        }

        juce::String formatGeneric(float value)
        {
            const float magnitude = std::abs(value);
            if (magnitude >= 100.0f)
                return juce::String(static_cast<int>(std::round(value)));
            if (magnitude >= 10.0f)
                return juce::String(value, 1);
            return juce::String(value, 2);
        }
    }

    juce::String panText(float pan)
    {
        const float shown = std::round(pan * 100.0f) / 100.0f;
        return juce::String(shown == 0.0f ? 0.0f : shown, 2);
    }

    juce::String centsText(float cents)
    {
        const float shown = std::round(cents * 10.0f) / 10.0f;
        return juce::String(shown == 0.0f ? 0.0f : shown, 1) + " ct";
    }

    juce::String slotPrefix(const SlotPath& path)
    {
        const juce::String slot = juce::String(kindPrefix(path.kind)) + juce::String(path.index);
        if (path.kind == SlotKind::master)
            return slot;
        return juce::String(path.part == Part::a ? "pA." : "pB.") + slot;
    }

    juce::String typeParameterId(const SlotPath& path)
    {
        return slotPrefix(path) + ".type";
    }

    juce::String genericParameterId(const SlotPath& path, int oneBased)
    {
        jassert(oneBased >= 1 && oneBased <= genericCountOf(path.kind));
        return slotPrefix(path) + ".p" + juce::String(oneBased);
    }

    juce::String fixedParameterId(const SlotPath& path, const char* suffix)
    {
        return slotPrefix(path) + "." + suffix;
    }

    juce::String hostPlaceOf(const juce::String& parameterId)
    {
        const auto first = parameterId.upToFirstOccurrenceOf(".", false, false);
        const auto isSlot = [](const juce::String& s)
        {
            return s.length() >= 2 && juce::String("gpif").containsChar(s[0]) && s.substring(1).containsOnly("0123456789");
        };
        // the panel's words for a slot's place, by its number, never its type (0.30.0): "g2" is "Source 2"
        const auto words = [](const juce::String& s)
        {
            const auto kind = s[0] == 'g' ? "Source " : s[0] == 'p' ? "Filter " : s[0] == 'i' ? "Effect " : "Master Effect ";
            return juce::String(kind) + s.substring(1);
        };
        // a master effect, "f1.p3": "Master Effect 1"
        if (first.length() >= 2 && first[0] == 'f' && isSlot(first) && parameterId.containsChar('.'))
            return words(first);
        if (first != "pA" && first != "pB")
            return {};
        const juce::String layer = first == "pA" ? "A" : "B";
        const auto second = parameterId.fromFirstOccurrenceOf(".", false, false).upToFirstOccurrenceOf(".", false, false);
        return isSlot(second) && second[0] != 'f' ? layer + " " + words(second) : layer;
    }

    juce::String hostSettingOf(const juce::String& parameterId, const juce::String& setting)
    {
        // a setting whose panel name leans on its card says its owner in a host's list (0.43.0): "Step Seq 3", not
        // "A Step 3"; "Filter Env Amount", not "A Env Amount"; the sound's chord "Chord Type", "Chord Custom 1 Note 2"
        const auto field = parameterId.fromFirstOccurrenceOf(".", false, false);
        if (field.startsWith("step.") && setting.startsWith("Step ") && ! setting.startsWith("Step Seq"))
            return "Step Seq " + setting.substring(5);
        if (field == "voice.env2ToP1" && setting.startsWith("Env "))
            return "Filter " + setting;
        if (parameterId == "chord.type" && setting == "Chord")
            return "Chord Type";
        if (parameterId.startsWith("chord.") && setting.startsWith("Custom "))
            return "Chord " + setting;
        return setting;
    }

    juce::String hostNameOf(const juce::String& parameterId, const juce::String& settingName, int maximumStringLength)
    {
        const auto setting = hostSettingOf(parameterId, settingName);
        const auto place = hostPlaceOf(parameterId);
        if (place.isEmpty() || setting.startsWith(place + " "))
            return setting.substring(0, maximumStringLength);
        // the whole name where it fits; where a host's line is shorter, the setting alone rather than a name cut in a
        // word ("A Filter 2 C"): the host shows the place beside it, by its group (0.30.0)
        const auto whole = place + " " + setting;
        if (whole.length() <= maximumStringLength)
            return whole;
        return setting.substring(0, maximumStringLength).trimEnd(); // "Amp Env", not "Amp Env " (0.34.0)
    }

    juce::String switchHostNameOf(const juce::String& parameterId, const juce::String& switchName, int maximumStringLength)
    {
        const auto name = hostSettingOf(parameterId, switchName);
        const auto place = hostPlaceOf(parameterId);
        const bool carriesPlace = place.isNotEmpty() && name.startsWith(place + " ");
        const auto whole = place.isEmpty() || carriesPlace ? name : place + " " + name;
        if (whole.length() <= maximumStringLength)
            return whole;
        const auto setting = carriesPlace ? name.substring(place.length() + 1) : name;
        juce::StringArray tries;
        juce::String owner; // the shortest name with its owner, for whole words from the left where nothing fits
        if (place.isNotEmpty() && place != "A" && place != "B")
        {
            // the owner kept: the place without its layer, then in the usual short words (0.31.0)
            const bool layered = place.startsWith("A ") || place.startsWith("B ");
            const auto bare = layered ? place.substring(2) : place;
            const auto brief = bare.replace("Master Effect", "MFX").replace("Source", "Src").replace("Filter", "Flt").replace("Effect", "FX");
            tries.add(bare + " " + setting);
            if (layered)
                tries.add(place.substring(0, 2) + brief + " " + setting);
            tries.add(brief + " " + setting);
            owner = brief + " " + setting;
        }
        tries.add(setting);
        // 0.33.0: the arp's step switches, "Arp Step 12 On": "Step 12 On", then "S12 On" (VST3's 8), never without On
        if (parameterId.startsWith("arpStepOn"))
        {
            const auto number = parameterId.fromFirstOccurrenceOf("arpStepOn", false, false);
            tries.add("Step " + number + " On");
            tries.add("S" + number + " On");
        }
        for (const auto& t : tries)
            if (t.length() <= maximumStringLength)
                return t;
        // whole words from the left that fit ("Src 2" for "Src 2 Normalize"); a word cut only where not one fits
        juce::String out;
        for (const auto& word : juce::StringArray::fromTokens(owner.isNotEmpty() ? owner : setting, " ", ""))
        {
            const auto next = out.isEmpty() ? word : out + " " + word;
            if (next.length() > maximumStringLength)
                break;
            out = next;
        }
        return out.isNotEmpty() ? out : setting.substring(0, maximumStringLength);
    }

    juce::String settingNameOf(const juce::AudioProcessorParameter& parameter)
    {
        if (const auto* placed = dynamic_cast<const PlacedName*>(&parameter))
            return placed->settingName();
        return parameter.getName(1024);
    }

    juce::String normaliseOptionName(const juce::String& name)
    {
        return name.toLowerCase().removeCharacters(" -_/");
    }

    juce::String formatDescriptorValue(const ParameterDescriptor& descriptor, float units)
    {
        if (descriptor.options != nullptr)
        {
            const auto names = juce::StringArray::fromTokens(descriptor.options, "|", "");
            const float position = juce::jlimit(0.0f, static_cast<float>(names.size() - 1), units);
            const int lower = static_cast<int>(std::floor(position));
            const float fraction = position - static_cast<float>(lower);
            if (fraction < 0.005f)
                return names[lower];
            if (fraction > 0.995f)
                return names[lower + 1];
            return names[lower] + " > " + names[lower + 1] + " " + juce::String(juce::roundToInt(fraction * 100.0f)) + " %";
        }

        // A value a player reads as a time: a reverb's Size as the length of its tail (D373).
        if (descriptor.seconds != nullptr)
        {
            const double seconds = descriptor.seconds(units);
            return (seconds < 0.995 ? juce::String(seconds, 2) : seconds < 9.95 ? juce::String(seconds, 1) : juce::String(juce::roundToInt(seconds)))
                   + " s";
        }

        switch (descriptor.unit)
        {
            case Unit::hertz:
                if (units >= 1000.0f)
                    return juce::String(units / 1000.0f, units >= 9995.0f ? 1 : 2) + " kHz"; // "20.0 kHz" from 10 kHz (TODO 62)
                return juce::String(units, units < 100.0f ? 2 : 1) + " Hz";
            case Unit::milliseconds:
                if (units >= 1000.0f)
                    return juce::String(units / 1000.0f, 2) + " s";
                return juce::String(static_cast<int>(std::round(units))) + " ms";
            case Unit::decibels:
                return juce::String(units, 1) + " dB";
            case Unit::semitones:
                return juce::String(units, 1) + " st";
            case Unit::cents:
                return juce::String(static_cast<int>(std::round(units))) + " ct";
            case Unit::percent:
                return juce::String(static_cast<int>(std::round(units * 100.0f))) + " %";
            case Unit::choice:
                return juce::String(static_cast<int>(std::round(units)));
            case Unit::degrees:
                return juce::String(static_cast<int>(std::round(units))) + juce::String(juce::CharPointer_UTF8("\xc2\xb0"));
            case Unit::generic:
                break;
        }
        return formatGeneric(units);
    }

    bool blendsBetweenNames(const ParameterDescriptor& descriptor) noexcept
    {
        return descriptor.options != nullptr && descriptor.unit != Unit::choice;
    }

    bool blendsBetweenNames(const juce::RangedAudioParameter& parameter)
    {
        auto* generic = dynamic_cast<const GenericSlotParameter*>(&parameter);
        if (generic == nullptr)
            return false;
        // the ID ends in ".p<n>": the n-th value of the slot's current type
        const int n = parameter.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
        const auto& d = generic->currentDescriptor();
        return n >= 1 && n <= d.usedParams && blendsBetweenNames(d.params[static_cast<std::size_t>(n - 1)]);
    }

    bool parseDescriptorValue(const ParameterDescriptor& descriptor, const juce::String& text, float& units)
    {
        const juce::String trimmed = text.trim();
        if (descriptor.options != nullptr)
        {
            const auto names = juce::StringArray::fromTokens(descriptor.options, "|", "");
            const auto wanted = normaliseOptionName(trimmed);
            for (int i = 0; i < names.size(); ++i)
            {
                if (normaliseOptionName(names[i]) == wanted)
                {
                    units = static_cast<float>(i);
                    return true;
                }
            }
            // a place between two names, as formatDescriptorValue writes it: "1/16. > 1/8T 25 %"
            if (trimmed.contains(" > ") && trimmed.endsWithChar('%'))
            {
                const auto from = normaliseOptionName(trimmed.upToFirstOccurrenceOf(" > ", false, false));
                const auto rest = trimmed.fromFirstOccurrenceOf(" > ", false, false).dropLastCharacters(1).trim();
                const auto to = normaliseOptionName(rest.upToLastOccurrenceOf(" ", false, false));
                const auto percent = rest.fromLastOccurrenceOf(" ", false, false);
                for (int i = 0; i + 1 < names.size(); ++i)
                    if (normaliseOptionName(names[i]) == from && normaliseOptionName(names[i + 1]) == to
                        && percent.containsOnly("0123456789."))
                    {
                        units = static_cast<float>(i) + juce::jlimit(0.0f, 1.0f, percent.getFloatValue() / 100.0f);
                        return true;
                    }
            }
        }
        int end = 0;
        while (end < trimmed.length())
        {
            const auto c = trimmed[end];
            const bool numeric = juce::CharacterFunctions::isDigit(c) || c == '.' || c == '-' || c == '+' || c == ',';
            if (! numeric)
                break;
            ++end;
        }
        if (end == 0)
            return false;

        float value = trimmed.substring(0, end).replaceCharacter(',', '.').getFloatValue();
        const juce::String suffix = trimmed.substring(end).trim().toLowerCase();

        // A time typed for a value shown as one (D373): "2.5 s" or "800 ms" is the tail's length, and the value is the
        // one that gives it (the time rises with the value). A bare "0.4", as the bank files write it, and "40 %" are
        // still the value itself.
        if (descriptor.seconds != nullptr && (suffix.startsWith("s") || suffix.startsWith("ms")))
        {
            const double wanted = suffix.startsWith("ms") ? value / 1000.0 : value;
            float low = descriptor.min, high = descriptor.max;
            for (int step = 0; step < 24; ++step)
            {
                const float middle = 0.5f * (low + high);
                (descriptor.seconds(middle) < wanted ? low : high) = middle;
            }
            units = 0.5f * (low + high);
            return true;
        }

        if (descriptor.unit == Unit::hertz && suffix.startsWith("k"))
            value *= 1000.0f;
        else if (descriptor.unit == Unit::milliseconds && suffix.startsWith("s"))
            value *= 1000.0f;
        else if (descriptor.unit == Unit::percent && suffix.startsWith("%"))
            value /= 100.0f; // "25 %" is a quarter; a bare "0.25" already is the fraction

        units = value;
        return true;
    }

    GenericSlotParameter::GenericSlotParameter(const juce::ParameterID& parameterId,
                                               int zeroBasedIndex,
                                               coolsynth::synth::v3::SlotTypeTable typeTable,
                                               const juce::AudioParameterChoice& typeParameter,
                                               int defaultType)
        : juce::AudioParameterFloat(parameterId,
                                    "P" + juce::String(zeroBasedIndex + 1),
                                    juce::NormalisableRange<float>(0.0f, 1.0f),
                                    [&]
                                    {
                                        const auto& d = typeTable.descriptor(juce::jlimit(0, typeTable.count - 1, defaultType));
                                        if (zeroBasedIndex >= d.usedParams)
                                            return 0.0f;
                                        const auto& p = d.params[static_cast<std::size_t>(zeroBasedIndex)];
                                        return coolsynth::synth::v3::unitsToNormalised(p, p.def);
                                    }())
        , index(zeroBasedIndex)
        , table(typeTable)
        , typeChoice(typeParameter)
    {
    }

    bool offersType(const juce::AudioParameterChoice& typeParameter, int type)
    {
        // a layer's source slot: "pA.g1.type"
        const auto id = typeParameter.getParameterID();
        return ! (id.matchesWildcard("p?.g?.type", true) && isRetiredSourceType(type)) && ! isSpareChoice(typeParameter, type);
    }

    bool offersChoice(const juce::RangedAudioParameter& parameter, int choice)
    {
        return ! (parameter.getParameterID().matchesWildcard("p?.play.mode", true) && choice == 4) // Kit
            && ! isSpareChoice(parameter, choice);
    }

    const coolsynth::synth::v3::ModuleDescriptor& GenericSlotParameter::currentDescriptor() const noexcept
    {
        const int typeIndex = juce::jlimit(0, table.count - 1, typeChoice.getIndex());
        return table.descriptor(typeIndex);
    }

    bool GenericSlotParameter::isUsedByCurrentType() const noexcept
    {
        return index < currentDescriptor().usedParams;
    }

    bool GenericSlotParameter::takesHostOffset() const noexcept
    {
        const auto& descriptor = currentDescriptor();
        if (index >= descriptor.usedParams)
            return false;
        const auto& p = descriptor.params[static_cast<std::size_t>(index)];
        return p.modulatable && p.unit != coolsynth::synth::v3::Unit::choice && p.options == nullptr;
    }

    bool GenericSlotParameter::tryNormalisedForText(const juce::String& text, float& normalised) const
    {
        if (! isUsedByCurrentType())
            return false;
        const auto& d = currentDescriptor().params[static_cast<std::size_t>(index)];
        float units = 0.0f;
        if (! parseDescriptorValue(d, text, units))
            return false;
        const float tolerance = 1.0e-4f * std::abs(d.max - d.min);
        if (units < d.min - tolerance || units > d.max + tolerance)
            return false;
        normalised = coolsynth::synth::v3::unitsToNormalised(d, units);
        return true;
    }

    float GenericSlotParameter::currentTypeDefault() const noexcept
    {
        if (! isUsedByCurrentType())
            return 0.0f;
        const auto& d = currentDescriptor().params[static_cast<std::size_t>(index)];
        return coolsynth::synth::v3::unitsToNormalised(d, d.def);
    }

    float GenericSlotParameter::getDefaultValue() const
    {
        // the current type's start (WP15 E1): a reset by the panel or a host puts a Ladder's Cutoff at Ladder's start,
        // not at the bottom of the range (the start of the type the slot had when the plugin was made)
        return currentTypeDefault();
    }

    juce::String GenericSlotParameter::nameForType(int typeIndex) const
    {
        if (typeIndex < 0 || typeIndex >= table.count)
            return {};
        const auto& d = table.descriptor(typeIndex);
        return index < d.usedParams ? juce::String(d.params[static_cast<std::size_t>(index)].name) : juce::String();
    }

    juce::String GenericSlotParameter::settingName() const
    {
        if (! isUsedByCurrentType())
            return "Unused " + juce::String(index + 1); // "Unused 7", no bare slot code (0.30.0)
        return juce::String(currentDescriptor().params[static_cast<std::size_t>(index)].name);
    }

    juce::String GenericSlotParameter::getName(int maximumStringLength) const
    {
        // K16: "A Filter 2 Cutoff"; an unused one "A Filter 3 (unused 7)", its short name "Unused 7"
        if (! isUsedByCurrentType())
            if (const auto whole = hostPlaceOf(paramID) + " (unused " + juce::String(index + 1) + ")"; whole.length() <= maximumStringLength)
                return whole;
        // the Ladder's "G3 To Cutoff" in the panel's word (MainKnobs): "A Filter 1 Source 3 To Cutoff"; the type keeps its own
        auto setting = settingName();
        if (setting == "G3 To Cutoff")
            setting = "Source 3 To Cutoff";
        // a type's setting named as one of the slot's own (Noise's "Type"; FM2's is "Ratio Fine" since 0.34.0) takes the type's name too, so no
        // two names in a place are alike: "A Source 1 Noise Type" beside "A Source 1 Type"
        static const juce::StringArray generatorsOwn { "Type", "Level", "Pan", "Octave", "Semitone", "Fine", "Key Track", "Combine",
                                                       "Combine Amount", "On", "Normalize", "Tune", "Files" };
        static const juce::StringArray othersOwn { "Type", "On" };
        const bool generator = paramID.fromFirstOccurrenceOf(".", false, false).startsWithChar('g');
        if ((generator ? generatorsOwn : othersOwn).contains(setting))
            if (const auto whole = hostPlaceOf(paramID) + " " + currentDescriptor().name + " " + setting; whole.length() <= maximumStringLength)
                return whole;
        return hostNameOf(paramID, setting, maximumStringLength);
    }

    juce::String GenericSlotParameter::getText(float normalisedValue, int maximumStringLength) const
    {
        if (! isUsedByCurrentType())
            return "-";
        const auto& d = currentDescriptor().params[static_cast<std::size_t>(index)];
        return formatDescriptorValue(d, coolsynth::synth::v3::descriptorToUnits(d, normalisedValue)).substring(0, maximumStringLength);
    }

    float GenericSlotParameter::getValueForText(const juce::String& text) const
    {
        if (! isUsedByCurrentType())
            return juce::jlimit(0.0f, 1.0f, text.getFloatValue());
        const auto& d = currentDescriptor().params[static_cast<std::size_t>(index)];
        float units = 0.0f;
        const float parsed = parseDescriptorValue(d, text, units) ? coolsynth::synth::v3::unitsToNormalised(d, units) : get();
        // read back as this type shows it, morphs ("Sine > Triangle 30 %") and units included (D228)
        return coolsynth::parameters::valueForText(text, [this](float v) { return getText(v, 1024); }, parsed);
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeSlotGroup(const SlotPath& path,
                                                                      coolsynth::synth::v3::SlotTypeTable typeTable,
                                                                      const juce::String& groupName,
                                                                      int defaultType)
    {
        jassert(typeTable.count > 0 && typeTable.descriptor != nullptr);

        juce::StringArray typeNames;
        for (int i = 0; i < typeTable.count; ++i)
            typeNames.add(typeTable.descriptor(i).name);
        // a source type that left (D590, D593) by its old name, not a sixth "Off" on a host's Type lane (0.43.0)
        if (path.kind == SlotKind::generator)
            for (const auto& [type, name] : { std::pair { 11, "Kick (removed)" }, { 12, "TB-303 (removed)" }, { 13, "808 Drums (removed)" },
                                              { 14, "808 Metal (removed)" }, { 15, "808 Snare & Clap (removed)" } })
                if (type < typeNames.size())
                    typeNames.set(type, name);

        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(slotPrefix(path), groupName, "|");

        const int initialType = juce::jlimit(0, typeTable.count - 1, defaultType);
        // the host's list to its 1.0 length, spares after the types; a spare plays as Off (SparedChoice.h)
        const int total = path.kind == SlotKind::generator ? listTotals::sourceType
                        : path.kind == SlotKind::processor ? listTotals::processorType : listTotals::effectType;
        auto typeParameter = std::make_unique<Placed<SparedChoice>>(makeId(typeParameterId(path)), "Type", typeNames, total, initialType, 0);
        const auto& typeRef = *typeParameter;
        group->addChild(std::move(typeParameter));

        for (int i = 0; i < genericCountOf(path.kind); ++i) // an effect's P13 to P17 after P12 (0.35.0)
            group->addChild(std::make_unique<GenericSlotParameter>(makeId(genericParameterId(path, i + 1)), i, typeTable, typeRef, initialType));

        if (path.kind == SlotKind::generator)
        {
            // Shown as a percent, for the Mixer page (D373); it showed "0.8000000".
            group->addChild(std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(
                makeId(fixedParameterId(path, "level")), "Level", juce::NormalisableRange<float>(0.0f, 1.0f), 0.8f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
                {
                    return juce::String(juce::roundToInt(v * 100.0f)) + " %";
                })));
            // Pan with two decimals, as the window drawing's Amp card ("0.00"); it showed "0.0000000" (WP06). Typed
            // values read back through FloatParameter.
            group->addChild(std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(
                makeId(fixedParameterId(path, "pan")), "Pan", juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return panText(v); })));
            group->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(
                makeId(fixedParameterId(path, "oct")), "Octave", octaveMin, octaveMax, 0));
            group->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(
                makeId(fixedParameterId(path, "semi")), "Semitone", semitoneMin, semitoneMax, 0));
            // Fine in cents, with one decimal: a fine drag (800 pixels for the 100 cents) moves it 0.125 ct a pixel,
            // which a whole number would not show; the layer's Fine reads the same way. D431: tenths, "8.4 ct", over
            // the drawing's whole cents
            group->addChild(std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(
                makeId(fixedParameterId(path, "fine")), "Fine", juce::NormalisableRange<float>(fineCentsMin, fineCentsMax), 0.0f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return centsText(v); })));
            group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(
                makeId(fixedParameterId(path, "key")), "Key Track", true));
            group->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(
                makeId(fixedParameterId(path, "combine")), "Combine", combineModeNames, 0));
            // How deep the link with the slot before reaches (sync, ring, FM, AM or live), 0 to 1: a percent, whole, as the
            // Level reads (WP06; it showed "0.5000000"). "Amount", "50 %" on a card (WP06's pick, D379)
            group->addChild(std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(
                makeId(fixedParameterId(path, "amount")), "Combine Amount", juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
                {
                    return juce::String(juce::roundToInt(v * 100.0f)) + " %";
                })));
        }

        return group;
    }

    juce::String onParameterId(const SlotPath& path)
    {
        return fixedParameterId(path, "on");
    }

    std::unique_ptr<juce::AudioParameterBool> makeSlotSwitch(const SlotPath& path)
    {
        // "A Source 1 On", "Master Effect 3 On": the name carries its own place (D391), in the panel's words (0.30.0)
        return std::make_unique<SwitchParameter>(makeId(onParameterId(path)), hostPlaceOf(onParameterId(path)) + " On", true);
    }

    juce::String normalizeParameterId(const SlotPath& path)
    {
        return fixedParameterId(path, "norm");
    }

    std::unique_ptr<juce::AudioParameterBool> makeSlotNormalize(const SlotPath& path)
    {
        // "A Source 1 Normalize", as "A Source 1 On" (D391); on by default (D235: a player's file levelled)
        return std::make_unique<SwitchParameter>(makeId(normalizeParameterId(path)), hostPlaceOf(normalizeParameterId(path)) + " Normalize", true);
    }

    juce::String tuneParameterId(const SlotPath& path)
    {
        return fixedParameterId(path, "tune");
    }

    std::unique_ptr<juce::AudioParameterChoice> makeSlotTune(const SlotPath& path)
    {
        // "A Source 1 Tune", as "A Source 1 Normalize"; Off by default: a sound saved before plays from the file's own root
        return std::make_unique<juce::AudioParameterChoice>(makeId(tuneParameterId(path)), hostPlaceOf(tuneParameterId(path)) + " Tune",
                                                            juce::StringArray { "Off", "Auto" }, 0);
    }

    juce::String filesParameterId(const SlotPath& path)
    {
        return fixedParameterId(path, "files");
    }

    std::unique_ptr<juce::AudioParameterChoice> makeSlotFiles(const SlotPath& path)
    {
        // "A Source 1 Files"; Kit by default: a folder saved before plays one file a key, as it did
        return std::make_unique<juce::AudioParameterChoice>(makeId(filesParameterId(path)), hostPlaceOf(filesParameterId(path)) + " Files",
                                                            juce::StringArray::fromTokens(coolsynth::synth::v3::folderMode::names, "|", ""), 0);
    }

    juce::String endParameterId(const SlotPath& path)
    {
        return fixedParameterId(path, "end");
    }

    std::unique_ptr<juce::AudioParameterFloat> makeSlotEnd(const SlotPath& path)
    {
        // "A Source 1 End" in a host (its place from the ID, K16), "End" on the card; 100 % by default, as Start's text
        return std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(
            makeId(endParameterId(path)), "End", juce::NormalisableRange<float>(0.0f, 1.0f), 1.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                return juce::String(static_cast<int>(std::round(v * 100.0f))) + " %";
            }));
    }

    int parameterCountForKind(SlotKind kind) noexcept
    {
        const int common = 1 + genericCountOf(kind);
        return kind == SlotKind::generator ? common + 8 : common;
    }

    SlotParameterPointers bindSlotPointers(juce::AudioProcessorValueTreeState& state, const SlotPath& path)
    {
        return bindSlotPointers(TreeValues(state), path);
    }

    SlotParameterPointers bindSlotPointers(const RawValues& state, const SlotPath& path)
    {
        SlotParameterPointers pointers;
        pointers.type = state.getRawParameterValue(typeParameterId(path));
        pointers.on = state.getRawParameterValue(onParameterId(path));
        for (int i = 0; i < genericCountOf(path.kind); ++i)
            pointers.p[static_cast<std::size_t>(i)] = state.getRawParameterValue(genericParameterId(path, i + 1));

        if (path.kind == SlotKind::generator)
        {
            pointers.level = state.getRawParameterValue(fixedParameterId(path, "level"));
            pointers.pan = state.getRawParameterValue(fixedParameterId(path, "pan"));
            pointers.octave = state.getRawParameterValue(fixedParameterId(path, "oct"));
            pointers.semitone = state.getRawParameterValue(fixedParameterId(path, "semi"));
            pointers.fineCents = state.getRawParameterValue(fixedParameterId(path, "fine"));
            pointers.keyTrack = state.getRawParameterValue(fixedParameterId(path, "key"));
            pointers.combine = state.getRawParameterValue(fixedParameterId(path, "combine"));
            pointers.amount = state.getRawParameterValue(fixedParameterId(path, "amount"));
            pointers.normalize = state.getRawParameterValue(normalizeParameterId(path));
            pointers.tune = state.getRawParameterValue(tuneParameterId(path));
            pointers.files = state.getRawParameterValue(filesParameterId(path));
            pointers.end = state.getRawParameterValue(endParameterId(path));
        }
        return pointers;
    }

    SlotTargets readSlotTargets(const SlotParameterPointers& pointers) noexcept
    {
        SlotTargets targets;
        if (pointers.type != nullptr)
            targets.typeIndex = static_cast<int>(std::lround(pointers.type->load()));
        for (std::size_t i = 0; i < pointers.p.size(); ++i)
            targets.p[i] = pointers.p[i] != nullptr ? pointers.p[i]->load() : 0.0f;

        if (pointers.level != nullptr)
            targets.level = pointers.level->load();
        if (pointers.pan != nullptr)
            targets.pan = pointers.pan->load();

        float semitones = 0.0f;
        if (pointers.octave != nullptr)
            semitones += 12.0f * pointers.octave->load();
        if (pointers.semitone != nullptr)
            semitones += pointers.semitone->load();
        if (pointers.fineCents != nullptr)
            semitones += pointers.fineCents->load() / 100.0f;
        targets.pitchSemitones = semitones;

        if (pointers.keyTrack != nullptr)
            targets.keyTrack = pointers.keyTrack->load() >= 0.5f;
        if (pointers.combine != nullptr)
            targets.combine = static_cast<CombineMode>(juce::jlimit(0, combineModeNames.size() - 1,
                                                                   static_cast<int>(std::lround(pointers.combine->load()))));
        if (pointers.amount != nullptr)
            targets.amount = pointers.amount->load();
        if (pointers.on != nullptr)
            targets.on = pointers.on->load() >= 0.5f;
        return targets;
    }

    void applySlotTargets(const SlotTargets& targets, coolsynth::synth::v3::SlotBase& base) noexcept
    {
        for (int i = 0; i < genericParameterCount; ++i)
            base.setTarget(i, targets.p[static_cast<std::size_t>(i)]);
        base.setLevelTarget(targets.level);
        base.setPanTarget(targets.pan);
        base.setPitchTarget(targets.pitchSemitones);
        base.setAmountTarget(targets.amount);
    }
}
