#include "InterfaceModel.h"

#include <algorithm>
#include <cmath>

#include "ModRoutings.h"
#include "PartNames.h"
#include "SlotClipboard.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "interface/CardSettings.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/UserLibrary.h"

namespace coolsynth::ui
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv = coolsynth::synth::v3;

    namespace
    {
        const std::array<const char*, 4> macroRoles { "Tone", "Character", "Time", "Movement" };

        int clampInt(int value, int low, int high) noexcept { return juce::jlimit(low, high, value); }

        juce::String withoutPrefix(juce::String name)
        {
            // "Amp Env Attack" -> "Attack": the slot is shown elsewhere (0.34.0's names, D664)
            for (const auto* prefix : { "Amp Env ", "Filter Env ", "Env 3 ", "Voice LFO 1 ", "Voice LFO 2 " })
                if (name.startsWith(prefix))
                    return name.substring(static_cast<int>(std::strlen(prefix)));
            return name;
        }

        /** How many positions a parameter has when it is a list (choice, switch, whole numbers, a slot value with
            option names); 0 when it is continuous. */
        int optionCount(const juce::RangedAudioParameter& parameter)
        {
            if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&parameter))
                return coolsynth::parameters::offeredChoices(*choice); // never a spare (1.0): placesOf has the host's count
            if (dynamic_cast<const juce::AudioParameterBool*>(&parameter) != nullptr)
                return 2;
            if (auto* integer = dynamic_cast<const juce::AudioParameterInt*>(&parameter))
                return integer->getRange().getLength() + 1;
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&parameter))
            {
                // the ID ends in ".p<n>": the n-th value of the slot's current type
                const int n = parameter.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& descriptor = generic->currentDescriptor();
                if (n >= 1 && n <= descriptor.usedParams)
                    if (const char* options = descriptor.params[static_cast<std::size_t>(n - 1)].options)
                        return juce::StringArray::fromTokens(options, "|", {}).size();
            }
            return 0;
        }

        /** The places a list's fraction counts: a choice's whole host list, its spares too (1.0); any other list's
            `options`. */
        int placesOf(const juce::RangedAudioParameter& parameter, int options)
        {
            if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&parameter))
                return choice->choices.size();
            return options;
        }

        /** The slot value's descriptor when a parameter is a generic slot value in semitones, else null. */
        const coolsynth::synth::v3::ParameterDescriptor* semitoneDescriptor(const juce::RangedAudioParameter& parameter)
        {
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&parameter))
            {
                const int n = parameter.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& descriptor = generic->currentDescriptor();
                if (n >= 1 && n <= descriptor.usedParams)
                {
                    const auto& d = descriptor.params[static_cast<std::size_t>(n - 1)];
                    if (d.unit == coolsynth::synth::v3::Unit::semitones && d.skew == coolsynth::synth::v3::Skew::linear)
                        return &d;
                }
            }
            return nullptr;
        }
    }

    juce::Colour tintColour(Tint tint) noexcept
    {
        switch (tint)
        {
            case Tint::sound:   return juce::Colour(0xfff2a33a);
            case Tint::shape:   return juce::Colour(0xff3b8bff); // a clear blue, not dark (D184; was cyan #35b8e0)
            case Tint::motion:  return juce::Colour(0xff9b7bff);
            case Tint::effects: return juce::Colour(0xffec5fa6);
            case Tint::perform: return juce::Colour(0xffa4d23f);
            case Tint::home:    return juce::Colour(0xff23c4b5);
            case Tint::stop:    return juce::Colour(0xffffffff);
            case Tint::play:    return juce::Colour(0xff3ccf73);
            case Tint::record:  return juce::Colour(0xffff0000); // pure red: the pad's LED shows #f0524f as pink
            case Tint::partB:   return juce::Colour(0xfff2c94c); // Home while part B is on: a warm yellow (D185)
        }
        return juce::Colours::grey;
    }

    juce::StringArray enginePillsOf(const std::function<juce::String(const juce::String& id, const juce::String& otherwise)>& entry)
    {
        const auto mode = entry(pv::partModeParameterId, "A");
        juce::StringArray parts;
        if (mode != "B")
            parts.add("pA");
        if (mode == "B" || mode == "Layer" || mode == "Split") // "Layer" the stack since 0.34.0 (D664; "Stack" before)
            parts.add("pB");

        juce::StringArray pills;
        bool noise = false;
        // a generator at level 0 that no matrix row opens is not heard (0.9.6, TODO 62: Siren's saw that shakes its
        // ladder through Snarl): not counted
        const auto silent = [&entry](const juce::String& part, int g)
        {
            if (entry(part + ".g" + juce::String(g) + ".level", "0.8").getFloatValue() > 0.0f)
                return false;
            namespace md = coolsynth::synth::v3::modDestination;
            const auto& level = pv::modDestinationNames()[md::generator(g - 1, md::generatorField::level)];
            const auto which = part == "pB" ? pv::Part::b : pv::Part::a;
            for (int row = 1; row <= coolsynth::synth::v3::matrixSlotCount; ++row)
                if (entry(pv::matrixParameterId(which, row, "dst"), {}) == level)
                    return false;
            return true;
        };
        for (const auto& part : parts)
            for (int g = 1; g <= 3; ++g)
            {
                const auto type = entry(part + ".g" + juce::String(g) + ".type", g == 1 ? "VA" : "Off");
                if (type != "Off" && silent(part, g))
                    continue;
                juce::String pill;
                if (type == "VA")
                    pill = "VA";
                else if (type == "Sample")
                    pill = "Sample";
                else if (type == "FM2" || type == "FM4")
                    pill = "FM";
                else if (type == "Wavetable")
                    pill = "WT";
                else if (type == "Grain")
                    pill = "Grain";
                else if (type == "Chip")
                    pill = "Chip";
                else if (type == "String" || type == "Modal")
                    pill = "Physical";
                else if (type == "Noise")
                    noise = true;
                if (pill.isNotEmpty() && pills.size() < 3)
                    pills.addIfNotAlreadyThere(pill);
            }
        if (pills.isEmpty() && noise)
            pills.add("Noise");
        // No generator at all: the sound is a filter ringing on its own (Siren's ladder at full resonance).
        if (pills.isEmpty())
            for (const auto& part : parts)
                for (int p = 1; p <= 3 && pills.isEmpty(); ++p)
                    if (entry(part + ".p" + juce::String(p) + ".type", p == 1 ? "Ladder" : "Off") != "Off")
                        pills.add("Filter");
        return pills;
    }

    juce::StringArray enginePills(int factoryPreset)
    {
        // Read from the preset's own entries; what a preset leaves out is the parameter's default: g1 VA, g2 and g3
        // Off, part A alone.
        static const std::vector<juce::StringArray> cache = []
        {
            std::vector<juce::StringArray> all;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(i);
                all.push_back(enginePillsOf([&](const juce::String& id, const juce::String& otherwise)
                {
                    juce::String text = otherwise;
                    for (const auto& e : preset.entries)
                        if (e.parameterId == id)
                            text = e.text; // the last one counts, as when it is applied
                    return text;
                }));
            }
            return all;
        }();
        return factoryPreset >= 0 && factoryPreset < static_cast<int>(cache.size()) ? cache[static_cast<std::size_t>(factoryPreset)]
                                                                                    : juce::StringArray();
    }

    InterfaceModel::InterfaceModel(SynthAudioProcessor& processor)
        : synth(processor), state(processor.getValueTreeState())
    {
        refreshMySounds();
        browser.category = categoryOfPreset(playingPreset());
        browser.row = 1;
        openHome(); // CoolSynth opens in Home, on the sound playing (D186)
    }

    // ---- The bank ---------------------------------------------------------------------------

    void InterfaceModel::refreshMySounds()
    {
        // The rooms: My Sounds first when it holds anything (D180), then the factory's in the order shown, the Atelier
        // first (D469; the bank's indices, the host's program numbers, stay 0.9.0's, K17).
        mySoundFiles.clear();
        for (const auto& file : coolsynth::presets::MySounds::list())
            mySoundFiles.push_back(file);
        bank.clear();
        const auto& shown = coolsynth::presets::factoryShownOrder();
        if (search.isNotEmpty())
        {
            // A search (D373): one list of every sound whose name holds the text, My Sounds first.
            bank.push_back({ "Search", {} });
            for (int k = 0; k < static_cast<int>(mySoundFiles.size()); ++k)
                if (soundName(mySoundBase + k).containsIgnoreCase(search))
                    bank.back().presets.push_back(mySoundBase + k);
            for (int i : shown)
                if (coolsynth::presets::getFactoryPreset(i).name.containsIgnoreCase(search))
                    bank.back().presets.push_back(i);
            browser.category = 0;
            browser.row = clampInt(browser.row, 0, static_cast<int>(bank.back().presets.size()));
            touched();
            return;
        }
        if (! mySoundFiles.empty())
        {
            bank.push_back({ "My Sounds", {} });
            for (int k = 0; k < static_cast<int>(mySoundFiles.size()); ++k)
                bank.back().presets.push_back(mySoundBase + k);
        }
        if (browser.byKind)
        {
            // By what they are (D373): the kinds in their own order, each with its sounds in the order shown.
            for (const auto& kind : coolsynth::presets::soundKinds())
            {
                Category group { kind, {} };
                for (int i : shown)
                    if (coolsynth::presets::getFactoryPreset(i).kind == kind)
                        group.presets.push_back(i);
                if (! group.presets.empty())
                    bank.push_back(std::move(group));
            }
        }
        else
        {
            for (int i : shown)
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(i);
                if (bank.empty() || bank.back().name != preset.category)
                    bank.push_back({ preset.category, {} });
                bank.back().presets.push_back(i);
            }
        }
        browser.category = clampInt(browser.category, emptyRow, static_cast<int>(bank.size()) - 1);
        touched();
    }

    void InterfaceModel::setSearch(const juce::String& text)
    {
        const auto wanted = text.trim();
        if (wanted == search)
            return;
        const bool searched = search.isNotEmpty();
        search = wanted;
        cancelPendingChoice();
        refreshMySounds();
        if (search.isNotEmpty())
        {
            currentView = View::home; // the list of what was found, on its first sound
            typeList.open = false;
            browser.inCategory = true;
            browser.row = bank.front().presets.empty() ? 0 : 1;
        }
        else if (searched)
        {
            browser.inCategory = false; // the rooms again, on the playing sound's
            browser.category = categoryOfPreset(playingPreset());
        }
        touched();
    }

    void InterfaceModel::leaveCategory()
    {
        if (search.isNotEmpty())
            setSearch({}); // back from what a search found: the search is over
        else
            browser.inCategory = false;
    }

    int InterfaceModel::categoryOfPreset(int preset) const noexcept
    {
        for (int c = 0; c < static_cast<int>(bank.size()); ++c)
            for (int p : bank[static_cast<std::size_t>(c)].presets)
                if (p == preset)
                    return c;
        return 0;
    }

    int InterfaceModel::playingPreset() const
    {
        // The sound layer A plays, or B's when only B plays (WP14). A saved sound has its own id past the factory's (D180).
        const auto& sound = synth.layerSound(soundLayer());
        if (const auto mine = sound.mySound; mine != juce::File())
        {
            for (std::size_t k = 0; k < mySoundFiles.size(); ++k)
                if (mySoundFiles[k] == mine)
                    return mySoundBase + static_cast<int>(k);
            return -1;
        }
        return sound.program; // -1: none, or a sound the bank does not have (D193)
    }

    juce::String InterfaceModel::layerMarksOf(int sound) const
    {
        if (sound < 0)
            return {};
        juce::String marks;
        for (int layer = 0; layer < 2; ++layer)
        {
            const auto& s = synth.soundInWork(layer);
            int id = s.program;
            if (s.mySound != juce::File())
            {
                id = -1;
                for (std::size_t k = 0; k < mySoundFiles.size(); ++k)
                    if (mySoundFiles[k] == s.mySound)
                        id = mySoundBase + static_cast<int>(k);
            }
            if (id == sound)
                marks << (layer == 1 ? "B" : "A");
        }
        return marks;
    }

    juce::String InterfaceModel::soundName(int sound) const
    {
        if (sound >= mySoundBase)
        {
            const auto k = static_cast<std::size_t>(sound - mySoundBase);
            return k < mySoundFiles.size() ? mySoundFiles[k].getFileNameWithoutExtension() : juce::String();
        }
        return coolsynth::presets::getFactoryPreset(sound).name;
    }

    juce::String InterfaceModel::soundNotInstalled(int sound) const
    {
        if (sound >= mySoundBase)
        {
            const auto k = static_cast<std::size_t>(sound - mySoundBase);
            if (k < mySoundFiles.size())
                if (const auto xml = juce::parseXML(mySoundFiles[k]))
                    return SynthAudioProcessor::missingInstrumentIn(*xml);
            return {};
        }
        return sound >= 0 ? SynthAudioProcessor::missingInstrumentOf(sound) : juce::String();
    }

    juce::StringArray InterfaceModel::soundPills(int sound) const
    {
        if (sound >= mySoundBase)
        {
            const auto k = static_cast<std::size_t>(sound - mySoundBase);
            return k < mySoundFiles.size() ? SynthAudioProcessor::mySoundPills(mySoundFiles[k]) : juce::StringArray();
        }
        auto pills = enginePills(sound);
        if (SynthAudioProcessor::isCombination(sound))
            pills.insert(0, "A+B"); // a combination of both layers: it loads whole (D194)
        return pills;
    }

    juce::String InterfaceModel::playingPresetName() const { return synth.getPatchName(); }

    void InterfaceModel::loadPreset(int preset)
    {
        loadSoundWhole(preset); // a load replaces the whole sound (WP14): no hidden layer target
    }

    void InterfaceModel::loadSoundWhole(int sound)
    {
        synth.keepEditForRecall(); // an edited sound stays reachable, first in the list of rooms (D225)
        if (sound >= mySoundBase)
        {
            if (const auto k = static_cast<std::size_t>(sound - mySoundBase); k < mySoundFiles.size())
                (void) synth.loadMySound(mySoundFiles[k]);
        }
        else if (sound >= 0 && sound < coolsynth::presets::getFactoryPresetCount())
            synth.loadSound(sound);
        touched();
    }

    void InterfaceModel::setLoadTarget(int layer)
    {
        loadInto = layer < 0 ? -1 : clampInt(layer, 0, 1);
        touched();
    }

    void InterfaceModel::loadSoundTargeted(int sound)
    {
        if (loadInto < 0)
            loadSoundWhole(sound);
        else
            loadSoundInto(sound, loadInto);
    }

    int InterfaceModel::clearTarget() const { return layerEmpty(1) ? 0 : 1; }

    int InterfaceModel::soundLayer() const { return layerEmpty(0) && ! layerEmpty(1) ? 1 : 0; }

    void InterfaceModel::loadSoundInto(int preset, int layer)
    {
        layer = clampInt(layer, 0, 1);
        synth.keepEditForRecall(); // an edited sound stays reachable, first in the list of rooms (D225)
        bool loaded = false;
        if (preset >= mySoundBase)
        {
            const auto k = static_cast<std::size_t>(preset - mySoundBase);
            if (k < mySoundFiles.size())
                loaded = synth.loadMySoundIntoLayer(mySoundFiles[k], layer);
        }
        else if (preset >= 0 && preset < coolsynth::presets::getFactoryPresetCount())
        {
            synth.loadSoundIntoLayer(preset, layer);
            loaded = true;
        }
        // A sound of both layers took the other layer's place too: the screen says so (D373).
        if (const auto& a = synth.layerSound(0); a.combination && a.combinedWith(synth.layerSound(1)))
        {
            notice = a.name + " uses both layers: A and B replaced.";
            importantNotice = false;
            ++notices;
        }
        // Knobs 5 to 8 stayed layer A's, layer B plays its own macros where it starts (D390, WP11's words)
        else if (loaded && layer == 1 && synth.lastLoadKeptMacros())
        {
            notice = synth.layerSound(1).name + "'s macros stay at default: " + synth.layerSound(0).name + " uses macros 5 to 8.";
            importantNotice = false;
            ++notices;
        }
        touched();
    }

    int InterfaceModel::browserRowSound(int row) const
    {
        if (! browser.inCategory || row <= 0 || ! juce::isPositiveAndBelow(browser.category, static_cast<int>(bank.size())))
            return -1;
        const auto& presets = bank[static_cast<std::size_t>(browser.category)].presets;
        return row - 1 < static_cast<int>(presets.size()) ? presets[static_cast<std::size_t>(row - 1)] : -1;
    }

    juce::File InterfaceModel::soundFile(int sound) const
    {
        if (sound < mySoundBase)
            return {};
        const auto k = static_cast<std::size_t>(sound - mySoundBase);
        return k < mySoundFiles.size() ? mySoundFiles[k] : juce::File();
    }

    bool InterfaceModel::soundFillsBothLayers(int sound) const
    {
        if (sound >= mySoundBase)
        {
            const auto file = soundFile(sound);
            return file != juce::File() && synth.mySoundLoadsWhole(file);
        }
        return SynthAudioProcessor::isCombination(sound);
    }

    bool InterfaceModel::nameTakenFor(int sound, const juce::String& newName) const
    {
        const auto clean = coolsynth::presets::MySounds::cleanName(newName);
        if (clean.isEmpty())
            return false;
        const auto target = coolsynth::presets::MySounds::fileFor(clean);
        return target.existsAsFile() && ! target.getFullPathName().equalsIgnoreCase(soundFile(sound).getFullPathName());
    }

    InterfaceModel::FileResult InterfaceModel::renameSound(int sound, const juce::String& newName, bool replace)
    {
        const auto file = soundFile(sound);
        if (file == juce::File())
            return FileResult::failed;
        const bool inMine = browser.inCategory && search.isEmpty() && juce::isPositiveAndBelow(browser.category, static_cast<int>(bank.size()))
                            && bank[static_cast<std::size_t>(browser.category)].name == "My Sounds";
        const auto result = synth.renameMySound(file, newName, replace);
        if (result == SynthAudioProcessor::SaveResult::exists)
            return FileResult::taken;
        if (result != SynthAudioProcessor::SaveResult::saved)
            return FileResult::failed;
        refreshMySounds();
        // the cursor on the sound under its new name (the room is A to Z)
        const auto renamed = coolsynth::presets::MySounds::fileFor(newName);
        // its stars go with it (D415); a sound it replaced takes its own away
        (void) coolsynth::presets::Ratings::renamed(coolsynth::presets::Ratings::mineKey(file.getFileNameWithoutExtension()),
                                                    coolsynth::presets::Ratings::mineKey(renamed.getFileNameWithoutExtension()));
        for (std::size_t k = 0; k < mySoundFiles.size(); ++k)
            if (mySoundFiles[k] == renamed && browser.inCategory && (inMine || search.isNotEmpty()))
            {
                const auto& presets = bank[static_cast<std::size_t>(browser.category)].presets;
                if (const auto at = std::find(presets.begin(), presets.end(), mySoundBase + static_cast<int>(k)); at != presets.end())
                    browser.row = static_cast<int>(at - presets.begin()) + 1;
            }
        touched();
        return FileResult::done;
    }

    juce::String InterfaceModel::kindOfSound(int sound) const
    {
        const auto file = soundFile(sound);
        if (file == juce::File())
            return {};
        const auto root = juce::parseXML(file);
        return root != nullptr ? root->getStringAttribute("kind") : juce::String();
    }

    bool InterfaceModel::setSoundKind(int sound, const juce::String& kind)
    {
        // 0.22.0 (D596): the kind outside the Save box, in the file's own "kind" (as Save sound writes it, D415)
        const auto file = soundFile(sound);
        if (file == juce::File() || (kind.isNotEmpty() && ! coolsynth::presets::soundKinds().contains(kind)))
            return false;
        const auto root = juce::parseXML(file);
        if (root == nullptr)
            return false;
        root->setAttribute("kind", kind);
        if (! root->writeTo(file))
        {
            notice = "Could not write the kind into \"" + soundName(sound) + "\".";
            importantNotice = false;
            ++notices;
            return false;
        }
        if (synth.playingMySound() == file)
            synth.setSoundKind(kind);
        refreshMySounds();
        notice = "\"" + soundName(sound) + "\" is now " + (kind.isEmpty() ? juce::String("without a kind") : "a " + kind) + ".";
        importantNotice = false;
        ++notices;
        touched();
        return true;
    }

    bool InterfaceModel::deleteSound(int sound)
    {
        const auto file = soundFile(sound);
        if (file == juce::File())
            return false;
        const bool inMine = browser.inCategory && search.isEmpty() && juce::isPositiveAndBelow(browser.category, static_cast<int>(bank.size()))
                            && bank[static_cast<std::size_t>(browser.category)].name == "My Sounds";
        if (! synth.deleteMySound(file))
        {
            // the file stays; the hint line says so (D425, WP11)
           #if JUCE_MAC
            notice = "Could not move \"" + soundName(sound) + "\" to the Trash.";
           #else
            notice = "Could not move \"" + soundName(sound) + "\" to the Recycle Bin.";
           #endif
            importantNotice = false;
            ++notices;
            touched();
            return false;
        }
        refreshMySounds();
        if (inMine && mySoundFiles.empty())
        {
            browser.inCategory = false; // the room went with its last sound
            browser.category = 0;
        }
        else if (browser.inCategory && juce::isPositiveAndBelow(browser.category, static_cast<int>(bank.size())))
            browser.row = clampInt(browser.row, 0, static_cast<int>(bank[static_cast<std::size_t>(browser.category)].presets.size()));
        touched();
        return true;
    }

    void InterfaceModel::showSoundInFolder(int sound) const
    {
        if (const auto file = soundFile(sound); file.existsAsFile())
            file.revealToUser();
    }

    void InterfaceModel::revertSound()
    {
        synth.revertToLoaded();
        touched();
    }

    // ---- Hold and the octave, for the screen's keys when no MiniLab is connected (D184) -----------------------

    int InterfaceModel::loadLayer() const noexcept { return synth.getViewState().lastLayerTab == 1 ? 1 : 0; }

    void InterfaceModel::setLoadLayer(int layer)
    {
        auto& view = synth.getViewState();
        if (view.lastLayerTab == clampInt(layer, 0, 1) && view.tab == view.lastLayerTab)
            return;
        view.showTab(clampInt(layer, 0, 1));
        followTab(layer); // WP15 E10
        touched();
    }

    void InterfaceModel::followTab(int layer)
    {
        // One layer in view (WP15 E10): the card pressed last, and with it a controller's knobs, the MiniLab's screen and
        // GLIDE, go to the tab opened. The same card there when it is filled (a slot by its code, the Amp, Notes); a
        // master effect stays, as both layers share it; else the layer's first filled card; an empty layer keeps the view.
        layer = clampInt(layer, 0, 1);
        if (currentPart == layer)
            return;
        const auto now = knobsCard();
        cancelPendingChoice();
        typeList.open = false;
        currentPart = layer;
        const bool master = now.section == 3 && now.slot >= pv::partInsertSlots;
        if (! now.none() && ! master)
        {
            const auto cards = cardsOf(layer);
            const auto same = std::find_if(cards.begin(), cards.end(), [&now](const KnobsCard& c)
            {
                return c.amp == now.amp && c.notes == now.notes && c.voices == now.voices && c.section == now.section && c.slot == now.slot;
            });
            if (same == cards.end() && ! cards.empty())
            {
                const auto& first = cards.front();
                if (first.amp || first.notes || first.voices)
                {
                    openHome();
                    currentLivePage = first.amp ? ampPage : voicePage;
                    egHeld = first.notes;
                }
                else
                {
                    currentView = View::section;
                    currentSection = first.section;
                    slotCursor[static_cast<std::size_t>(first.section)] = first.slot;
                }
            }
        }
        touched();
    }

    void InterfaceModel::resetView()
    {
        currentPart = 0;
        synth.getViewState().lastLayerTab = 0; // sounds load into layer A again (D404)
        currentLivePage = 0;
        egHeld = false;
        openHome();
        touched();
    }

    bool InterfaceModel::holdIsArps() const
    {
        const auto* arp = parameter(coolsynth::parameters::ids::arpEnabled);
        return arp != nullptr && arp->getValue() >= 0.5f;
    }

    bool InterfaceModel::holdOn() const
    {
        if (! holdIsArps())
            return hold;
        const auto* latch = parameter(coolsynth::parameters::ids::arpLatch);
        return latch != nullptr && latch->getValue() >= 0.5f;
    }

    void InterfaceModel::toggleHold()
    {
        followArp();
        if (holdIsArps())
        {
            if (auto* latch = parameter(coolsynth::parameters::ids::arpLatch); latch != nullptr)
                setNormalised(*latch, latch->getValue() >= 0.5f ? 0.0f : 1.0f); // one undo step, as the arp card's Hold
        }
        else
        {
            hold = ! hold;
            synth.setScreenHold(hold);
        }
        touched();
    }

    void InterfaceModel::followArp()
    {
        const auto loads = synth.loadsMade();
        const bool loaded = loads != holdLoadsSeen;
        holdLoadsSeen = loads;
        // The sustain is only kept while the arp is off: Hold on with the arp on means the arp came on since.
        if (! hold || ! holdIsArps())
            return;
        hold = false;
        synth.setScreenHold(false); // the sustained notes let go (the processor sends the pedal's release)
        if (! loaded)
            if (auto* latch = parameter(coolsynth::parameters::ids::arpLatch); latch != nullptr && latch->getValue() < 0.5f)
                setNormalised(*latch, 1.0f);
        touched();
    }

    void InterfaceModel::shiftOctave(int steps)
    {
        octave = clampInt(octave + steps, -maxOctaveShift, maxOctaveShift);
        touched();
    }

    int InterfaceModel::keyboardKeys() const noexcept
    {
        return hardware ? 25 : coolsynth::midi::ControllerSetup::instance().keyboardKeys();
    }

    int InterfaceModel::homeLowKey(int keys) noexcept
    {
        if (keys >= 88)
            return 21;
        return keys >= 49 ? 36 : 48;
    }

    int InterfaceModel::keyboardLowKey() const noexcept
    {
        const int keys = keyboardKeys();
        return homeLowKey(keys) + (keys == keyboardOctaveKeys ? 12 * keyboardOctave : 0);
    }

    void InterfaceModel::keyPlayed(int note) noexcept
    {
        const int keys = keyboardKeys();
        if (keys == 0)
            return;
        if (keys != keyboardOctaveKeys)
        {
            keyboardOctaveKeys = keys;
            keyboardOctave = 0;
        }
        const int home = homeLowKey(keys), span = keys - 1;
        const int low = home + 12 * keyboardOctave;
        int octaveNow = keyboardOctave;
        if (note < low)
            octaveNow = static_cast<int>(std::floor(static_cast<double>(note - home) / 12.0));
        else if (note > low + span)
            octaveNow = static_cast<int>(std::ceil(static_cast<double>(note - home - span) / 12.0));
        // Four octaves each way, as the MiniLab shifts, and never past MIDI's 128 notes.
        octaveNow = clampInt(octaveNow, juce::jmax(-4, -(home / 12)), juce::jmin(4, (127 - home - span) / 12));
        if (octaveNow != keyboardOctave)
        {
            keyboardOctave = octaveNow;
            touched();
        }
    }

    void InterfaceModel::setHardwareConnected(bool connected)
    {
        if (connected == hardware)
            return;
        hardware = connected;
        // The MiniLab has its own Hold and octave: the screen's let go of theirs (the sustain; the arp's Hold is the sound's).
        if (hardware && hold)
        {
            hold = false;
            synth.setScreenHold(false);
        }
        octave = 0;
        touched();
    }

    // ---- Sections and slots -------------------------------------------------------------------

    juce::String InterfaceModel::sectionName(int section)
    {
        static const juce::StringArray names { "Sound", "Shape", "Motion", "Effects" };
        return names[clampInt(section, 0, sectionCount - 1)];
    }

    Tint InterfaceModel::sectionTint(int section) noexcept
    {
        static constexpr std::array<Tint, sectionCount> tints { Tint::sound, Tint::shape, Tint::motion, Tint::effects };
        return tints[static_cast<std::size_t>(clampInt(section, 0, sectionCount - 1))];
    }

    std::vector<SectionRow> InterfaceModel::rowsOf(int section)
    {
        const juce::String arrow = juce::String(juce::CharPointer_UTF8("\xe2\x86\x92"));
        switch (section)
        {
            case 0: return { { "mixed", { 0, 1, 2 }, "+", arrow + " Shape" } };
            case 1: return { { "in a row", { 0, 1, 2 }, arrow, arrow + " Effects" } };
            case 2: return { { "envelopes", { 0, 1, 2 }, "", "" }, { "LFOs", { 3, 4 }, "", "" } };
            // the layer's six slots, then the chain at the end, the whole sound's (D194)
            default: return { { "layer", { 0, 1, 2 }, arrow, "" }, { "", { 3, 4, 5 }, arrow, "" },
                              { "master", { 6, 7, 8 }, arrow, "" }, { "", { 9, 10, 11 }, arrow, "" } };
        }
    }

    bool InterfaceModel::currentLayerEmpty() const { return layerEmpty(currentPart); }

    juce::String InterfaceModel::layerSoundName(int layer) const
    {
        const auto& name = synth.layerSound(layer).name; // each layer's own sound (D194)
        return name.isNotEmpty() ? name : synth.getPatchName();
    }

    juce::String InterfaceModel::layerModeText() const
    {
        namespace pv3 = coolsynth::parameters::v3;
        auto* mode = parameter(pv3::partModeParameterId);
        if (mode == nullptr)
            return {};
        auto text = mode->getCurrentValueAsText().toUpperCase();
        if (text == "VELOCITY")
            if (auto* split = parameter(pv3::velocitySplitParameterId))
                text << " " << split->getCurrentValueAsText();
        return text;
    }

    int InterfaceModel::wholeValueOf(const juce::String& id, int otherwise) const
    {
        auto* p = parameter(id);
        return p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : otherwise;
    }

    bool InterfaceModel::layerEmpty(int layer) const
    {
        const juce::String prefix = layer == 0 ? "pA" : "pB";
        for (int s = 1; s <= 3; ++s)
            for (const char* kind : { ".g", ".p" })
                if (auto* type = synth.getValueTreeState().getRawParameterValue(prefix + kind + juce::String(s) + ".type");
                    type != nullptr && juce::roundToInt(type->load()) != 0)
                    return false;
        return true;
    }

    juce::RangedAudioParameter* InterfaceModel::parameter(const juce::String& id) const
    {
        return id.isEmpty() ? nullptr : state.getParameter(id);
    }

    int InterfaceModel::openSlotOf(int layer, int section) const noexcept
    {
        if (currentView != View::section || currentSection != section || currentPart != layer)
            return -1;
        return slotCursor[static_cast<std::size_t>(clampInt(section, 0, sectionCount - 1))];
    }

    std::vector<Slot> InterfaceModel::slotsOf(int section, int layer) const
    {
        const auto part = layer == 0 ? pv::Part::a : pv::Part::b;
        std::vector<Slot> slots;

        auto typedSlot = [&](pv::SlotPath path, const juce::String& code, const juce::String& label)
        {
            Slot slot;
            slot.code = code;
            slot.label = label;
            slot.typeId = pv::typeParameterId(path);
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(slot.typeId));
            slot.typeName = type != nullptr ? type->getCurrentChoiceName() : juce::String("?");
            slot.empty = type == nullptr || type->getIndex() == 0;
            if (! slot.empty)
            {
                // The card's order (WP06, D379): its four main knobs first, then the rest in rows of four as the
                // unfolded card has them, from the one table (MainKnobs), so a controller and the card never disagree.
                // A page is named after its first setting. The generators' Mixer page (D373) is gone with it: no card
                // shows it, and the other generators' levels on one page are on no page now.
                namespace mk = coolsynth::ui::mainKnobs;
                const auto kind = path.kind == pv::SlotKind::generator ? mk::Kind::source
                                  : path.kind == pv::SlotKind::processor ? mk::Kind::filter : mk::Kind::effect;
                const auto settings = mk::settingsOf(state, kind, pv::slotPrefix(path), slot.typeName);
                std::vector<mk::Setting> order(settings.main.begin(), settings.main.end());
                order.insert(order.end(), settings.rest.begin(), settings.rest.end());
                for (std::size_t start = 0; start < order.size(); start += 4)
                {
                    Page page;
                    for (std::size_t k = 0; k < 4 && start + k < order.size(); ++k)
                    {
                        page.ids[k] = order[start + k].id;
                        page.labels[k] = order[start + k].name;
                        if (page.name.isEmpty())
                            page.name = order[start + k].name;
                    }
                    if (page.name.isNotEmpty())
                        slot.pages.push_back(page);
                }
            }
            slots.push_back(std::move(slot));
        };

        switch (section)
        {
            case 0:
                for (int i = 1; i <= pv::partGeneratorSlots; ++i)
                    typedSlot({ part, pv::SlotKind::generator, i }, "G" + juce::String(i), "Gen " + juce::String(i));
                break;
            case 1:
                for (int i = 1; i <= pv::partProcessorSlots; ++i)
                    typedSlot({ part, pv::SlotKind::processor, i }, "P" + juce::String(i), "Shaper " + juce::String(i));
                break;
            case 2:
            {
                // 0.22.0: the panel's words (were Amp env, Filter env, Mod env); 0.34.0 (D664): Amp Env, Filter Env, Env 3
                // (Amp EG and EG before)
                for (int i = 1; i <= pv::partEnvelopes; ++i)
                {
                    auto id = [&](const char* field) { return pv::envelopeParameterId(part, i, field); };
                    slots.push_back({ "E" + juce::String(i), pv::envelopeName(i), {}, "Env", false,
                                      { { "Envelope", { id("attack"), id("decay"), id("sustain"), id("release") },
                                                      { "Attack", "Decay", "Sustain", "Release" } },
                                        { "Timing", { id("delay"), id("hold"), id("velocity"), id("keyTime") },
                                                    { "Delay", "Hold", "Velocity", "Key time" } },
                                        // D388: Times on a page of its own, after Timing
                                        { "Times", { id("times"), {}, {}, {} }, { "Times", {}, {}, {} } },
                                        { "Curves", { id("attackCurve"), id("decayCurve"), id("releaseCurve"), id("loop") },
                                                    { "Attack curve", "Decay curve", "Release curve", "Loop" } } } });
                }
                for (int i = 1; i <= pv::partLocalLfos; ++i)
                {
                    const juce::String lfo = "lfo" + juce::String(i);
                    auto id = [&](const char* field) { return pv::lfoParameterId(part, lfo, field); };
                    slots.push_back({ "L" + juce::String(i), "Voice LFO " + juce::String(i), {}, "LFO", false, // 0.22.0 (D597)
                                      { { "LFO", { id("shape"), id("rate"), id("delay"), id("fade") },
                                                 { "Shape", "Rate", "Delay", "Fade" } },
                                        { "Sync", { id("sync"), id("division"), id("phase"), id("retrigger") },
                                                  { "Sync", "Division", "Phase", "Retrigger" } } } });
                }
                break;
            }
            default:
                for (int i = 1; i <= pv::partInsertSlots; ++i)
                    typedSlot({ part, pv::SlotKind::insert, i }, "I" + juce::String(i), "Insert " + juce::String(i));
                for (int i = 1; i <= pv::masterEffectSlots; ++i)
                    typedSlot({ part, pv::SlotKind::master, i }, "F" + juce::String(i), "Master " + juce::String(i));
                break;
        }
        return slots;
    }

    juce::String InterfaceModel::slotKey(int section, int slot) const
    {
        return juce::String(currentPart) + "." + juce::String(section) + "." + juce::String(slot);
    }

    int InterfaceModel::pageIndexOf(int section, int slot) const
    {
        const auto found = pageOfSlot.find(slotKey(section, slot));
        return found == pageOfSlot.end() ? 0 : found->second;
    }

    bool InterfaceModel::editingMaster() const
    {
        return currentView == View::section && currentSlot().code.startsWith("F");
    }

    Slot InterfaceModel::currentSlot() const
    {
        const auto slots = slotsOf(currentSection);
        return slots[static_cast<std::size_t>(clampInt(slotCursor[static_cast<std::size_t>(currentSection)], 0,
                                                       static_cast<int>(slots.size()) - 1))];
    }

    juce::StringArray InterfaceModel::livePageNames() const { return { "Macros", "Macros 5-8", "Arp", "Groove", "Chord", "Voice", "Layers", "Amp" }; }

    juce::StringArray InterfaceModel::layerActionNames(int layer) const
    {
        layer = clampInt(layer, 0, 1);
        const juce::String x = layer == 0 ? "A" : "B", y = layer == 0 ? "B" : "A";
        const bool solo = synth.soloLayer() == layer;
        return { "Copy " + x + " to " + y, "Copy " + y + " to " + x, "Swap A and B", "Double " + x + " onto " + y,
                 x + " an octave lower on " + y, x + " an octave higher on " + y,
                 solo ? "Solo " + x + ": on" : "Solo " + x, "Empty layer " + y };
    }

    void InterfaceModel::doLayerAction(int action, int layer)
    {
        const int x = clampInt(layer, 0, 1), y = 1 - x;
        switch (action)
        {
            case 0: synth.copyLayer(x, y); break;
            case 1: synth.copyLayer(y, x); break;
            case 2: synth.swapLayers(); break;
            case 3: synth.doubleLayer(x); break;
            case 4: synth.octaveLayer(x, -12); break;
            case 5: synth.octaveLayer(x, 12); break;
            case 6: synth.setSoloLayer(synth.soloLayer() == x ? -1 : x); break;
            case 7: synth.clearLayer(y); break; // one undo step (WP14 F4)
            default: break;
        }
        touched(); // the panel looks again: Solo makes the other layer's knobs idle (D404)
    }

    juce::String InterfaceModel::layerActionNotice(int action, int layer) const
    {
        // what a layer action did, once done, with the layer it went to (WP15 bundle 7): the other layer may be out of
        // sight; Double and Octave also say what they set beside the copy
        const int x = clampInt(layer, 0, 1);
        const juce::String a = x == 0 ? "A" : "B", b = x == 0 ? "B" : "A";
        const auto text = [this](const char* id) { auto* p = parameter(id); return p != nullptr ? p->getCurrentValueAsText() : juce::String(); };
        const auto said = [&]() -> juce::String
        {
            switch (action)
            {
                case 0: return "Copied layer " + a + " to layer " + b;
                case 1: return "Copied layer " + b + " to layer " + a;
                case 2: return "Swapped layers A and B";
                case 3:
                {
                    // Spread as the lid's knob shows it, "50 %"
                    auto* spread = parameter(pv::layerSpreadParameterId);
                    const auto spreadText = spread != nullptr ? juce::String(juce::roundToInt(100.0f * spread->convertFrom0to1(spread->getValue()))) + " %" : juce::String();
                    return "Doubled " + a + " onto " + b + ": Detune " + text(pv::layerDetuneParameterId) + ", Spread " + spreadText + ", both levels 3 dB down";
                }
                case 4: return "Copied " + a + " to " + b + " an octave down, its level 6 dB down";
                case 5: return "Copied " + a + " to " + b + " an octave up, its level 6 dB down";
                default: return {};
            }
        }();
        // 0.22.0: a copy onto a layer whose route rows its own master-effect routes hold leaves the rest out, and says so
        if (const int out = synth.lastCopyRoutesLeftOut(); out > 0 && (action == 0 || action == 1 || action == 3 || action == 4 || action == 5))
            return said + ". " + juce::String(out) + (out == 1 ? " effect route was" : " effect routes were") + " left out: layer "
                   + (action == 1 ? a : b) + " has no free route row";
        return said;
    }

    int InterfaceModel::soloLayer() const noexcept { return synth.soloLayer(); }

    void InterfaceModel::clearLayer(int layer)
    {
        synth.keepEditForRecall();
        synth.clearLayer(clampInt(layer, 0, 1)); // one undo step (WP14 F4)
        touched();
    }

    Page InterfaceModel::livePageAt(int livePage) const
    {
        const auto part = currentPart == 0 ? pv::Part::a : pv::Part::b;
        namespace ids = coolsynth::parameters::ids;
        // The sound's arp and chord, the only ones since 0.29.0.
        const auto chordId = [](const char* field) { return pv::soundChordParameterId(field); };
        {
            switch (livePage)
            {
                case macrosPage:
                case moreMacrosPage:
                {
                    // The sound's 8 macros (D375, D380), four to a page; the sound's own names where it has them (D177;
                    // a saved sound keeps them, D180), else the roles on the first four and the plain names on the rest.
                    const int first = livePage == macrosPage ? 0 : 4;
                    Page page { livePage == macrosPage ? "Macros" : "Macros 5-8", {}, {} };
                    for (int m = 0; m < 4; ++m)
                    {
                        const auto& name = synth.macroNames()[static_cast<std::size_t>(first + m)];
                        page.ids[static_cast<std::size_t>(m)] = pv::macroParameterId(first + m + 1);
                        page.labels[static_cast<std::size_t>(m)] = name.isNotEmpty() ? name
                                                                   : (first == 0 ? juce::String(macroRoles[static_cast<std::size_t>(m)]) : juce::String());
                    }
                    return page;
                }
                case arpPage: return { "Arp", { ids::arpEnabled, ids::arpRateDivision, ids::arpPattern, ids::arpOctaveRange },
                                       { "Arp", "Div", "Pattern", "Oct" } };
                case groovePage: return { "Groove", { ids::arpGate, ids::arpSwing, ids::arpChance, ids::arpLatch },
                                          { "Gate", "Swing", "Chance", "Hold" } };
                case 4: return { "Chord", { chordId("type"), chordId("strum"), chordId("learn"), {} },
                                 { "Chord", "Strum", "Learn", {} } };
                case 5: return { "Voice", { pv::playParameterId(part, "mode"), pv::playParameterId(part, "voices"),
                                            pv::voiceParameterId(part, "glide"), pv::playParameterId(part, "bendRange") },
                                 { "Mode", "Voices", "Glide", "Bend range" } };
                case ampPage:
                {
                    // the layer's Amp card's four, from the one table (MainKnobs); the card shows nothing more
                    const auto amp = coolsynth::ui::mainKnobs::ampSettings(currentPart);
                    Page page { "Amp", {}, {} };
                    for (std::size_t k = 0; k < 4; ++k)
                    {
                        page.ids[k] = amp.main[k].id;
                        page.labels[k] = amp.main[k].name;
                    }
                    return page;
                }
                default: // the Layers page (D196): between the layers, and the other layer's transposition
                {
                    const auto other = currentPart == 0 ? pv::Part::b : pv::Part::a;
                    return { "Layers", { pv::layerBalanceParameterId, pv::layerDetuneParameterId, pv::mixParameterId(other, "transpose"),
                                         pv::layerSpreadParameterId },
                             { "Balance", "Detune", currentPart == 0 ? "B Transpose" : "A Transpose", "Spread" } };
                }
            }
        }
    }

    Page InterfaceModel::currentPage() const
    {
        if (currentView == View::home)
            return livePageAt(currentLivePage);
        const auto slot = currentSlot();
        if (slot.pages.empty())
            return { "empty", {}, {} };
        const int page = clampInt(pageIndexOf(currentSection, slotCursor[static_cast<std::size_t>(currentSection)]), 0,
                                  static_cast<int>(slot.pages.size()) - 1);
        return slot.pages[static_cast<std::size_t>(page)];
    }

    Tint InterfaceModel::pageTint() const noexcept
    {
        if (currentView == View::home) // Home belongs to the layer it is on: teal for A, yellow for B (D194)
            return currentLivePage == macrosPage || currentLivePage == moreMacrosPage ? (currentPart == 0 ? Tint::home : Tint::partB) : Tint::perform;
        return sectionTint(currentSection);
    }

    // ---- Knobs ----------------------------------------------------------------------------------

    KnobView InterfaceModel::knob(int knobNumber) const
    {
        KnobView view;
        juce::RangedAudioParameter* p = nullptr;
        juce::String label;
        if (knobNumber >= 1 && knobNumber <= 4)
        {
            const auto page = currentPage();
            const auto k = static_cast<std::size_t>(knobNumber - 1);
            p = parameter(page.ids[k]);
            label = page.labels[k];
            view.role = currentView == View::home && currentLivePage == macrosPage
                            ? (page.ids[k].isNotEmpty() ? juce::String(macroRoles[k]) : juce::String())
                            : "knob " + juce::String(knobNumber);
            if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p); generic != nullptr && ! generic->isUsedByCurrentType())
                p = nullptr;
        }
        else if (knobNumber == 6)
        {
            p = parameter(pv::voiceParameterId(currentPart == 0 ? pv::Part::a : pv::Part::b, "glide"));
            label = "Glide";
            view.role = "always";
        }
        else if (knobNumber == 7 || knobNumber == 8)
        {
            // Every filter of the sound together; every reverb, delay and room (D176).
            p = parameter(knobNumber == 7 ? coolsynth::parameters::ids::brightness : coolsynth::parameters::ids::space);
            label = knobNumber == 7 ? "Brightness" : "Space";
            view.role = "always";
        }

        auto shown = viewOf(p, label);
        shown.role = view.role;
        return shown;
    }

    KnobView InterfaceModel::viewOf(juce::RangedAudioParameter* p, const juce::String& label) const
    {
        KnobView view;
        if (p == nullptr)
        {
            view.name = juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")); // em dash
            return view;
        }
        view.name = label.isNotEmpty() ? label : withoutPrefix(pv::settingNameOf(*p).substring(0, 32));
        view.value = p->getCurrentValueAsText();
        view.normalised = p->getValue();
        view.active = true;

        // A setting that does nothing at the moment shows dimmed, still turnable, with the reason (D201, D404) and the
        // step that wakes it (WP26, D489).
        const auto idle = idleOf(p->getParameterID());
        view.why = idle.reason;
        view.step = idle.step;
        view.idle = idle.idle();

        int part = 0, slot = 0;
        const bool source = sampleSourceOf(p->getParameterID(), part, slot);
        const int instruments = std::max(2, optionCount(*p));
        if (pendingChoice.has_value() && pendingChoice->id == p->getParameterID())
        {
            view.value = source && pendingChoice->index >= instruments ? userEntryText(pendingChoice->index - instruments)
                                                                      : p->getText(pendingChoice->value, 64);
            if (const int entry = pendingChoice->index - instruments;
                source && entry >= 0 && entry < static_cast<int>(userEntries.size()) && userEntries[static_cast<std::size_t>(entry)].name.isNotEmpty())
                describeUserFile(userEntries[static_cast<std::size_t>(entry)].name, userEntries[static_cast<std::size_t>(entry)].kit, view.name, view.value);
            view.normalised = pendingChoice->value;
            view.pending = true;
        }
        else if (source && synth.getUserFile(part, slot).isNotEmpty())
        {
            // The user's own file or kit (D207), by its name.
            const auto file = synth.getUserFile(part, slot);
            const bool kit = coolsynth::synth::v3::UserLibrary::instance().fileFor(file).isDirectory();
            describeUserFile(file, kit, view.name, view.value);
            view.normalised = 1.0f;
        }
        return view;
    }

    void InterfaceModel::setNormalised(juce::RangedAudioParameter& p, float value)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, value));
        p.endChangeGesture();
    }

    void InterfaceModel::stepParameter(juce::RangedAudioParameter& p, int steps, bool fine)
    {
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(&p); generic != nullptr && ! generic->isUsedByCurrentType())
            return;
        // a pinned knob steps as its setting does (WP31), written to the knob so its lane records
        const auto& rule = stepRuleOf(p);
        const int options = optionCount(rule); // lists step one position per detent
        float value = p.getValue();
        if (const int places = placesOf(rule, options); options >= 2 && places > options)
        {
            // a spared choice (1.0): its offered entries only, never on into the spares
            const int at = juce::jlimit(0, options - 1, juce::roundToInt(value * static_cast<float>(places - 1)) + steps);
            value = static_cast<float>(at) / static_cast<float>(places - 1);
        }
        else if (options >= 2)
            value += static_cast<float>(steps) / static_cast<float>(options - 1);
        else if (const auto* semitone = semitoneDescriptor(rule))
        {
            // A shift in semitones steps by whole semitones, a tenth with Shift (D205): +7 and +12 are a turn away.
            const float step = fine ? 0.1f : 1.0f;
            const float units = semitone->min + value * (semitone->max - semitone->min);
            const float moved = (std::round(units / step) + static_cast<float>(steps)) * step;
            value = (std::clamp(moved, semitone->min, semitone->max) - semitone->min) / (semitone->max - semitone->min);
        }
        else
            value += static_cast<float>(steps) * (fine ? 0.001f : 0.01f);
        setFromController(p, value); // a controller's steps of one setting join into one undo step (WP15 E8)
    }

    void InterfaceModel::turnKnob(int knobNumber, int steps, bool fine)
    {
        if (steps == 0)
            return;
        juce::RangedAudioParameter* p = nullptr;
        if (knobNumber >= 1 && knobNumber <= 4)
        {
            if (typeList.open)
                return;
            const auto page = currentPage();
            p = parameter(page.ids[static_cast<std::size_t>(knobNumber - 1)]);
        }
        else if (knobNumber == 6)
            p = parameter(pv::voiceParameterId(currentPart == 0 ? pv::Part::a : pv::Part::b, "glide"));
        else if (knobNumber == 7 || knobNumber == 8)
            p = parameter(knobNumber == 7 ? coolsynth::parameters::ids::brightness : coolsynth::parameters::ids::space);
        turnParameter(p, knobNumber, steps, fine, knobNumber <= 4, [this, knobNumber] { return knob(knobNumber); });
    }

    void InterfaceModel::turnControllerKnob(int knobNumber, int steps, bool fine)
    {
        if (steps == 0 || knobNumber < 1 || knobNumber > knobsPerPage)
            return;
        if (controllerKnobParameter(knobNumber) == nullptr)
        {
            sayNothingHere(knobNumber); // a place the card leaves empty (WP26 C1)
            return;
        }
        turnParameter(controllerKnobParameter(knobNumber), knobNumber, steps, fine, true,
                      [this, knobNumber] { return controllerKnob(knobNumber); });
    }

    void InterfaceModel::turnParameter(juce::RangedAudioParameter* p, int knobNumber, int steps, bool fine, bool mayChooseInstrument,
                                       const std::function<KnobView()>& shown)
    {
        if (p == nullptr)
            return;
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p); generic != nullptr && ! generic->isUsedByCurrentType())
            return;
        if (mayChooseInstrument && loadsInstrument(p->getParameterID()))
        {
            // Browsing instruments reads nothing in: the knob shows the choice, a press loads it (D156). A Sample slot's
            // source goes on past the instruments into the user's own files and kits (D207).
            const int instruments = std::max(2, optionCount(*p));
            int part = 0, slot = 0;
            const bool source = sampleSourceOf(p->getParameterID(), part, slot);
            const bool browsing = pendingChoice.has_value() && pendingChoice->id == p->getParameterID();
            if (source && ! browsing)
                refreshUserEntries();
            const int total = instruments + (source ? static_cast<int>(userEntries.size()) : 0);
            const int loaded = source ? loadedSourceIndex(*p, part, slot) : juce::roundToInt(p->getValue() * static_cast<float>(instruments - 1));
            const int index = clampInt((browsing ? pendingChoice->index : loaded) + steps, 0, total - 1);
            const float value = index < instruments ? static_cast<float>(index) / static_cast<float>(instruments - 1) : p->getValue();
            if (index == loaded)
                pendingChoice.reset(); // back on what is loaded
            else
                pendingChoice = PendingChoice { p->getParameterID(), knobNumber, value, index };
        }
        else
            stepParameter(*p, steps, fine);
        const auto view = shown();
        raiseSettingPopup(p->getParameterID(), view.name, view.value, view.normalised, knobNumber);
        touched();
    }

    void InterfaceModel::turnKnobFromDevice(int knobNumber, int counts, bool fine)
    {
        if (counts == 0 || knobNumber < 1 || knobNumber > 8)
            return;
        // What the knob moves (the controller's page, WP11 bundle 4), and how many counts make a step of it.
        juce::String target;
        int perStep = 1;
        if (auto* p = controllerKnobParameter(knobNumber))
        {
            target = p->getParameterID();
            const auto& rule = stepRuleOf(*p); // a pinned knob counts as its setting (WP31)
            const int options = optionCount(rule);
            perStep = options == 2 ? countsPerSwitchStep : (options > 2 ? countsPerListStep : 1);
            if (options == 0 && ! fine && semitoneDescriptor(rule) != nullptr)
                perStep = countsPerListStep; // whole semitones step as a list does (D205)
        }
        if (perStep == 1)
        {
            turnControllerKnob(knobNumber, counts, fine);
            return;
        }
        auto& held = deviceCounts[static_cast<std::size_t>(knobNumber)];
        auto& last = deviceTargets[static_cast<std::size_t>(knobNumber)];
        if (target != last || (held != 0 && (held > 0) != (counts > 0)))
            held = 0; // another setting, or the other way: start afresh
        last = target;
        held += counts;
        const int steps = held / perStep;
        held -= steps * perStep;
        if (steps == 0)
        {
            // the pop-up from the first count, the step at 10 or 6 as before (WP26 C12, TODO 55)
            const auto view = controllerKnob(knobNumber);
            raiseSettingPopup(target, view.name, view.value, view.normalised, knobNumber);
            return;
        }
        turnControllerKnob(knobNumber, steps, fine);
    }

    void InterfaceModel::pressKnob(int knobNumber)
    {
        if (pendingChoice.has_value() && pendingChoice->knob == knobNumber)
        {
            commitPendingChoice();
            touched();
        }
    }

    bool InterfaceModel::loadsInstrument(const juce::String& parameterId) const
    {
        // a Sample slot's instrument (p1) and style (p8)
        if (! (parameterId.endsWith(".p1") || parameterId.endsWith(".p8")))
            return false;
        auto* type = parameter(parameterId.upToLastOccurrenceOf(".p", false, false) + ".type");
        return type != nullptr && type->getCurrentValueAsText().equalsIgnoreCase("Sample");
    }

    void InterfaceModel::commitPendingChoice()
    {
        if (! pendingChoice.has_value())
            return;
        if (auto* p = parameter(pendingChoice->id))
        {
            int part = 0, slot = 0;
            const bool source = sampleSourceOf(pendingChoice->id, part, slot);
            const int instruments = std::max(2, optionCount(*p));
            if (source && pendingChoice->index >= instruments)
            {
                // One of the user's files or kits (D207); the "none yet" line chooses nothing.
                const int entry = pendingChoice->index - instruments;
                if (entry < static_cast<int>(userEntries.size()) && userEntries[static_cast<std::size_t>(entry)].name.isNotEmpty())
                    synth.setUserFile(part, slot, userEntries[static_cast<std::size_t>(entry)].name);
            }
            else
            {
                setNormalised(*p, pendingChoice->value);
                if (source && synth.getUserFile(part, slot).isNotEmpty())
                    synth.setUserFile(part, slot, {}); // an instrument again: the file is let go
            }
        }
        pendingChoice.reset();
    }

    bool InterfaceModel::sampleSourceOf(const juce::String& parameterId, int& part, int& slot) const
    {
        // "pA.g1.p1": layer A's first generator, its source
        if (! parameterId.endsWith(".p1") || ! loadsInstrument(parameterId))
            return false;
        part = parameterId.startsWith("pB.") ? 1 : 0;
        slot = parameterId.fromFirstOccurrenceOf(".g", false, false).getIntValue();
        return slot >= 1 && slot <= pv::partGeneratorSlots;
    }

    void InterfaceModel::refreshUserEntries(bool fromController)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (fromController && userEntriesReadAt != 0 && now - userEntriesReadAt < 1000)
            return;
        userEntriesReadAt = now == 0 ? 1 : now;
        userEntries.clear();
        // 0.26.0: My Samples, then the older User folder, a name in both My Samples'. My Samples is made here, so there
        // is always a place to put one's files (D207); the older folder is only read.
        const auto mySamples = coolsynth::synth::v3::UserLibrary::instance().folder();
        (void) mySamples.createDirectory();
        userFolderPath = mySamples.getFullPathName();
        juce::StringArray kits, names;
        for (const auto& folder : coolsynth::synth::v3::UserLibrary::instance().folders())
            for (const auto& file : folder.findChildFiles(juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac"))
            {
                const auto name = file.getRelativePathFrom(folder).replaceCharacter('\\', '/');
                if (names.contains(name))
                    continue;
                names.add(name);
                userEntries.push_back({ name, false });
                const auto parent = file.getParentDirectory();
                if (parent != folder)
                    kits.addIfNotAlreadyThere(parent.getRelativePathFrom(folder).replaceCharacter('\\', '/'));
            }
        for (const auto& kit : kits)
            userEntries.push_back({ kit, true });
        std::sort(userEntries.begin(), userEntries.end(), [](const UserEntry& a, const UserEntry& b)
        {
            const int order = a.name.compareNatural(b.name);
            return order != 0 ? order < 0 : a.kit && ! b.kit; // a folder before the files in it
        });
        constexpr std::size_t most = 2000;
        if (userEntries.size() > most)
            userEntries.resize(most);
        if (userEntries.empty())
            userEntries.push_back({ {}, false });
    }

    int InterfaceModel::loadedSourceIndex(const juce::RangedAudioParameter& source, int part, int slot) const
    {
        const int instruments = std::max(2, optionCount(source));
        const auto file = synth.getUserFile(part, slot);
        if (file.isNotEmpty())
            for (std::size_t i = 0; i < userEntries.size(); ++i)
                if (userEntries[i].name == file)
                    return instruments + static_cast<int>(i);
        return juce::roundToInt(source.getValue() * static_cast<float>(instruments - 1));
    }

    juce::String InterfaceModel::ownFileText(const juce::String& parameterId) const
    {
        int part = 0, slot = 0;
        if (! sampleSourceOf(parameterId, part, slot))
            return {};
        const auto file = synth.getUserFile(part, slot);
        if (file.isEmpty())
            return {};
        const auto onDisk = coolsynth::synth::v3::UserLibrary::instance().fileFor(file);
        juce::String where, name;
        describeUserFile(file, onDisk.isDirectory(), where, name);
        const auto text = onDisk.isDirectory() ? where : name;
        return synth.missingUserFile(part, slot).isEmpty() ? text : text + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 missing"));
    }

    void InterfaceModel::describeUserFile(const juce::String& file, bool kit, juce::String& where, juce::String& name) const
    {
        if (kit)
        {
            int files = 0;
            for (const auto& e : userEntries)
                if (! e.kit && e.name.startsWith(file + "/") && ! e.name.fromFirstOccurrenceOf(file + "/", false, false).containsChar('/'))
                    ++files;
            where = "Kit: " + file;
            name = files == 1 ? juce::String("1 file") : juce::String(files) + " files";
            return;
        }
        const auto folder = file.containsChar('/') ? file.upToLastOccurrenceOf("/", false, false) : juce::String();
        where = folder.isEmpty() ? juce::String("Your files") : folder + "/";
        const auto own = file.fromLastOccurrenceOf("/", false, false);
        name = own.containsChar('.') ? own.upToLastOccurrenceOf(".", false, false) : own;
    }

    juce::String InterfaceModel::userEntryText(int entry) const
    {
        if (entry < 0 || entry >= static_cast<int>(userEntries.size()))
            return {};
        const auto& e = userEntries[static_cast<std::size_t>(entry)];
        if (e.name.isEmpty())
            return "No files yet: put WAV files in " + userFolderPath;
        return e.kit ? e.name + "/ (kit)" : e.name;
    }

    void InterfaceModel::raisePopup(const juce::String& name, const juce::String& value, float normalised, bool fader, int control)
    {
        lastPopup.name = name;
        lastPopup.value = value;
        lastPopup.normalised = normalised;
        lastPopup.fader = fader;
        lastPopup.control = control;
        ++lastPopup.serial;
        popupAt = juce::Time::getMillisecondCounter();
    }

    // ---- Faders ---------------------------------------------------------------------------------

    std::vector<juce::String> InterfaceModel::faderParameterIds(int fader) const
    {
        switch (fader)
        {
            // The layers' Layer Volume, the sound's own (0.34.0, D664); FX Mix and Master volumes over the sound as
            // designed (D184).
            case 0: return { coolsynth::parameters::ids::layerVolumeA };
            case 1: return { coolsynth::parameters::ids::layerVolumeB };
            case 2: return { coolsynth::parameters::ids::volumeFx };
            default: return { coolsynth::parameters::ids::volumeMaster };
        }
    }

    juce::String InterfaceModel::faderName(int fader) const
    {
        // 0.22.0: the faders' own words; "FX Mix" since 0.34.0 (D664, "FX send" before)
        static const juce::StringArray names { "Layer A", "Layer B", "FX Mix", "Volume" };
        return names[clampInt(fader, 0, 3)];
    }

    float InterfaceModel::faderValue(int fader) const
    {
        if (auto* p = parameter(faderParameterIds(fader).front()))
            return p->getValue();
        return 0.0f;
    }

    float InterfaceModel::masterBoostDb() const
    {
        if (auto* p = parameter(coolsynth::parameters::ids::masterBoost))
            return p->convertFrom0to1(p->getValue());
        return 0.0f;
    }

    void InterfaceModel::setMasterBoost(float db)
    {
        if (auto* p = parameter(coolsynth::parameters::ids::masterBoost))
            setFromController(*p, p->convertTo0to1(juce::jlimit(0.0f, 12.0f, db)));
        raisePopup("Master boost", "+" + juce::String(masterBoostDb(), 1) + " dB", masterBoostDb() / 12.0f, true, 3);
        touched();
    }

    juce::String InterfaceModel::volumeText() const
    {
        // what the Master fader's travel plays (D225, D228): over its top the Boost, below it the Master Volume
        if (const float db = masterBoostDb(); db > 0.0f)
            return "+" + juce::String(db, 1) + " dB";
        if (auto* p = parameter(coolsynth::parameters::ids::volumeMaster))
            return p->getCurrentValueAsText();
        return {};
    }

    float InterfaceModel::masterTravel() const
    {
        return faderValue(3) + masterBoostTravel * masterBoostDb() / masterBoostMaxDb;
    }

    void InterfaceModel::moveMasterAlongTravel(float travel)
    {
        travel = juce::jlimit(0.0f, 1.0f + masterBoostTravel, travel);
        if (travel <= 1.0f)
        {
            if (masterBoostDb() > 0.0f) // at its top or below: no boost
                if (auto* p = parameter(coolsynth::parameters::ids::masterBoost))
                    setFromController(*p, 0.0f);
            moveFader(3, travel, false);
            return;
        }
        if (faderValue(3) < 0.999f)
            moveFader(3, 1.0f, false);
        setMasterBoost(masterBoostMaxDb * (travel - 1.0f) / masterBoostTravel);
    }

    void InterfaceModel::moveFaderFromController(int fader, float position01)
    {
        position01 = juce::jlimit(0.0f, 1.0f, position01);
        if (clampInt(fader, 0, 3) == 3)
            moveMasterAlongTravel(position01 * (1.0f + masterBoostTravel));
        else
            moveFader(fader, position01, false);
    }

    float InterfaceModel::controllerFaderPosition(int fader) const
    {
        return clampInt(fader, 0, 3) == 3 ? masterTravel() / (1.0f + masterBoostTravel) : faderValue(fader);
    }

    InterfaceModel::TravelOver InterfaceModel::travelOverOf(const juce::String& id)
    {
        if (id == coolsynth::parameters::ids::volumeMaster)
            return { coolsynth::parameters::ids::masterBoost, masterBoostTravel };
        return {};
    }

    InterfaceModel::MasterPlaces InterfaceModel::masterPlacesAt(float place01) const
    {
        // below 0 dB no boost; past it the Master at its top (D225: what the fader shows is what plays)
        const float travel = juce::jlimit(0.0f, 1.0f, place01) * (1.0f + masterBoostTravel);
        MasterPlaces places;
        places.master = std::min(1.0f, travel);
        if (auto* p = parameter(coolsynth::parameters::ids::masterBoost))
            places.boost = p->convertTo0to1(travel > 1.0f ? masterBoostMaxDb * (travel - 1.0f) / masterBoostTravel : 0.0f);
        return places;
    }

    std::optional<float> InterfaceModel::masterPlaceOfText(const juce::String& typed) const
    {
        const auto number = typed.retainCharacters("+-.0123456789");
        auto* master = parameter(coolsynth::parameters::ids::volumeMaster);
        if (number.isEmpty() || master == nullptr)
            return std::nullopt;
        if (const float db = number.getFloatValue(); db > 0.0f)
            return (1.0f + masterBoostTravel * std::min(masterBoostMaxDb, db) / masterBoostMaxDb) / (1.0f + masterBoostTravel);
        return master->getValueForText(typed) / (1.0f + masterBoostTravel);
    }

    void InterfaceModel::moveFader(int fader, float value01, bool pickup)
    {
        fader = clampInt(fader, 0, 3);
        // The Master below its top takes the boost away (D225): a boost lives only above the top, so what the faders
        // show is what plays, the MiniLab's fader too.
        if (fader == 3 && value01 < 0.999f && masterBoostDb() > 0.0f)
            if (auto* p = parameter(coolsynth::parameters::ids::masterBoost))
                setFromController(*p, 0.0f);
        const auto f = static_cast<std::size_t>(fader);
        // The faders are volumes the player keeps across sounds (D184): a position means the same whatever plays,
        // so the MiniLab's faders are taken as they are, with no catching up.
        juce::ignoreUnused(pickup, f);
        for (const auto& id : faderParameterIds(fader))
            if (auto* p = parameter(id))
                setFromController(*p, value01); // a fader's sweep is one undo step (WP15 E8)
        juce::String text;
        if (auto* p = parameter(faderParameterIds(fader).front()))
            text = p->getCurrentValueAsText();
        raisePopup(faderName(fader), text, value01, true, fader);
        touched();
    }

    // ---- Any controller (D211) ----------------------------------------------------------------------

    float InterfaceModel::valueScaled(float position, float h0, float h1) noexcept
    {
        // Ableton's "Value Scaling": the knob's move, scaled by the room the value has left that way to the room the
        // knob has. Where they agree it is the knob's move itself; at an end they agree from then on.
        if (h1 > h0 && h0 < 1.0f)
            return juce::jlimit(0.0f, 1.0f, position + (h1 - h0) * (1.0f - position) / (1.0f - h0));
        if (h1 < h0 && h0 > 0.0f)
            return juce::jlimit(0.0f, 1.0f, position - (h0 - h1) * position / h0);
        return position;
    }

    void InterfaceModel::scaleList(ScaledPlace& place, const juce::String& target, int index, int count, float h0, float h1,
                                   const std::function<void(int)>& turn, float low, float high)
    {
        if (count < 2)
            return;
        // 0.35.0 (D669): the options from low's to high's (the other way round when low is over high); all by default
        const int first = clampInt(juce::roundToInt(low * static_cast<float>(count - 1)), 0, count - 1);
        const int last = clampInt(juce::roundToInt(high * static_cast<float>(count - 1)), 0, count - 1);
        const int way = last >= first ? 1 : -1, span = std::abs(last - first);
        if (span == 0)
        {
            if (index != first)
                turn(first - index);
            return;
        }
        float position = static_cast<float>(clampInt((index - first) * way, 0, span)) / static_cast<float>(span);
        if (place.target == target && place.seenIndex == index)
            position = place.position; // still where this knob left it: go on from its finer place
        position = valueScaled(position, h0, h1);
        const int wanted = first + way * clampInt(juce::roundToInt(position * static_cast<float>(span)), 0, span);
        place.target = target;
        place.position = position;
        place.seenIndex = wanted;
        place.seenValue = -1.0f;
        if (wanted != index)
            turn(wanted - index);
    }

    bool InterfaceModel::scaleNumber(ScaledPlace& place, juce::RangedAudioParameter& p, float h0, float h1, float low, float high)
    {
        const auto id = p.getParameterID();
        // 0.35.0 (D669): the place within the part of the range swept, low to high (0 to 1 by default: the value itself)
        const float span = high - low, value = p.getValue();
        float position = std::abs(span) < 1.0e-6f ? 0.0f : juce::jlimit(0.0f, 1.0f, (value - low) / span);
        if (place.target == id && std::abs(value - place.seenValue) < 1.0e-5f)
            position = place.position;
        position = valueScaled(position, h0, h1);
        setFromController(p, low + position * span);
        place.target = id;
        place.position = position;
        place.seenValue = p.getValue();
        place.seenIndex = -1;
        return true;
    }

    juce::String InterfaceModel::settingName(const juce::String& parameterId) const
    {
        for (int k = 1; k <= knobsPerPage; ++k)
            if (auto* p = controllerKnobParameter(k); p != nullptr && p->getParameterID() == parameterId)
                return controllerKnob(k).name; // the page's own label when it has one
        if (auto* p = parameter(parameterId))
            return withoutPrefix(pv::settingNameOf(*p).substring(0, 32));
        return parameterId;
    }

    void InterfaceModel::moveKnobFromController(int knobNumber, int from, int to)
    {
        if (knobNumber < 1 || knobNumber > 8 || from == to || from < 0)
            return;
        const float h0 = static_cast<float>(from) / 127.0f, h1 = static_cast<float>(to) / 127.0f;
        auto& place = scaledKnobs[static_cast<std::size_t>(knobNumber)];
        auto* p = controllerKnobParameter(knobNumber); // the controller's page (WP11 bundle 4)
        if (p == nullptr)
        {
            sayNothingHere(knobNumber); // a place the card leaves empty (WP26 C1)
            return;
        }
        const auto id = p->getParameterID();
        auto turn = [this, knobNumber](int steps) { turnControllerKnob(knobNumber, steps, false); };
        if (loadsInstrument(id))
        {
            // The instruments and the user's files, as the knob browses them (D156, D207): a press loads the choice.
            const int instruments = std::max(2, optionCount(*p));
            int part = 0, slot = 0;
            const bool source = sampleSourceOf(id, part, slot);
            const bool browsing = pendingChoice.has_value() && pendingChoice->id == id;
            if (source && ! browsing)
                refreshUserEntries(true);
            const int total = instruments + (source ? static_cast<int>(userEntries.size()) : 0);
            const int loaded = source ? loadedSourceIndex(*p, part, slot) : juce::roundToInt(p->getValue() * static_cast<float>(instruments - 1));
            scaleList(place, id, browsing ? pendingChoice->index : loaded, total, h0, h1, turn);
            return;
        }
        const auto& rule = stepRuleOf(*p); // a pinned knob moves as its setting does (WP31)
        if (const int options = optionCount(rule); options >= 2)
        {
            scaleList(place, id, juce::roundToInt(p->getValue() * static_cast<float>(placesOf(rule, options) - 1)), options, h0, h1, turn);
            return;
        }
        if (const auto* semitone = semitoneDescriptor(rule))
        {
            // whole semitones, as the MiniLab's knobs step them (D205)
            const float units = semitone->min + p->getValue() * (semitone->max - semitone->min);
            const int count = juce::roundToInt(semitone->max - semitone->min) + 1;
            scaleList(place, id, juce::roundToInt(units - semitone->min), count, h0, h1, turn);
            return;
        }
        scaleNumber(place, *p, h0, h1);
        const auto view = controllerKnob(knobNumber);
        raiseSettingPopup(id, view.name, view.value, view.normalised, knobNumber);
        touched();
    }

    void InterfaceModel::moveSettingFromController(const juce::String& parameterId, int from, int to, float low, float high)
    {
        auto* p = parameter(parameterId);
        if (p == nullptr || from == to || from < 0)
            return;
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p); generic != nullptr && ! generic->isUsedByCurrentType())
        {
            sayUnused(parameterId); // absolute and endless alike (WP26 C3)
            return;
        }
        const float h0 = static_cast<float>(from) / 127.0f, h1 = static_cast<float>(to) / 127.0f;
        auto& place = scaledSettings[parameterId];
        auto turn = [this, p](int steps) { stepParameter(*p, steps, false); };
        if (const int options = optionCount(*p); options >= 2)
            scaleList(place, parameterId, juce::roundToInt(p->getValue() * static_cast<float>(placesOf(*p, options) - 1)), options, h0, h1, turn,
                      low, high);
        else if (const auto* semitone = semitoneDescriptor(*p))
        {
            const float units = semitone->min + p->getValue() * (semitone->max - semitone->min);
            scaleList(place, parameterId, juce::roundToInt(units - semitone->min),
                      juce::roundToInt(semitone->max - semitone->min) + 1, h0, h1, turn, low, high);
        }
        else
            scaleNumber(place, *p, h0, h1, low, high);
        raiseSettingPopup(parameterId, settingName(parameterId), p->getCurrentValueAsText(), p->getValue(), 0);
        touched();
    }

    void InterfaceModel::turnSettingFromController(const juce::String& parameterId, int steps, bool fine, float low, float high)
    {
        auto* p = parameter(parameterId);
        if (p == nullptr || steps == 0)
            return;
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p); generic != nullptr && ! generic->isUsedByCurrentType())
        {
            sayUnused(parameterId); // before, the bare name with "-" (WP26 C3)
            return;
        }
        // 0.35.0 (D669): a range turned round turns the other way; the value stays inside it
        const bool part = low > 1.0e-6f || high < 1.0f - 1.0e-6f;
        stepParameter(*p, high < low ? -steps : steps, fine);
        if (part)
        {
            const float bottom = std::min(low, high), top = std::max(low, high), value = p->getValue();
            if (value < bottom - 1.0e-6f || value > top + 1.0e-6f)
                setFromController(*p, juce::jlimit(bottom, top, value));
        }
        raiseSettingPopup(parameterId, settingName(parameterId), p->getCurrentValueAsText(), p->getValue(), 0);
        touched();
    }

    // ---- Navigation -------------------------------------------------------------------------------

    void InterfaceModel::openHome()
    {
        cancelPendingChoice();
        search.clear(); // Home opens on the playing sound, whatever was searched for (D373)
        refreshMySounds(); // sounds saved, or copied into the folder, since
        currentView = View::home;
        typeList.open = false;
        browser.inCategory = true;
        browser.category = categoryOfPreset(playingPreset());
        const auto& presets = bank[static_cast<std::size_t>(browser.category)].presets;
        const auto at = std::find(presets.begin(), presets.end(), playingPreset());
        browser.row = at == presets.end() ? 1 : static_cast<int>(at - presets.begin()) + 1;
    }

    juce::StringArray InterfaceModel::typeNames() const
    {
        juce::StringArray names;
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(currentSlot().typeId)))
        {
            names = type->choices;
            names.removeRange(coolsynth::parameters::offeredChoices(*type), names.size()); // the spares stay out (1.0)
        }
        return names;
    }

    void InterfaceModel::openTypeList()
    {
        const auto slot = currentSlot();
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(slot.typeId));
        if (type == nullptr)
            return; // Motion's slots have one type
        cancelPendingChoice();
        typeList.open = true;
        typeList.row = type->getIndex() + 1;
    }

    void InterfaceModel::chooseType(int typeIndex)
    {
        if (applyType(currentSlot(), typeIndex))
            pageOfSlot[slotKey(currentSection, slotCursor[static_cast<std::size_t>(currentSection)])] = 0;
    }

    bool InterfaceModel::applyType(const Slot& slot, int typeIndex)
    {
        // the step by the slot's name as it showed, "Type VA" (0.11.0, WP34 bundle 3)
        return changeType(slot.typeId, typeIndex, "Type " + names::nameOf(state, slot.typeId.upToLastOccurrenceOf(".", false, false)));
    }

    bool InterfaceModel::changeType(const juce::String& typeId, int typeIndex, const juce::String& stepName)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(typeId));
        if (type == nullptr)
            return false;
        if (typeIndex == type->getIndex())
            return false;
        const auto prefix = typeId.upToLastOccurrenceOf(".", false, false);
        // a source slot ("pA.g2"): its own file goes unless both types play files (WP15 E4)
        const bool source = prefix.length() == 5 && (prefix.startsWith("pA.g") || prefix.startsWith("pB.g"));
        const int part = prefix.startsWith("pB.") ? 1 : 0, sourceSlot = source ? prefix.getTrailingIntValue() : 0;
        const auto playsFiles = [](const juce::String& name) { return name == "Sample" || name == "Grain"; };
        const bool fileGoes = source && synth.getUserFile(part, sourceSlot).isNotEmpty()
                              && ! (playsFiles(type->getCurrentChoiceName()) && playsFiles(type->choices[typeIndex]));
        typeChangeSaid.clear();
        const auto spot = clip::Spot::ofPrefix(prefix);
        std::vector<int> pinnedHere; // the knobs pinned to the slot's own settings: they go with the old type (WP31)
        for (int k = 0; k < sv::macroCount; ++k)
            if (synth.pinOf(k).parameterId.startsWith(prefix + ".") && synth.pinOf(k).slotType.isNotEmpty())
                pinnedHere.push_back(k);
        int removed = 0;
        juce::String fixed;
        synth.performUndoableEdit(stepName, [&]
        {
            setNormalised(*type, type->convertTo0to1(static_cast<float>(typeIndex)));
            // the new type starts from its own defaults, as a preset would set it
            for (int i = 1; i <= pv::effectParameterCount; ++i) // an effect's P13 to P17 too (0.35.0); none on other slots
                if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(parameter(prefix + ".p" + juce::String(i))))
                    setNormalised(*generic, generic->currentTypeDefault());
            // a file chosen for a sampler is rarely a wavetable, and no other type shows it: let go, Undo brings it back
            if (fileGoes)
                synth.setUserFile(part, sourceSlot, {});
            // a routing's destination is the slot's setting by number: on another type it would move another thing,
            // so the routings that end in the slot go with the old type, as Surge's do (WP15 E3)
            if (spot.has_value())
            {
                removed = clip::removeRoutingsEndingIn(synth, *spot);
                fixed = clip::letFixedConnectionsGo(synth, *spot);
            }
        });
        juce::StringArray said;
        if (fileGoes)
            said.add("your file let go");
        said.add(clip::removedWords(removed));
        said.add(fixed);
        for (const int k : pinnedHere)
            if (synth.pinOf(k).empty())
                said.add("knob " + juce::String(k + 1) + "'s pin went with it");
        said.removeEmptyStrings();
        typeChangeSaid = said.joinIntoString("; ");
        return true;
    }

    void InterfaceModel::setSlotType(int layer, int section, int slot, int typeIndex)
    {
        layer = clampInt(layer, 0, 1);
        const auto slots = slotsOf(clampInt(section, 0, sectionCount - 1), layer);
        if (slot < 0 || slot >= static_cast<int>(slots.size()))
            return;
        if (! applyType(slots[static_cast<std::size_t>(slot)], typeIndex))
            return;
        // as chooseType: the slot opens on its first page again
        pageOfSlot[juce::String(layer) + "." + juce::String(section) + "." + juce::String(slot)] = 0;
        touched();
    }

    void InterfaceModel::beginDrag(juce::RangedAudioParameter& p) { p.beginChangeGesture(); }

    void InterfaceModel::dragTo(juce::RangedAudioParameter& p, float normalised)
    {
        p.setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, normalised));
    }

    void InterfaceModel::endDrag(juce::RangedAudioParameter& p) { p.endChangeGesture(); }

    void InterfaceModel::nudge(juce::RangedAudioParameter& p, float byNormalised)
    {
        synth.setAsJoinedStep(p, p.getValue() + byNormalised, nudgeJoinMilliseconds);
    }

    void InterfaceModel::resetToDefault(juce::RangedAudioParameter& p)
    {
        // a slot's setting answers its type's start (GenericSlotParameter::getDefaultValue, WP15 E1)
        // a pinned knob or a default (WP31): its setting's start, written to the knob so its lane records it
        setNormalised(p, stepRuleOf(p).getDefaultValue());
    }

    void InterfaceModel::refuse(const juce::String& words)
    {
        notice = words;
        importantNotice = true;
        noticeFor = 6000;
        ++notices;
    }

    void InterfaceModel::say(const juce::String& words)
    {
        notice = words;
        importantNotice = false;
        noticeFor = 4000;
        ++notices;
    }

    void InterfaceModel::sayForController(const juce::String& words)
    {
        notice = words;
        importantNotice = true;
        noticeFor = 2000;
        ++notices;
    }

    void InterfaceModel::sayNothingHere(int knobNumber)
    {
        const auto page = controllerPage();
        int settings = 0;
        for (const auto& id : page.ids)
            settings += id.isNotEmpty() ? 1 : 0;
        // "Phaser 1": the card's name alone where it has one page
        const auto card = controllerPageCount() > 1 ? page.name : page.name.upToLastOccurrenceOf(" ", false, false);
        const auto knob = "Knob " + juce::String(knobNumber);
        raisePopup(knob, "Nothing here", 0.0f, false, knobNumber);
        sayForController(knob + ": nothing on " + (card.isNotEmpty() ? card : page.name) + ", it has " + juce::String(settings)
                         + (settings == 1 ? " setting" : " settings"));
    }

    void InterfaceModel::raiseSettingPopup(const juce::String& parameterId, const juce::String& givenName, const juce::String& givenValue,
                                           float normalised, int control)
    {
        auto name = givenName;
        auto value = givenValue;
        // one of the eight knobs (WP31): "1 Cutoff" over its value and where it points, "5 Glide A" over "0.0 ms
        // Default", a free 1 to 4 "Knob 3" over "Free"
        if (parameterId.length() == 6 && parameterId.startsWith("macro"))
        {
            const int knob = parameterId.getLastCharacter() - '0';
            const auto kind = knobKind(knob);
            if (kind == KnobKind::free && knob <= 4)
            {
                raisePopup("Knob " + juce::String(knob), "Free", normalised, false, control);
                sayForController("Knob " + juce::String(knob) + ": Free" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "idle: "
                                 + idleOf(parameterId).words());
                return;
            }
            name = juce::String(knob) + " " + knobName(knob);
            if (kind == KnobKind::defaultPin)
                value = (value + " Default").substring(0, 18).trimEnd();
            else if (auto* target = kind == KnobKind::pin ? knobTarget(knob) : nullptr; target != nullptr && ! idleOf(parameterId).idle())
                if (const auto where = settingWhere(target->getParameterID()); where.isNotEmpty())
                    value = (value + " " + where).substring(0, 18).trimEnd();
        }
        const auto idle = idleOf(parameterId);
        if (! idle.idle())
        {
            raisePopup(name, value, normalised, false, control);
            return;
        }
        raisePopup(name, (value + " " + idle.reason).substring(0, 18).trimEnd(), normalised, false, control);
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        sayForController(name + ": " + value + dot + "idle: " + idle.words());
    }

    void InterfaceModel::sayUnused(const juce::String& parameterId)
    {
        auto* type = parameter(parameterId.upToLastOccurrenceOf(".", false, false) + ".type");
        const auto typeName = type != nullptr ? type->getCurrentValueAsText() : juce::String();
        raisePopup("Learned control", "Nothing here", 0.0f, false, 0);
        sayForController("Learned control: nothing here, " + (typeName.isNotEmpty() ? typeName : juce::String("this type")) + " has no setting there");
    }

    bool InterfaceModel::isLocked(const juce::RangedAudioParameter& p) const { return synth.isLocked(p.paramID); }

    juce::String InterfaceModel::lockElsewhere(const juce::RangedAudioParameter& p) const
    {
        // WP15 E7: a lock that waits for another type than the slot holds
        if (synth.isLocked(p.paramID))
            return {};
        const auto type = synth.lockedOnType(p.paramID);
        return type.isNotEmpty() ? "locked on " + type : juce::String();
    }

    juce::String InterfaceModel::lockedName(const juce::String& id) const
    {
        auto* p = parameter(id);
        if (p == nullptr)
            return {};
        const auto type = synth.lockedOnType(id);
        if (synth.isLocked(id) || type.isEmpty())
            return pv::settingNameOf(*p);
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p))
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameter(id.upToLastOccurrenceOf(".", false, false) + ".type")))
                if (const auto name = generic->nameForType(choice->choices.indexOf(type)); name.isNotEmpty())
                    return name + " (" + type + ")";
        return pv::settingNameOf(*p);
    }

    void InterfaceModel::asJoinedStep(const void* key, const std::function<void()>& edit)
    {
        synth.runAsJoinedStep(key, nudgeJoinMilliseconds, edit);
    }

    void InterfaceModel::setFromController(juce::RangedAudioParameter& p, float value)
    {
        // WP15 E8: a controller's moves of one setting within 300 ms of each other are one undo step, as the wheel's
        synth.setAsJoinedStep(p, juce::jlimit(0.0f, 1.0f, value), nudgeJoinMilliseconds);
    }

    void InterfaceModel::touched() noexcept
    {
        ++changeCount;
        synth.structureChanged();
    }

    void InterfaceModel::turnMain(int steps)
    {
        if (steps == 0)
            return;
        mainTurns += steps;
        cancelPendingChoice();
        if (typeList.open)
            typeList.row = clampInt(typeList.row + steps, 0, typeNames().size());
        else if (currentView == View::home)
        {
            if (currentLivePage == layersPage)
                layerAction = clampInt(layerAction + steps, 0, layerActionNames().size() - 1);
            else
                moveBrowser(steps);
        }
        else
        {
            const int count = static_cast<int>(slotsOf(currentSection).size());
            auto& cursor = slotCursor[static_cast<std::size_t>(currentSection)];
            cursor = clampInt(cursor + steps, 0, count - 1);
        }
        touched();
    }

    void InterfaceModel::pressMain()
    {
        if (typeList.open)
        {
            if (typeList.row > 0)
                chooseType(typeList.row - 1);
            typeList.open = false; // ‹ Back keeps the type
        }
        else if (pendingChoice.has_value())
            commitPendingChoice(); // the instrument a knob shows is read in now (D156)
        else if (currentView == View::home)
        {
            if (currentLivePage == layersPage)
                doLayerAction(layerAction); // (D196)
            else
                pressBrowserRow();
        }
        else
            openTypeList();
        touched();
    }

    void InterfaceModel::moveBrowser(int steps)
    {
        if (! browser.inCategory) // above the rooms: the switch to kinds (D373), "Empty layer" (D194), an edit to go back to (D225)
            browser.category = clampInt(browser.category + steps, synth.hasEditRecall() ? recallRow : emptyRow, static_cast<int>(bank.size()) - 1);
        else
            browser.row = clampInt(browser.row + steps, 0, static_cast<int>(bank[static_cast<std::size_t>(browser.category)].presets.size()));
    }

    void InterfaceModel::pressBrowserRow()
    {
        if (! browser.inCategory && browser.category == recallRow)
        {
            synth.restoreEditRecall(); // the edit back, as it was (D225)
            browser.category = 0;
        }
        else if (! browser.inCategory && browser.category == switchRow)
        {
            browser.byKind = ! browser.byKind; // the same sounds, by what they are or by their rooms (D373)
            refreshMySounds();
            browser.category = switchRow;
        }
        else if (! browser.inCategory && browser.category < 0)
        {
            synth.keepEditForRecall();
            synth.clearLayer(clearTarget()); // "Clear layer A/B" (D194): B while it plays, else A (WP14); one undo step (F4)
        }
        else if (! browser.inCategory)
        {
            browser.inCategory = true;
            const auto& presets = bank[static_cast<std::size_t>(browser.category)].presets;
            const auto at = std::find(presets.begin(), presets.end(), playingPreset());
            browser.row = at == presets.end() ? 1 : static_cast<int>(at - presets.begin()) + 1;
        }
        else if (browser.row == 0)
            leaveCategory(); // ‹ Back to categories
        else
        {
            const int preset = bank[static_cast<std::size_t>(browser.category)].presets[static_cast<std::size_t>(browser.row - 1)];
            if (preset != playingPreset())
                loadPreset(preset);
        }
    }

    void InterfaceModel::pointBrowserAt(int row)
    {
        if (browser.inCategory)
            browser.row = row;
        else
            browser.category = row - 2 - (synth.hasEditRecall() ? 1 : 0); // "Empty layer" first (D194), an edit before it (D225), the switch after (D373)
    }

    void InterfaceModel::turnBrowser(int steps)
    {
        if (steps == 0)
            return;
        moveBrowser(steps);
        touched();
    }

    void InterfaceModel::cursorBrowser(int steps)
    {
        if (steps == 0)
            return;
        moveBrowser(steps);
        // on a sound, it loads at once (D389): the lit row is the lamp's; "‹ Back", the rooms and the rows above them only move
        if (const int sound = browserRowSound(browser.row); browser.inCategory && sound >= 0 && sound != playingPreset())
            loadPreset(sound);
        touched();
    }

    InterfaceModel::KnobsCard InterfaceModel::knobsCard() const
    {
        KnobsCard at;
        if (currentView == View::section)
        {
            if (currentSection == 2)
                return at; // Motion: no card of the rack
            at.layer = currentPart;
            at.section = currentSection;
            at.slot = slotCursor[static_cast<std::size_t>(currentSection)];
        }
        else if (currentLivePage == ampPage || currentLivePage == voicePage)
        {
            at.layer = currentPart;
            at.amp = currentLivePage == ampPage;
            // Home's Voice page: the Voices card (D522), or the EG card when the browse knob put the knobs there
            at.notes = ! at.amp && egHeld;
            at.voices = ! at.amp && ! egHeld;
        }
        return at;
    }

    bool InterfaceModel::controllerSetUp() const
    {
        // 0.9.2: a saved mapping with its keyboard unplugged, or every input off, showed the outline as if one were there
        const auto& setup = coolsynth::midi::ControllerSetup::instance();
        return hardware || (! setup.map().empty() && setup.anyInputOpen());
    }

    bool InterfaceModel::controllerHasKnob(int knob) const
    {
        namespace cm = coolsynth::midi;
        if (knob < 1 || knob > knobsPerPage)
            return false;
        // a knob a learned setting has holds no card's knob: no number on the card (K5); Remove gives it back
        const auto& map = cm::ControllerSetup::instance().map();
        if (hardware)
            return map.settingOver({ cm::ControlId::Kind::cc, 1, cm::minilab3::knobControllers[static_cast<std::size_t>(knob - 1)] }) == nullptr;
        return map.placeHeld(cm::knobPlace(knob));
    }

    bool InterfaceModel::controllerHasFader(int fader) const
    {
        namespace cm = coolsynth::midi;
        if (fader < 1 || fader > 4)
            return false;
        const auto& map = cm::ControllerSetup::instance().map();
        if (hardware)
            return map.settingOver({ cm::ControlId::Kind::cc, 1, cm::minilab3::faderControllers[static_cast<std::size_t>(fader - 1)] }) == nullptr;
        return map.placeHeld(static_cast<cm::Place>(static_cast<int>(cm::Place::fader1) + fader - 1));
    }

    juce::StringArray InterfaceModel::controllerBadgesOf(const juce::String& parameterId) const
    {
        return controllerBadgesOf(juce::StringArray(parameterId)).front();
    }

    std::vector<juce::StringArray> InterfaceModel::controllerBadgesOf(const juce::StringArray& parameterIds) const
    {
        namespace cm = coolsynth::midi;
        std::vector<juce::StringArray> all(static_cast<std::size_t>(std::max(1, parameterIds.size())));
        if (! controllerSetUp())
            return all;
        // its knobs, as the lid and the page hand them out now (K10's hand-off included)
        std::array<juce::String, knobsPerPage> knobIds;
        {
            const auto page = controllerPage();
            for (int k = 1; k <= knobsPerPage; ++k)
                if (controllerHasKnob(k) && controllerKnobParameter(k) != nullptr)
                    knobIds[static_cast<std::size_t>(k - 1)] = page.ids[static_cast<std::size_t>(k - 1)];
        }
        // its faders: the layers' volumes (0.34.0), FX Mix and the Master's (D184, D228)
        static const char* const faderIds[] { coolsynth::parameters::ids::layerVolumeA, coolsynth::parameters::ids::layerVolumeB,
                                              coolsynth::parameters::ids::volumeFx, coolsynth::parameters::ids::volumeMaster };
        const auto& map = cm::ControllerSetup::instance().map();
        for (int i = 0; i < parameterIds.size(); ++i)
        {
            const auto& id = parameterIds[i];
            auto& badges = all[static_cast<std::size_t>(i)];
            if (id.isEmpty())
                continue;
            for (int k = 1; k <= knobsPerPage; ++k)
                if (knobIds[static_cast<std::size_t>(k - 1)] == id)
                    badges.add(juce::String(k));
            for (int f = 1; f <= 4; ++f)
                if (id == faderIds[f - 1] && controllerHasFader(f))
                    badges.add("F" + juce::String(f));
            // a control learned on this one setting (WP17 B's missing mark): its own number, a MiniLab pad as the pad
            if (const auto* learned = map.linkOf(id))
            {
                const auto& c = learned->control;
                if (c.kind == cm::ControlId::Kind::cc)
                    badges.add("CC" + juce::String(c.number));
                else if (hardware && c.channel == 10 && c.number >= 36 && c.number <= 43)
                    badges.add("P" + juce::String(c.number - 35)); // the MiniLab's pads 1-8 in its DAW program
                else
                    badges.add("N" + juce::String(c.number));
            }
        }
        return all;
    }

    bool InterfaceModel::macroIsFree(int m) const
    {
        // the processor works it out once per change of the structure, the names or the pins (WP31)
        return synth.knobIsFree(m);
    }

    // ---- The eight knobs: pins (0.10.3, WP31) ------------------------------------------------------------------------

    InterfaceModel::KnobKind InterfaceModel::knobKind(int knobNumber) const
    {
        const int k = knobNumber - 1;
        if (! synth.pinOf(k).empty())
            return KnobKind::pin;
        if (synth.defaultPinOf(k).isNotEmpty())
            return KnobKind::defaultPin;
        return synth.knobIsFree(k) ? KnobKind::free : KnobKind::macro;
    }

    juce::RangedAudioParameter* InterfaceModel::knobTarget(int knobNumber) const { return synth.knobTarget(knobNumber - 1); }

    juce::RangedAudioParameter* InterfaceModel::pinTargetOf(int knobNumber) const
    {
        return knobKind(knobNumber) == KnobKind::pin ? synth.knobTarget(knobNumber - 1) : nullptr;
    }

    int InterfaceModel::pinnedKnobOf(const juce::String& parameterId) const { return synth.pinnedKnobOf(parameterId) + 1; }

    juce::String InterfaceModel::knobName(int knobNumber) const
    {
        if (const auto name = synth.knobName(knobNumber - 1); name.isNotEmpty())
            return name;
        return macroIsFree(knobNumber - 1) ? juce::String("Free") : "Macro " + juce::String(knobNumber);
    }

    juce::String InterfaceModel::settingWhere(const juce::String& id, const juce::String& between) const
    {
        const auto join = [&between](const juce::String& a, const juce::String& b) { return a.isEmpty() ? b : a + between + b; };
        const bool layered = id.startsWith("pA.") || id.startsWith("pB.");
        const juce::String layer = layered ? juce::String(id.startsWith("pB.") ? "B" : "A") : juce::String();
        const auto rest = layered ? id.substring(3) : id;
        if (! rest.containsChar('.'))
            return layer;
        const auto slot = rest.upToFirstOccurrenceOf(".", false, false);
        const auto slotPrefix = (layered ? id.substring(0, 3) : juce::String()) + slot;
        if (parameter(slotPrefix + ".type") != nullptr) // the slot's name, "A VA 2", "Master Distortion" (0.11.0, WP34 bundle 3)
            return join(layered ? layer : juce::String("Master"), names::nameOf(state, slotPrefix));
        const auto number = slot.retainCharacters("0123456789");
        if (slot.startsWith("genv"))
            return join(layer, pv::layerEnvelopeName); // 0.16.1: the designer's name; the DAW's too since 0.30.0
        if (slot.startsWith("glfo"))
            return join(layer, "Layer LFO " + number);
        if (slot.startsWith("env")) // the panel's words (0.34.0, D664): "A Amp Env", "A Filter Env", "A Env 3"
            return join(layer, pv::envelopeName(number.getIntValue()));
        if (slot.startsWith("lfo"))
            return join(layer, "Voice LFO " + number);
        return layer;
    }

    const juce::RangedAudioParameter& InterfaceModel::stepRuleOf(const juce::RangedAudioParameter& p)
    {
        if (auto* knob = dynamic_cast<const pv::MacroParameter*>(&p))
            if (auto* target = knob->target())
                return *target;
        return p;
    }

    InterfaceModel::PinTag InterfaceModel::pinTagOf(const juce::String& id) const
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        namespace pids = coolsynth::parameters::ids;
        if (id == pids::brightness || id == pids::space)
            return { "Always", Section::amp };
        // a layer fader's setting is its layer's Layer Volume since 0.34.0 (D664): still the faders' tag
        if (id.startsWith("volume") || id == pids::masterBoost || id == pids::layerVolumeA || id == pids::layerVolumeB)
            return { "Faders", Section::amp };
        if (id.startsWith("part."))
            return { "Layers", Section::amp };
        const bool layered = id.startsWith("pA.") || id.startsWith("pB.");
        const juce::String layer = layered ? juce::String(id.startsWith("pB.") ? "B" : "A") : juce::String("Master");
        const auto rest = layered ? id.substring(3) : id;
        const auto slot = rest.upToFirstOccurrenceOf(".", false, false);
        const bool numbered = slot.length() >= 2 && slot.substring(1).containsOnly("0123456789");
        if (numbered && juce::String("gpif").containsChar(slot[0]))
        {
            const auto section = slot[0] == 'g' ? Section::sources : slot[0] == 'p' ? Section::filters : Section::effects;
            // the slot's name by the one rule, "A · VA 2", "Master · Distortion" (0.11.0, WP34 bundle 3)
            const auto slotPrefix = (layered ? id.substring(0, 3) : juce::String()) + slot;
            return { layer + dot + names::nameOf(state, slotPrefix), section }; // "A · Filter 2" when empty, never a code
        }
        const auto number = slot.retainCharacters("0123456789");
        if (slot.startsWith("genv"))
            return { layer + dot + pv::layerEnvelopeName, Section::modulation };
        if (slot.startsWith("glfo"))
            return { layer + dot + "Layer LFO " + number, Section::modulation };
        if (slot.startsWith("env")) // the cards' words (0.34.0, D664): "A · Amp Env", "A · Filter Env", "A · Env 3"
            return { layer + dot + pv::envelopeName(number.getIntValue()), Section::modulation };
        if (slot.startsWith("lfo"))
            return { layer + dot + "Voice LFO " + number, Section::modulation }; // 0.22.0 (D597)
        if (! layered)
            return { "Always", Section::amp };
        if (slot.startsWith("voice") || slot.startsWith("play"))
            return { layer + dot + "Voices", Section::amp };
        if (rest.startsWith("arp") || slot.startsWith("step"))
            return { layer + dot + "Arp", Section::amp };
        if (slot.startsWith("chord"))
            return { layer + dot + "Chord", Section::amp };
        return { layer + dot + "Amp", Section::amp };
    }

    int InterfaceModel::macroSettingCount(int knobNumber) const
    {
        juce::StringArray targets;
        for (const auto& row : synth.getModRoutings().rows())
            if (row.source == static_cast<int>(sv::macroSource(knobNumber - 1)) && ! row.stale && ! row.bypassed
                && std::abs(row.amount) > 1.0e-6f && row.targetName.isNotEmpty())
                targets.addIfNotAlreadyThere(row.targetName);
        return targets.size();
    }

    juce::String InterfaceModel::knobTag(int knobNumber) const
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        switch (knobKind(knobNumber))
        {
            case KnobKind::pin:
                return pinTagOf(synth.pinOf(knobNumber - 1).parameterId).words;
            case KnobKind::defaultPin:
                return "Default";
            case KnobKind::macro:
            {
                const int n = macroSettingCount(knobNumber);
                return "Macro" + dot + juce::String(n) + (n == 1 ? " setting" : " settings");
            }
            case KnobKind::free:
                break;
        }
        return {};
    }

    juce::String InterfaceModel::pinRowWords(int knobNumber, const juce::String& parameterId) const
    {
        const auto n = juce::String(knobNumber) + "  ";
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        switch (knobKind(knobNumber))
        {
            case KnobKind::free:
                return n + "Free";
            case KnobKind::defaultPin:
                return n + knobName(knobNumber) + dot + "default";
            case KnobKind::macro:
            {
                const int count = macroSettingCount(knobNumber);
                return n + "Replace " + knobName(knobNumber) + dot + "macro, " + juce::String(count) + (count == 1 ? " setting" : " settings");
            }
            case KnobKind::pin:
                break;
        }
        if (synth.pinOf(knobNumber - 1).parameterId == parameterId)
            return n + knobName(knobNumber) + dot + "pinned here " + juce::String(juce::CharPointer_UTF8("\xe2\x9c\x93"));
        return n + "Replace " + knobName(knobNumber) + dot + pinTagOf(synth.pinOf(knobNumber - 1).parameterId).words.replace(dot, " ");
    }

    juce::String InterfaceModel::movedBy(const juce::String& parameterId) const
    {
        auto& routings = synth.getModRoutings();
        juce::StringArray sources;
        for (const auto& row : routings.rows())
            if (row.targetId == parameterId && ! row.stale && ! row.bypassed && std::abs(row.amount) > 1.0e-6f)
                sources.addIfNotAlreadyThere(routings.sourceName(row.layer, row.source));
        sources.removeEmptyStrings();
        if (sources.isEmpty())
            return {};
        const auto last = sources[sources.size() - 1];
        sources.remove(sources.size() - 1);
        return (sources.isEmpty() ? last : sources.joinIntoString(", ") + " and " + last) + (sources.isEmpty() ? " moves it" : " move it");
    }

    int InterfaceModel::pinnedCount() const
    {
        int n = 0;
        for (int k = 1; k <= sv::macroCount; ++k)
            if (const auto kind = knobKind(k); kind == KnobKind::pin || kind == KnobKind::macro)
                ++n;
        return n;
    }

    // ---- A controller's eight knobs: pages of 8 (WP11 bundle 4, D447, D448) ---------------------------------------------

    InterfaceModel::KnobsCard InterfaceModel::controllerCard() const
    {
        if (! synth.getViewState().lidOpen)
            return {}; // the Editor hidden (the closed lid before 0.25.0, D604): no card in hand, the 8 macros
        return knobsCard();
    }

    juce::String InterfaceModel::cardKey(const KnobsCard& card)
    {
        if (card.none())
            return "macros";
        return juce::String(card.layer) + (card.amp ? ".amp" : card.notes ? ".notes" : card.voices ? ".voices" : "." + juce::String(card.section) + "." + juce::String(card.slot));
    }

    std::vector<InterfaceModel::KnobsCard> InterfaceModel::cardsOf(int layer) const
    {
        std::vector<KnobsCard> cards;
        const bool empty = layerEmpty(layer);
        const auto addSection = [&](int section, int upTo)
        {
            const auto slots = slotsOf(section, layer);
            for (int i = 0; i < std::min(upTo, static_cast<int>(slots.size())); ++i)
                if (! slots[static_cast<std::size_t>(i)].empty)
                    cards.push_back({ layer, section, i, false, false });
        };
        addSection(0, pv::partGeneratorSlots);
        if (! empty)
            cards.push_back({ layer, -1, -1, true, false });
        addSection(1, pv::partProcessorSlots);
        if (! empty)
        {
            cards.push_back({ layer, -1, -1, false, true });
            // D522: the voice settings and the Notes card's arp and chord, in 0.10.3's Notes place after EG, so nothing
            // a controller or the DAW reached then is out of reach (on the panel they are the tab row's read-outs)
            cards.push_back({ layer, -1, -1, false, false, true });
        }
        addSection(3, pv::partInsertSlots);
        return cards;
    }

    std::vector<InterfaceModel::KnobsCard> InterfaceModel::masterCards() const
    {
        std::vector<KnobsCard> cards;
        const auto slots = slotsOf(3, 0);
        for (int i = pv::partInsertSlots; i < static_cast<int>(slots.size()); ++i)
            if (! slots[static_cast<std::size_t>(i)].empty)
                cards.push_back({ 0, 3, i, false, false });
        return cards;
    }

    juce::String InterfaceModel::cardWhere(const KnobsCard& card) const
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        if (card.none())
            return "Macros";
        const juce::String layer = card.layer == 1 ? "B" : "A";
        if (card.amp || card.notes || card.voices)
            return layer + dot + (card.amp ? pv::envelopeName(1) : card.notes ? pv::envelopeName(2) : juce::String("Voices")); // WP34, D522, D664
        const auto slots = slotsOf(card.section, card.layer);
        if (card.slot < 0 || card.slot >= static_cast<int>(slots.size()))
            return layer;
        // the panel's place words, no slot code (0.30.0): "A · Ladder", "A · VA 2", "Master · Reverb", "A · Filter 2"
        return names::placeOf(state, slots[static_cast<std::size_t>(card.slot)].typeId.upToLastOccurrenceOf(".", false, false));
    }

    juce::String InterfaceModel::panelWhere(const KnobsCard& card) const
    {
        if (card.none() || card.amp || card.notes || card.voices)
            return cardWhere(card);
        const auto slots = slotsOf(card.section, card.layer);
        if (card.slot < 0 || card.slot >= static_cast<int>(slots.size()))
            return cardWhere(card);
        return names::placeOf(state, slots[static_cast<std::size_t>(card.slot)].typeId.upToLastOccurrenceOf(".", false, false));
    }

    std::vector<InterfaceModel::KnobPage> InterfaceModel::knobPagesOf(const KnobsCard& card) const
    {
        namespace mk = coolsynth::ui::mainKnobs;
        std::vector<KnobPage> pages;
        if (card.none())
        {
            // the sound's 8 macros, by the sound's names where it has them (D177, D380), else the first four's roles
            KnobPage page { "Macros", {}, {} };
            for (std::size_t m = 0; m < 8; ++m)
            {
                // the knob itself, whatever it holds (WP31: a pin's or a default's turns go through it, so its lane
                // records); its effective name, a Free one "Free" as the panel names it (WP26 C4), else its role
                const auto name = synth.knobName(static_cast<int>(m));
                page.ids[m] = pv::macroParameterId(static_cast<int>(m) + 1);
                page.labels[m] = name.isNotEmpty() ? name
                               : macroIsFree(static_cast<int>(m)) ? juce::String("Free")
                               : (m < 4 ? juce::String(macroRoles[m]) : "Macro " + juce::String(static_cast<int>(m) + 1));
            }
            pages.push_back(std::move(page));
            return pages;
        }
        mk::Settings settings;
        juce::String title;
        if (card.amp)
        {
            settings = mk::ampEgSettings(card.layer); // WP34: the Amp Env card, Env 1 first
            title = pv::envelopeName(1);
        }
        else if (card.notes)
        {
            settings = mk::egSettings(card.layer); // WP34: the Filter Env card (Env 2, with Env Amount) in the Notes card's place
            title = pv::envelopeName(2);
        }
        else if (card.voices)
        {
            // D522: 0.10.3's Notes page whole: Mode, Voices, Glide, Bend, then the sound's arp and chord
            settings = mk::notesSettings(card.layer);
            // 0.34.0 (D665): the layer's Volume, Pan, Transpose and Fine left Amp Env for the Layer lane's Output card;
            // on a controller and in the DAW they follow the Voices pages' last, so every knob before keeps its place
            const auto output = mk::layerSettings(mk::LayerCard::output, card.layer);
            for (const auto& one : output.main)
                if (one.id.isNotEmpty())
                    settings.rest.push_back(one);
            settings.rest.insert(settings.rest.end(), output.rest.begin(), output.rest.end());
            title = "Voices";
        }
        else
        {
            const auto slots = slotsOf(card.section, card.layer);
            if (card.slot < 0 || card.slot >= static_cast<int>(slots.size()) || slots[static_cast<std::size_t>(card.slot)].empty)
                return pages;
            const auto& slot = slots[static_cast<std::size_t>(card.slot)];
            const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
            const auto kind = card.section == 0 ? mk::Kind::source : card.section == 1 ? mk::Kind::filter : mk::Kind::effect;
            // 0.34.0 (D664): Filter 1's pages as its card, without Env Amount, which is the Filter Env card's alone (WP34
            // bundle 2 had it second on P1's)
            settings = mk::settingsOf(state, kind, prefix, slot.typeName);
            title = slot.typeName;
        }
        // the card's own order (WP06, D379): its four main knobs on knobs 1-4, a place it leaves empty left still, then
        // the rest as the unfolded card stands them
        std::vector<mk::Setting> order(settings.main.begin(), settings.main.end());
        order.insert(order.end(), settings.rest.begin(), settings.rest.end());
        for (std::size_t start = 0; start < order.size(); start += static_cast<std::size_t>(knobsPerPage))
        {
            KnobPage page { title + " " + juce::String(static_cast<int>(pages.size()) + 1), {}, {} };
            bool any = false;
            for (std::size_t k = 0; k < static_cast<std::size_t>(knobsPerPage) && start + k < order.size(); ++k)
            {
                page.ids[k] = order[start + k].id;
                page.labels[k] = order[start + k].name;
                any = any || page.ids[k].isNotEmpty();
            }
            if (any)
                pages.push_back(std::move(page));
        }
        return pages;
    }

    int InterfaceModel::controllerPageCount() const { return static_cast<int>(knobPagesOf(controllerCard()).size()); }

    int InterfaceModel::controllerPageIndex() const
    {
        const auto found = controllerPageOf.find(cardKey(controllerCard()));
        const int count = controllerPageCount();
        return count == 0 || found == controllerPageOf.end() ? 0 : clampInt(found->second, 0, count - 1);
    }

    InterfaceModel::KnobPage InterfaceModel::controllerPage() const
    {
        const auto card = controllerCard();
        const auto pages = knobPagesOf(card);
        if (pages.empty())
            return {};
        // K10's hand-off of a free 5 to 8 is the knob's own default now (WP31): the page keeps the eight knobs
        return pages[static_cast<std::size_t>(clampInt(controllerPageIndex(), 0, static_cast<int>(pages.size()) - 1))];
    }

    void InterfaceModel::stepControllerPage(int steps, bool wrap)
    {
        const int count = controllerPageCount();
        if (steps == 0 || count < 2)
            return;
        const int now = controllerPageIndex();
        const int next = wrap ? ((now + steps) % count + count) % count : clampInt(now + steps, 0, count - 1);
        if (next == now)
            return;
        controllerPageOf[cardKey(controllerCard())] = next;
        pageTurns += steps;
        cancelPendingChoice();
        raisePopup("Page", controllerPage().name, static_cast<float>(next) / static_cast<float>(count - 1), false, Popup::pageControl);
        touched();
    }

    juce::RangedAudioParameter* InterfaceModel::controllerKnobParameter(int knobNumber) const
    {
        if (knobNumber < 1 || knobNumber > knobsPerPage)
            return nullptr;
        auto* p = parameter(controllerPage().ids[static_cast<std::size_t>(knobNumber - 1)]);
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p); generic != nullptr && ! generic->isUsedByCurrentType())
            return nullptr;
        return p;
    }

    KnobView InterfaceModel::controllerKnob(int knobNumber) const
    {
        if (knobNumber < 1 || knobNumber > knobsPerPage)
            return viewOf(nullptr, {});
        auto view = viewOf(controllerKnobParameter(knobNumber), controllerPage().labels[static_cast<std::size_t>(knobNumber - 1)]);
        view.role = "knob " + juce::String(knobNumber);
        return view;
    }

    void InterfaceModel::browseKnob(int steps)
    {
        if (steps == 0)
            return;
        if (typeList.open)
        {
            turnMain(steps);
            return;
        }
        const auto& view = synth.getViewState();
        if (! view.lidOpen)
        {
            turnBrowser(steps);
            return;
        }
        if (hardwareShift)
        {
            stepControllerPage(steps, false); // Shift with the browse knob: the pages inside the card (WP11 bundle 4, D448)
            return;
        }
        // the filled cards of the layer in view, in the rack's order, then the master's effects
        const int layer = (view.tab == 2 ? view.lastLayerTab : view.tab) == 1 ? 1 : 0;
        auto cards = cardsOf(layer);
        for (const auto& master : masterCards())
            cards.push_back({ layer, master.section, master.slot, false, false });
        const auto now = knobsCard();
        int index = -1;
        for (std::size_t i = 0; i < cards.size(); ++i)
            if (cards[i] == now)
                index = static_cast<int>(i);
        const int last = static_cast<int>(cards.size()) - 1;
        const int next = index < 0 ? (steps > 0 ? 0 : last) : clampInt(index + steps, 0, last);
        if (next == index)
            return;
        const auto& card = cards[static_cast<std::size_t>(next)];
        if (card.amp || card.notes || card.voices)
        {
            openHomeFor(layer);
            clickPage(card.amp ? ampPage : voicePage);
            if (card.notes)
            {
                egHeld = true; // EG shares Home's Voice page with Voices (D522)
                touched();
            }
        }
        else
            openSlot(layer, card.section, card.slot);
    }

    void InterfaceModel::pressBrowser()
    {
        pressBrowserRow();
        touched();
    }

    void InterfaceModel::clickBrowserRow(int row)
    {
        if (row < 0 || row >= browserList().rows.size())
            return;
        pointBrowserAt(row);
        pressBrowser();
    }

    void InterfaceModel::browserBack()
    {
        if (browser.inCategory)
            leaveCategory();
        touched();
    }

    // ---- The mouse on the screen ---------------------------------------------------------------------

    void InterfaceModel::clickListRow(int row)
    {
        const auto view = list();
        if (row < 0 || row >= view.rows.size())
            return;
        if (typeList.open)
            typeList.row = row;
        else if (currentView == View::home)
        {
            if (currentLivePage == layersPage)
                layerAction = row;
            else
                pointBrowserAt(row);
        }
        else
            return;
        pressMain();
    }

    void InterfaceModel::clickSlot(int slot)
    {
        if (currentView != View::section)
            return;
        cancelPendingChoice();
        const int target = clampInt(slot, 0, static_cast<int>(slotsOf(currentSection).size()) - 1);
        auto& cursor = slotCursor[static_cast<std::size_t>(currentSection)];
        // The slot already chosen, clicked again: its type list, as a press of the main knob (D181).
        if (target == cursor && ! typeList.open)
        {
            openTypeList();
            touched();
            return;
        }
        typeList.open = false;
        cursor = target;
        touched();
    }

    void InterfaceModel::openSlot(int layer, int section, int slot)
    {
        layer = clampInt(layer, 0, 1);
        section = clampInt(section, 0, sectionCount - 1);
        if (currentView == View::section && currentSection == section && currentPart == layer)
        {
            clickSlot(slot); // already there: a slot clicked again opens its type list
            return;
        }
        cancelPendingChoice();
        typeList.open = false;
        currentPart = layer;
        currentView = View::section;
        currentSection = section;
        slotCursor[static_cast<std::size_t>(section)] = clampInt(slot, 0, static_cast<int>(slotsOf(section).size()) - 1);
        touched();
    }

    void InterfaceModel::stepSound(int direction)
    {
        const int playing = playingPreset();
        if (playing < 0 || direction == 0)
            return;
        for (std::size_t c = 0; c < bank.size(); ++c)
        {
            const auto& presets = bank[c].presets;
            const auto found = std::find(presets.begin(), presets.end(), playing);
            if (found == presets.end())
                continue;
            const auto at = static_cast<int>(found - presets.begin()) + (direction > 0 ? 1 : -1);
            if (at < 0 || at >= static_cast<int>(presets.size()))
                return; // at the room's end it stops, as Serum's arrows stay in a folder (D377)
            cancelPendingChoice();
            {
                const int sound = presets[static_cast<std::size_t>(at)];
                const SynthAudioProcessor::PlayersPick pick(synth, sound);
                loadPreset(sound);
            }
            if (browser.inCategory && browser.category == static_cast<int>(c))
                browser.row = at + 1; // the list's cursor follows, on the sound now playing
            touched();
            return;
        }
    }

    void InterfaceModel::openHomeFor(int layer)
    {
        currentPart = clampInt(layer, 0, 1);
        openHome();
        touched();
    }

    void InterfaceModel::takeEnvelopeCard(int layer, bool ampEg)
    {
        layer = clampInt(layer, 0, 1);
        const int page = ampEg ? ampPage : voicePage;
        // the page already there is not opened again (as the chain's Amp chip, Board::openCard)
        if (! (currentView == View::home && currentPart == layer && currentLivePage == page))
        {
            openHomeFor(layer);
            clickPage(page);
        }
        if (egHeld != ! ampEg)
        {
            egHeld = ! ampEg; // EG shares Home's Voice page with Voices (D522)
            touched();
        }
    }

    void InterfaceModel::back()
    {
        // One level up, for a mouse or a computer keyboard (D181): the type list closes, a sound list goes back to
        // the rooms, a section goes Home.
        if (pendingChoice.has_value())
            cancelPendingChoice();
        else if (typeList.open)
            typeList.open = false;
        else if (currentView == View::home)
        {
            if (browser.inCategory)
                leaveCategory();
        }
        else
            openHome();
        touched();
    }

    void InterfaceModel::clickTrail(int item)
    {
        // Each part of the trail does what it names (D181).
        const auto items = trail();
        if (item < 0 || item >= static_cast<int>(items.size()))
            return;
        const auto& clicked = items[static_cast<std::size_t>(item)];
        const bool cursor = clicked.mark == juce::String(juce::CharPointer_UTF8("\xe2\x97\x8e"));
        const bool page = clicked.mark == "5";
        if (cursor)
        {
            pressMain(); // the row or slot the main knob is on: open, load, choose
            return;
        }
        if (page)
        {
            // the next page, round again after the last
            const int count = currentView == View::home && ! typeList.open ? livePageCount : static_cast<int>(currentSlot().pages.size());
            const int now = currentView == View::home && ! typeList.open ? currentLivePage
                                                                          : pageIndexOf(currentSection, slotIndex(currentSection));
            if (count > 1)
                clickPage((now + 1) % count);
            return;
        }
        if (currentView == View::home && ! typeList.open)
        {
            cancelPendingChoice();
            if (item == 0)
                leaveCategory(); // Categories
            else
                browser.inCategory = true;  // the room the list is in
            touched();
            return;
        }
        // In a section: the sound's name goes Home, the section's name closes the type list.
        if (item == 0)
            openHome();
        else
        {
            cancelPendingChoice();
            typeList.open = false;
        }
        touched();
    }

    void InterfaceModel::clickPage(int page)
    {
        if (typeList.open)
            return;
        cancelPendingChoice();
        if (currentView == View::home)
        {
            currentLivePage = clampInt(page, 0, livePageCount - 1);
            egHeld = false; // Home's Voice page clicked is the Voices card (D522)
        }
        else
        {
            const auto slot = currentSlot();
            if (slot.pages.empty())
                return;
            pageOfSlot[slotKey(currentSection, slotCursor[static_cast<std::size_t>(currentSection)])]
                = clampInt(page, 0, static_cast<int>(slot.pages.size()) - 1);
        }
        touched();
    }

    // ---- What to show -----------------------------------------------------------------------------

    ListView InterfaceModel::list() const
    {
        ListView view;
        if (typeList.open)
        {
            const auto slot = currentSlot();
            view.title = "TYPE " + slot.code;
            view.rows.add(juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9 Back")));
            for (const auto& name : typeNames())
                view.rows.add(name == "Off" ? juce::String("Empty") : name);
            view.cursor = typeList.row;
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(slot.typeId)))
                view.used = type->getIndex() + 1;
            view.firstRowIsBack = true;
            return view;
        }
        if (currentView != View::home)
            return view;
        if (currentLivePage == layersPage) // the main knob picks a layer action (D196)
        {
            view.title = "LAYERS";
            view.rows = layerActionNames();
            view.cursor = clampInt(layerAction, 0, view.rows.size() - 1);
            return view;
        }
        return browserList();
    }

    ListView InterfaceModel::browserList() const
    {
        ListView view;
        if (! browser.inCategory)
        {
            view.title = browser.byKind ? "KINDS" : "CATEGORIES";
            // The edited sound another replaced, to go back to (D225), then a way to clear the layer (D194), then the
            // switch between the rooms and the kinds (D373).
            const int extra = synth.hasEditRecall() ? 1 : 0;
            if (extra != 0)
                view.rows.add("Undo: back to " + synth.editRecallName() + " (edited)"); // WP11 (D403)
            view.rows.add("Clear layer " + juce::String(clearTarget() == 0 ? "A" : "B")); // first, to clear the layer (D194, WP11, WP14)
            view.rows.add(browser.byKind ? "Show by room" : "Show by kind");
            for (const auto& category : bank)
                view.rows.add(category.name);
            view.cursor = juce::jlimit(0, view.rows.size() - 1, browser.category + 2 + extra);
            view.used = layerEmpty(soundLayer()) ? extra : categoryOfPreset(playingPreset()) + 2 + extra;
            return view;
        }
        const auto& category = bank[static_cast<std::size_t>(browser.category)];
        view.title = search.isNotEmpty() ? "SEARCH" : category.name.toUpperCase();
        view.rows.add(juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9 Back"))); // WP11 (D403)
        view.pills.emplace_back();
        for (int preset : category.presets)
        {
            view.rows.add(soundName(preset));
            view.pills.push_back(soundPills(preset));
            if (search.isNotEmpty()) // found across the rooms: each with its room beside it (D373)
                view.pills.back().add(preset >= mySoundBase ? juce::String("My Sounds") : coolsynth::presets::getFactoryPreset(preset).category);
            if (preset == playingPreset())
                view.used = view.rows.size() - 1;
        }
        view.cursor = browser.row;
        view.firstRowIsBack = true;
        return view;
    }

    std::vector<TrailItem> InterfaceModel::trail() const
    {
        std::vector<TrailItem> items;
        if (currentView == View::home && ! typeList.open)
        {
            const auto l = list();
            if (currentLivePage == layersPage)
            {
                items.push_back({ "Layers", {}, false });
                items.push_back({ l.rows[l.cursor], juce::String(juce::CharPointer_UTF8("\xe2\x97\x8e")), true });
                return items;
            }
            items.push_back({ "Categories", {}, false });
            if (browser.inCategory)
                items.push_back({ bank[static_cast<std::size_t>(browser.category)].name, {}, false });
            items.push_back({ l.rows[l.cursor], juce::String(juce::CharPointer_UTF8("\xe2\x97\x8e")), true });
            items.push_back({ livePageNames()[currentLivePage], "5", false });
            return items;
        }
        const auto slot = currentSlot();
        items.push_back({ playingPresetName(), {}, false });
        items.push_back({ sectionName(currentSection), {}, false });
        items.push_back({ slot.code + " " + (slot.empty ? juce::String("empty") : slot.typeName),
                          juce::String(juce::CharPointer_UTF8("\xe2\x97\x8e")), true });
        items.push_back({ slot.empty ? juce::String("no pages") : currentPage().name, "5", false });
        return items;
    }

    juce::String InterfaceModel::mainTurnRole() const
    {
        if (typeList.open)
            return "Type";
        if (currentView == View::home)
            return currentLivePage == layersPage ? "Action" : (browser.inCategory ? "Sound" : "Category");
        return "Slot";
    }

    juce::String InterfaceModel::mainPressRole() const
    {
        const juce::String none = juce::String(juce::CharPointer_UTF8("\xe2\x80\x94"));
        if (typeList.open)
            return typeList.row == 0 ? "Back" : "Set";
        if (currentView == View::home)
        {
            if (currentLivePage == layersPage)
                return "Do";
            if (! browser.inCategory)
                return browser.category == recallRow ? juce::String("Restore")
                       : browser.category == switchRow ? juce::String("Switch")
                       : (browser.category < 0 ? (layerEmpty(clearTarget()) ? none : juce::String("Empty")) : juce::String("Open"));
            if (browser.row == 0)
                return "Back";
            const int preset = bank[static_cast<std::size_t>(browser.category)].presets[static_cast<std::size_t>(browser.row - 1)];
            return preset == playingPreset() ? none : juce::String("Load");
        }
        if (pendingChoice.has_value())
            return "Load";
        return currentSlot().typeId.isEmpty() ? none : juce::String("Type");
    }

    juce::String InterfaceModel::pageKnobRole() const
    {
        if (typeList.open)
            return juce::String(juce::CharPointer_UTF8("\xe2\x80\x94"));
        return currentView == View::home ? "Live page" : "Page";
    }

    bool InterfaceModel::loadingInstrument() const { return synth.isLoadingInstrument(); }

    juce::String InterfaceModel::loadingInstrumentName() const
    {
        if (loadingStandIn.has_value())
            return *loadingStandIn;
        if (! loadingInstrument())
            return {};
        // the first Sample slot of a layer that plays: its instrument, or the user's file by its name (D207)
        for (int layer = 0; layer < 2; ++layer)
        {
            if (layerEmpty(layer))
                continue;
            for (int slot = 1; slot <= pv::partGeneratorSlots; ++slot)
            {
                const auto id = juce::String(layer == 0 ? "pA" : "pB") + ".g" + juce::String(slot) + ".p1";
                if (! loadsInstrument(id))
                    continue;
                if (const auto file = synth.getUserFile(layer, slot); file.isNotEmpty())
                {
                    const auto name = file.fromLastOccurrenceOf("/", false, false); // a path in the User folder, a kit's folder or a file
                    return name.containsChar('.') ? name.upToLastOccurrenceOf(".", false, false) : name;
                }
                if (auto* p = parameter(id))
                    return p->getCurrentValueAsText();
            }
        }
        return synth.getPatchName(); // none found: the sound's name
    }

    juce::String InterfaceModel::hint() const
    {
        // The computer too small for the instruments, or one that does not fit: said, never a silent sound (D162).
        const auto warning = coolsynth::synth::v3::SampleLibrary::instance().memoryWarning();
        if (loadingInstrument())
            return warning.isNotEmpty() ? warning
                                        : juce::String(juce::CharPointer_UTF8("Loading the instrument \xc2\xb7 the keys play once Home stops glowing"));
        if (pendingChoice.has_value())
            return juce::String(juce::CharPointer_UTF8("Press \xe2\x97\x8e or click the knob to load it \xc2\xb7 turn on to keep browsing"));
        if (warning.isNotEmpty())
            return warning;
        if (typeList.open)
            return juce::String(juce::CharPointer_UTF8("Turn \xe2\x97\x8e to pick \xc2\xb7 press to set \xc2\xb7 \xe2\x80\xb9 Back on top keeps the type"));
        if (currentView == View::home)
        {
            if (currentLivePage == layersPage)
                return juce::String(juce::CharPointer_UTF8("Turn \xe2\x97\x8e to pick \xc2\xb7 press to do it"));
            if (! browser.inCategory)
                return juce::String(juce::CharPointer_UTF8("Turn \xe2\x97\x8e to pick a category \xc2\xb7 press to open it"));
            if (browser.row == 0)
                return "Press to go back to the categories";
            return mainPressRole() == "Load" ? juce::String("Press to load") : juce::String("Playing now"); // no pad opens anything (D404)
        }
        return currentSlot().empty ? "Empty slot: press for a type" : juce::String();
    }

    DeviceScreen InterfaceModel::deviceScreen() const
    {
        DeviceScreen screen;
        auto position = [](int at, int count) { return count > 1 ? juce::roundToInt(127.0f * static_cast<float>(at) / static_cast<float>(count - 1)) : 0; };
        const auto& view = synth.getViewState();
        if (typeList.open || (currentView == View::home && ! view.lidOpen))
        {
            const auto l = list();
            if (typeList.open)
                screen.line1 = "Type " + currentSlot().code;
            else
                screen.line1 = currentLivePage == layersPage ? juce::String("Layers")
                             : (browser.inCategory ? bank[static_cast<std::size_t>(browser.category)].name : juce::String("Categories"));
            auto row = l.rows[l.cursor];
            if (l.firstRowIsBack && l.cursor == 0)
                row = "< Back";
            if (l.cursor == l.used && ! (! typeList.open && ! browser.inCategory))
                row += " *";
            screen.line2 = row;
            screen.position = position(l.cursor, l.rows.size());
            if (loadingInstrument())
                screen.line1 = "Loading...";
            return screen;
        }
        if (! view.lidOpen)
        {
            // the Editor hidden (the closed lid before 0.25.0, D604: no card in hand): the browse knob scrolls the sound
            // list (D411), so the screen shows it, as Home's list
            const auto l = browserList();
            screen.line1 = loadingInstrument() ? juce::String("Loading...")
                         : pendingChoice.has_value() ? juce::String("Press to load")
                         : browser.inCategory && browser.category >= 0 && browser.category < static_cast<int>(bank.size())
                               ? bank[static_cast<std::size_t>(browser.category)].name : juce::String("Categories");
            if (l.rows.isEmpty())
                return screen;
            const int cursor = clampInt(l.cursor, 0, l.rows.size() - 1);
            auto row = l.firstRowIsBack && cursor == 0 ? juce::String("< Back") : l.rows[cursor];
            if (cursor == l.used && browser.inCategory)
                row += " *";
            screen.line2 = row;
            screen.position = position(cursor, l.rows.size());
            return screen;
        }
        // the lid open (D448): line 1 the card the knobs hold and its page, line 2 the setting turning or the slot; no
        // section names (WP11 bundle 4)
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const auto card = controllerCard();
        juce::String where = "Macros", slotWords = "8 macros";
        if (! card.none())
        {
            const juce::String layer = card.layer == 1 ? "B" : "A";
            if (card.amp || card.notes || card.voices)
                where = slotWords = card.amp ? pv::envelopeName(1) : card.notes ? pv::envelopeName(2) : juce::String("Voices"); // WP34, D522, D664
            else if (const auto slots = slotsOf(card.section, card.layer); card.slot >= 0 && card.slot < static_cast<int>(slots.size()))
            {
                const auto& slot = slots[static_cast<std::size_t>(card.slot)];
                where = slot.empty ? juce::String("empty") : slot.typeName;
                // the slot by the panel's name, no code (0.30.0): "VA 2", "Ladder", "Filter 2" when empty
                slotWords = names::nameOf(state, slot.typeId.upToLastOccurrenceOf(".", false, false));
            }
            where = (card.section == 3 && card.slot >= pv::partInsertSlots ? juce::String("Master") : layer) + dot + where;
        }
        const int pages = controllerPageCount();
        const auto pageWords = pages > 1 ? " " + juce::String(controllerPageIndex() + 1) + "/" + juce::String(pages) : juce::String();
        screen.line1 = loadingInstrument() ? juce::String("Loading...")
                     : pendingChoice.has_value() ? juce::String("Press to load")
                                                 : where.substring(0, deviceLine1Chars - pageWords.length()) + pageWords;
        const bool turning = lastPopup.control >= 1 && lastPopup.control <= knobsPerPage && ! lastPopup.fader && popupAt != 0
                          && juce::Time::getMillisecondCounter() - popupAt < turnShownMs;
        if (turning)
        {
            // the value whole where it fits, the name cut before it
            const auto value = lastPopup.value.substring(0, deviceLine2Chars);
            const int room = deviceLine2Chars - value.length() - 1;
            screen.line2 = room > 0 ? lastPopup.name.substring(0, room) + " " + value : value;
        }
        else
            screen.line2 = slotWords.substring(0, deviceLine2Chars);
        std::vector<KnobsCard> cards = card.none() ? std::vector<KnobsCard> {} : cardsOf(card.layer);
        for (const auto& master : masterCards())
            cards.push_back({ card.layer, master.section, master.slot, false, false });
        for (std::size_t i = 0; i < cards.size(); ++i)
            if (cards[i] == card)
                screen.position = position(static_cast<int>(i), static_cast<int>(cards.size()));
        return screen;
    }
}
