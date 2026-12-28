#include "FactoryPresets.h"

#include "parameters/ParameterIDs.h"

#include <algorithm>
#include <optional>
#include <utility>

#include <FactoryBankData.h>

#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"

namespace coolsynth::presets
{
    namespace
    {
        // 0.9.0's factory list, "Room/Name" (K17)
        const char* const order090[] = {
#include "ProgramOrder090.inc"
        };
        // 0.9.0's sounds that left the bank (D590, 0.21.0: the drum kits, on the 808 kit sources that left; D607, 0.26.0:
        // Succession 808, the owner's choice): each keeps its place as a stand-in (K17; TODO's rule: a sound that has to
        // go keeps its place with a stand-in), so no other sound's program number moves. What a host's choice of it says.
        struct Retired
        {
            const char* key;
            const char* why;
        };
        const Retired retired090[] = {
            { "Workshop/Basic Kit", " left CoolSynth in 0.21.0 with the drum-kit sources it played; drums are in CoolSynth 808." },
            { "Studio 1982/808 Kit", " left CoolSynth in 0.21.0 with the drum-kit sources it played; drums are in CoolSynth 808." },
            { "Engine Room/Succession 808", " left CoolSynth in 0.26.0; 808 Boom is the 808 bass in Engine Room." },
        };
        // 0.25.0: the sounds added since 0.9.0, "Room/Name", in the places 0.24.0 gave them (programs 209 to 221, as
        // tests/data/host-parameters-0.9.5.txt pins them). Fixed like 0.9.0's list: a sound added later to a room file
        // that sorts before 13-museum.csbank still goes after these and moves none of their numbers. Never reorder or
        // shorten it; a release that adds sounds may add their keys at its end.
        const char* const orderSince090[] = {
            "Museum/Odyssey Chameleon Bass",
            "Museum/Odyssey Sync Lead",
            "Museum/2600 Sample & Hold",
            "Museum/ARP String Ensemble",
            "Museum/2600 Ring Bell",
            "Museum/2600 Three-VCO Lead",
            "Museum/OB-Xa Jump",
            "Museum/OB-X Stabs",
            "Museum/SEM Notch Pad",
            "Museum/SEM Bass",
            "Museum/OB-Xa Unison Lead",
            "Museum/OB-8 Pad",
            "Museum/Alpha Juno Hoover",
        };

        struct Bank
        {
            std::vector<FactoryPreset> presets;
            juce::StringArray errors;
        };

        const Bank& bank()
        {
            static const Bank instance = []
            {
                Bank result;
                std::vector<std::pair<juce::String, int>> files;
                for (int i = 0; i < FactoryBankData::namedResourceListSize; ++i)
                    files.emplace_back(FactoryBankData::originalFilenames[i], i);
                std::sort(files.begin(), files.end());

                for (const auto& [fileName, index] : files)
                {
                    int size = 0;
                    const char* data = FactoryBankData::getNamedResource(FactoryBankData::namedResourceList[index], size);
                    auto parsed = parseBankFile(juce::String::fromUTF8(data, size), fileName);
                    result.errors.addArray(parsed.errors);
                    for (auto& preset : parsed.presets)
                        result.presets.push_back(std::move(preset));
                }

                if (result.presets.empty())
                    result.presets.push_back({ "Init", "Workshop", {}, {} });

                // The host's program numbers are places in this list (K17): 0.9.0's sounds keep their places, in its
                // order, and a sound added since goes after them, so a project's program number names the same sound.
                std::vector<FactoryPreset> ordered;
                std::vector<bool> taken(result.presets.size(), false);
                ordered.reserve(result.presets.size());
                const auto place = [&](const juce::String& room, const juce::String& name)
                {
                    for (std::size_t i = 0; i < result.presets.size(); ++i)
                        if (! taken[i] && result.presets[i].category == room && result.presets[i].name == name)
                        {
                            taken[i] = true;
                            ordered.push_back(std::move(result.presets[i]));
                            break;
                        }
                };
                for (const char* key : order090)
                {
                    const auto k = juce::String::fromUTF8(key);
                    const auto room = k.upToFirstOccurrenceOf("/", false, false), name = k.fromFirstOccurrenceOf("/", false, false);
                    if (const auto* r = std::find_if(std::begin(retired090), std::end(retired090), [&](const Retired& x) { return k == x.key; });
                        r != std::end(retired090))
                    {
                        FactoryPreset standIn;
                        standIn.name = name;
                        standIn.category = room;
                        standIn.kind = "Drums & Hits"; // as they were
                        standIn.retired = true;
                        standIn.retiredNotice = name + r->why;
                        ordered.push_back(std::move(standIn));
                        continue;
                    }
                    place(room, name);
                }
                // then the sounds added since, in their fixed places (0.25.0), then any newer, in bank file order
                for (const char* key : orderSince090)
                {
                    const auto k = juce::String::fromUTF8(key);
                    place(k.upToFirstOccurrenceOf("/", false, false), k.fromFirstOccurrenceOf("/", false, false));
                }
                for (std::size_t i = 0; i < result.presets.size(); ++i)
                    if (! taken[i])
                        ordered.push_back(std::move(result.presets[i]));
                result.presets = std::move(ordered);
                return result;
            }();
            return instance;
        }

