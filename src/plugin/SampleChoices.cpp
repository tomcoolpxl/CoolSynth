#include "plugin/SampleChoices.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "plugin/SynthAudioProcessor.h"
#include "interface/PartNames.h"
#include "parameters/v3/SlotParameters.h"
#include "presets/Ratings.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/Samples.h"
#include "synth/v3/UserLibrary.h"

namespace coolsynth::samples
{
    namespace
    {
        namespace pv3 = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;

        constexpr std::size_t mostFiles = 2000; // as the MiniLab's list of the player's files
        const juce::String audioFiles = "*.wav;*.aif;*.aiff;*.flac";

        juce::StringArray madeNames()
        {
            return juce::StringArray::fromTokens(sv3::SampleBank::optionNames, "|", "");
        }

        Choice madeChoice(int index)
        {
            Choice c;
            c.kind = Choice::Kind::made;
            c.made = index;
            c.name = madeNames()[index];
            c.source = sources[0];
            return c;
        }

        Choice instrumentChoice(int instrument, int style)
        {
            const auto& catalogue = sv3::InstrumentCatalogue::instance();
            const auto& entry = catalogue.at(instrument);
            Choice c;
            c.kind = Choice::Kind::instrument;
            c.instrument = instrument;
            c.style = style;
            c.name = juce::String(entry.name);
            if (style >= 0 && style < static_cast<int>(entry.styles.size()))
                c.styleName = juce::String(entry.styles[static_cast<std::size_t>(style)].name);
            c.family = juce::String(entry.family);
            c.source = sources[0];
            return c;
        }

        Choice fileChoice(const juce::String& path, bool kit)
        {
            Choice c;
            c.kind = kit ? Choice::Kind::kit : Choice::Kind::file;
            c.file = path;
            const auto own = path.fromLastOccurrenceOf("/", false, false);
            c.name = ! kit && own.containsChar('.') ? own.upToLastOccurrenceOf(".", false, false) : own;
            c.source = sources[1];
            return c;
        }

        int familyRank(const juce::String& family)
        {
            const int at = familyOrder.indexOf(family);
            return at >= 0 ? at : familyOrder.size();
        }

        pv3::SlotPath pathOf(SlotRef s)
        {
            return { s.layer == 1 ? pv3::Part::b : pv3::Part::a, pv3::SlotKind::generator,
                     juce::jlimit(1, pv3::partGeneratorSlots, s.slot) };
        }

        juce::AudioParameterChoice* typeOf(SynthAudioProcessor& synth, SlotRef s)
        {
            return dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(pv3::typeParameterId(pathOf(s))));
        }

        /** The slot's generic parameter whose descriptor id is `id` ("sample", "style") for its current type, and its
            descriptor. */
        struct Generic
        {
            pv3::GenericSlotParameter* parameter = nullptr;
            const sv3::ParameterDescriptor* descriptor = nullptr;
            explicit operator bool() const noexcept { return parameter != nullptr; }
        };

        Generic genericById(SynthAudioProcessor& synth, SlotRef s, const char* id)
        {
            for (int i = 1; i <= pv3::genericParameterCount; ++i)
                if (auto* p = dynamic_cast<pv3::GenericSlotParameter*>(synth.getValueTreeState().getParameter(pv3::genericParameterId(pathOf(s), i))))
                    if (const auto& d = p->currentDescriptor().params[static_cast<std::size_t>(i - 1)];
                        p->isUsedByCurrentType() && juce::String(d.id) == id)
                        return { p, &d };
            return {};
        }

        int unitsOf(const Generic& g)
        {
            return static_cast<int>(std::lround(sv3::descriptorToUnits(*g.descriptor, static_cast<juce::AudioProcessorParameter*>(g.parameter)->getValue())));
        }

        void setNormalised(juce::RangedAudioParameter& p, float value)
        {
            p.beginChangeGesture();
            p.setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, value));
            p.endChangeGesture();
        }

        void setUnits(SynthAudioProcessor& synth, SlotRef s, const char* id, int units)
        {
            if (const auto g = genericById(synth, s, id))
                setNormalised(*g.parameter, sv3::unitsToNormalised(*g.descriptor, static_cast<float>(units)));
        }

        void writeRecent(const juce::StringArray& keys)
        {
            juce::Array<juce::var> list;
            for (const auto& key : keys)
                list.add(key);
            auto root = std::make_unique<juce::DynamicObject>();
            root->setProperty("recent", list);
            const auto text = juce::JSON::toString(juce::var(root.release()), false);
            const auto f = Recent::file();
            if (! f.getParentDirectory().createDirectory())
                return;
            // beside it first, then over it, as ratings.json: another CoolSynth never reads half a file
            juce::TemporaryFile temp(f);
            if (temp.getFile().replaceWithText(text))
                temp.overwriteTargetFileWithTemporary();
        }
    }

    // ---- A choice ----------------------------------------------------------------------------------------------

    juce::String Choice::key() const
    {
        switch (kind)
        {
            case Kind::made: return "sample/" + name;
            case Kind::instrument: return "sample/" + name + "/" + styleName;
            case Kind::file:
            case Kind::kit: return "file/" + file;
        }
        return {};
    }

    juce::String Choice::title() const
    {
        return kind == Kind::instrument && styleName.isNotEmpty() ? name + ", " + styleName : name;
    }

    // ---- The lists -----------------------------------------------------------------------------------------------

    std::vector<Choice> userFiles(Card card)
    {
        std::vector<Choice> list;
        // 0.26.0: My Samples first, then the older User folder; a name in both is My Samples' (UserLibrary::fileFor)
        juce::StringArray kits, names;
        for (const auto& folder : sv3::UserLibrary::instance().folders())
        {
            if (! folder.isDirectory())
                continue;
            for (const auto& file : folder.findChildFiles(juce::File::findFiles, true, audioFiles))
            {
                const auto name = file.getRelativePathFrom(folder).replaceCharacter('\\', '/');
                if (names.contains(name))
                    continue;
                names.add(name);
                list.push_back(fileChoice(name, false));
                if (const auto parent = file.getParentDirectory(); parent != folder && card == Card::sample)
                    kits.addIfNotAlreadyThere(parent.getRelativePathFrom(folder).replaceCharacter('\\', '/'));
            }
        }
        for (const auto& kit : kits) // a kit has no grains: a Sample card's only
            list.push_back(fileChoice(kit, true));
        std::sort(list.begin(), list.end(), [](const Choice& a, const Choice& b)
        {
            const int order = a.file.compareNatural(b.file);
            return order != 0 ? order < 0 : a.kind == Choice::Kind::kit && b.kind != Choice::Kind::kit; // a folder before its files
        });
        if (list.size() > mostFiles)
            list.resize(mostFiles);
        return list;
    }

    std::vector<Choice> choicesFor(Card card)
    {
        std::vector<Choice> list;
        for (int i = 0; i < sv3::SampleBank::sampleCount; ++i)
            list.push_back(madeChoice(i));
        if (card == Card::sample)
        {
            // Grain plays the made samples and the player's files only (D442's answers): the instruments are Sample's,
            // each style only when it is installed (D446): one not on disk would play nothing.
            const auto& catalogue = sv3::InstrumentCatalogue::instance();
            const auto& library = sv3::SampleLibrary::instance();
            std::vector<Choice> instruments;
            for (int i = 0; i < catalogue.count(); ++i)
                for (int s = 0; s < static_cast<int>(catalogue.at(i).styles.size()); ++s)
                    if (library.installed(i, s))
                        instruments.push_back(instrumentChoice(i, s));
            std::stable_sort(instruments.begin(), instruments.end(), [](const Choice& a, const Choice& b)
            {
                return familyRank(a.family) < familyRank(b.family);
            });
            list.insert(list.end(), instruments.begin(), instruments.end());
        }
        const auto files = userFiles(card);
        list.insert(list.end(), files.begin(), files.end());
        return list;
    }

    juce::StringArray installedFamilies()
    {
        const auto& catalogue = sv3::InstrumentCatalogue::instance();
        const auto& library = sv3::SampleLibrary::instance();
        juce::StringArray found;
        for (int i = 0; i < catalogue.count(); ++i)
            for (int s = 0; s < static_cast<int>(catalogue.at(i).styles.size()); ++s)
                if (library.installed(i, s))
                {
                    found.addIfNotAlreadyThere(juce::String(catalogue.at(i).family));
                    break;
                }
        juce::StringArray out;
        for (const auto& family : familyOrder)
            if (found.contains(family))
                out.add(family);
        for (const auto& family : found)
            out.addIfNotAlreadyThere(family);
        return out;
    }

    std::vector<Choice> recentFor(Card card)
    {
        const auto keys = Recent::keys();
        std::vector<Choice> list;
        if (keys.isEmpty())
            return list;
        std::map<juce::String, Choice> byKey;
        for (auto& c : choicesFor(card))
            byKey.emplace(c.key(), std::move(c));
        for (const auto& key : keys)
            if (const auto found = byKey.find(key); found != byKey.end())
                list.push_back(found->second);
        return list;
    }

    std::optional<Choice> findChoice(Card card, const juce::String& key)
    {
        for (auto& c : choicesFor(card))
            if (c.key() == key)
                return c;
        return std::nullopt;
    }

    // ---- Slots ---------------------------------------------------------------------------------------------------

    juce::String SlotRef::code() const
    {
        return juce::String(layer == 1 ? "B" : "A") + " G" + juce::String(juce::jlimit(1, pv3::partGeneratorSlots, slot));
    }

    std::optional<Card> cardOf(SynthAudioProcessor& synth, SlotRef slot)
    {
        if (auto* type = typeOf(synth, slot))
        {
            const auto name = type->getCurrentChoiceName();
            if (name == "Sample")
                return Card::sample;
            if (name == "Grain")
                return Card::grain;
        }
        return std::nullopt;
    }

    bool isEmptySlot(SynthAudioProcessor& synth, SlotRef slot)
    {
        auto* type = typeOf(synth, slot);
        return type != nullptr && type->getCurrentChoiceName() == "Off";
    }

    std::optional<Choice> playing(SynthAudioProcessor& synth, SlotRef slot)
    {
        const auto card = cardOf(synth, slot);
        if (! card)
            return std::nullopt;
        if (const auto file = synth.getUserFile(slot.layer, slot.slot); file.isNotEmpty())
            return fileChoice(file, sv3::UserLibrary::instance().fileFor(file).isDirectory());
        const auto sample = genericById(synth, slot, "sample");
        if (! sample)
            return std::nullopt;
        const int which = unitsOf(sample);
        if (which < sv3::SampleBank::sampleCount || *card == Card::grain)
            return madeChoice(juce::jlimit(0, sv3::SampleBank::sampleCount - 1, which));
        const int instrument = which - sv3::SampleBank::sampleCount;
        if (instrument >= sv3::InstrumentCatalogue::instance().count())
            return std::nullopt;
        int style = 0;
        if (const auto styleParameter = genericById(synth, slot, "style"))
            style = unitsOf(styleParameter);
        const auto styles = static_cast<int>(sv3::InstrumentCatalogue::instance().at(instrument).styles.size());
        return instrumentChoice(instrument, juce::jlimit(0, std::max(0, styles - 1), style)); // as the engine plays it
    }

    std::optional<Target> targetOfCard(SynthAudioProcessor& synth, SlotRef slot)
    {
        if (const auto card = cardOf(synth, slot))
            return Target { slot, *card, false };
        return std::nullopt;
    }

    std::optional<Target> targetFor(SynthAudioProcessor& synth, int layer)
    {
        for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
            if (auto target = targetOfCard(synth, { layer, slot }))
                return target;
        for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
            if (isEmptySlot(synth, { layer, slot }))
                return Target { { layer, slot }, Card::sample, true };
        return std::nullopt;
    }

    std::optional<SlotRef> slotOfSampleSetting(SynthAudioProcessor& synth, const juce::String& parameterId)
    {
        for (int layer = 0; layer < 2; ++layer)
            for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
                if (cardOf(synth, { layer, slot }).has_value())
                    if (const auto g = genericById(synth, { layer, slot }, "sample"); g && g.parameter->getParameterID() == parameterId)
                        return SlotRef { layer, slot };
        return std::nullopt;
    }

    juce::String undoLabel(SynthAudioProcessor& synth, SlotRef slot)
    {
        // the slot's place by the shared names rule, as it stands before the step (0.11.0 repair: was "Sample A G1")
        return "Sample into " + coolsynth::ui::names::placeOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(slot.layer, "G" + juce::String(slot.slot)));
    }

    bool apply(SynthAudioProcessor& synth, const Target& target, const Choice& choice, bool toRecent)
    {
        const auto slot = target.slot;
        if (target.card == Card::grain && (choice.kind == Choice::Kind::instrument || choice.kind == Choice::Kind::kit))
            return false; // Grain plays neither
        if (target.becomesSample ? ! isEmptySlot(synth, slot) : cardOf(synth, slot) != target.card)
            return false; // the slot changed since the target was found
        if (! target.becomesSample)
            if (const auto now = playing(synth, slot); now && now->sameAs(choice))
                return false;

        synth.performUndoableEdit(undoLabel(synth, slot), [&]
        {
            if (target.becomesSample)
                if (auto* type = typeOf(synth, slot))
                {
                    setNormalised(*type, type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
                    // the new type starts from its own defaults, as a type chosen on the card does
                    for (int i = 1; i <= pv3::genericParameterCount; ++i)
                        if (auto* generic = dynamic_cast<pv3::GenericSlotParameter*>(
                                synth.getValueTreeState().getParameter(pv3::genericParameterId(pathOf(slot), i))))
                            setNormalised(*generic, generic->currentTypeDefault());
                }
            switch (choice.kind)
            {
                case Choice::Kind::made:
                    setUnits(synth, slot, "sample", choice.made);
                    break;
                case Choice::Kind::instrument:
                    setUnits(synth, slot, "sample", sv3::SampleBank::sampleCount + choice.instrument);
                    setUnits(synth, slot, "style", choice.style);
                    break;
                case Choice::Kind::file:
                case Choice::Kind::kit:
                    synth.setUserFile(slot.layer, slot.slot, choice.file);
                    return;
            }
            if (synth.getUserFile(slot.layer, slot.slot).isNotEmpty())
                synth.setUserFile(slot.layer, slot.slot, {}); // a built-in sample again: the file is let go
        });
        if (toRecent)
            Recent::chosen(choice.key());
        return true;
    }

    // ---- Recent --------------------------------------------------------------------------------------------------

    juce::File Recent::file()
    {
        return coolsynth::presets::Ratings::file().getSiblingFile("recent.json");
    }

    juce::StringArray Recent::keys()
    {
        juce::StringArray keys;
        const auto f = file();
        if (! f.existsAsFile())
            return keys;
        const auto parsed = juce::JSON::parse(f); // kept: getArray() points into it
        const auto recent = parsed.getProperty("recent", {});
        if (const auto* list = recent.getArray())
            for (const auto& key : *list)
                if (key.isString() && key.toString().isNotEmpty() && ! keys.contains(key.toString()) && keys.size() < most)
                    keys.add(key.toString());
        return keys;
    }

    bool Recent::chosen(const juce::String& key)
    {
        if (key.isEmpty())
            return false;
        auto keys = Recent::keys();
        keys.removeString(key);
        keys.insert(0, key);
        while (keys.size() > most)
            keys.remove(keys.size() - 1);
        writeRecent(keys);
        return Recent::keys() == keys;
    }
}