        bool isNumber(const juce::String& text)
        {
            const auto t = text.trim();
            return t.isNotEmpty() && t.containsOnly("0123456789+-.eE") && t.containsAnyOf("0123456789");
        }

        std::optional<float> toNormalised(juce::RangedAudioParameter& parameter, const juce::String& text, juce::String& problem)
        {
            if (auto* generic = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(&parameter))
            {
                float normalised = 0.0f;
                if (generic->tryNormalisedForText(text, normalised))
                    return normalised;
                problem = generic->isUsedByCurrentType() ? "not a value of " + generic->getName(64) : "unused by this slot type";
                return std::nullopt;
            }

            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&parameter))
            {
                const auto wanted = coolsynth::parameters::v3::normaliseOptionName(text);
                for (int i = 0; i < choice->choices.size(); ++i)
                    if (coolsynth::parameters::v3::normaliseOptionName(choice->choices[i]) == wanted)
                        return choice->convertTo0to1(static_cast<float>(i));
                problem = "expected one of " + choice->choices.joinIntoString(", ");
                return std::nullopt;
            }

            if (dynamic_cast<juce::AudioParameterBool*>(&parameter) != nullptr)
            {
                const auto t = text.trim().toLowerCase();
                if (t == "on" || t == "true" || t == "yes" || t == "1")
                    return 1.0f;
                if (t == "off" || t == "false" || t == "no" || t == "0")
                    return 0.0f;
                problem = "expected on or off";
                return std::nullopt;
            }

            if (! isNumber(text))
            {
                problem = "not a number";
                return std::nullopt;
            }
            const float value = text.trim().getFloatValue();
            const auto& range = parameter.getNormalisableRange();
            const float tolerance = 1.0e-4f * (range.end - range.start);
            if (value < range.start - tolerance || value > range.end + tolerance)
            {
                problem = "outside " + juce::String(range.start) + " .. " + juce::String(range.end);
                return std::nullopt;
            }
            return parameter.convertTo0to1(juce::jlimit(range.start, range.end, value));
        }

        /** Sets a parameter that is not already there: a preset moves a few dozen of several hundred. */
        void set(juce::RangedAudioParameter& parameter, float normalised)
        {
            if (parameter.getValue() == normalised)
                return;
            parameter.beginChangeGesture();
            parameter.setValueNotifyingHost(normalised);
            parameter.endChangeGesture();
        }
    }

    int getFactoryPresetCount() noexcept
    {
        return static_cast<int>(bank().presets.size());
    }

    int getFactorySoundCount() noexcept
    {
        const auto& presets = bank().presets;
        return static_cast<int>(std::count_if(presets.begin(), presets.end(), [](const FactoryPreset& p) { return ! p.retired; }));
    }

    const FactoryPreset& getFactoryPreset(int index) noexcept
    {
        const auto& presets = bank().presets;
        return presets[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(presets.size()) - 1, index))];
    }

    const juce::StringArray& getFactoryBankErrors() noexcept
    {
        return bank().errors;
    }

    juce::StringArray programOrder090()
    {
        juce::StringArray keys;
        for (const char* key : order090)
            keys.add(juce::String::fromUTF8(key));
        return keys;
    }

    const std::vector<int>& factoryShownOrder()
    {
        // The Atelier first, by the user (D469); the rest as the bank has them, the Workshop's inits next. The bank's own
        // order, and so the host's program numbers, stay 0.9.0's (K17).
        static const std::vector<int> order = []
        {
            juce::StringArray rooms;
            for (int i = 0; i < getFactoryPresetCount(); ++i)
                rooms.add(getFactoryPreset(i).category);
            auto all = roomsTogether(rooms);
            // a place kept for a sound that left (D590) is in no list
            all.erase(std::remove_if(all.begin(), all.end(), [](int i) { return getFactoryPreset(i).retired; }), all.end());
            return all;
        }();
        return order;
    }

    std::vector<int> roomsTogether(const juce::StringArray& roomOfEach)
    {
        juce::StringArray rooms { "Atelier" }; // first (D469), then each room where it first comes
        for (const auto& room : roomOfEach)
            rooms.addIfNotAlreadyThere(room);
        std::vector<int> out;
        for (const auto& room : rooms)
            for (int i = 0; i < roomOfEach.size(); ++i)
                if (roomOfEach[i] == room)
                    out.push_back(i);
        return out;
    }

    juce::StringArray applyFactoryPreset(juce::AudioProcessorValueTreeState& apvts, const FactoryPreset& preset)
    {
        juce::StringArray problems;

        // The FX and Master faders are the player's volumes over whatever plays (D184): a sound never moves them. The
        // layers' volumes are the sound's own since 0.34.0 (D664).
        static const juce::StringArray keptAcrossSounds { coolsynth::parameters::ids::volumeFx, coolsynth::parameters::ids::volumeMaster,
                                                          coolsynth::parameters::ids::masterBoost }; // and the boost over it (D225)
        for (auto* base : apvts.processor.getParameters())
            if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*>(base); parameter != nullptr
                && ! keptAcrossSounds.contains(parameter->getParameterID()))
                set(*parameter, coolsynth::parameters::v3::ownDefaultOf(*parameter)); // a knob its own start, not its pin's

        // A knob that is a pin or shows a default keeps a write to it waiting for the next audio block, which hands it
        // to its setting (WP31). The reset above wrote each knob's own start: that is no turn of the knob, and handed on
        // it set knob 8's Volume to 0 (D534). What the reset and the sound's own values left waiting is dropped, here
        // for every caller: the processor's loads (which also mark a load in progress), the renderer, the levelling tool
        // and the tests.
        const auto dropKnobWrites = [&apvts]
        {
            for (auto* base : apvts.processor.getParameters())
                if (auto* knob = dynamic_cast<coolsynth::parameters::v3::MacroParameter*>(base))
                    (void) knob->takePending();
        };
        dropKnobWrites();

        // The user's own files a preset names (decision D137) are not parameters: they go into the state's own child.
        namespace pv3 = coolsynth::parameters::v3;
        apvts.state.removeChild(apvts.state.getChildWithName(pv3::userFilesTag), nullptr);
        // 0.33.0 (D655): a factory sound keeps no Arp card state: its card normal
        apvts.state.removeChild(apvts.state.getChildWithName("ARP_CARD"), nullptr);
        // 0.35.0 (D672): nor any arp step's own note: every step follows the order
        apvts.state.removeChild(apvts.state.getChildWithName("ARP_NOTES"), nullptr);
        // 0.39.0: nor a drawn LFO's grid: each at its start
        apvts.state.removeChild(apvts.state.getChildWithName("LFO_GRIDS"), nullptr);

        for (const auto& entry : preset.entries)
        {
            if (const auto key = pv3::userFileKeyForEntry(entry.parameterId); key.isNotEmpty())
            {
                apvts.state.getOrCreateChildWithName(pv3::userFilesTag, nullptr).setProperty(key, entry.text, nullptr);
                continue;
            }

            auto* parameter = apvts.getParameter(entry.parameterId);
            if (parameter == nullptr)
            {
                problems.add(preset.name + ": unknown parameter " + entry.parameterId);
                continue;
            }

            juce::String problem;
            const auto normalised = toNormalised(*parameter, entry.text, problem);
            if (! normalised)
            {
                problems.add(preset.name + ": " + entry.parameterId + " = '" + entry.text + "': " + problem);
                continue;
            }
            set(*parameter, *normalised);

            // A new slot type starts from its own defaults, not from what the slot held before.
            if (entry.parameterId.endsWith(".type"))
            {
                const auto prefix = entry.parameterId.dropLastCharacters(5);
                for (int i = 1; i <= coolsynth::parameters::v3::effectParameterCount; ++i) // an effect's P13 to P17 too (0.35.0)
                    if (auto* generic = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(apvts.getParameter(prefix + ".p" + juce::String(i))))
                        set(*generic, generic->currentTypeDefault());
            }
        }
        dropKnobWrites(); // a knob's own value the sound sets is not a turn either

        return problems;
    }
}
