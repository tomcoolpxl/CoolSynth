#include "SynthAudioProcessor.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#if defined(__linux__)
 #include <dlfcn.h> // dladdr, dlopen (stayLoaded)
#endif

#include "FullPath.h"
#include "interface/ControllerInput.h"
#include "interface/MiniLab3Driver.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/GlobalParameterBindings.h"
#include "parameters/ParameterIDs.h"
#include "parameters/ParameterLayout.h"
#include "BuildInfo.h"
#include "diagnostics/AudioThreadAlarm.h"
#include "diagnostics/FlightRecorder.h"
#include "plugin/SampleChoices.h"
#include "interface/InterfaceModel.h"
#include "presets/EgIntConversion.h"
#include "presets/EqConversion.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/PatchState.h"
#include "presets/SampleKeys.h"
#include "standalone/SettingsStore.h"
#include "synth/v3/AudioWorkers.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/FileNoteNames.h"
#include "synth/v3/FolderPlay.h"
#include "synth/v3/UserLibrary.h"
#include "screen/WebEditor.h"

namespace
{
    std::atomic<int> liveProcessors { 0 }; // CoolSynths alive in this program (the controller setup's timers)

    /** Linux: the plugin's library stays in memory until the program ends, as Qt loads its plugins (RTLD_NODELETE).
        JUCE's threads are detached: stopThread returns when run() has ended, while the thread still runs the end of
        JUCE's entry function, in this library. The engine's singletons stop theirs in static destructors and JUCE
        its own timer thread at its shutdown, both just before a host's dlclose unmapped the library, so a thread
        could still be in it: pluginval's SIGSEGV after its last test. macOS never unmaps a bundle with Objective-C,
        and Windows' FreeLibrary waits for a thread's exit under the loader lock; Linux alone unmapped. A host's
        dlclose now leaves the library mapped and its statics run at the program's end. Once a program. */
    void stayLoaded()
    {
       #if defined(__linux__)
        static const bool done = []
        {
            Dl_info info {};
            if (dladdr(reinterpret_cast<const void*>(&stayLoaded), &info) == 0 || info.dli_fname == nullptr)
                return false;
            // RTLD_NOLOAD: the library already loaded, its count raised and never to be unloaded
            return dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE) != nullptr;
        }();
        juce::ignoreUnused(done);
       #endif
    }

    using MacroNames = std::array<juce::String, coolsynth::synth::v3::macroCount>;

    MacroNames splitNames(const juce::String& text)
    {
        MacroNames names {};
        const auto parts = juce::StringArray::fromTokens(text, ",", "");
        for (int i = 0; i < std::min(static_cast<int>(names.size()), parts.size()); ++i)
            names[static_cast<std::size_t>(i)] = parts[i];
        return names;
    }

    juce::String joinNames(const MacroNames& names)
    {
        juce::StringArray all;
        for (const auto& n : names)
            all.add(n.replaceCharacter(',', ' '));
        return all.joinIntoString(",");
    }

    /** Macro 1 to 8 as 0 to 7 from a routing's source (a ModSource's number), or -1 for another source. */
    int macroOfSource(int source) noexcept
    {
        namespace sv3 = coolsynth::synth::v3;
        for (int k = 0; k < sv3::macroCount; ++k)
            if (source == static_cast<int>(sv3::macroSource(k)))
                return k;
        return -1;
    }

    /** A layer's setting that names a source a macro can be: a matrix row's or an effect route's source or "scaled by". */
    bool isRoutingSourceId(const juce::String& id, const juce::String& layerPrefix)
    {
        if (! id.startsWith(layerPrefix))
            return false;
        const auto rest = id.substring(layerPrefix.length());
        return (rest.startsWith("mod") || rest.startsWith("fx")) && (rest.endsWith(".src") || rest.endsWith(".via"));
    }

    inline constexpr char apvtsParameterChildType[] = "PARAM";
    inline constexpr char apvtsParameterIdProperty[] = "id";
    inline constexpr char apvtsParameterValueProperty[] = "value";

    // A Sample slot's instrument by name (WP15 bundle 7): "pA.g1" and on, each slot's type and first setting
    struct SampleSlot
    {
        bool layerB = false;
        int slot = 0;
        juce::String prefix;
        juce::AudioParameterChoice* type = nullptr;
        juce::RangedAudioParameter* first = nullptr;
        [[nodiscard]] bool isSample(int choice) const { return type != nullptr && type->choices[choice] == "Sample"; }
    };

    std::vector<SampleSlot> sampleSlots(const juce::AudioProcessorValueTreeState& apvts)
    {
        std::vector<SampleSlot> slots;
        for (const bool b : { false, true })
            for (int slot = 1;; ++slot)
            {
                SampleSlot s { b, slot, juce::String(b ? "pB.g" : "pA.g") + juce::String(slot), nullptr, nullptr };
                s.type = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(s.prefix + ".type"));
                s.first = apvts.getParameter(s.prefix + ".p1");
                if (s.type == nullptr || s.first == nullptr)
                    break;
                slots.push_back(s);
            }
        return slots;
    }

    /** The parameter state with its Sample slots' instruments by name beside the fractions: a SAMPLES child, none when
        no slot plays a Sample. */
    void addSampleNames(const juce::AudioProcessorValueTreeState& apvts, juce::XmlElement& state)
    {
        namespace keys = coolsynth::presets::sampleKeys;
        juce::XmlElement* names = nullptr;
        for (const auto& s : sampleSlots(apvts))
            if (s.isSample(s.type->getIndex()))
            {
                if (names == nullptr)
                    names = state.createNewChildElement(keys::tag);
                names->setAttribute(keys::keyOf(s.layerB, s.slot), keys::nameAt(s.first->getValue()));
            }
    }

    /** Each knob's own value in the parameter state (WP31): a knob that is a pin or shows a default answers the host
        with its setting's value, which the parameter tree follows; the state keeps the macro's own, which the sound's
        routings read once the knob is a macro again. */
    void keepOwnMacroValues(juce::XmlElement& state,
                            const std::array<coolsynth::parameters::v3::MacroParameter*, coolsynth::synth::v3::macroCount>& knobs)
    {
        for (auto* child : state.getChildWithTagNameIterator(apvtsParameterChildType))
            for (auto* knob : knobs)
                if (knob != nullptr && child->getStringAttribute("id") == knob->paramID)
                    child->setAttribute("value", static_cast<double>(knob->ownValue()));
    }

    inline constexpr char processorStateRootTag[] = "COOLSYNTH_PROCESSOR_STATE";
    inline constexpr char processorStateVersionProperty[] = "formatVersion";
    // 17: the SVF's seven modes, Morph and Character (D233). 18: the sound's 8 macros and its own arp and chord, each
    // layer's Own arp (D375, D380). 19: each envelope's Times (D382). 20: each slot's switch, the sound's kind and a
    // user file's levelling gain (WP10, D415). 21: each source slot's Normalize (D446), and the locked settings ("locks",
    // WP11; none when absent). A state of this version must name every parameter. One of an older version from 21 on
    // (0.9.0's) loads, a setting it does not name at its default (K1): a version that adds a setting raises the number
    // and still opens 0.9.0's projects. Older than 21 or newer is refused, and kept as it came (D375: no migration of
    // the versions before WP07's).
    // 22: a routing's bypass (WP16), optional on load. 23: a Sample slot's choice by name beside its fraction (SAMPLES in
    // the parameter state, REVERT's "sample"; WP15 bundle 7), optional on load: a fraction without one reads 0.9.0's list.
    // 24: each layer's EG Target and Wheel on Global LFO 1 (D582), optional on load: an older state plays them at Cutoff
    // and 0, the sound it had.
    // 25: each layer's Accent, Accent Threshold and Slide (D588), optional on load: off, the sound it had.
    // 26 (0.23.0): each layer's accent per step and the sound's Own Tempo, optional on load (off when absent); EG int
    // towards pitch on its curve and the Diode's Mode, an older state converted on load so it plays as it did
    // (presets/EgIntConversion.h).
    // 27 (0.26.0): each source slot's Tune and Files, optional on load: Off and Kit when absent, the sound it had; a user
    // file's note beside its gain in USER_FILES ("pA_g1_note", "pA_g1_noteBy").
    // 28 (0.27.0): each layer's envelope follower, optional on load: at its defaults when absent, read by nothing.
    // 29 (0.28.0): each source slot's End, optional on load: 100 % when absent, the sound it had.
    // 30 (0.29.0): one arp for the sound, its Div in a new order, Offset, the note loop, a switch per layer, Custom 1 to 3;
    // the layers' own arps and chords, Ratchet, Accent and New patterns gone. An older state's plain arp settings are
    // carried over on load (Rate, Rotation, the note loop); what is gone is not read.
    // 31 (0.31.0): the arp's Layers (A, B, A+B) for the two layer switches, Chord On beside a Chord with no Off, the EG
    // Target's three choices (Cutoff, Pitch, Cutoff + Pitch); an older state converted on load so it plays as it did
    // (the switches to Layers, Off to the switch off, Pitch 2 to Pitch, Cutoff + Pitch 2 to Cutoff + Pitch).
    // 32 (0.33.0): the arp's step lanes and its card's state, each LFO's drawn shape and Smooth (D661).
    // 33 (0.34.0): one volume per layer (D664): the layer faders `volumeA` and `volumeB` gone, each layer's Layer Volume
    // (`mix.level`) the one, on the fader's feel; an older state's fader added into its level on load.
    // 34 (0.35.0): the four-band EQ, an effect slot's P13 to P17; an older state's three-gain EQ (and a route to it)
    // converted on load to the four bands that play it the same (presets/EqConversion.h).
    inline constexpr int processorStateFormatVersion = 34;
    inline constexpr int oldestLoadableStateVersion = 21; // 0.9.0's
    int stateVersionNow = processorStateFormatVersion;    // a later version's number, for tests (K1)
    // 1.0: the oldest format whose CoolSynth can read this project ("readableFrom"). A newer project this version may
    // read loads what this version knows, a setting it does not name at its default, and is handed back to the host as
    // it came until the player edits; a later version raises it only when a stored value's meaning changes, never for an
    // addition (docs/architecture.md, "What 1.0 keeps"). A project without one is readable from its own format alone.
    inline constexpr int processorStateReadableFrom = 34;
    inline constexpr char processorStateReadableFromProperty[] = "readableFrom";
    const juce::String newerProjectNotice = "Project made with a newer CoolSynth version: loaded what this version knows, kept untouched until you edit.";
    const juce::String newerSoundNotice = "Saved with a newer CoolSynth version: loaded what this version knows.";
    inline constexpr char processorStateKindProperty[] = "kind";     // the sound's kind (D415), empty when not known
    inline constexpr char processorStateLocksProperty[] = "locks";   // the locked settings (WP11): "id=type;id=;..."
    inline constexpr char mySoundKindProperty[] = "kind";            // the same in a saved sound's file
    inline constexpr char processorStateMacrosProperty[] = "macros"; // the sound's 8 macro names, comma-separated
    inline constexpr char mySoundMacrosProperty[] = "macros";        // the same in a saved sound's file
    inline constexpr char processorStateProductProperty[] = "product";
    inline constexpr char processorStateStateTypeProperty[] = "stateType";
    inline constexpr char processorStatePatchNameProperty[] = "patchName";
    inline constexpr char processorStateMySoundProperty[] = "mySound"; // the My Sounds file playing, if one (D193)
    inline constexpr char processorStatePatchDirtyProperty[] = "patchDirty";

    // True on a thread while it tells listeners of a pinned knob's or its setting's value (WP31's mirror): the processor's
    // own listener then hands no knob's value on again, nor marks the sound edited by a knob's lane.
    thread_local bool mirroringPins = false;
    struct MirrorScope
    {
        MirrorScope() noexcept : previous(std::exchange(mirroringPins, true)) {}
        ~MirrorScope() noexcept { mirroringPins = previous; }
        bool previous;
    };

    // Sets an atomic flag for the current scope and restores the previous value after.
    struct AtomicFlagScope
    {
        AtomicFlagScope(std::atomic<bool>& flagToSet, bool value) noexcept
            : flag(flagToSet), previous(flagToSet.exchange(value)) {}
        ~AtomicFlagScope() noexcept { flag.store(previous); }
        std::atomic<bool>& flag;
        bool previous;
    };

    std::optional<coolsynth::synth::EngineMidiEvent> makeEngineMidiEvent(const juce::MidiMessage& message,
                                                                         int sampleOffset) noexcept
    {
        using namespace coolsynth::synth;

        EngineMidiEvent event;
        event.sampleOffset = juce::jmax(0, sampleOffset);

        if (message.isNoteOn())
        {
            event.type = EngineMidiEventType::noteOn;
            event.noteNumber = static_cast<uint8_t> (message.getNoteNumber());
            event.value = juce::jlimit(0.0f, 1.0f, message.getFloatVelocity());
            return event;
        }

        if (message.isNoteOff())
        {
            event.type = EngineMidiEventType::noteOff;
            event.noteNumber = static_cast<uint8_t> (message.getNoteNumber());
            return event;
        }

        if (message.isPitchWheel())
        {
            event.type = EngineMidiEventType::pitchBend;
            event.value = juce::jlimit(-1.0f,
                                       1.0f,
                                       static_cast<float> (message.getPitchWheelValue() - 8192) / 8192.0f);
            return event;
        }

        if (message.isControllerOfType(1))
        {
            event.type = EngineMidiEventType::modWheel;
            event.value = static_cast<float> (message.getControllerValue()) / 127.0f;
            return event;
        }

        if (message.isControllerOfType(64))
        {
            event.type = EngineMidiEventType::sustainPedal;
            event.value = message.getControllerValue() >= 64 ? 1.0f : 0.0f;
            return event;
        }

        // Key pressure and the expression pedal (decision D136).
        if (message.isChannelPressure())
        {
            event.type = EngineMidiEventType::channelPressure;
            event.value = static_cast<float> (message.getChannelPressureValue()) / 127.0f;
            return event;
        }

        if (message.isAftertouch())
        {
            event.type = EngineMidiEventType::polyPressure;
            event.noteNumber = static_cast<uint8_t> (message.getNoteNumber());
            event.value = static_cast<float> (message.getAfterTouchValue()) / 127.0f;
            return event;
        }

        if (message.isControllerOfType(11))
        {
            event.type = EngineMidiEventType::expression;
            event.value = static_cast<float> (message.getControllerValue()) / 127.0f;
            return event;
        }

        if (message.isAllNotesOff())
        {
            event.type = EngineMidiEventType::allNotesOff;
            return event;
        }

        if (message.isAllSoundOff())
        {
            event.type = EngineMidiEventType::allSoundOff;
            return event;
        }

        if (message.isResetAllControllers())
        {
            event.type = EngineMidiEventType::resetControllers;
            return event;
        }

        return std::nullopt;
    }

    const juce::XmlElement* findSingleMatchingChild(const juce::XmlElement& parent,
                                                    juce::StringRef tagName) noexcept
    {
        const juce::XmlElement* matchingChild = nullptr;

        for (auto* child : parent.getChildIterator())
        {
            if (!child->hasTagName(tagName))
                continue;

            if (matchingChild != nullptr)
                return nullptr;

            matchingChild = child;
        }

        return matchingChild;
    }

    juce::ValueTree filesTree(const juce::String& text)
    {
        return text.isNotEmpty() ? juce::ValueTree::fromXml(text) : juce::ValueTree();
    }

    juce::String filesText(const juce::ValueTree& files)
    {
        if (! files.isValid() || files.getNumProperties() == 0)
            return {};
        if (const auto xml = files.createXml())
            return xml->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());
        return {};
    }

    /** The user files (USER_FILES as text) with the keys of one layer ("pB_g1", its gain "pB_g1_gainDb") taken from
        `source`'s keys of `from` ("pA_"), every other key kept from `base` (WP14 F2: a load into one layer keeps the
        other layer's own files, and a saved sound's file lands in the layer it is loaded into). */
    juce::String filesMoved(const juce::String& base, const juce::String& source, const juce::String& from, const juce::String& to)
    {
        const auto b = filesTree(base), s = filesTree(source);
        juce::ValueTree out(coolsynth::parameters::v3::userFilesTag);
        for (int i = 0; b.isValid() && i < b.getNumProperties(); ++i)
            if (const auto name = b.getPropertyName(i); ! name.toString().startsWith(to))
                out.setProperty(name, b.getProperty(name), nullptr);
        for (int i = 0; s.isValid() && i < s.getNumProperties(); ++i)
            if (const auto name = s.getPropertyName(i); name.toString().startsWith(from))
                out.setProperty(to + name.toString().substring(from.length()), s.getProperty(name), nullptr);
        return filesText(out);
    }

    /** The two layers' user files swapped. */
    juce::String filesSwapped(const juce::String& text)
    {
        const auto in = filesTree(text);
        juce::ValueTree out(coolsynth::parameters::v3::userFilesTag);
        for (int i = 0; in.isValid() && i < in.getNumProperties(); ++i)
        {
            const auto name = in.getPropertyName(i).toString();
            const auto to = name.startsWith("pA_") ? "pB_" + name.substring(3) : name.startsWith("pB_") ? "pA_" + name.substring(3) : name;
            out.setProperty(to, in.getProperty(in.getPropertyName(i)), nullptr);
        }
        return filesText(out);
    }

    /** A saved state with its two layers swapped, in place: every "pA." setting is "pB." and the other way, each layer's
        files with it, the arp's layer choice A for B, the balance mirrored. A sound of layer B alone loaded into a layer
        is read as a sound of layer A (0.43.0). */
    void swapLayersInState(juce::XmlElement& state)
    {
        for (auto* child : state.getChildIterator())
        {
            if (! child->hasTagName(apvtsParameterChildType)) // USER_FILES, SAMPLES: keyed "pA_g1", "pB_g1_gainDb"
            {
                juce::StringPairArray swapped(false);
                for (int i = 0; i < child->getNumAttributes(); ++i)
                {
                    const auto name = child->getAttributeName(i);
                    swapped.set(name.startsWith("pA_") ? "pB_" + name.substring(3) : name.startsWith("pB_") ? "pA_" + name.substring(3) : name,
                                child->getAttributeValue(i));
                }
                child->removeAllAttributes();
                for (const auto& key : swapped.getAllKeys())
                    child->setAttribute(key, swapped[key]);
                continue;
            }
            const auto id = child->getStringAttribute(apvtsParameterIdProperty);
            if (id.startsWith("pA.") || id.startsWith("pB."))
                child->setAttribute(apvtsParameterIdProperty, (id.startsWith("pA.") ? "pB." : "pA.") + id.substring(3));
            else if (id == coolsynth::parameters::ids::arpLayers)
            {
                namespace choice = coolsynth::parameters::ids::arpLayerChoice;
                const int was = juce::roundToInt(child->getDoubleAttribute(apvtsParameterValueProperty));
                if (was == choice::a || was == choice::b)
                    child->setAttribute(apvtsParameterValueProperty, was == choice::a ? choice::b : choice::a);
            }
            else if (id == coolsynth::parameters::v3::layerBalanceParameterId)
                child->setAttribute(apvtsParameterValueProperty, -child->getDoubleAttribute(apvtsParameterValueProperty));
        }
    }

    /** A value written so that it reads back the same float (Revert's record in a state). */
    juce::String exactText(float value)
    {
        std::array<char, 32> text {};
       #if defined(__APPLE__)
        // Apple's library has the float to_chars from macOS 13.3 and from_chars from 26 only: nine significant digits
        // read back the same float too, and either form reads on either system.
        const int length = std::snprintf(text.data(), text.size(), "%.9g", static_cast<double>(value));
        return juce::String(text.data(), static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(text.size()) - 1, length)));
       #else
        const auto end = std::to_chars(text.data(), text.data() + text.size(), value).ptr;
        return juce::String(text.data(), static_cast<std::size_t>(end - text.data()));
       #endif
    }

    float exactValue(const juce::String& text)
    {
        const auto s = text.trim().toStdString();
       #if defined(__APPLE__)
        return std::strtof(s.c_str(), nullptr);
       #else
        float value = 0.0f;
        std::from_chars(s.data(), s.data() + s.size(), value);
        return value;
       #endif
    }
}

SynthAudioProcessor::SynthAudioProcessor()
    : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , parameters(*this, nullptr, "CoolSynthState", coolsynth::parameters::createParameterLayout())
    , parameterValues(bindParameterPointers(parameters))
    , partParameterValues { coolsynth::parameters::v3::bindPartPointers(parameters, coolsynth::parameters::v3::Part::a),
                            coolsynth::parameters::v3::bindPartPointers(parameters, coolsynth::parameters::v3::Part::b) }
    , partModeValue(parameters.getRawParameterValue(coolsynth::parameters::v3::partModeParameterId))
    , velocitySplitValue(parameters.getRawParameterValue(coolsynth::parameters::v3::velocitySplitParameterId))
    , velocityFadeValue(parameters.getRawParameterValue(coolsynth::parameters::v3::velocityFadeParameterId))
    , layerBalanceValue(parameters.getRawParameterValue(coolsynth::parameters::v3::layerBalanceParameterId))
    , layerDetuneValue(parameters.getRawParameterValue(coolsynth::parameters::v3::layerDetuneParameterId))
    , layerSpreadValue(parameters.getRawParameterValue(coolsynth::parameters::v3::layerSpreadParameterId))
    , masterEffectValues(coolsynth::parameters::v3::bindMasterEffectPointers(parameters))
    , mappedActionBridge(*this)
{
    liveProcessors.fetch_add(1, std::memory_order_relaxed);
    if (madeByHostOrApp())
        stayLoaded();
    for (auto* parameter : getParameters())
    {
        parameter->addListener(this);
        // 0.31.0: a route's Target reads the slot's setting by its name now ("Filter 2 Cutoff")
        if (auto* route = dynamic_cast<coolsynth::parameters::v3::RouteChoiceParameter*>(parameter))
            route->find = [this](const juce::String& id) -> const juce::AudioProcessorParameter* { return parameters.getParameter(id); };
        auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter);
        if (withId != nullptr)
            knownParameterIds.add(withId->paramID);
        slotTypeParameter.push_back(withId != nullptr && withId->paramID.endsWith(".type"));
        // What changes what the panel shows (D380): a routing's source (which macro knobs are free)
        structureParameter.push_back(withId != nullptr
                                     && (isRoutingSourceId(withId->paramID, "pA.") || isRoutingSourceId(withId->paramID, "pB.")));
        // What a change marks edited (D425): its layer's part, or the rest; the faders and the Boost nothing
        {
            namespace ids = coolsynth::parameters::ids;
            const juce::String id = withId != nullptr ? withId->paramID : juce::String();
            unsigned char part = editedGlobal;
            if (id == ids::volumeFx || id == ids::volumeMaster || id == ids::masterBoost)
                part = 0;
            else if (id.startsWith("pA."))
                part = editedA;
            else if (id.startsWith("pB."))
                part = editedB;
            parameterPart.push_back(part);
        }
    }
    // Each setting's index by its id, and its twin in the other layer (Revert's record, Copy, Swap; WP14)
    {
        const auto& all = getParameters();
        for (int i = 0; i < all.size(); ++i)
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[i]))
                indexOfId.emplace(withId->paramID, i);
        slotSettingsOf.resize(static_cast<std::size_t>(all.size()));
        rawValueOf.resize(static_cast<std::size_t>(all.size()), nullptr);
        for (const auto& [id, i] : indexOfId)
        {
            rawValueOf[static_cast<std::size_t>(i)] = parameters.getRawParameterValue(id);
            if (id.endsWith(".type"))
                for (int k = 1; k <= 17; ++k) // an effect's P13 to P17 too (0.35.0)
                    if (const auto own = indexOfId.find(id.dropLastCharacters(5) + ".p" + juce::String(k)); own != indexOfId.end())
                        slotSettingsOf[static_cast<std::size_t>(i)].push_back(own->second);
        }
        otherLayerIndex.assign(static_cast<std::size_t>(all.size()), -1);
        for (const auto& [id, i] : indexOfId)
            if (id.startsWith("pA."))
                if (const auto twin = indexOfId.find("pB." + id.substring(3)); twin != indexOfId.end())
                {
                    otherLayerIndex[static_cast<std::size_t>(i)] = twin->second;
                    otherLayerIndex[static_cast<std::size_t>(twin->second)] = i;
                }
    }
    // 0.23.0: a sound's own tempo, when this build declares its flag (null otherwise: no sound brings its tempo)
    soundOwnTempoValue = parameters.getRawParameterValue(soundOwnTempoId);
    for (auto& layer : heldMacros)
        for (auto& macro : layer)
            macro.store(std::numeric_limits<float>::quiet_NaN());
    for (auto& handle : userSoundHandles)
        handle.store(-1);
    for (auto& note : userSoundNotes)
        note.store(-1.0f);
    soundArpValues = coolsynth::synth::bindArpPointers(parameters); // D380; the only arp since 0.29.0
    soundChordValues = coolsynth::parameters::v3::bindChordPointers(parameters);
    arpLayersValue = parameters.getRawParameterValue(coolsynth::parameters::ids::arpLayers);
    if (auto* learn = parameters.getParameter(coolsynth::parameters::v3::soundChordParameterId("learn")))
        chordLearnIndex = learn->getParameterIndex();
    if (auto* type = parameters.getParameter(coolsynth::parameters::v3::soundChordParameterId("type")))
        chordTypeIndex = type->getParameterIndex();
    if (auto* on = parameters.getParameter(coolsynth::parameters::v3::soundChordParameterId("on")))
        chordOnIndex = on->getParameterIndex();
    for (int m = 0; m < coolsynth::synth::v3::macroCount; ++m)
    {
        macroParameters[static_cast<std::size_t>(m)] = dynamic_cast<coolsynth::parameters::v3::MacroParameter*>(
            parameters.getParameter(coolsynth::parameters::v3::macroParameterId(m + 1)));
        macroValues[static_cast<std::size_t>(m)] = parameters.getRawParameterValue(coolsynth::parameters::v3::macroParameterId(m + 1));
        const auto mi = static_cast<std::size_t>(m);
        macroIndex[mi] = macroParameters[mi] != nullptr ? macroParameters[mi]->getParameterIndex() : -1;
        lastPublished[mi].store(std::numeric_limits<float>::quiet_NaN());
        pendingSince[mi].store(0.0);
        informTarget[mi].store(false);
    }
    bindHostModulation(); // 0.30.0
    parameters.state.addListener(this);
    keyboardState.addListener(this);

    // The plugin's Multi-core choice is the computer's, not the project's (D174); the standalone app applies its own.
    if (inDaw()
        && juce::SystemStats::getEnvironmentVariable("COOLSYNTH_MULTICORE", "1") != "0")
        if (auto& options = pluginOptions(); options.containsKey("multiCore"))
            setMultiCore(options.getBoolValue("multiCore", true));
    // So is its Quality (0.27.0): Standard when never chosen
    if (inDaw())
        setHighQuality(pluginOptions().getIntValue("quality", 0) == 1);
    // So is its velocity curve (D175): the player's keyboard is the computer's.
    if (inDaw())
        setVelocityCurve(pluginOptions().getIntValue("velocityCurve", normalCurve));
    // And so are the new panel's folded rows and compact cards (D375); tests and tools leave the file alone.
    if (madeByHostOrApp())
    {
        coolsynth::ui::restoreViewState(viewState, pluginOptions());
        panelThemeChosen = panelThemeIn(pluginOptions()); // the default when none is saved (0.11.0)
        // new windows open at the WINDOW SIZE chosen on this computer (0.10.1); a project's own kept scale wins on load
        windowSizeChosen = juce::jlimit(75, 200, pluginOptions().getIntValue("panel.windowSize", 100));
        editorScale = windowSizeChosen / 100.0;
        panelValueMarksChosen = pluginOptions().getBoolValue("panel.valueMarks", true);
        previewOnPickChosen = pluginOptions().getBoolValue("browser.preview", false); // D716
        computerKeysChosen = pluginOptions().getBoolValue("keys.computer", true);
        appTempoNow.store(juce::jlimit(40.0, 240.0, pluginOptions().getDoubleValue("app.tempo", 120.0)), std::memory_order_relaxed);
        clockInMode.store(juce::jlimit(0, 2, pluginOptions().getIntValue("clock.in", clockTempoAndTransport)), std::memory_order_relaxed); // 0.23.0
        openingSeen.store(pluginOptions().getBoolValue("opening.shown", false), std::memory_order_relaxed);
    }
    // And so is the controller setup (D211): read once for the app and every plugin in this program.
    if (madeByHostOrApp())
        coolsynth::midi::ControllerSetup::instance().start();

    // A new CoolSynth, in the app or a host, starts on the start sound (D193, D212). Tests and tools (no wrapper) keep the
    // parameters' own defaults. A host's saved project, and the app's state from last time, are loaded after this.
    if (madeByHostOrApp())
        if (const int start = startSoundIndex(); start >= 0)
            applyProgram(start);
    // A host reads the names as soon as the plugin is made: the start sound's macro names are there from the start.
    followMacroNames();
    parameterNamesChanged.store(false, std::memory_order_release);
    programToldToHost = currentProgram; // the host reads the program as it makes the plugin
    // D534: in a host the pins' moves are told off the message thread, as values (JUCE's VST3 wrapper sends a change
    // told on the message thread as an edit of the plugin's own, which a host records; WP31 records none); the app and
    // the tests tell them from the timer
    if (wrapperType != wrapperType_Undefined && wrapperType != wrapperType_Standalone)
        pinTeller = std::make_unique<PinTeller>(*this);
}

int SynthAudioProcessor::startSoundIndex()
{
    for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        if (coolsynth::presets::getFactoryPreset(i).name == startSoundName)
            return i;
    return -1;
}

float SynthAudioProcessor::shapeVelocity(float velocity, int curve) noexcept
{
    // Power curves: Soft lifts the light touches (velocity 32 of 127 plays as 56), Hard holds them back (32 as 14);
    // both leave the softest and the hardest where they are.
    const float v = std::clamp(velocity, 0.0f, 1.0f);
    float shaped = v;
    if (curve == softCurve)
        shaped = std::pow(v, 0.6f);
    else if (curve == hardCurve)
        shaped = std::pow(v, 1.6f);
    return v > 0.0f ? std::max(shaped, 1.0f / 127.0f) : 0.0f;
}

void SynthAudioProcessor::chooseVelocityCurve(int curve)
{
    setVelocityCurve(curve);
    if (rememberVelocityCurve)
        rememberVelocityCurve(velocityCurve());
    else
    {
        pluginOptions().setValue("velocityCurve", velocityCurve());
        pluginOptions().saveIfNeeded();
    }
}

void SynthAudioProcessor::chooseMidiChannel(int channel)
{
    setMidiChannel(channel);
    if (rememberMidiChannel)
        rememberMidiChannel(midiChannel());
}

juce::PropertiesFile& SynthAudioProcessor::pluginOptions()
{
    // %APPDATA%\CoolSynth\plugin.options (macOS: ~/Library/Application Support/CoolSynth): what the plugin
    // remembers on this computer. Message thread. A test instance given its own settings file (COOLSYNTH_SETTINGS_FILE)
    // keeps these beside it, same name with ".options", and leaves the player's alone.
    static juce::PropertiesFile file = []
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "plugin";
        options.filenameSuffix = ".options";
        options.folderName = "CoolSynth";
        options.osxLibrarySubFolder = "Application Support";
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        if (const auto own = coolsynth::standalone::settingsFileFromEnvironment(); own != juce::File())
            return juce::PropertiesFile(own.withFileExtension(".options"), options);
        return juce::PropertiesFile(options);
    }();
    return file;
}

void SynthAudioProcessor::chooseMultiCore(bool on)
{
    setMultiCore(on);
    if (rememberMultiCore)
        rememberMultiCore(on);
    else
    {
        pluginOptions().setValue("multiCore", on);
        pluginOptions().saveIfNeeded();
    }
}

void SynthAudioProcessor::setHighQuality(bool high)
{
    if (highQualityWanted.exchange(high, std::memory_order_relaxed) == high && synthEngine.highQualityPrepared() == high)
        return;
    synthEngine.setHighQuality(high);
    if (! enginePrepared)
        return; // taken up by the next prepareToPlay
    // The voices' rate and the Drive's change only in prepare: prepared again at the host's rate and block, the audio
    // held meanwhile (the wrappers and the app's player output silence while suspended), the new latency told.
    suspendProcessing(true);
    synthEngine.prepare(getSampleRate(), getBlockSize(), getTotalNumOutputChannels());
    setLatencySamples(synthEngine.getLatencySamples());
    suspendProcessing(false);
}

void SynthAudioProcessor::chooseHighQuality(bool high)
{
    setHighQuality(high);
    if (rememberHighQuality)
        rememberHighQuality(high);
    else if (madeByHostOrApp()) // tests and tools leave the computer's file alone
    {
        pluginOptions().setValue("quality", high ? 1 : 0);
        pluginOptions().saveIfNeeded();
    }
}

SynthAudioProcessor::~SynthAudioProcessor()
{
    pinTeller.reset(); // its thread ends before anything it reads goes
    // The last CoolSynth in this program: the controller setup's timers go while JUCE still runs (review of D211).
    if (liveProcessors.fetch_sub(1, std::memory_order_relaxed) == 1)
        coolsynth::midi::ControllerSetup::instance().shutDown();
    keyboardState.removeListener(this);
    parameters.state.removeListener(this);
    for (const auto& retired : retiredUserSounds)
        coolsynth::synth::v3::UserLibrary::instance().release(retired.handle);
    retiredUserSounds.clear();
    for (auto& handle : userSoundHandles)
        if (const int held = handle.exchange(-1); held >= 0)
            coolsynth::synth::v3::UserLibrary::instance().release(held);
    for (auto* parameter : getParameters())
        parameter->removeListener(this);
}

// ---- The user's own sounds (decision D137) ----------------------------------------

void SynthAudioProcessor::setUserFile(int part, int slot, const juce::String& name)
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    auto files = parameters.state.getOrCreateChildWithName(pv3::userFilesTag, nullptr);
    // The last 47 characters: a long path keeps its file's name (D224).
    coolsynth::diag::record(coolsynth::diag::Event::userFile, part, slot, 0.0f, 0.0f, name.trim().getLastCharacters(47).toRawUTF8());
    const auto before = files.getProperty(key).toString();
    if (name.trim().isEmpty())
        files.removeProperty(key, nullptr);
    else
        files.setProperty(key, name.trim().replaceCharacter('\\', '/'), nullptr);
    if (files.getProperty(key).toString() != before)
    {
        files.removeProperty(key + "_gainDb", nullptr); // another file: its levelling is not known (D415)
        files.removeProperty(key + "_note", nullptr);   // nor its note (0.26.0)
        files.removeProperty(key + "_noteBy", nullptr);
        parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads again: a card says the file's name
        if (! applyingPatch.load(std::memory_order_relaxed))
        {
            setEditedParts(editedParts() | (part == 0 ? editedA : editedB)); // a file's choice is an edit of its layer (D425)
            setOwnRecordingDefaults(part, juce::jlimit(1, pv3::partGeneratorSlots, slot), name); // in tune, a folder by its names
            levelUserFile(part, juce::jlimit(1, pv3::partGeneratorSlots, slot)); // and it is measured (WP10 chunk 11)
        }
    }
}

void SynthAudioProcessor::setOwnRecordingDefaults(int part, int slot, const juce::String& name)
{
    // A file the player takes now plays in tune (Tune Auto, 0.26.0); a folder whose files all name a note plays as a
    // keymap, any other as a kit. A sound or a project loaded keeps what it saved (applyingPatch skips this).
    namespace pv3 = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    if (name.trim().isEmpty())
        return;
    const pv3::SlotPath path { part == 0 ? pv3::Part::a : pv3::Part::b, pv3::SlotKind::generator, slot };
    const auto file = sv3::UserLibrary::instance().fileFor(name.trim().replaceCharacter('\\', '/'));
    if (! file.isDirectory())
    {
        if (auto* tune = parameters.getParameter(pv3::tuneParameterId(path)))
            applyNormalizedParameterValue(*tune, 1.0f);
        return;
    }
    if (auto* filesMode = parameters.getParameter(pv3::filesParameterId(path)))
    {
        const auto members = sv3::UserLibrary::kitFiles(file);
        bool allNamed = members.size() >= 2;
        for (const auto& member : members)
            allNamed = allNamed && sv3::fileNames::noteIn(member.getFileNameWithoutExtension()) >= 0;
        applyNormalizedParameterValue(*filesMode, filesMode->convertTo0to1(static_cast<float>(allNamed ? sv3::folderMode::keymap : sv3::folderMode::kit)));
    }
}

// ---- A user file's levelling (WP10 chunk 11, UserFileLevel.h) ---------------------

int SynthAudioProcessor::userFileForm(int part, int slot)
{
    if (getUserFile(part, slot).isEmpty())
        return 0;
    const auto card = coolsynth::samples::cardOf(*this, { part, slot });
    return ! card.has_value() ? 0 : *card == coolsynth::samples::Card::sample ? 1 : 2;
}

void SynthAudioProcessor::levelUserFile(int part, int slot, bool gainToo)
{
    const auto index = static_cast<std::size_t>(part * coolsynth::parameters::v3::partGeneratorSlots + slot - 1);
    const int form = userFileForm(part, slot);
    levelledForm[index] = form;
    const auto name = getUserFile(part, slot);
    if (form == 0)
    {
        levelPending[index].clear(); // a Wavetable's file, or none: not levelled
        return;
    }
    if (leveller == nullptr)
        leveller = std::make_unique<coolsynth::samples::Leveller>();
    levelPending[index] = name;
    const auto file = coolsynth::synth::v3::UserLibrary::instance().fileFor(name);
    leveller->measure(file, form == 1 ? coolsynth::samples::Form::sample : coolsynth::samples::Form::grain,
                      [this, part, slot, index, name, form, gainToo](const coolsynth::samples::Measure& measured)
                      {
                          // only while the slot still plays that file as that form: an answer for a file let go, or
                          // for the slot's other form, is not this slot's
                          if (levelPending[index] == name)
                              levelPending[index].clear();
                          if (getUserFile(part, slot) == name && userFileForm(part, slot) == form)
                          {
                              // a sound saved before Tune keeps its gain when only its note was asked for
                              if (gainToo)
                                  setUserFileGain(part, slot, measured.gainDb);
                              if (measured.read)
                                  setUserFileNote(part, slot, measured.note, measured.noteByName);
                          }
                      });
}

void SynthAudioProcessor::levelUserFilesNow()
{
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 1; slot <= coolsynth::parameters::v3::partGeneratorSlots; ++slot)
        {
            auto& pending = levelPending[static_cast<std::size_t>(part * coolsynth::parameters::v3::partGeneratorSlots + slot - 1)];
            const auto name = std::exchange(pending, {});
            const int form = userFileForm(part, slot);
            if (name.isEmpty() || getUserFile(part, slot) != name || form == 0)
                continue;
            const auto file = coolsynth::synth::v3::UserLibrary::instance().fileFor(name);
            const auto measured = coolsynth::samples::Leveller::measureKept(file, form == 1 ? coolsynth::samples::Form::sample
                                                                                            : coolsynth::samples::Form::grain);
            setUserFileGain(part, slot, measured.gainDb);
            if (measured.read)
                setUserFileNote(part, slot, measured.note, measured.noteByName);
        }
}

void SynthAudioProcessor::followUserFileForms()
{
    if (applyingPatch.load(std::memory_order_relaxed))
        return;
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 1; slot <= coolsynth::parameters::v3::partGeneratorSlots; ++slot)
        {
            const auto index = static_cast<std::size_t>(part * coolsynth::parameters::v3::partGeneratorSlots + slot - 1);
            const int form = userFileForm(part, slot);
            // Tune turned to Auto on a file never measured for its note (a sound saved before Tune, 0.26.0): its note
            // now, once, its gain left as saved
            if (const auto name = getUserFile(part, slot);
                form != 0 && form == levelledForm[index] && name.isNotEmpty() && noteAsked[index] != name
                && getUserFileNote(part, slot) < -1.5 && levelPending[index] != name)
                if (const auto* tune = partParameterValues[static_cast<std::size_t>(part)].generators[static_cast<std::size_t>(slot - 1)].tune;
                    tune != nullptr && tune->load(std::memory_order_relaxed) >= 0.5f)
                {
                    noteAsked[index] = name;
                    levelUserFile(part, slot, false);
                }
            if (form == levelledForm[index])
                continue;
            // a Sample slot turned Grain or back plays its file another way: measured again; a slot that had no file
            // in either form (a Wavetable's, or none) only notes its new form
            if (form != 0 && levelledForm[index] != 0)
                levelUserFile(part, slot);
            else
                levelledForm[index] = form;
        }
}

void SynthAudioProcessor::levelFilesWithoutGain()
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto files = parameters.state.getChildWithName(pv3::userFilesTag);
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
        {
            const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, slot);
            // a file at exactly 0 dB keeps no gain either: measured again from the kept measure, the same answer
            if (getUserFile(part, slot).isNotEmpty() && ! files.hasProperty(key + "_gainDb") && userFileForm(part, slot) != 0
                && levelPending[static_cast<std::size_t>(part * pv3::partGeneratorSlots + slot - 1)] != getUserFile(part, slot))
                levelUserFile(part, slot);
        }
}

void SynthAudioProcessor::noteLevelledForms()
{
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 1; slot <= coolsynth::parameters::v3::partGeneratorSlots; ++slot)
            levelledForm[static_cast<std::size_t>(part * coolsynth::parameters::v3::partGeneratorSlots + slot - 1)] = userFileForm(part, slot);
}

juce::String SynthAudioProcessor::userFilesText() const
{
    const auto files = parameters.state.getChildWithName(coolsynth::parameters::v3::userFilesTag);
    if (! files.isValid() || files.getNumProperties() == 0)
        return {};
    if (const auto xml = files.createXml())
        return xml->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());
    return {};
}

void SynthAudioProcessor::restoreUserFiles(const juce::String& text)
{
    const auto kept = text.isNotEmpty() ? juce::ValueTree::fromXml(text) : juce::ValueTree();
    auto files = parameters.state.getOrCreateChildWithName(coolsynth::parameters::v3::userFilesTag, nullptr);
    for (int i = files.getNumProperties(); --i >= 0;)
        if (const auto name = files.getPropertyName(i); ! kept.isValid() || ! kept.hasProperty(name))
            files.removeProperty(name, nullptr);
    if (kept.isValid())
        for (int i = 0; i < kept.getNumProperties(); ++i)
            files.setProperty(kept.getPropertyName(i), kept.getProperty(kept.getPropertyName(i)), nullptr);
}

namespace
{
    const juce::Identifier arpCardTag { "ARP_CARD" };
}

juce::String SynthAudioProcessor::arpCardView() const
{
    const auto v = parameters.state.getChildWithName(arpCardTag).getProperty("view").toString();
    return v == "enhanced" || v == "folded" ? v : juce::String("normal");
}

juce::String SynthAudioProcessor::arpCardBeforeFold() const
{
    return parameters.state.getChildWithName(arpCardTag).getProperty("before").toString() == "enhanced" ? "enhanced" : "normal";
}

void SynthAudioProcessor::setArpCardView(const juce::String& view, const juce::String& beforeFold)
{
    auto card = parameters.state.getOrCreateChildWithName(arpCardTag, nullptr);
    card.setProperty("view", view, nullptr);
    card.setProperty("before", beforeFold, nullptr);
}

namespace
{
    // 0.39.0: LFO_GRIDS, a property per drawn LFO with its grid set ("pA_lfo1" = 8)
    const juce::Identifier lfoGridsTag { "LFO_GRIDS" };
    juce::Identifier lfoGridKey(const juce::String& lfo) { return juce::Identifier(lfo.replaceCharacter('.', '_')); }
}

int SynthAudioProcessor::lfoGrid(const juce::String& lfo) const
{
    return static_cast<int>(parameters.state.getChildWithName(lfoGridsTag).getProperty(lfoGridKey(lfo), 0));
}

void SynthAudioProcessor::setLfoGrid(const juce::String& lfo, int steps)
{
    parameters.state.getOrCreateChildWithName(lfoGridsTag, nullptr).setProperty(lfoGridKey(lfo), steps, nullptr);
}

// ---- 0.35.0 (D672): the arp's own notes per step ------------------------------------------------------------------

namespace
{
    // ARP_NOTES: a property "s1" to "s16" per step with its own note, "<note> <octave>" (note 0 the lowest held)
    const juce::Identifier arpNotesTag { "ARP_NOTES" };
    constexpr int arpNoteMost = 15; // the 16th held note, the arp's most (maxArpHeldNotes)
    juce::Identifier arpNoteKey(int step) { return juce::Identifier("s" + juce::String(step + 1)); }
}

SynthAudioProcessor::ArpStepNote SynthAudioProcessor::arpStepNote(int step) const
{
    if (! juce::isPositiveAndBelow(step, coolsynth::synth::maxArpSteps))
        return {};
    const auto words = parameters.state.getChildWithName(arpNotesTag).getProperty(arpNoteKey(step)).toString();
    if (words.isEmpty())
        return {};
    const auto parts = juce::StringArray::fromTokens(words, " ", "");
    const int note = parts[0].getIntValue();
    if (parts.size() < 1 || note < 0)
        return {};
    return { juce::jlimit(0, arpNoteMost, note), juce::jlimit(-2, 2, parts[1].getIntValue()) };
}

int SynthAudioProcessor::arpStepNoteCount() const
{
    int count = 0;
    for (int i = 0; i < coolsynth::synth::maxArpSteps; ++i)
        count += arpStepNote(i).note >= 0 ? 1 : 0;
    return count;
}

void SynthAudioProcessor::setArpStepNote(int step, ArpStepNote value, bool undoable)
{
    if (! juce::isPositiveAndBelow(step, coolsynth::synth::maxArpSteps))
        return;
    const auto write = [this, step, value]
    {
        auto notes = parameters.state.getOrCreateChildWithName(arpNotesTag, nullptr);
        if (value.note < 0)
            notes.removeProperty(arpNoteKey(step), nullptr);
        else
            notes.setProperty(arpNoteKey(step), juce::String(juce::jlimit(0, arpNoteMost, value.note)) + " "
                                                      + juce::String(juce::jlimit(-2, 2, value.octave)), nullptr);
        if (notes.getNumProperties() == 0)
            parameters.state.removeChild(notes, nullptr); // none: the sound as one saved before
    };
    if (! undoable)
    {
        write();
        return;
    }
    if (arpStepNote(step) == value)
        return;
    performUndoableEdit("Arp step " + juce::String(step + 1) + (value.note < 0 ? " back to the order" : " note"), [this, &write]
    {
        write();
        setEditedParts(editedParts() | editedGlobal);
    });
}

void SynthAudioProcessor::clearArpStepNotes()
{
    if (arpStepNoteCount() == 0)
        return;
    performUndoableEdit("Clear edits", [this]
    {
        parameters.state.removeChild(parameters.state.getChildWithName(arpNotesTag), nullptr);
        setEditedParts(editedParts() | editedGlobal);
    });
}

void SynthAudioProcessor::refreshArpStepNotes()
{
    for (int i = 0; i < coolsynth::synth::maxArpSteps; ++i)
    {
        const auto own = arpStepNote(i);
        arpStepNoteCodes[static_cast<std::size_t>(i)].store(own.note < 0 ? 0 : 1 + own.note * 8 + own.octave + 2, std::memory_order_relaxed);
    }
    parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads again
}

juce::String SynthAudioProcessor::arpStepNotesText() const
{
    const auto notes = parameters.state.getChildWithName(arpNotesTag);
    if (! notes.isValid() || notes.getNumProperties() == 0)
        return {};
    if (const auto xml = notes.createXml())
        return xml->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());
    return {};
}

void SynthAudioProcessor::restoreArpStepNotes(const juce::String& text)
{
    if (text == arpStepNotesText())
        return;
    parameters.state.removeChild(parameters.state.getChildWithName(arpNotesTag), nullptr);
    if (const auto kept = text.isNotEmpty() ? juce::ValueTree::fromXml(text) : juce::ValueTree(); kept.isValid() && kept.hasType(arpNotesTag))
        parameters.state.appendChild(kept, nullptr);
}

void SynthAudioProcessor::setUserFileGain(int part, int slot, float decibels)
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    auto files = parameters.state.getOrCreateChildWithName(pv3::userFilesTag, nullptr);
    const auto before = files.getProperty(key + "_gainDb");
    if (decibels == 0.0f)
        files.removeProperty(key + "_gainDb", nullptr);
    else
        files.setProperty(key + "_gainDb", decibels, nullptr);
    if (files.getProperty(key + "_gainDb") != before)
        parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads again: Normalize's words give the gain (WP15 bundle 7)
}

void SynthAudioProcessor::setUserFileNote(int part, int slot, double note, bool byName)
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    auto files = parameters.state.getOrCreateChildWithName(pv3::userFilesTag, nullptr);
    const auto before = files.getProperty(key + "_note");
    const auto beforeBy = files.getProperty(key + "_noteBy");
    files.setProperty(key + "_note", note >= 0.0 ? note : -1.0, nullptr); // -1: measured, no note
    if (byName && note >= 0.0)
        files.setProperty(key + "_noteBy", "name", nullptr);
    else
        files.removeProperty(key + "_noteBy", nullptr);
    if (files.getProperty(key + "_note") != before || files.getProperty(key + "_noteBy") != beforeBy)
    {
        refreshUserSounds(); // the note the engine plays from
        parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads again: Tune's words give the note
    }
}

double SynthAudioProcessor::getUserFileNote(int part, int slot) const
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    const auto files = parameters.state.getChildWithName(pv3::userFilesTag);
    return files.hasProperty(key + "_note") ? static_cast<double>(files.getProperty(key + "_note")) : -2.0;
}

bool SynthAudioProcessor::userFileNoteByName(int part, int slot) const
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    return parameters.state.getChildWithName(pv3::userFilesTag).getProperty(key + "_noteBy").toString() == "name";
}

float SynthAudioProcessor::getUserFileGain(int part, int slot) const
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    return static_cast<float>(parameters.state.getChildWithName(pv3::userFilesTag).getProperty(key + "_gainDb", 0.0));
}

bool SynthAudioProcessor::userFileMeasuring(int part, int slot) const
{
    const int s = juce::jlimit(1, coolsynth::parameters::v3::partGeneratorSlots, slot);
    const auto& pending = levelPending[static_cast<std::size_t>(juce::jlimit(0, 1, part) * coolsynth::parameters::v3::partGeneratorSlots + s - 1)];
    return pending.isNotEmpty() && pending == getUserFile(part, s);
}

juce::String SynthAudioProcessor::getUserFile(int part, int slot) const
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, juce::jlimit(1, pv3::partGeneratorSlots, slot));
    return parameters.state.getChildWithName(pv3::userFilesTag).getProperty(key).toString();
}

juce::String SynthAudioProcessor::getUserFileStatus(int part, int slot) const
{
    const auto index = static_cast<std::size_t>(juce::jlimit(0, 1, part) * coolsynth::parameters::v3::partGeneratorSlots
                                                + juce::jlimit(1, coolsynth::parameters::v3::partGeneratorSlots, slot) - 1);
    if (userSoundNames[index].isEmpty())
        return {};
    const int handle = userSoundHandles[index].load();
    if (handle < 0)
        return "too many files in use at once";
    return coolsynth::synth::v3::UserLibrary::instance().problem(handle);
}

juce::String SynthAudioProcessor::missingUserFile(int part, int slot) const
{
    const auto name = getUserFile(part, slot);
    if (name.isEmpty())
        return {};
    const auto file = coolsynth::synth::v3::UserLibrary::instance().fileFor(name);
    return file.exists() ? juce::String() : file.getFullPathName();
}

void SynthAudioProcessor::followMissingFiles(bool now)
{
    if (! now && ++missingFileTicks < 100)
        return; // once a second: it reads the disk
    missingFileTicks = 0;
    int missing = 0;
    for (int part = 0; part < 2; ++part)
        for (int slot = 1; slot <= coolsynth::parameters::v3::partGeneratorSlots; ++slot)
            if (missingUserFile(part, slot).isNotEmpty())
                missing |= 1 << (part * coolsynth::parameters::v3::partGeneratorSlots + slot - 1);
    if (missing != missingFilesSeen)
    {
        missingFilesSeen = missing;
        structureChanged();
    }
}

bool SynthAudioProcessor::loadUserSoundsNow(int timeoutMilliseconds)
{
    refreshUserSounds();
    bool allThere = true;
    for (std::size_t i = 0; i < userSoundHandles.size(); ++i)
        if (userSoundNames[i].isNotEmpty())
            allThere = coolsynth::synth::v3::UserLibrary::instance().waitUntilLoaded(userSoundHandles[i].load(), timeoutMilliseconds) && allThere;
    return allThere;
}

void SynthAudioProcessor::refreshUserSounds()
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto files = parameters.state.getChildWithName(pv3::userFilesTag);
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
        {
            const auto index = static_cast<std::size_t>(part * pv3::partGeneratorSlots + slot - 1);
            const auto key = pv3::userFileKey(part == 0 ? pv3::Part::a : pv3::Part::b, slot);
            const auto name = files.getProperty(key).toString();
            // The file's levelling gain, played by the engine (D235, D425; 0 dB when absent or with no file).
            userSoundGains[index].store(name.isEmpty() ? 0.0f : static_cast<float>(files.getProperty(key + "_gainDb", 0.0)),
                                        std::memory_order_relaxed);
            // The note Tune Auto plays the file from (0.26.0): -1 with no file, none found or not measured.
            userSoundNotes[index].store(name.isEmpty() ? -1.0f : static_cast<float>(static_cast<double>(files.getProperty(key + "_note", -1.0))),
                                        std::memory_order_relaxed);
            if (name == userSoundNames[index])
                continue;
            // The new sound's handle first, so a file both names share stays in memory. (The library and its
            // loader thread start only once a patch names a file.)
            auto& library = coolsynth::synth::v3::UserLibrary::instance();
            const int handle = library.acquire(name);
            const int previous = userSoundHandles[index].exchange(handle);
            // A sound being replaced may ring on (D158): its files are let go only once it has ended.
            if (loadingSound && previous >= 0)
                retiredUserSounds.push_back({ previous, soundGeneration.load(std::memory_order_relaxed) - 1u });
            else
                library.release(previous);
            userSoundNames[index] = name;
        }
}

void SynthAudioProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier&)
{
    if (tree.hasType(coolsynth::parameters::v3::userFilesTag))
        refreshUserSounds();
    if (tree.hasType(arpNotesTag))
        refreshArpStepNotes(); // 0.35.0
}

void SynthAudioProcessor::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& child)
{
    if (child.hasType(coolsynth::parameters::v3::userFilesTag))
        refreshUserSounds();
    if (child.hasType(arpNotesTag))
        refreshArpStepNotes();
}

void SynthAudioProcessor::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& child, int)
{
    if (child.hasType(coolsynth::parameters::v3::userFilesTag))
        refreshUserSounds();
    if (child.hasType(arpNotesTag))
        refreshArpStepNotes();
}

void SynthAudioProcessor::valueTreeRedirected(juce::ValueTree&)
{
    refreshUserSounds(); // a whole new state: a saved sound or a project
    refreshArpStepNotes(); // 0.35.0: and its arp's own notes
    // its files keep the gains it came with; a measure still running was for the state before (WP10 chunk 11)
    if (leveller != nullptr)
        leveller->forget();
    levelPending = {};
    noteAsked = {};
    noteLevelledForms();
}

void SynthAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    startFlightRecorderIfWanted();
    synthEngine.setHighQuality(highQualityWanted.load(std::memory_order_relaxed)); // 0.27.0's Quality
    synthEngine.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    setLatencySamples(synthEngine.getLatencySamples());
    enginePrepared = true;
    clapHost.forgetAll(); // a CLAP host starting the plugin again starts its notes afresh (0.30.0)
    duplicateNotes.prepare(sampleRate);
    samplesSoFar = 0;
    clockIn.prepare(sampleRate); // 0.23.0: the clock's pulses are timed on samplesSoFar, which starts again here
    clockIn.reset();
    clockTempoNow.store(0.0, std::memory_order_relaxed);
    hostWasPlaying = false;
    bounceGaveUp = false;
    phraseMidi.ensureSize(2048); // a preview phrase's notes of a block, never grown on the audio thread
    phrases.reset();
    playersKeys = {};
}

void SynthAudioProcessor::releaseResources()
{
    enginePrepared = false;
    synthEngine.releaseResources();
}

void SynthAudioProcessor::reset()
{
    panicRequested.store(false, std::memory_order_release);
    stopPreviewedPick();
    playersKeys = {};
    synthEngine.restart(); // as freshly prepared, every random number from its seed: a defined start (D222)
    bounceGaveUp = false;
    keyboardDisplayCleared.store(true, std::memory_order_release); // hosts may call this on the audio thread: no lock here
}

void SynthAudioProcessor::pushKey(juce::AbstractFifo& fifo, std::array<KeyEvent, keyQueueSize>& events, KeyEvent event) noexcept
{
    const auto scope = fifo.write(1);
    if (scope.blockSize1 > 0)
        events[static_cast<std::size_t>(scope.startIndex1)] = event;
    else if (scope.blockSize2 > 0)
        events[static_cast<std::size_t>(scope.startIndex2)] = event;
}

void SynthAudioProcessor::handleNoteOn(juce::MidiKeyboardState*, int, int midiNoteNumber, float velocity)
{
    // the opening ends at the first note from anywhere, the panel's keys, the computer's or a MIDI keyboard (0.9.5)
    if (! openingSeen.exchange(true, std::memory_order_relaxed) && isApp() && madeByHostOrApp()
        && juce::MessageManager::existsAndIsCurrentThread())
    {
        pluginOptions().setValue("opening.shown", true);
        pluginOptions().saveIfNeeded();
    }
    if (! clickingLearnKey && chordLearning())
        learnKeys.played.insert(midiNoteNumber);
    if (showingHeardKeys)
        return; // the keyboard only shows what was played elsewhere
    pushKey(clickedKeys, clickedKeyEvents,
            { static_cast<std::uint8_t>(juce::jlimit(0, 127, midiNoteNumber)), static_cast<std::uint8_t>(juce::jlimit(1, 127, juce::roundToInt(velocity * 127.0f))) });
}

void SynthAudioProcessor::handleNoteOff(juce::MidiKeyboardState*, int, int midiNoteNumber, float)
{
    if (showingHeardKeys)
        return;
    pushKey(clickedKeys, clickedKeyEvents, { static_cast<std::uint8_t>(juce::jlimit(0, 127, midiNoteNumber)), 0 });
}

void SynthAudioProcessor::releaseRetiredUserSounds()
{
    const auto oldest = oldestSoundingGeneration.load(std::memory_order_acquire);
    for (auto it = retiredUserSounds.begin(); it != retiredUserSounds.end();)
    {
        if (static_cast<std::int32_t>(it->generation - oldest) < 0) // that sound has ended
        {
            coolsynth::synth::v3::UserLibrary::instance().release(it->handle);
            it = retiredUserSounds.erase(it);
        }
        else
            ++it;
    }
}

void SynthAudioProcessor::showHeardKeys()
{
    const juce::ScopedValueSetter<bool> showing(showingHeardKeys, true);
    if (keyboardDisplayCleared.exchange(false, std::memory_order_acq_rel))
    {
        keyboardState.allNotesOff(0);
        learnKeys.clicked.clear(); // a chord being learned starts afresh
        learnKeys.played.clear();
    }
    // The line over the screen's keys follows any keyboard's notes (D218); the MiniLab's own, only by its driver,
    // which hears the MiniLab itself and not a DAW's played-back notes.
    auto* lineModel = interfaceModel != nullptr && ! interfaceModel->hardwareConnected() ? interfaceModel.get() : nullptr;
    const auto scope = heardKeys.read(heardKeys.getNumReady());
    scope.forEach([&](int index)
    {
        const auto event = heardKeyEvents[static_cast<std::size_t>(index)];
        if (event.velocity > 0)
        {
            keyboardState.noteOn(1, event.note, static_cast<float>(event.velocity) / 127.0f);
            if (lineModel != nullptr)
                lineModel->keyPlayed(event.note);
        }
        else
            keyboardState.noteOff(1, event.note, 0.0f);
    });
}

bool SynthAudioProcessor::pushLiveMidi(const juce::MidiMessage& message) noexcept { return liveMidi.push(message); }

bool SynthAudioProcessor::pushPanelMidi(const juce::MidiMessage& message) noexcept { return panelMidi.push(message); }

bool SynthAudioProcessor::pushToolMidi(const juce::MidiMessage& message) noexcept { return toolMidi.push(message); }

int SynthAudioProcessor::drainLiveMidiForTesting(const std::function<void(const juce::MidiMessage&)>& take)
{
    int count = 0;
    for (auto* queue : { &liveMidi, &panelMidi })
        queue->readAll([&](const LiveMessage& m)
        {
            take(juce::MidiMessage(m.bytes.data(), m.size, 0.0));
            ++count;
        });
    return count;
}

bool SynthAudioProcessor::LiveQueue::push(const juce::MidiMessage& message) noexcept
{
    const int size = message.getRawDataSize();
    if (size <= 0 || size > 3)
        return false; // notes, controllers, bend and pressure only
    const auto scope = fifo.write(1);
    LiveMessage* slot = scope.blockSize1 > 0 ? &messages[static_cast<std::size_t>(scope.startIndex1)]
                      : scope.blockSize2 > 0 ? &messages[static_cast<std::size_t>(scope.startIndex2)] : nullptr;
    if (slot == nullptr)
        return false;
    std::copy_n(message.getRawData(), size, slot->bytes.begin());
    slot->size = static_cast<std::uint8_t>(size);
    slot->milliseconds = juce::Time::getMillisecondCounterHiRes();
    return true;
}

bool SynthAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (!layouts.inputBuses.isEmpty())
        return false;

    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void SynthAudioProcessor::PlayersKeys::hear(const juce::MidiMessage& message) noexcept
{
    const auto channel = static_cast<std::uint16_t>(1u << (std::max(1, message.getChannel()) - 1));
    if (message.isNoteOnOrOff())
    {
        auto& channels = down[static_cast<std::size_t>(message.getNoteNumber() & 127)];
        channels = static_cast<std::uint16_t>(message.isNoteOn() ? channels | channel : channels & ~channel);
        struck = struck || message.isNoteOn();
    }
    else if (message.isControllerOfType(64))
    {
        const bool held = message.getControllerValue() >= 64;
        pedal = static_cast<std::uint16_t>(held ? pedal | channel : pedal & ~channel);
        struck = struck || held;
    }
    else if (message.isResetAllControllers())
        pedal = 0;
    else if (message.isAllNotesOff() || message.isAllSoundOff())
        down.fill(0);
}

void SynthAudioProcessor::InputsHeld::hear(const juce::MidiMessage& message) noexcept
{
    keys.hear(message);
    if (message.isPitchWheel())
        bend = message.getPitchWheelValue() != 8192;
    else if (message.isChannelPressure())
        pressure = message.getChannelPressureValue() > 0;
}

coolsynth::preview::PickGate SynthAudioProcessor::pickGate(const coolsynth::synth::v3::EngineSettings& settings, bool loading, bool arpHolds) const noexcept
{
    coolsynth::preview::PickGate gate;
    const auto a = settings.parts[0].soundGeneration, b = settings.parts[1].soundGeneration;
    gate.sound = static_cast<std::int32_t>(b - a) > 0 ? b : a; // the sound loaded last, as EngineV3::newestCount
    gate.taken = synthEngine.soundCount() == gate.sound;
    gate.loading = loading;
    for (const auto& part : settings.parts)
        for (const auto& generator : part.voice.generators)
            if (const int file = generator.userSound; file >= 0) // the library runs only once a sound names a file
            {
                const auto& library = coolsynth::synth::v3::UserLibrary::instance();
                gate.filesLoading = gate.filesLoading || (library.sample(file) == nullptr && library.wavetable(file) == nullptr
                                                          && library.grains(file) == nullptr);
            }
    // A line that crossed is the preview; and with Arp and Hold on, the arp would hold the phrase's notes for good.
    gate.arpHolds = arpHolds || (gate.taken && synthEngine.arpLineGoesOn());
    gate.refused = playersKeys.playing() || isNonRealtime() || inBypassedBlock;
    gate.milliseconds = juce::Time::getMillisecondCounter();
    return gate;
}

void SynthAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    const coolsynth::diag::AudioBlockScope audioBlock; // the allocation alarm watches this thread now (D161)
    juce::ScopedNoDenormals noDenormals;
    const double blockStartMs = juce::Time::getMillisecondCounterHiRes();
    struct BlockTripwires
    {
        SynthAudioProcessor& owner;
        juce::AudioBuffer<float>& audio;
        double startMs;
        ~BlockTripwires() { owner.checkBlockTripwires(audio, startMs); }
    } tripwires { *this, buffer, blockStartMs };
    buffer.clear();
    blocksPlayed.fetch_add(1, std::memory_order_relaxed); // the app's proof its sound plays (D562)

    // Stop (requestPanic): the keys of this block are dropped, the engine's output fades out over its kill fade (10 ms,
    // at every block size), and then every voice, the arps and the effects' tails end (the click fixes' "Kill fades",
    // C6: the app's own 3 ms fade of the buffer was a cut at a block of 1).
    const bool stopping = panicRequested.exchange(false, std::memory_order_acq_rel);
    if (stopping)
    {
        midiMessages.clear();
        clapHost.releaseAll(); // a CLAP host's notes too, told ended as their voices fade out (0.30.0)
        synthEngine.stopWithFade();
        phrases.reset(); // Stop ends a preview's phrase too
        playersKeys = {};
    }
    playersKeys.struck = false;
    // Back from a host's bypass, whose output was silent: every sound ends, so none resumes mid-wave.
    if (hostBypassed && ! inBypassedBlock)
    {
        hostBypassed = false;
        synthEngine.panic();
    }
    if (std::exchange(bypassStopWanted, false))
        synthEngine.stopWithFade();
    // The pinned knobs and their settings (WP31): a waiting write handed on, before the settings are read, so the block
    // plays what was written; the host is told off this thread (D534: no listener's lock here, tellPinMoves)
    mirrorPins();

    std::array<coolsynth::synth::EngineMidiEvent, coolsynth::synth::maxEngineEventsPerBlock> engineEvents {};
    int engineEventCount = 0;

    // While the sound's sampled instrument is still being read in, a key is ignored rather than played half
    // ready (D154); notes already sounding go on. Checked before the keys, so even the first block of a new
    // preset holds them back.
    const auto& settings = makeEngineSettings();
    // A bounce has the time a live block has not (D222): it waits for those sounds, so every key plays from the first.
    // One that is not there after the wait is not waited for again until the next start.
    if (isNonRealtime() && ! bounceGaveUp)
    {
        const auto waitStarted = juce::Time::getMillisecondCounter();
        if (! coolsynth::synth::v3::EngineV3::waitForSounds(settings, bounceWaitMilliseconds)
            && juce::Time::getMillisecondCounter() - waitStarted >= static_cast<juce::uint32>(bounceWaitMilliseconds))
            bounceGaveUp = true;
    }
    const bool loading = coolsynth::synth::v3::EngineV3::sampledInstrumentPending(settings);
    if (loading != instrumentLoading.load(std::memory_order_relaxed))
    {
        instrumentLoading.store(loading, std::memory_order_relaxed);
        coolsynth::diag::record(coolsynth::diag::Event::message, loading ? 0 : notesHeldBack, 0, 0.0f, 0.0f,
                                loading ? "instrument loading: keys wait" : "instrument ready; keys ignored while loading");
        notesHeldBack = 0;
    }

    // One path for every message: the controller's, the loading gate, the engine's events, the flight recorder, the
    // keyboard's display.
    const int curve = velocityCurve(); // one curve for the whole block
    bool fromPanel = false; // the panel's own messages (its strips): not a keyboard's wheels
    bool fromPhrase = false; // the browser's preview phrase, no key of the player's
    bool fromInputs = false; // the app's MIDI inputs (in a plugin the host's MIDI): what the MIDI channel chooses from
    const int onlyChannel = isApp() ? midiChannel() : 0; // one channel for the whole block, 0 every one
    // 0.23.0: MIDI clock in, Prefs' choice for the whole block; switched off, the follower forgets the clock
    const int clockMode = clockInMode.load(std::memory_order_relaxed);
    if (clockMode == clockOff)
        clockIn.reset();
    auto take = [&](const juce::MidiMessage& message, int samplePosition, bool clicked)
    {
        // A controller's knob, pad or button the setup links goes to the panel, not the sound (D211); while a control
        // is being learned, all of them.
        if (! clicked)
        {
            const std::int64_t time = samplesSoFar + samplePosition;
            const bool otherChannel = fromInputs && onlyChannel != 0 && message.getChannel() != onlyChannel;
            // 0.23.0: a MIDI clock's pulses, Start, Stop, Continue and Song Position go to the clock follower, never to
            // the sound (makeEngineMidiEvent drops them anyway); in time order within each source
            if (message.isMidiClock() || message.isMidiStart() || message.isMidiStop() || message.isMidiContinue()
                || message.isSongPositionPointer())
            {
                if (clockMode == clockOff)
                    return;
                if (message.isMidiClock())
                    clockIn.clock(static_cast<double>(time));
                else if (message.isMidiStart())
                    clockIn.start();
                else if (message.isMidiStop())
                    clockIn.stop();
                else if (message.isMidiContinue())
                    clockIn.proceed();
                else
                    clockIn.songPosition(message.getSongPositionPointerMidiBeat());
                return;
            }
            // The MiniLab's knobs, pads and buttons the host passes on while a CoolSynth here drives it (D211): the
            // driver has them already, and a pad must not play a note. By message, exactly (D216), and only one the
            // driver had from its own port just before: another controller's CC 14 or pad note is not the MiniLab's
            // (WP26 C18).
            namespace ml = coolsynth::midi::minilab3;
            if (coolsynth::ui::MiniLab3Driver::drivenInPlugin() && ml::decode(message).kind != ml::Control::Kind::other
                && coolsynth::ui::MiniLab3Driver::heardFromPort(message))
            {
                if (message.isNoteOn())
                    duplicateNotes.noteTaken(message.getNoteNumber(), time);
                return;
            }
            // 0.22.0 (D596): a program change at the app's own MIDI input steps to that sound of the bank, on the
            // message thread (followProgramChange). A plugin leaves it to its host, which maps it through the VST3
            // program parameter (setCurrentProgram) or the CLAP host's own preset load
            if (message.isProgramChange())
            {
                if (isApp() && ! otherChannel)
                    heardProgram.store(message.getProgramChangeNumber(), std::memory_order_release);
                return;
            }
            using coolsynth::midi::ControllerSetup;
            if (ControllerSetup::wanted(message))
                if (const auto event = coolsynth::midi::toControllerEvent(message))
                    enqueueControllerEvent(*event);
            if (ControllerSetup::takesFromSound(message, ! otherChannel))
            {
                if (message.isNoteOn())
                    duplicateNotes.noteTaken(message.getNoteNumber(), time);
                return;
            }
            // The app's MIDI channel: what came on another one plays nothing and shows nothing. After the clock and the
            // controller setup, which hear every channel.
            if (otherChannel)
                return;
            // The same note again by a second route (FL Studio with a MIDI port set): it plays once (D216).
            if (duplicateNotes.isDuplicate(message, time))
                return;
            // a keyboard's bend and mod wheel reaching the sound: the panel's strips follow them (0.9.5, TODO 41)
            if (! fromPanel)
            {
                if (message.isPitchWheel())
                {
                    heardBend.store(message.getPitchWheelValue(), std::memory_order_relaxed);
                    heardBends.fetch_add(1, std::memory_order_relaxed);
                }
                else if (message.isController() && message.getControllerNumber() == 1)
                {
                    heardMod.store(message.getControllerValue(), std::memory_order_relaxed);
                    heardMods.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
        if (! fromPhrase)
            playersKeys.hear(message);
        if (fromInputs)
            inputsHeld.hear(message);
        if (loading && message.isNoteOn())
        {
            ++notesHeldBack;
            return;
        }
        if (auto event = makeEngineMidiEvent(message, samplePosition))
        {
            event->hostNote = hostNoteTaking; // a CLAP host's note: its voices take its offsets (0.30.0)
            event->audition = fromPhrase; // a latched arp plays it and never keeps it (D719)
            // Every key, from the host, the MiniLab or the screen, through the chosen velocity curve (D175).
            if (event->type == coolsynth::synth::EngineMidiEventType::noteOn && curve != normalCurve)
                event->value = shapeVelocity(event->value, curve);
            // The last slots are kept for what ends sound: a flood of controller moves may lose a move, never a
            // key's release, a pedal's lift or All Notes Off, which would leave a note hanging (D170).
            using Type = coolsynth::synth::EngineMidiEventType;
            const bool ending = event->type == Type::noteOff || event->type == Type::allNotesOff
                             || event->type == Type::allSoundOff || event->type == Type::resetControllers
                             || (event->type == Type::sustainPedal && event->value < 0.5f);
            const int limit = static_cast<int>(engineEvents.size()) - (ending ? 0 : reservedEndingEvents);
            if (engineEventCount < limit)
                engineEvents[static_cast<size_t> (engineEventCount++)] = *event;
            else
                ++eventsDropped;
        }
        if (message.isNoteOn())
        {
            coolsynth::diag::record(coolsynth::diag::Event::noteOn, message.getNoteNumber(), message.getVelocity());
            if (! clicked)
                pushKey(heardKeys, heardKeyEvents, { static_cast<std::uint8_t>(message.getNoteNumber()), message.getVelocity() });
        }
        else if (message.isNoteOff())
        {
            coolsynth::diag::record(coolsynth::diag::Event::noteOff, message.getNoteNumber());
            if (! clicked)
                pushKey(heardKeys, heardKeyEvents, { static_cast<std::uint8_t>(message.getNoteNumber()), 0 });
        }
    };

    // The MIDI channel changed: what the MIDI inputs hold is let go as its keys, pedal, bend and pressure would let it
    // go, for their own releases may come on a channel no longer heard.
    if (std::exchange(midiChannelInUse, onlyChannel) != onlyChannel)
    {
        const auto held = std::exchange(inputsHeld, {});
        duplicateNotes.reset(); // a copy's release it waits for may not come either
        for (int channel = 1; channel <= 16; ++channel)
        {
            const auto bit = 1u << (channel - 1);
            for (int note = 0; note < 128; ++note)
                if ((held.keys.down[static_cast<std::size_t>(note)] & bit) != 0)
                {
                    take(juce::MidiMessage::noteOff(channel, note), 0, true);
                    pushKey(heardKeys, heardKeyEvents, { static_cast<std::uint8_t>(note), 0 }); // and the screen's key up
                }
            if ((held.keys.pedal & bit) != 0)
                take(juce::MidiMessage::controllerEvent(channel, 64, 0), 0, true);
        }
        if (held.bend)
        {
            take(juce::MidiMessage::pitchWheel(1, 8192), 0, true);
            heardBend.store(8192, std::memory_order_relaxed);
            heardBends.fetch_add(1, std::memory_order_relaxed);
        }
        if (held.pressure)
            take(juce::MidiMessage::channelPressureChange(1, 0), 0, true);
    }

    // The screen's Hold (D184): with the arp off it is a sustain pedal held down, sent when it changes.
    {
        const bool sustain = screenHold.load(std::memory_order_relaxed) && ! settings.parts[0].arp.enabled && ! settings.parts[1].arp.enabled;
        if (sustain != screenSustainSent)
        {
            screenSustainSent = sustain;
            take(juce::MidiMessage::controllerEvent(1, 64, sustain ? 127 : 0), 0, true);
        }
    }

    // Keys clicked on the screen, at the block's start (D159).
    {
        const auto clicks = clickedKeys.read(clickedKeys.getNumReady());
        clicks.forEach([&](int index)
        {
            const auto key = clickedKeyEvents[static_cast<std::size_t>(index)];
            take(key.velocity > 0 ? juce::MidiMessage::noteOn(1, key.note, key.velocity) : juce::MidiMessage::noteOff(1, key.note), 0, true);
        });
    }

    // The host's MIDI, and a CLAP host's notes with their ids (0.30.0) in time order with it, MIDI first at a tie
    {
        fromInputs = true;
        const int blockLength = buffer.getNumSamples();
        int next = 0;
        const int count = clapHost.queuedCount();
        const auto takeHostNote = [&](const coolsynth::plugin::ClapHostModulation::QueuedNote& note)
        {
            const int channel = note.channel + 1;
            hostNoteTaking = note.on ? note.handle : 0u;
            take(note.on ? juce::MidiMessage::noteOn(channel, note.key, note.velocity)
                         : juce::MidiMessage::noteOff(channel, note.key, note.velocity),
                 juce::jlimit(0, std::max(0, blockLength - 1), note.time), false);
            hostNoteTaking = 0;
        };
        for (const auto metadata : midiMessages)
        {
            while (next < count && clapHost.queued(next).time < metadata.samplePosition)
                takeHostNote(clapHost.queued(next++));
            take(metadata.getMessage(), metadata.samplePosition, false);
        }
        while (next < count)
            takeHostNote(clapHost.queued(next++));
        clapHost.clearQueue();
        fromInputs = false;
    }

    // The MiniLab's own messages, the panel's keys and the MCP server's moves, one block late, each at its distance from
    // the block before (D159).
    {
        const int blockLength = buffer.getNumSamples();
        const double rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
        const double windowStartMs = blockStartMs - 1000.0 * blockLength / rate;
        for (auto* queue : { &liveMidi, &panelMidi, &toolMidi })
            queue->readAll([&](const LiveMessage& m)
            {
                fromPanel = queue == &panelMidi;
                const int offset = juce::jlimit(0, blockLength - 1, static_cast<int>(std::lround((m.milliseconds - windowStartMs) * rate / 1000.0)));
                take(juce::MidiMessage(m.bytes.data(), m.size, 0.0), offset, false);
            });
        fromPanel = false;
    }

    // The browser's preview phrase (WP10 chunk 10), as keys clicked on the screen are, at the last block's tempo
    phraseMidi.clear();
    {
        const auto holds = [](const auto& part) { return part.arp.enabled && part.arp.latch; };
        const bool arpHolds = std::any_of(settings.parts.begin(), settings.parts.end(), holds);
        const auto gate = pickGate(settings, loading, arpHolds);
        const bool gaveWay = phrases.render(phraseMidi, buffer.getNumSamples(), getSampleRate(), phraseTempo, gate);
        const int before = engineEventCount;
        fromPhrase = true;
        for (const auto metadata : phraseMidi)
            take(metadata.getMessage(), metadata.samplePosition, true);
        fromPhrase = false;
        if (gaveWay)
        {
            // its releases before what it gave way to: the player's key of the same pitch plays, the pedal holds none
            std::rotate(engineEvents.begin(), engineEvents.begin() + before, engineEvents.begin() + engineEventCount);
            if (arpHolds && gate.taken)
                synthEngine.stopWithFade(); // Hold came on under the phrase's notes: all fades out with them
        }
    }

    if (eventsDropped > 0)
    {
        coolsynth::diag::record(coolsynth::diag::Event::eventsDropped, eventsDropped, engineEventCount);
        eventsDropped = 0;
    }

    // The three sources in time order; already nearly so, and an insertion sort neither allocates nor reorders ties.
    for (int i = 1; i < engineEventCount; ++i)
    {
        const auto event = engineEvents[static_cast<std::size_t>(i)];
        int j = i - 1;
        while (j >= 0 && engineEvents[static_cast<std::size_t>(j)].sampleOffset > event.sampleOffset)
        {
            engineEvents[static_cast<std::size_t>(j + 1)] = engineEvents[static_cast<std::size_t>(j)];
            --j;
        }
        engineEvents[static_cast<std::size_t>(j + 1)] = event;
    }

    coolsynth::synth::EngineTransportInfo transportInfo;
    transportInfo.auditionPlays = phrases.inThisBlock();

    if (! juce::JUCEApplicationBase::isStandaloneApp())
    {
        if (auto* hostPlayHead = getPlayHead())
        {
            if (const auto position = hostPlayHead->getPosition())
            {
                if (const auto bpm = position->getBpm())
                {
                    transportInfo.hostHasTempo = true;
                    transportInfo.hostBpm = *bpm;
                }
                if (const auto ppq = position->getPpqPosition())
                {
                    transportInfo.hostHasPpq = true;
                    transportInfo.hostPpqAtBlockStart = *ppq;
                }
                transportInfo.hostIsPlaying = position->getIsPlaying();
            }
        }
    }

    // 0.23.0: MIDI clock in (TODO 25, D235). Where no host gives a tempo (the app, a host without one), a followed clock
    // is the tempo, and with Prefs' Tempo and transport its Start and Stop move the arps and synced LFOs as a DAW's
    // transport does, its pulses giving the beat. A clock silent for 500 ms is let go; the app keeps its last tempo
    // (followClockTempo on the message thread).
    {
        const double blockStart = static_cast<double>(samplesSoFar);
        (void) clockIn.advance(blockStart);
        double followed = 0.0;
        if (clockMode != clockOff && ! transportInfo.hostHasTempo && clockIn.following())
        {
            followed = clockIn.bpm();
            transportInfo.hostHasTempo = true;
            transportInfo.hostBpm = followed;
            if (clockMode == clockTempoAndTransport && clockIn.playing())
            {
                transportInfo.hostIsPlaying = true;
                transportInfo.hostHasPpq = true;
                transportInfo.hostPpqAtBlockStart = clockIn.beatsAt(blockStart);
            }
        }
        clockTempoNow.store(followed, std::memory_order_relaxed);
    }

    // The host's transport starting is a defined start (D222): every random number from its seed, so playing a
    // song from the same place twice sounds the same, and so does bouncing it.
    if (transportInfo.hostIsPlaying && ! hostWasPlaying)
        synthEngine.reseed();
    hostWasPlaying = transportInfo.hostIsPlaying;
    // the preview's tempo from the next block on: the host's while it plays, 120 otherwise (D415)
    phraseTempo = coolsynth::preview::previewTempo(transportInfo.hostIsPlaying && transportInfo.hostHasTempo, transportInfo.hostBpm);

    // The tempo the sound uses: the host's whenever it gives one, playing or stopped, as the arps and synced LFOs do
    // (docs/research/tempo.md found the row showing the internal tempo in a stopped DAW).
    tempoNow.store(transportInfo.hostHasTempo && transportInfo.hostBpm > 0.0 ? static_cast<float>(transportInfo.hostBpm)
                                                                             : internalTempo(),
                   std::memory_order_relaxed);
    synthEngine.setMultiCore(multiCoreWanted.load(std::memory_order_relaxed) && ! isNonRealtime());
    synthEngine.carryArpLineSince(settingsCarrySince[static_cast<std::size_t>(liveSettings)]);
    synthEngine.render(buffer,
                       std::span<const coolsynth::synth::EngineMidiEvent>(engineEvents.data(),
                                                                          static_cast<size_t> (engineEventCount)),
                       settings,
                       transportInfo);
    if (stopping)
        keyboardDisplayCleared.store(true, std::memory_order_release); // the engine's fade ends every sound
    clapHost.endFinishedNotes(synthEngine); // a CLAP host's notes no voice holds and whose key is up have ended (0.30.0)
    oldestSoundingGeneration.store(synthEngine.oldestSoundingGeneration(), std::memory_order_release);
    arpLineKnown.store((std::uint64_t { 1 } << 32 | synthEngine.soundCount()) << 1 | (synthEngine.arpLineGoesOn() ? 1u : 0u), std::memory_order_release);

    // A chord learned from the keys becomes parameter values on the message thread.
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
    {
        if (const auto learned = synthEngine.consumeLearnedChord(part); learned != 0)
        {
            pendingLearnedChord[static_cast<size_t>(part)].store(learned, std::memory_order_release);
            mappedActionBridge.triggerAsyncUpdate();
        }
    }

    const int numSamples = buffer.getNumSamples();
    // The OUT meter's peaks and clip, held from every block until the window reads them (0.9.7, WP23: the live record
    // is the newest block's alone, so the meter saw one block a frame and missed short peaks). The main output, after
    // the engine's soft clip: a sample past its knee's 0.8 there was past it before (EngineV3::softClip).
    if (liveState.wanted() && buffer.getNumChannels() >= 1)
    {
        float left = 0.0f, right = 0.0f;
        const float* l = buffer.getReadPointer(0);
        const float* r = buffer.getReadPointer(buffer.getNumChannels() >= 2 ? 1 : 0);
        for (int i = 0; i < numSamples; ++i)
        {
            left = std::max(left, std::abs(l[i]));
            right = std::max(right, std::abs(r[i]));
        }
        liveState.holdOutput(left, right, std::max(left, right) > coolsynth::plugin::LiveState::clipKnee);
    }
    samplesSoFar += numSamples; // the duplicate-note filter's clock (D216)
}

void SynthAudioProcessor::checkBlockTripwires(juce::AudioBuffer<float>& buffer, double startMs) noexcept
{
    namespace diag = coolsynth::diag;
    const int n = buffer.getNumSamples();
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float budget = static_cast<float>(1000.0 * n / rate);
    const float took = static_cast<float>(juce::Time::getMillisecondCounterHiRes() - startMs);
    // The engine lets an earlier sound go when the blocks run short of time (D158). Measured over at least 64 samples:
    // FL Studio's slivers of a few samples cost more than their budget by their fixed work alone, and would have
    // faded a ringing sound with time to spare (the review of D211).
    loadTookMs += took;
    loadSamples += n;
    if (loadSamples >= 64)
    {
        const float span = static_cast<float>(1000.0 * loadSamples / rate);
        // A bounce takes the time it needs: no sound gives way to the load there (D222).
        synthEngine.setLoad(span > 0.0f && ! isNonRealtime() && ! loadIgnoredForTesting ? loadTookMs / span : 0.0f);
        loadTookMs = 0.0f;
        loadSamples = 0;
    }

    // Each second of audio, the work of every thread: the audio thread's blocks and each helper's tasks (D172). The
    // screen shows it (cpuLoad); the flight recorder logs it. The helpers are the program's, so with two CoolSynths
    // in one host each sees the part of their work that falls in its own seconds.
    secondBusyMs += took;
    secondWorstMs = std::max(secondWorstMs, took);
    secondSamples += n;
    const bool secondOver = secondSamples >= static_cast<int>(rate);
    coolsynth::synth::v3::AudioWorkers::Activity activity;
    if (secondOver)
    {
        const double secondMs = 1000.0 * secondSamples / rate;
        activity = coolsynth::synth::v3::AudioWorkers::instance().takeActivity();
        const int threads = std::min(activity.threads, static_cast<int>(threadLoad.size()));
        threadLoad[0].store(static_cast<float>(100.0 * secondBusyMs / secondMs), std::memory_order_relaxed);
        for (int t = 1; t < threads; ++t)
            threadLoad[static_cast<std::size_t>(t)].store(static_cast<float>(100.0 * activity.taskMs[static_cast<std::size_t>(t)] / secondMs),
                                                          std::memory_order_relaxed);
        threadLoadCount.store(threads, std::memory_order_relaxed);
        worstBlockShare.store(budget > 0.0f ? secondWorstMs / budget : 0.0f, std::memory_order_relaxed);
        if (diag::FlightRecorder::instance().running())
        {
            diag::record(diag::Event::threadLoad, 0, 0, threadLoad[0].load(std::memory_order_relaxed), static_cast<float>(activity.worstWaitMs),
                         nullptr, static_cast<float>(activity.sharedBlocks));
            for (int t = 1; t < threads; ++t)
            {
                const auto i = static_cast<std::size_t>(t);
                if (activity.sharedBlocks > 0 || activity.lateWakes[i] > 0)
                    diag::record(diag::Event::threadLoad, t, 0, threadLoad[i].load(std::memory_order_relaxed),
                                 static_cast<float>(activity.worstWakeMs[i]), nullptr, static_cast<float>(activity.lateWakes[i]));
            }
        }
        secondBusyMs = 0.0;
        secondWorstMs = 0.0f;
        secondSamples = 0;
    }

    // The MCP's play tool reads the output too (D225): its loudest sample and most voices, and with a file what it
    // played (D443); with neither it nor the flight log, nothing more to do here. The top bar's voices first, whether
    // or not either runs (0.22.0: without them a processor read "0/0 voices", as in the README's pictures)
    voicesNow.store(synthEngine.activeVoiceCount(), std::memory_order_relaxed);
    voiceLimitNow.store(synthEngine.voiceLimit(), std::memory_order_relaxed);
    const bool flightLog = diag::FlightRecorder::instance().running();
    const bool taking = takeArmed.load(std::memory_order_acquire);
    if (! flightLog && ! taking)
        return;

    // broken values make clicks: count and silence them
    int nonFinite = 0;
    float peak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer(ch);
        for (int i = 0; i < n; ++i)
        {
            if (! std::isfinite(data[i]))
            {
                data[i] = 0.0f;
                ++nonFinite;
            }
            peak = std::max(peak, std::abs(data[i]));
        }
    }
    if (taking && buffer.getNumChannels() > 0)
        writeTake(buffer, n);
    if (peak > loudestSinceAsked.load(std::memory_order_relaxed))
        loudestSinceAsked.store(peak, std::memory_order_relaxed);
    if (const int voices = synthEngine.activeVoiceCount(); voices > mostVoicesSinceAsked.load(std::memory_order_relaxed))
        mostVoicesSinceAsked.store(voices, std::memory_order_relaxed);
    if (! flightLog)
        return;
    if (nonFinite > 0)
        diag::record(diag::Event::nonFinite, nonFinite);

    // FL Studio cuts its buffer into slivers of a few samples at each event: a sliver's budget is far below a block's
    // fixed cost, and its time counts in the second's summary anyway. Only real blocks raise the alarm (D211).
    const auto& stage = synthEngine.slowestStage();
    constexpr int shortestCheckedBlock = 64;
    if (n >= shortestCheckedBlock && took > budget)
        diag::record(diag::Event::blockOverrun, stage.code, static_cast<int>(stage.milliseconds * 100.0f), took, budget);
    else if (n >= shortestCheckedBlock && took > 0.5f * budget)
        diag::record(diag::Event::blockSlow, stage.code, static_cast<int>(stage.milliseconds * 100.0f), took, budget);

    // once per second of audio: a summary line
    tripwireWorstMs = std::max(tripwireWorstMs, took);
    tripwirePeak = std::max(tripwirePeak, peak);
    tripwireVoices = std::max(tripwireVoices, synthEngine.activeVoiceCount());
    tripwireClipped += synthEngine.consumeClippedSamples();
    tripwireSamples += n;
    if (tripwireSamples >= static_cast<int>(rate))
    {
        // The peak travels as a number; the writer thread formats it (no snprintf on the audio thread, D170).
        diag::record(diag::Event::secondSummary, tripwireVoices, tripwireClipped, tripwireWorstMs, budget, nullptr,
                     juce::Decibels::gainToDecibels(tripwirePeak, -120.0f));
        tripwireWorstMs = 0.0f;
        tripwirePeak = 0.0f;
        tripwireVoices = 0;
        tripwireClipped = 0;
        tripwireSamples = 0;
    }
}

void SynthAudioProcessor::writeTake(const juce::AudioBuffer<float>& buffer, int n) noexcept
{
    // audio thread, while armed: outputRing was made before takeArmed was set and is never freed or resized while kept
    auto& ring = *outputRing;
    const float* left = buffer.getReadPointer(0);
    const float* right = buffer.getReadPointer(buffer.getNumChannels() > 1 ? 1 : 0);
    const auto scope = ring.fifo.write(n);
    const auto copy = [&](int start, int size, int from)
    {
        if (size > 0)
        {
            std::copy_n(left + from, size, ring.left.data() + start);
            std::copy_n(right + from, size, ring.right.data() + start);
        }
    };
    copy(scope.startIndex1, scope.blockSize1, 0);
    copy(scope.startIndex2, scope.blockSize2, scope.blockSize1);
    if (const int lost = n - scope.blockSize1 - scope.blockSize2; lost > 0)
        droppedFromTake.fetch_add(lost, std::memory_order_relaxed);
}

void SynthAudioProcessor::armTake(bool on)
{
    if (on)
    {
        if (outputRing == nullptr)
            outputRing = std::make_unique<OutputRing>();
        outputRing->fifo.reset(); // not armed now, so the audio thread is not writing
        droppedFromTake.store(0, std::memory_order_relaxed);
    }
    takeArmed.store(on, std::memory_order_release);
}

int SynthAudioProcessor::drainTake(std::vector<float>& left, std::vector<float>& right)
{
    if (outputRing == nullptr)
        return 0;
    auto& ring = *outputRing;
    const int ready = ring.fifo.getNumReady();
    const auto scope = ring.fifo.read(ready);
    const auto append = [&](int start, int size)
    {
        left.insert(left.end(), ring.left.begin() + start, ring.left.begin() + start + size);
        right.insert(right.end(), ring.right.begin() + start, ring.right.begin() + start + size);
    };
    append(scope.startIndex1, scope.blockSize1);
    append(scope.startIndex2, scope.blockSize2);
    return scope.blockSize1 + scope.blockSize2;
}

int SynthAudioProcessor::getNumPrograms()
{
    // the factory's, by K17's numbers, then the entry for a sound of the player's own (0.9.3)
    return coolsynth::presets::getFactoryPresetCount() + 1;
}

int SynthAudioProcessor::getCurrentProgram()
{
    return ownSoundForHost.load(std::memory_order_relaxed) ? coolsynth::presets::getFactoryPresetCount() : currentProgram;
}

const juce::String SynthAudioProcessor::getProgramName(int index)
{
    if (index >= coolsynth::presets::getFactoryPresetCount())
    {
        // a VST3 host's preset field reads the program's name: the saved sound playing, not the last factory one
        const juce::SpinLock::ScopedLockType lock(ownNameLock);
        return ownNameForHost.isNotEmpty() ? "My sounds: " + ownNameForHost : juce::String("My sounds");
    }
    if (index < 0)
        return {};
    const auto& preset = coolsynth::presets::getFactoryPreset(index);
    return preset.category + ": " + (preset.section.isNotEmpty() ? preset.section + ": " : juce::String()) + preset.name;
}

bool SynthAudioProcessor::loadSampledInstrumentsNow()
{
    bool allThere = true;
    forEachSampledStyle([&](int, int, const coolsynth::synth::v3::LoadedStyle* style) { allThere = allThere && style != nullptr; });
    return allThere;
}

juce::StringArray SynthAudioProcessor::sampledInstrumentProblems()
{
    namespace sv3 = coolsynth::synth::v3;
    auto& library = sv3::SampleLibrary::instance();
    juce::StringArray problems;
    forEachSampledStyle([&](int instrument, int style, const sv3::LoadedStyle* loaded)
    {
        if (loaded != nullptr)
            return;
        const auto& entry = sv3::InstrumentCatalogue::instance().at(instrument);
        const auto name = juce::String(entry.name)
                          + (style >= 0 && style < static_cast<int>(entry.styles.size()) ? " (" + juce::String(entry.styles[static_cast<std::size_t>(style)].name) + ")" : juce::String());
        // The library keeps the last style that did not fit; it is this one's reason only if it names it.
        const auto problem = library.memoryReport().problem;
        if (! library.installed(instrument, style))
            problems.addIfNotAlreadyThere(name + " is not installed in " + library.root().getFullPathName());
        else if (problem.startsWith(name))
            problems.addIfNotAlreadyThere(problem);
        else
            problems.addIfNotAlreadyThere(name + " was still loading after a minute");
    });
    return problems;
}

bool SynthAudioProcessor::sampledInstrumentRange(int& lowestNote, int& highestNote)
{
    int lowest = 128, highest = -1;
    forEachSampledStyle([&](int, int, const coolsynth::synth::v3::LoadedStyle* style)
    {
        if (style != nullptr && ! style->zones.empty())
        {
            lowest = std::min(lowest, style->zones.front().root);
            highest = std::max(highest, style->zones.back().root);
        }
    });
    if (highest < 0)
        return false;
    lowestNote = lowest;
    highestNote = highest;
    return true;
}

template <typename Visit>
void SynthAudioProcessor::forEachSampledStyle(Visit&& visit)
{
    namespace sv3 = coolsynth::synth::v3;
    // Its own copy: the audio thread's settings are the audio thread's alone.
    const auto own = std::make_unique<sv3::EngineSettings>();
    fillEngineSettings(*own);
    const auto& settings = *own;
    const auto& d = sv3::SampleGenerator::descriptor();
    for (const auto& part : settings.parts)
        for (const auto& generator : part.voice.generators)
        {
            if (generator.type != sv3::generatorType::sample)
                continue;
            const int which = static_cast<int>(std::lround(sv3::descriptorToUnits(d.params[sv3::SampleGenerator::sample], generator.p[sv3::SampleGenerator::sample])));
            if (which < sv3::SampleGenerator::firstInstrument)
                continue;
            const int style = static_cast<int>(std::lround(sv3::descriptorToUnits(d.params[sv3::SampleGenerator::style], generator.p[sv3::SampleGenerator::style])));
            const int instrument = which - sv3::SampleGenerator::firstInstrument;
            visit(instrument, style, sv3::SampleLibrary::instance().loadNow(instrument, style));
        }
}

void SynthAudioProcessor::setCurrentProgram(int index)
{
    // A host may send the program it has already, with no wish for a new sound: the notes play on when nothing changes.
    changeProgram(index, playingFactorySound && index == currentProgram);
}

void SynthAudioProcessor::loadProgram(int index) { changeProgram(index, false); }

void SynthAudioProcessor::changeProgram(int index, bool hostRepeats)
{
    if (index < 0 || index >= getNumPrograms())
        return;
    // the own sound's entry chosen in the host: nothing loads, and the host is told its field again (0.9.3)
    if (index >= coolsynth::presets::getFactoryPresetCount())
    {
        programToldToHost = -1;
        return;
    }
    // A place kept for a sound that left (D590): nothing loads, the sound playing stays, and the player is told
    if (coolsynth::presets::getFactoryPreset(index).retired)
    {
        stateNotice = coolsynth::presets::getFactoryPreset(index).retiredNotice;
        programToldToHost = -1;
        return;
    }
    // A host's program change is one undo step, as every other load (WP14). JUCE's VST3 wrapper calls this from the
    // edit controller (ProgramChangeParameter::setNormalized), which a VST3 host calls on its UI thread; anywhere else
    // it loads with no step, as the undo history is the message thread's.
    if (replayingLoads || ! juce::MessageManager::existsAndIsCurrentThread())
    {
        applyProgram(index, hostRepeats);
        return;
    }
    performUndoableEdit("Load " + coolsynth::presets::getFactoryPreset(index).name, [&] { applyProgram(index, hostRepeats); });
}

void SynthAudioProcessor::applyProgram(int index, bool hostRepeats)
{
    if (index < 0 || index >= coolsynth::presets::getFactoryPresetCount() || coolsynth::presets::getFactoryPreset(index).retired)
        return;
    dropRefusedState(); // a sound chosen: a refused project is no longer kept (K1)
    setSoloLayer(-1);   // a whole sound is heard whole: solo ends with it (U6, as a mixer's solo is not a sound's)
    currentProgram = index;
    playingFactorySound = true;
    const auto& preset = coolsynth::presets::getFactoryPreset(index);
    coolsynth::diag::record(coolsynth::diag::Event::presetLoaded, index, 0, 0.0f, 0.0f, preset.name.toRawUTF8());
    const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true); // one bulk edit, not a gesture per parameter
    const BulkEdit whole(*this); // the audio thread sees the old preset or the new one, never a mix (D157)
    NewSoundScope newSound(*this);
    if (hostRepeats)
        newSound.onlyIfChanged();
    const juce::ScopedValueSetter<bool> loading(loadingSound, true);
    const auto held = lockedValues();
    coolsynth::presets::applyFactoryPreset(parameters, preset);
    if (preset.name == "Init")
        clearLocks(); // Init lets go of every lock, as Serum 2's Init Preset does (WP11)
    else
        keepLocked(held);
    playingMySoundFile = juce::File(); // a factory sound again (D180)
    setPatchIdentity(preset.name, false);
    // Each layer's sound (D194): a combination fills both, a single sound layer A. Its macro names are the sound's (D380).
    const bool combination = isCombination(index);
    layerSounds[0] = { index, {}, preset.name, combination };
    layerSounds[1] = combination ? LayerSound { index, {}, preset.name, true } : LayerSound {};
    soundMacroNames = preset.macroNames;
    currentSoundKind = preset.kind; // D415
    dropPinWrites();
    setPins({}); // a factory sound has no pins (WP31)
    clearHeldMacros(0);
    clearHeldMacros(1);
    noteLoadedNow(); // Revert's snapshot (WP14)
    loadsCounted.fetch_add(1, std::memory_order_relaxed);
}

juce::String SynthAudioProcessor::roomOf(int program)
{
    return program >= 0 && program < coolsynth::presets::getFactoryPresetCount() ? coolsynth::presets::getFactoryPreset(program).category
                                                                                : juce::String();
}

juce::String SynthAudioProcessor::missingInstrumentOf(int program)
{
    namespace sv3 = coolsynth::synth::v3;
    if (program < 0 || program >= coolsynth::presets::getFactoryPresetCount())
        return {};
    const auto& preset = coolsynth::presets::getFactoryPreset(program);
    const auto& catalogue = sv3::InstrumentCatalogue::instance();
    const auto& library = sv3::SampleLibrary::instance();
    const juce::String sampleField = ".p" + juce::String(sv3::SampleGenerator::sample + 1);
    const juce::String styleField = ".p" + juce::String(sv3::SampleGenerator::style + 1);
    for (const auto& entry : preset.entries)
    {
        // a Sample slot that names a library instrument: "g1 = Sample sample=steinway-grand style=grand"
        if (! entry.parameterId.endsWith(".type") || ! entry.text.equalsIgnoreCase("Sample"))
            continue;
        const auto slot = entry.parameterId.upToLastOccurrenceOf(".type", false, false);
        juce::String which, style;
        for (const auto& f : preset.entries)
        {
            if (f.parameterId == slot + sampleField)
                which = f.text;
            else if (f.parameterId == slot + styleField)
                style = f.text; // the bank's style by number, "1" to "4"
        }
        const int instrument = catalogue.find(which.toStdString());
        if (instrument < 0)
            continue; // a made sample: always there
        const int s = style.isEmpty() ? 0 : juce::jmax(0, style.getIntValue() - 1);
        if (! library.installed(instrument, s))
            return juce::String(catalogue.at(instrument).name);
    }
    return {};
}

juce::String SynthAudioProcessor::missingInstrumentIn(const juce::XmlElement& savedSound)
{
    return firstNotInstalled(instrumentsIn(savedSound));
}

juce::String SynthAudioProcessor::firstNotInstalled(const std::vector<std::pair<int, int>>& instruments)
{
    namespace sv3 = coolsynth::synth::v3;
    for (const auto& [instrument, style] : instruments)
        if (! sv3::SampleLibrary::instance().installed(instrument, style))
            return juce::String(sv3::InstrumentCatalogue::instance().at(instrument).name);
    return {};
}

std::vector<std::pair<int, int>> SynthAudioProcessor::instrumentsIn(const juce::XmlElement& savedSound)
{
    std::vector<std::pair<int, int>> out;
    namespace sv3 = coolsynth::synth::v3;
    namespace keys = coolsynth::presets::sampleKeys;
    // the parameter state: the file's child that holds the PARAMs (a saved sound), or the element itself
    const juce::XmlElement* state = &savedSound;
    for (auto* child : savedSound.getChildIterator())
        if (child->getChildByName(apvtsParameterChildType) != nullptr)
        {
            state = child;
            break;
        }
    std::map<juce::String, float> values;
    for (auto* p : state->getChildWithTagNameIterator(apvtsParameterChildType))
        values[p->getStringAttribute(apvtsParameterIdProperty)] = static_cast<float>(p->getDoubleAttribute(apvtsParameterValueProperty));
    const auto* names = state->getChildByName(keys::tag);
    const auto& d = sv3::SampleGenerator::descriptor();
    for (const bool layerB : { false, true })
        for (int slot = 1; slot <= 8; ++slot)
        {
            const juce::String prefix = juce::String(layerB ? "pB.g" : "pA.g") + juce::String(slot);
            const auto type = values.find(prefix + ".type");
            if (type == values.end() || juce::roundToInt(type->second) != sv3::generatorType::sample)
                continue;
            const auto first = values.find(prefix + ".p" + juce::String(sv3::SampleGenerator::sample + 1));
            if (first == values.end())
                continue;
            // the name saved beside the fraction (WP15 bundle 7), else the fraction in 0.9.0's list
            const auto name = names != nullptr ? names->getStringAttribute(keys::keyOf(layerB, slot)) : juce::String();
            const float fraction = keys::fractionFor(juce::jlimit(0.0f, 1.0f, first->second), name);
            const int which = static_cast<int>(std::lround(sv3::descriptorToUnits(d.params[sv3::SampleGenerator::sample], fraction)));
            if (which < sv3::SampleGenerator::firstInstrument)
                continue; // a made sample: always there
            const auto styleAt = values.find(prefix + ".p" + juce::String(sv3::SampleGenerator::style + 1));
            const int style = styleAt == values.end() ? 0
                            : static_cast<int>(std::lround(sv3::descriptorToUnits(d.params[sv3::SampleGenerator::style], styleAt->second)));
            out.emplace_back(which - sv3::SampleGenerator::firstInstrument, juce::jmax(0, style));
        }
    return out;
}

juce::String SynthAudioProcessor::withFileMissing(const juce::String& name)
{
    static const juce::String mark = " (file missing)";
    return name.endsWith(mark) ? name : name + mark;
}

juce::String SynthAudioProcessor::withoutFileMissing(const juce::String& name)
{
    static const juce::String mark = " (file missing)";
    return name.endsWith(mark) ? name.dropLastCharacters(mark.length()) : name;
}

int SynthAudioProcessor::programNamed(const juce::String& name, const juce::String& room, int layer, bool combination) const
{
    // By name and room (WP14 F1). A 0.9.0 state names no room: of the sounds with the name, the one whose slots (each
    // source's and filter's type, and a source's first setting, the instrument) are what the layer has now; the first
    // when none fits better.
    int best = -1, bestScore = -1;
    for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
    {
        const auto& preset = coolsynth::presets::getFactoryPreset(i);
        if (preset.name != name || preset.retired) // a place kept for a sound that left (D590) is no sound
            continue;
        if (room.isNotEmpty())
        {
            if (preset.category == room)
                return i;
            continue;
        }
        if (layer < 0)
            return i;
        const juce::String mine = layer == 1 ? "pB." : "pA.", from = combination ? mine : juce::String("pA.");
        int score = 0;
        for (const char* slot : { "g1", "g2", "g3", "p1", "p2", "p3" })
            for (const char* field : { ".type", ".p1" })
            {
                auto* p = parameters.getParameter(mine + slot + field);
                if (p == nullptr)
                    continue;
                juce::String want;
                for (const auto& entry : preset.entries)
                    if (entry.parameterId == from + slot + field)
                        want = entry.text;
                if (want.isEmpty() && juce::String(field) == ".type")
                    want = p->getText(p->getDefaultValue(), 64); // a slot the sound does not name is Off
                if (want.isNotEmpty() && p->getCurrentValueAsText().equalsIgnoreCase(want.trim()))
                    ++score;
            }
        if (score > bestScore)
        {
            best = i;
            bestScore = score;
        }
    }
    if (room.isNotEmpty()) // the room is gone from the bank: by the name alone
        return programNamed(name, {}, layer, combination);
    return best;
}

void SynthAudioProcessor::loadSound(int program)
{
    if (program < 0 || program >= coolsynth::presets::getFactoryPresetCount() || coolsynth::presets::getFactoryPreset(program).retired)
        return;
    if (replayingLoads)
    {
        applyProgram(program);
        return;
    }
    performUndoableEdit("Load " + coolsynth::presets::getFactoryPreset(program).name, [&] { applyProgram(program); });
}

void SynthAudioProcessor::clearLayer(int layer)
{
    layer = juce::jlimit(0, 1, layer);
    performUndoableEdit(juce::String("Clear layer ") + (layer == 1 ? "B" : "A"), [&] { emptyLayer(layer); }); // WP14 F4
}

bool SynthAudioProcessor::isCombination(int program)
{
    if (program < 0 || program >= coolsynth::presets::getFactoryPresetCount())
        return false;
    for (const auto& entry : coolsynth::presets::getFactoryPreset(program).entries)
        if (entry.parameterId.startsWith("pB."))
            return true;
    return false;
}

bool SynthAudioProcessor::layerHasSound(int layer) const
{
    const juce::String prefix = layer == 1 ? "pB" : "pA";
    for (int s = 1; s <= 3; ++s)
        for (const char* kind : { ".g", ".p" })
            if (auto* type = parameters.getRawParameterValue(prefix + kind + juce::String(s) + ".type");
                type != nullptr && juce::roundToInt(type->load()) != 0)
                return true;
    return false;
}

void SynthAudioProcessor::updatePatchName(unsigned marks)
{
    // The whole sound's name: one layer's, or both joined.
    const bool a = layerHasSound(0), b = layerHasSound(1);
    const auto& sa = layerSounds[0];
    const auto& sb = layerSounds[1];
    if (a && b && ! sa.combinedWith(sb) && sa.name.isNotEmpty() && sb.name.isNotEmpty())
        setPatchIdentity(sa.name + " + " + sb.name, false);
    else if (! a && b && sb.name.isNotEmpty())
        setPatchIdentity(sb.name, false);
    else if (sa.name.isNotEmpty())
        setPatchIdentity(sa.name, false);
    setEditedParts(marks); // what stays edited: the other layer's edits after a load into one (D427)
}

void SynthAudioProcessor::setEditedParts(unsigned marks) noexcept
{
    editedMarks.store(marks, std::memory_order_relaxed);
    patchDirty.store(marks != 0u, std::memory_order_relaxed);
}

float SynthAudioProcessor::heldMacro(int layer, int macro) const noexcept
{
    if (! juce::isPositiveAndBelow(layer, 2) || ! juce::isPositiveAndBelow(macro, coolsynth::synth::v3::macroCount))
        return std::numeric_limits<float>::quiet_NaN();
    return heldMacros[static_cast<std::size_t>(layer)][static_cast<std::size_t>(macro)].load(std::memory_order_relaxed);
}

void SynthAudioProcessor::clearHeldMacros(int layer) noexcept
{
    for (auto& macro : heldMacros[static_cast<std::size_t>(juce::jlimit(0, 1, layer))])
        macro.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
}

juce::String SynthAudioProcessor::heldMacrosText(int layer) const
{
    // eight values, an empty one for a macro the layer follows; empty when it holds none
    juce::StringArray values;
    bool any = false;
    for (const auto& macro : heldMacros[static_cast<std::size_t>(juce::jlimit(0, 1, layer))])
    {
        const float v = macro.load(std::memory_order_relaxed);
        any = any || ! std::isnan(v);
        values.add(std::isnan(v) ? juce::String() : juce::String(v, 6));
    }
    return any ? values.joinIntoString(",") : juce::String();
}

void SynthAudioProcessor::readHeldMacros(int layer, const juce::String& text) noexcept
{
    clearHeldMacros(layer);
    const auto values = juce::StringArray::fromTokens(text, ",", "");
    auto& held = heldMacros[static_cast<std::size_t>(juce::jlimit(0, 1, layer))];
    for (int k = 0; k < juce::jmin(values.size(), static_cast<int>(held.size())); ++k)
        if (values[k].trim().isNotEmpty())
            held[static_cast<std::size_t>(k)].store(values[k].getFloatValue(), std::memory_order_relaxed);
}

void SynthAudioProcessor::noteLoadedNow()
{
    // a whole sound loaded: everything as it is now is what Revert goes back to
    loaded.values = captureNormalisedValues();
    loaded.userFiles = userFilesText();
    loaded.arpNotes = arpStepNotesText();
    loaded.sounds = layerSounds;
    loaded.macroNames = soundMacroNames;
    loaded.heldMacros = { heldMacrosText(0), heldMacrosText(1) };
    loaded.pins = pinTable;
    loaded.kind = currentSoundKind;
    loaded.playingFile = playingMySoundFile;
}

void SynthAudioProcessor::noteLoadedLayer(int layer, const std::vector<float>* before)
{
    layer = juce::jlimit(0, 1, layer);
    const auto now = captureNormalisedValues();
    if (loaded.values.size() != now.size())
    {
        noteLoadedNow(); // nothing noted before: the sound as it is now
        return;
    }
    const unsigned mine = layer == 1 ? static_cast<unsigned>(editedB) : static_cast<unsigned>(editedA);
    for (std::size_t i = 0; i < now.size(); ++i)
        if (parameterPart[i] == mine || (before != nullptr && i < before->size() && (*before)[i] != now[i]))
            loaded.values[i] = now[i]; // the layer, and what its load moved beside it: the macros, the tempo, a kept layer's routings
    const juce::String key = layer == 1 ? "pB_" : "pA_";
    loaded.userFiles = filesMoved(loaded.userFiles, userFilesText(), key, key);
    loaded.sounds[static_cast<std::size_t>(layer)] = layerSounds[static_cast<std::size_t>(layer)];
    loaded.sounds[static_cast<std::size_t>(1 - layer)].combination = layerSounds[static_cast<std::size_t>(1 - layer)].combination;
    loaded.macroNames = soundMacroNames;
    loaded.heldMacros = { heldMacrosText(0), heldMacrosText(1) };
    loaded.pins = pinTable; // the load dropped the pins into the layer it replaced (WP31)
    loaded.playingFile = playingMySoundFile;
}

void SynthAudioProcessor::moveLoadedLayer(int from, int to, bool swap)
{
    if (loaded.values.size() != otherLayerIndex.size())
        return;
    const unsigned toPart = to == 1 ? static_cast<unsigned>(editedB) : static_cast<unsigned>(editedA);
    const auto was = loaded.values;
    for (std::size_t i = 0; i < was.size(); ++i)
        if (const int twin = otherLayerIndex[i]; twin >= 0 && (swap ? parameterPart[i] != 0u : parameterPart[i] == toPart))
            loaded.values[i] = was[static_cast<std::size_t>(twin)];
    const auto f = static_cast<std::size_t>(from), t = static_cast<std::size_t>(to);
    // the pins Revert gives back: a swap takes them along, a copy carries none and leaves none into the layer copied over
    for (auto& pin : loaded.pins)
    {
        const bool inA = pin.parameterId.startsWith("pA."), inB = pin.parameterId.startsWith("pB.");
        if (swap && (inA || inB))
            pin.parameterId = (inA ? "pB." : "pA.") + pin.parameterId.substring(3);
        else if (! swap && (to == 1 ? inB : inA))
            pin = {};
    }
    if (swap)
    {
        std::swap(loaded.sounds[0], loaded.sounds[1]);
        std::swap(loaded.heldMacros[0], loaded.heldMacros[1]);
        loaded.userFiles = filesSwapped(loaded.userFiles);
    }
    else
    {
        loaded.sounds[t] = loaded.sounds[f];
        loaded.heldMacros[t] = loaded.heldMacros[f];
        loaded.userFiles = filesMoved(loaded.userFiles, loaded.userFiles, from == 1 ? "pB_" : "pA_", to == 1 ? "pB_" : "pA_");
    }
    loaded.sounds[0].combination = loaded.sounds[1].combination = false; // a copy, not a combination
}

juce::String SynthAudioProcessor::shownNames() const
{
    // what the panel names: the sound, each layer's sound and the macros
    return getPatchName() + "\n" + layerSounds[0].name + "\n" + layerSounds[1].name + "\n" + joinNames(soundMacroNames);
}

std::unique_ptr<juce::XmlElement> SynthAudioProcessor::loadedXml(const std::vector<float>& now) const
{
    if (loaded.values.size() != now.size())
        return nullptr;
    auto xml = std::make_unique<juce::XmlElement>("REVERT");
    for (int layer = 0; layer < 2; ++layer)
    {
        const auto& s = loaded.sounds[static_cast<std::size_t>(layer)];
        const juce::String key = layer == 0 ? "layerA" : "layerB";
        xml->setAttribute(key, s.name);
        if (const auto room = roomOf(s.program); room.isNotEmpty())
            xml->setAttribute(key + "Room", room);
        if (s.mySound != juce::File())
            xml->setAttribute(key + "File", s.mySound.getFullPathName());
        xml->setAttribute(key + "Combination", s.combination);
        if (loaded.heldMacros[static_cast<std::size_t>(layer)].isNotEmpty())
            xml->setAttribute(layer == 0 ? "heldMacrosA" : "heldMacrosB", loaded.heldMacros[static_cast<std::size_t>(layer)]);
    }
    xml->setAttribute(processorStateMacrosProperty, joinNames(loaded.macroNames));
    writePins(*xml, loaded.pins); // WP31
    xml->setAttribute(processorStateKindProperty, loaded.kind);
    if (loaded.playingFile != juce::File())
        xml->setAttribute(processorStateMySoundProperty, loaded.playingFile.getFullPathName());
    if (loaded.userFiles.isNotEmpty())
        xml->setAttribute("userFiles", loaded.userFiles);
    if (loaded.arpNotes.isNotEmpty())
        xml->setAttribute("arpNotes", loaded.arpNotes); // 0.35.0
    // the values as loaded where they differ from the sound's now: the edits
    const auto& all = getParameters();
    for (std::size_t i = 0; i < now.size(); ++i)
        if (loaded.values[i] != now[i])
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[static_cast<int>(i)]))
            {
                auto* v = xml->createNewChildElement("V");
                v->setAttribute("id", withId->paramID);
                v->setAttribute("v", exactText(loaded.values[i]));
            }
    // a Sample slot's instrument by name beside its fraction (WP15 bundle 7)
    for (auto* v : xml->getChildWithTagNameIterator("V"))
        for (const auto& s : sampleSlots(parameters))
            if (v->getStringAttribute("id") == s.prefix + ".p1")
                if (const auto type = indexOfId.find(s.prefix + ".type"); type != indexOfId.end()
                    && static_cast<std::size_t>(type->second) < loaded.values.size()
                    && s.isSample(juce::roundToInt(s.type->convertFrom0to1(loaded.values[static_cast<std::size_t>(type->second)]))))
                    v->setAttribute("sample", coolsynth::presets::sampleKeys::nameAt(exactValue(v->getStringAttribute("v"))));
    return xml;
}

bool SynthAudioProcessor::readLoadedXml(const juce::XmlElement* xml, const std::vector<float>& now)
{
    if (xml == nullptr)
        return false;
    loaded.values = now;
    for (auto* v : xml->getChildWithTagNameIterator("V"))
        if (const auto at = indexOfId.find(v->getStringAttribute("id")); at != indexOfId.end()
            && static_cast<std::size_t>(at->second) < loaded.values.size())
            loaded.values[static_cast<std::size_t>(at->second)] = juce::jlimit(0.0f, 1.0f, exactValue(v->getStringAttribute("v")));
    // a Sample slot's instrument by the name beside its fraction; none: 0.9.0's list's (WP15 bundle 7)
    for (auto* v : xml->getChildWithTagNameIterator("V"))
        for (const auto& slot : sampleSlots(parameters))
            if (v->getStringAttribute("id") == slot.prefix + ".p1")
                if (const auto type = indexOfId.find(slot.prefix + ".type"), first = indexOfId.find(slot.prefix + ".p1");
                    type != indexOfId.end() && first != indexOfId.end()
                    && static_cast<std::size_t>(juce::jmax(type->second, first->second)) < loaded.values.size()
                    && slot.isSample(juce::roundToInt(slot.type->convertFrom0to1(loaded.values[static_cast<std::size_t>(type->second)]))))
                {
                    auto& value = loaded.values[static_cast<std::size_t>(first->second)];
                    value = coolsynth::presets::sampleKeys::fractionFor(value, v->getStringAttribute("sample"));
                }
    for (int layer = 0; layer < 2; ++layer)
    {
        const juce::String key = layer == 0 ? "layerA" : "layerB";
        LayerSound s;
        s.name = xml->getStringAttribute(key);
        s.combination = xml->getBoolAttribute(key + "Combination", false);
        const auto path = xml->getStringAttribute(key + "File");
        if (path.isNotEmpty() && coolsynth::isFullPathHere(path))
            s.mySound = juce::File(path);
        if (path.isEmpty() && s.name.isNotEmpty()) // a saved sound is never taken for a factory one by its name (K7)
            s.program = programNamed(s.name, xml->getStringAttribute(key + "Room"), -1, s.combination);
        loaded.sounds[static_cast<std::size_t>(layer)] = s;
        loaded.heldMacros[static_cast<std::size_t>(layer)] = xml->getStringAttribute(layer == 0 ? "heldMacrosA" : "heldMacrosB");
    }
    loaded.macroNames = splitNames(xml->getStringAttribute(processorStateMacrosProperty));
    loaded.pins = pinsAsWritten(*xml); // as this build wrote them: the record's own slot types may differ from now's
    loaded.kind = xml->getStringAttribute(processorStateKindProperty);
    const auto playing = xml->getStringAttribute(processorStateMySoundProperty);
    loaded.playingFile = playing.isNotEmpty() && coolsynth::isFullPathHere(playing) ? juce::File(playing) : juce::File();
    loaded.userFiles = xml->getStringAttribute("userFiles");
    loaded.arpNotes = xml->getStringAttribute("arpNotes"); // 0.35.0; none before
    return true;
}

std::vector<SynthAudioProcessor::LoadStep> SynthAudioProcessor::readLoadedSteps(const juce::String& text)
{
    // 0.9.0's "loaded": one line each, layer|program|clear|fresh|file
    std::vector<LoadStep> steps;
    for (const auto& line : juce::StringArray::fromLines(text))
    {
        if (line.trim().isEmpty())
            continue;
        const auto fields = juce::StringArray::fromTokens(line.upToLastOccurrenceOf("|", false, false), "|", "");
        if (fields.size() < 4)
            continue;
        LoadStep step;
        step.layer = juce::jlimit(-1, 1, fields[0].getIntValue());
        step.program = fields[1].getIntValue();
        step.clear = fields[2] == "1";
        step.fresh = fields[3] == "1";
        const auto path = line.fromLastOccurrenceOf("|", false, false);
        if (path.isNotEmpty() && coolsynth::isFullPathHere(path))
            step.file = juce::File(path);
        if (step.program >= coolsynth::presets::getFactoryPresetCount() || (step.program >= 0 && coolsynth::presets::getFactoryPreset(step.program).retired))
            step.program = -1;
        steps.push_back(step);
    }
    return steps;
}

bool SynthAudioProcessor::loadedFromSteps(const juce::String& text)
{
    // A 0.9.0 state kept what was loaded as a list of loads (D430): played once here, on the message thread, the
    // snapshot taken, and the sound in work put back as it was. Not when a file is gone or the layers it ends on are
    // not the ones the state names (another bank): then the sound as it is counts as loaded.
    const auto steps = readLoadedSteps(text);
    if (steps.empty())
        return false;
    for (const auto& s : steps)
        if (! s.clear && s.program < 0 && ! s.file.existsAsFile())
            return false;
    const auto work = captureSnapshot({});
    const std::array<juce::String, 2> names { layerSounds[0].name, layerSounds[1].name };
    const auto keptLocks = locks;
    const int keptProgram = currentProgram;
    const bool keptFactory = playingFactorySound, keptMacros = keptMacrosOnLoad;
    const auto keptKind = currentSoundKind;
    bool played = true;
    {
        const juce::ScopedValueSetter<bool> replay(replayingLoads, true);
        for (const auto& s : steps)
        {
            if (s.layer < 0)
            {
                if (s.program >= 0)
                    applyProgram(s.program);
                else
                    played = loadMySound(s.file) && played;
            }
            else if (s.clear)
                emptyLayer(s.layer);
            else
            {
                if (s.fresh)
                    emptyLayer(1 - s.layer);
                if (s.program >= 0)
                    loadSoundIntoLayer(s.program, s.layer);
                else
                    played = loadMySoundIntoLayer(s.file, s.layer) && played;
            }
        }
    }
    played = played && layerSounds[0].name == names[0] && layerSounds[1].name == names[1];
    const auto taken = loaded;
    restoreSnapshot(work);
    locks = keptLocks;
    currentProgram = keptProgram;
    playingFactorySound = keptFactory;
    keptMacrosOnLoad = keptMacros;
    currentSoundKind = keptKind;
    if (! played)
        return false;
    loaded = taken;
    return true;
}

bool SynthAudioProcessor::revertToLoaded()
{
    if (! isPatchDirty())
        return false;
    const auto& all = getParameters();
    if (loaded.values.size() != static_cast<std::size_t>(all.size()))
        return false;
    keepEditForRecall(); // the list's "Undo: back to … (edited)" takes it back (D430)
    performUndoableEdit("Revert", [&]
    {
        // the snapshot taken at the load (WP14): each value in the order of the parameters, a slot's type before its own
        // settings (F9); the faders stay where the player has them (D184), a locked setting as it is (WP11)
        const AtomicFlagScope applying(applyingPatch, true);
        const NewSoundScope newSound(*this);
        const juce::ScopedValueSetter<bool> loading(loadingSound, true);
        const auto held = lockedValues();
        writeValues(loaded.values, [this](std::size_t i) { return parameterPart[i] != 0u; });
        restoreUserFiles(loaded.userFiles);
        restoreArpStepNotes(loaded.arpNotes); // 0.35.0
        layerSounds = loaded.sounds;
        soundMacroNames = loaded.macroNames;
        dropPinWrites();
        setPins(loaded.pins); // the pins as loaded (WP31)
        readHeldMacros(0, loaded.heldMacros[0]);
        readHeldMacros(1, loaded.heldMacros[1]);
        currentSoundKind = loaded.kind;
        playingMySoundFile = loaded.playingFile;
        if (const int program = layerSounds[0].program; program >= 0)
            currentProgram = program;
        keepLocked(held);
        updatePatchName(0u);
        noteLevelledForms();
        structureChanged();
    });
    setEditedParts(0u);
    return true;
}

bool SynthAudioProcessor::loadIntoLayer(int layer, const std::function<bool()>& applyWhole, LayerSound sound,
                                        const std::array<juce::String, coolsynth::synth::v3::macroCount>& names)
{
    layer = juce::jlimit(0, 1, layer);
    // A single sound never empties the other layer, a combination's other half included: it plays on (D373; D194
    // took the combination apart). Beside an empty layer the pick is a whole new sound: its global settings (master,
    // the chain at the end) come too.
    const bool takeGlobals = ! layerHasSound(1 - layer);
    const auto& all = getParameters();
    std::map<juce::String, int> indexOf;
    for (int i = 0; i < all.size(); ++i)
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(all[i]))
            indexOf.emplace(ranged->paramID, i);

    // One undo step, which puts the layer, its macros' names and the sounds' names back whole (D380). Revert's own loads
    // are inside its one step (D442).
    const bool ownStep = ! replayingLoads;
    juce::String namesBefore; // the sound's name and what is kept beside the values: a load that changes only them is a step too (TODO 51)
    bool heldThrough = false; // a drag held through the load goes on as a step of its own (WP15)
    if (ownStep)
    {
        heldThrough = closeOpenStep();
        namesBefore = shownNames();
        undoHistory.beginEdit(captureSnapshot("Load " + sound.name));
    }
    const unsigned marksBefore = editedParts();
    const auto before = captureNormalisedValues();
    const auto filesBefore = userFilesText();
    const auto numbersBefore = soundNumbers();
    const auto held = lockedValues();
    const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true);
    const BulkEdit whole(*this);
    NewSoundScope newSound(*this, layer);
    const juce::ScopedValueSetter<bool> loading(loadingSound, true);
    if (! applyWhole())
    {
        newSound.onlyIfChanged();
        if (ownStep)
        {
            undoHistory.commitEdit(before); // nothing changed: no step
            reopenHeldStep(heldThrough);
        }
        return false;
    }
    const auto after = captureNormalisedValues();
    // The pins into the layer it replaces go; the others stay, and the sound brings none (WP31)
    const auto pinsBefore = pinTable;
    dropLayerPins(layer);
    const auto pinnedIn = [this](int first)
    {
        for (int k = first; k < first + 4; ++k)
            if (! pinTable[static_cast<std::size_t>(k)].empty())
                return true;
        return false;
    };

    namespace ids = coolsynth::parameters::ids;
    namespace pv3 = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    const auto at = [&](const juce::String& id) { return static_cast<std::size_t>(indexOf.at(id)); };
    const auto ranged = [&](std::size_t i) { return dynamic_cast<juce::RangedAudioParameter*>(all[static_cast<int>(i)]); };
    const juce::String mine = layer == 1 ? "pB." : "pA.", other = layer == 1 ? "pA." : "pB.";

    // The sound has one arp (0.29.0) and one choice of the layers it plays (0.31.0). A sound loaded into one layer keeps
    // the arp where it had it:
    // - its arp on and playing its layer A (the part loaded): its arp comes, playing this layer only; the kept layer
    //   plays its keys as they are;
    // - otherwise this layer plays its keys as they are, and the arp stays as it was for the kept layer: a choice of
    //   both layers becomes the kept layer alone, a choice of this layer alone turns the Arp switch off (the choice
    //   kept). The choice never names no layer, so turning Arp on always plays one.
    // Its chord comes with it when it has one.
    const auto layersOf = [&](const std::vector<float>& values)
    {
        return juce::roundToInt(ranged(at(ids::arpLayers))->convertFrom0to1(values[at(ids::arpLayers)]));
    };
    const bool newArpOn = after[at(ids::arpEnabled)] >= 0.5f && ids::arpPlaysLayer(layersOf(after), 0);
    const bool newChord = after[at(pv3::soundChordParameterId("on"))] >= 0.5f;

    // Whose macros are which (D380): the new sound's 1 to 4 are 1 to 4 in layer A and 5 to 8 in layer B. A kept layer B
    // that reads 1 to 4 (the other half of a two-layer sound) moves to 5 to 8 first, so it goes on as it was.
    // A kept layer B that reads 5 to 8 as well stays as it is, and a layer A sound that reads 5 to 8 meets it there:
    // B's macros hold their values and the hint line says so (D390, keepAMacros).
    const auto reads = [&](const std::vector<float>& values, const juce::String& prefix, int first)
    {
        for (const auto& [id, i] : indexOf)
            if (isRoutingSourceId(id, prefix))
                if (const int k = macroOfSource(juce::roundToInt(ranged(static_cast<std::size_t>(i))->convertFrom0to1(values[static_cast<std::size_t>(i)])));
                    k >= first && k < first + 4)
                    return true;
        return false;
    };
    const bool moveKeptB = layer == 0 && ! takeGlobals && reads(before, "pB.", 0) && ! reads(before, "pB.", 4)
                           && std::isnan(heldMacro(1, 0)) // a layer B holding its own macros (D390) follows no knob
                           && ! pinnedIn(4);              // nor moves onto a pinned knob (WP31)
    // D390: layer A's sound reads macros 5 to 8 and a sound comes into layer B: knobs 5 to 8 stay layer A's, and layer B
    // plays its own macros at their starting values, its routings on 1 to 4, held there for layer B alone.
    const bool keepAMacros = layer == 1 && ! takeGlobals && reads(before, "pA.", 4);

    std::vector<float> target = before;
    for (const auto& [id, i] : indexOf)
    {
        auto& t = target[static_cast<std::size_t>(i)];
        if (id.startsWith(mine))
        {
            // the sound's layer A, in this layer
            if (const auto from = indexOf.find("pA." + id.substring(3)); from != indexOf.end())
                t = after[static_cast<std::size_t>(from->second)];
        }
        else if (id.startsWith(other))
        {
            // the other layer stays as it is
        }
        else if (id == ids::volumeFx || id == ids::volumeMaster || id == ids::masterBoost)
            t = before[static_cast<std::size_t>(i)]; // the player's faders stay (D184)
        else if (takeGlobals || (id == ids::arpInternalTempoBpm && newArpOn))
            t = after[static_cast<std::size_t>(i)]; // the sound's global settings, or its tempo for its arp
    }
    {
        auto* choice = ranged(at(ids::arpLayers));
        const auto setLayers = [&](int c) { target[at(ids::arpLayers)] = choice->convertTo0to1(static_cast<float>(c)); };
        const int thisOnly = layer == 1 ? ids::arpLayerChoice::b : ids::arpLayerChoice::a;
        const int otherOnly = layer == 1 ? ids::arpLayerChoice::a : ids::arpLayerChoice::b;
        if (newArpOn)
        {
            for (const auto* id : ids::arpIds)
                target[at(id)] = after[at(id)];
            target[at(ids::arpSteps)] = after[at(ids::arpSteps)]; // 0.33.0: the step lanes with the arp
            for (const auto& lane : { ids::arpStepOnIds, ids::arpStepVelocityIds, ids::arpStepLengthIds })
                for (const auto* id : lane)
                    target[at(id)] = after[at(id)];
            setLayers(thisOnly);
        }
        else if (takeGlobals)
            target[at(ids::arpEnabled)] = 0.0f; // beside an empty layer: the sound's arp, if on, played a part not loaded
        else if (const int was = layersOf(before); was == ids::arpLayerChoice::both)
            setLayers(otherOnly);
        else if (was == thisOnly)
            target[at(ids::arpEnabled)] = 0.0f;
        if (! takeGlobals && newChord)
            for (const auto* id : ids::soundChordIds)
                target[at(id)] = after[at(id)];
    }
    for (int k = 0; k < 4; ++k)
    {
        const auto first = at(pv3::macroParameterId(k + 1)), second = at(pv3::macroParameterId(k + 5));
        if (keepAMacros)
        {
            target[first] = before[first];
            target[second] = before[second];
        }
        else if (layer == 1)
        {
            target[second] = after[first];
            target[first] = before[first];
        }
        else
        {
            target[first] = after[first];
            if (moveKeptB)
                target[second] = before[first];
        }
    }
    const auto moveSources = [&](const juce::String& prefix)
    {
        for (const auto& [id, i] : indexOf)
            if (isRoutingSourceId(id, prefix))
            {
                auto* p = ranged(static_cast<std::size_t>(i));
                auto& t = target[static_cast<std::size_t>(i)];
                if (const int k = macroOfSource(juce::roundToInt(p->convertFrom0to1(t))); k >= 0 && k < 4)
                    t = p->convertTo0to1(static_cast<float>(static_cast<int>(sv3::macroSource(k + 4))));
            }
    };
    if (layer == 1 && ! keepAMacros)
        moveSources(mine);
    if (moveKeptB)
        moveSources("pB.");
    // the loaded layer follows the knobs, or (D390) holds its own four
    clearHeldMacros(layer);
    if (takeGlobals)
        clearHeldMacros(1 - layer); // the other layer is empty: nothing of it is held
    if (keepAMacros)
        for (int k = 0; k < 4; ++k)
        {
            const auto first = at(pv3::macroParameterId(k + 1));
            heldMacros[1][static_cast<std::size_t>(k)].store(ranged(first)->convertFrom0to1(after[first]), std::memory_order_relaxed);
        }
    keptMacrosOnLoad = keepAMacros;
    // A pinned knob is in use (WP31): a macro of the loaded sound that would land on it is held for its layer at the
    // value it came with (D390's way), so the pin stays and the sound plays as designed
    for (int k = 0; k < sv3::macroCount; ++k)
    {
        if (pinTable[static_cast<std::size_t>(k)].empty() || ! std::isnan(heldMacro(layer, k)))
            continue;
        bool read = false;
        for (const auto& [id, i] : indexOf)
            if (isRoutingSourceId(id, mine) && macroOfSource(juce::roundToInt(ranged(static_cast<std::size_t>(i))->convertFrom0to1(target[static_cast<std::size_t>(i)]))) == k)
                read = true;
        if (! read)
            continue;
        const auto knob = at(pv3::macroParameterId(k + 1));
        heldMacros[static_cast<std::size_t>(layer)][static_cast<std::size_t>(k)].store(ranged(knob)->convertFrom0to1(target[knob]), std::memory_order_relaxed);
        target[knob] = before[knob];
    }

    // Each slot's type before its own settings: written in the order of their ids, a kept layer's first setting came
    // before its type, and under a Kick the load had put there it snapped (WP14 F9: Glockenspiel played Timpani; the Kick
    // left in 0.21.0, the order stays).
    writeValues(target);
    // Each layer's own files (WP14 F2): the other layer keeps its own, and the sound's own (its layer A's) go to this layer.
    restoreUserFiles(filesMoved(filesBefore, userFilesText(), "pA_", layer == 1 ? "pB_" : "pA_"));

    auto placed = soundMacroNames;
    for (int k = 0; k < 4; ++k)
    {
        const auto first = static_cast<std::size_t>(k), second = static_cast<std::size_t>(k + 4);
        if (keepAMacros)
            continue; // the knobs keep layer A's names (D390)
        if (layer == 1)
            placed[second] = names[first];
        else
        {
            if (moveKeptB)
                placed[second] = soundMacroNames[first];
            else if (takeGlobals)
                placed[second] = names[second];
            placed[first] = names[first];
        }
    }
    for (int k = 0; k < sv3::macroCount; ++k) // a pinned knob keeps its rename, whatever macro would have come there
        if (! pinTable[static_cast<std::size_t>(k)].empty())
            placed[static_cast<std::size_t>(k)] = soundMacroNames[static_cast<std::size_t>(k)];
    soundMacroNames = placed;

    layerSounds[static_cast<std::size_t>(1 - layer)].combination = false; // half a combination is a sound of its own now
    layerSounds[static_cast<std::size_t>(layer)] = std::move(sound);
    playingMySoundFile = juce::File();
    // "(edited)" stays for what the other layer kept (D427): this layer's mark goes, and the rest's when it came too
    updatePatchName(marksBefore & ~(layer == 1 ? static_cast<unsigned>(editedB) : static_cast<unsigned>(editedA))
                    & (takeGlobals ? static_cast<unsigned>(editedA | editedB) : ~0u));
    keepLocked(held); // a locked setting keeps its value (WP11), inside the load's one step
    // Revert's snapshot (WP14): beside an empty layer the whole sound, else this layer and what the load moved
    if (takeGlobals)
        noteLoadedNow();
    else
        noteLoadedLayer(layer, &before);
    loadsCounted.fetch_add(1, std::memory_order_relaxed);
    if (ownStep)
    {
        if (! undoHistory.commitEdit(captureNormalisedValues(),
                                     shownNames() != namesBefore || userFilesText() != filesBefore || pinTable != pinsBefore))
            setSoundNumbers(numbersBefore); // as performUndoableEdit
        reopenHeldStep(heldThrough);
    }
    followMacroNames(); // the knobs' targets and the host's names (WP31)
    return true;
}

void SynthAudioProcessor::loadSoundIntoLayer(int program, int layer)
{
    if (program < 0 || program >= coolsynth::presets::getFactoryPresetCount() || coolsynth::presets::getFactoryPreset(program).retired)
        return;
    if (isCombination(program))
    {
        loadSound(program); // a combination loads whole, one undo step (WP14 F3)
        return;
    }
    const auto& preset = coolsynth::presets::getFactoryPreset(program);
    coolsynth::diag::record(coolsynth::diag::Event::presetLoaded, program, layer, 0.0f, 0.0f, preset.name.toRawUTF8());
    loadIntoLayer(layer, [&]
    {
        coolsynth::presets::applyFactoryPreset(parameters, preset);
        return true;
    }, { program, {}, preset.name }, preset.macroNames);
    currentProgram = program;
}

void SynthAudioProcessor::keepEditForRecall()
{
    if (! isPatchDirty())
        return;
    editRecall.reset();
    writeOwnState(editRecall);
    editRecallSound = getPatchName();
}

bool SynthAudioProcessor::restoreEditRecall()
{
    if (editRecall.getSize() == 0)
        return false;
    const auto state = editRecall;
    const auto name = std::exchange(editRecallSound, {});
    editRecall.reset();
    // one undo step of the history the player has (WP14 F5): the state's load clears the steps, so they are kept
    // around it and the step goes on top
    if (undoHistory.isEditPending())
        undoHistory.commitEdit(captureNormalisedValues());
    activeGestureCount = 0;
    auto history = undoHistory;
    auto before = captureSnapshot("Undo: back to " + name);
    {
        const juce::ScopedValueSetter<bool> own(restoringOwnState, true);
        setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    }
    setEditedParts(editedParts() != 0u ? editedParts() : static_cast<unsigned>(editedGlobal)); // it is the edit again
    undoHistory = std::move(history);
    lastJoinedStep = {};
    undoHistory.beginEdit(std::move(before));
    undoHistory.commitEdit(captureNormalisedValues(), true);
    return true;
}

void SynthAudioProcessor::keepSoundForCancel() { keptForCancel = captureSnapshot({}); }

bool SynthAudioProcessor::putBackKeptSound()
{
    if (! keptForCancel.has_value())
        return false;
    const auto kept = std::move(*keptForCancel);
    keptForCancel.reset();
    const auto now = captureSnapshot({});
    if (now.normalisedValues == kept.normalisedValues && now.patchName == kept.patchName && now.patchDirty == kept.patchDirty
        && now.sound == kept.sound)
        return false;
    // as an undo of each step since would: the step's snapshot restored, the whole of it one step of its own
    performUndoableEdit("Cancel: back to " + kept.patchName, [this, &kept] { restoreSnapshot(kept); });
    return true;
}

void SynthAudioProcessor::keepSoundForPreview()
{
    if (previewState.getSize() > 0)
        return; // previews in a row: the sound in work is kept already
    // the state holds the name, "(edited)" per layer, each layer's sound, Revert's record of loads, the held macros
    // and the kind (createProcessorStateXml); what it does not hold is kept beside it
    writeOwnState(previewState);
    previewRecall = editRecall;
    previewRecallName = editRecallSound;
    previewUndo = undoHistory;
    previewKeptMacros = keptMacrosOnLoad;
    levelPendingKept = levelPending; // a file still being measured for the sound in work, measured again after
    previewSounds = layerSounds;
    previewName = getPatchName();
    previewMarks = editedParts();
    previewNumbers = soundNumbers();
}

const SynthAudioProcessor::LayerSound& SynthAudioProcessor::soundInWork(int layer) const noexcept
{
    const auto at = layer == 1 ? 1u : 0u;
    return previewKeeps() ? previewSounds[at] : layerSounds[at];
}

juce::String SynthAudioProcessor::nameInWork() const { return previewKeeps() ? previewName : getPatchName(); }

bool SynthAudioProcessor::dirtyInWork() const noexcept { return previewKeeps() ? previewMarks != 0u : isPatchDirty(); }

bool SynthAudioProcessor::layerEditedInWork(int layer) const noexcept
{
    const unsigned marks = previewKeeps() ? previewMarks : editedParts();
    if ((marks & (layer == 1 ? static_cast<unsigned>(editedB) : static_cast<unsigned>(editedA))) != 0u)
        return true;
    // the sound's own settings (the macros, the master, its arp) on the first layer that has a sound
    const int first = soundInWork(0).name.isNotEmpty() || soundInWork(1).name.isEmpty() ? 0 : 1;
    return (marks & static_cast<unsigned>(editedGlobal)) != 0u && layer == first;
}

juce::String SynthAudioProcessor::loadedName() const
{
    // as updatePatchName joins the layers' names
    const auto& a = loaded.sounds[0];
    const auto& b = loaded.sounds[1];
    if (a.name.isNotEmpty() && b.name.isNotEmpty() && ! a.combinedWith(b))
        return a.name + " + " + b.name;
    return a.name.isNotEmpty() ? a.name : b.name;
}

bool SynthAudioProcessor::endPreview()
{
    phrases.stop();
    if (previewState.getSize() == 0)
        return false;
    const auto state = previewState;
    previewState.reset();
    {
        const juce::ScopedValueSetter<bool> own(restoringOwnState, true);
        setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    }
    undoHistory = previewUndo; // setStateInformation cleared the steps: the preview leaves none of its own
    previewUndo = {};
    setSoundNumbers(previewNumbers); // the sound those steps are of
    lastJoinedStep = {};       // the next nudge starts a step of its own
    editRecall = previewRecall;
    editRecallSound = previewRecallName;
    previewRecall.reset();
    previewRecallName.clear();
    keptMacrosOnLoad = previewKeptMacros;
    // The state gave back each slot's file with its gain (USER_FILES is in it), and its load forgot every measure
    // still running, so a previewed sample's late gain never lands on the sound given back. A file of the sound in
    // work that was still being measured when the preview began is measured again (the kept measure answers at once).
    const auto pending = std::exchange(levelPendingKept, {});
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 1; slot <= coolsynth::parameters::v3::partGeneratorSlots; ++slot)
        {
            const auto& name = pending[static_cast<std::size_t>(part * coolsynth::parameters::v3::partGeneratorSlots + slot - 1)];
            if (name.isNotEmpty() && getUserFile(part, slot) == name)
                levelUserFile(part, slot);
        }
    return true;
}

bool SynthAudioProcessor::loadMySoundIntoLayer(const juce::File& file, int layer)
{
    auto result = coolsynth::presets::readPatchFile(file, getParameterStateTypeName());
    if (! result.succeeded() || result.parameterStateXml == nullptr)
    {
        // a saved sound of another version, clicked in the list: its words on the hint line, as a refused project's;
        // the sound in work stays as it is
        if (result.error == coolsynth::presets::PatchStateError::unsupportedFormatVersion)
            stateNotice = result.message;
        return false;
    }
    auto plays = [&](const juce::String& prefix)
    {
        for (auto* child : result.parameterStateXml->getChildWithTagNameIterator(apvtsParameterChildType))
        {
            const auto id = child->getStringAttribute(apvtsParameterIdProperty);
            if (id.startsWith(prefix) && (id.matchesWildcard("p?.g?.type", true) || id.matchesWildcard("p?.p?.type", true))
                && juce::roundToInt(child->getDoubleAttribute(apvtsParameterValueProperty)) != 0)
                return true;
        }
        return false;
    };
    // A saved sound of both layers is a combination, and one with no layer playing an empty sound: they load whole. One of
    // layer B alone loads into the layer as one of layer A would, the other layer kept (0.43.0: it loaded whole and
    // emptied layer A, TODO 41).
    const bool aPlays = plays("pA."), bPlays = plays("pB.");
    if (aPlays == bPlays)
        return loadMySound(file);
    const auto root = juce::parseXML(file);
    const auto name = root != nullptr ? root->getStringAttribute("name", file.getFileNameWithoutExtension()) : file.getFileNameWithoutExtension();
    const auto macros = splitNames(root != nullptr ? root->getStringAttribute(mySoundMacrosProperty) : juce::String());
    auto state = std::move(result.parameterStateXml);
    if (bPlays)
        swapLayersInState(*state);
    const bool older = result.olderVersion; // an older version's sound: what it does not name at its default (K1)
    const bool loaded = loadIntoLayer(layer, [&] { return applyParameterStateXml(*state, older); }, { -1, file, name }, macros);
    if (loaded)
        sayRetiredSources(name);
    if (loaded && result.newerVersion)
        sayNewer(newerSoundNotice);
    return loaded;
}

int SynthAudioProcessor::keepMasterRoutes(int from, int to, const std::vector<float>& now, std::vector<float>& target) const
{
    // 0.12.2 (D554): a copy leaves the master effects as they were. The engine adds each layer's routes to a master
    // effect, so a copied one moved it twice and the Matrix listed it twice. The source layer's routes to a master
    // effect are not copied, and the target layer's own stay in their rows. Every other route of the source is copied
    // as before, to its own row, or to the first free row when a kept master route holds that one (with every row
    // taken, it is left out: 8 rows, so only a target with master routes and a source with 8 others).
    namespace pv3 = coolsynth::parameters::v3;
    namespace ed = coolsynth::synth::v3::effectDestination;
    constexpr int count = coolsynth::synth::v3::effectRouteCount;
    const auto& all = getParameters();
    const auto fromPart = from == 1 ? pv3::Part::b : pv3::Part::a;
    const auto toPart = to == 1 ? pv3::Part::b : pv3::Part::a;
    const auto plain = [&](pv3::Part part, int route, const char* field) -> float
    {
        const auto it = indexOfId.find(pv3::effectRouteParameterId(part, route, field));
        if (it == indexOfId.end() || static_cast<std::size_t>(it->second) >= now.size())
            return 0.0f;
        auto* p = dynamic_cast<juce::RangedAudioParameter*>(all[it->second]);
        return p != nullptr ? p->convertFrom0to1(now[static_cast<std::size_t>(it->second)]) : 0.0f;
    };
    const auto toMaster = [&](pv3::Part part, int route) { return ed::isMaster(juce::roundToInt(plain(part, route, "dst"))); };
    // as ModRoutings counts a row free: no source, no destination, no amount
    const auto inUse = [&](pv3::Part part, int route)
    {
        return juce::roundToInt(plain(part, route, "src")) != 0 || juce::roundToInt(plain(part, route, "dst")) != 0
               || plain(part, route, "amount") != 0.0f;
    };
    std::array<bool, count> sourceMaster {}, targetMaster {};
    bool any = false;
    for (int r = 0; r < count; ++r)
    {
        sourceMaster[static_cast<std::size_t>(r)] = toMaster(fromPart, r + 1);
        targetMaster[static_cast<std::size_t>(r)] = toMaster(toPart, r + 1);
        any = any || sourceMaster[static_cast<std::size_t>(r)] || targetMaster[static_cast<std::size_t>(r)];
    }
    if (! any)
        return 0; // no master route in either layer: the copy as it was
    // each target row: -1 kept as its layer held it, 0 emptied, else the source's route (1 to 8) copied there
    std::array<int, count> plan {};
    std::vector<int> waiting;
    for (int r = 0; r < count; ++r)
    {
        const auto k = static_cast<std::size_t>(r);
        if (targetMaster[k])
            plan[k] = -1;
        if (sourceMaster[k] || ! inUse(fromPart, r + 1))
            continue;
        if (targetMaster[k])
            waiting.push_back(r + 1);
        else
            plan[k] = r + 1;
    }
    int leftOut = 0; // 0.22.0: said in the copy's notice
    for (const int route : waiting)
    {
        bool placed = false;
        for (auto& row : plan)
            if (row == 0)
            {
                row = route;
                placed = true;
                break;
            }
        if (! placed)
            ++leftOut;
    }
    // a row's settings by their field ("src", "amount"), each layer's
    const auto fieldsOf = [&](pv3::Part part, int route)
    {
        std::map<juce::String, int> out;
        const auto prefix = pv3::effectRouteParameterId(part, route, "");
        for (auto it = indexOfId.lower_bound(prefix); it != indexOfId.end() && it->first.startsWith(prefix); ++it)
            out.emplace(it->first.substring(prefix.length()), it->second);
        return out;
    };
    for (int r = 0; r < count; ++r)
    {
        const auto rowFields = fieldsOf(toPart, r + 1);
        const int what = plan[static_cast<std::size_t>(r)];
        const auto copied = what > 0 ? fieldsOf(fromPart, what) : std::map<juce::String, int> {};
        for (const auto& [field, index] : rowFields)
        {
            const auto i = static_cast<std::size_t>(index);
            if (i >= target.size())
                continue;
            if (what < 0)
                target[i] = now[i];
            else if (what > 0)
            {
                if (const auto twin = copied.find(field); twin != copied.end())
                    target[i] = now[static_cast<std::size_t>(twin->second)];
            }
            else
                target[i] = all[index]->getDefaultValue();
        }
    }
    return leftOut;
}

void SynthAudioProcessor::copyLayerValues(int from, int to)
{
    // a slot's type before its own settings, or a first setting written under the type still there snaps (WP14 F9)
    const unsigned source = from == 1 ? static_cast<unsigned>(editedB) : static_cast<unsigned>(editedA);
    auto target = captureNormalisedValues();
    const auto now = target;
    for (std::size_t i = 0; i < now.size(); ++i)
        if (const int twin = otherLayerIndex[i]; twin >= 0 && parameterPart[i] == source)
            target[static_cast<std::size_t>(twin)] = now[i];
    routesLeftOut = keepMasterRoutes(from, to, now, target);
    writeValues(target);
    // and its own files (WP14 F2)
    restoreUserFiles(filesMoved(userFilesText(), userFilesText(), from == 1 ? "pB_" : "pA_", to == 1 ? "pB_" : "pA_"));
}

void SynthAudioProcessor::copyLayer(int from, int to)
{
    from = juce::jlimit(0, 1, from);
    to = juce::jlimit(0, 1, to);
    if (from == to)
        return;
    performUndoableEdit("Copy layer", [&]
    {
        const BulkEdit whole(*this);
        copyLayerValues(from, to);
        layerSounds[static_cast<std::size_t>(to)] = layerSounds[static_cast<std::size_t>(from)];
        layerSounds[0].combination = layerSounds[1].combination = false; // a copy, not a combination
        layerCopied(to, from); // its held macros, and no name left on a knob that moves nothing (WP15 E6)
        updatePatchName();
        moveLoadedLayer(from, to, false); // Revert: each layer as the sound its name says was loaded
    });
    followMacroNames(); // the host hears the names that went (WP15 E6)
}

// ---- Lock through sound changes (WP11 bundle 3) -------------------------------------------------------------------------

namespace
{
    /** A slot's own setting whose meaning is its type's (p1 to p12): its slot's type parameter, else empty. */
    juce::String typeIdOfGeneric(const juce::String& id)
    {
        const auto last = id.fromLastOccurrenceOf(".", false, false);
        if (! last.startsWithChar('p') || ! last.substring(1).containsOnly("0123456789") || last.length() < 2)
            return {};
        const auto slot = id.upToLastOccurrenceOf(".", false, false);
        const auto code = slot.fromLastOccurrenceOf(".", false, false);
        if (code.length() < 2 || ! juce::String("gpif").containsChar(code[0]) || ! code.substring(1).containsOnly("0123456789"))
            return {};
        return slot + ".type";
    }
}

juce::String SynthAudioProcessor::lockTypeOf(const juce::String& id) const
{
    if (const auto typeId = typeIdOfGeneric(id); typeId.isNotEmpty())
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameters.getParameter(typeId)))
            return type->getCurrentChoiceName();
    return {};
}

bool SynthAudioProcessor::isLocked(const juce::String& parameterId) const
{
    // a slot's own setting only while the slot holds the type it was locked on (WP15 E7): a Comb's first setting is
    // not the Ladder's Cutoff that was locked, and a load would not keep it either (keepLocked)
    const auto found = locks.find(parameterId);
    return found != locks.end() && (found->second.isEmpty() || lockTypeOf(parameterId) == found->second);
}

juce::String SynthAudioProcessor::lockedOnType(const juce::String& parameterId) const
{
    const auto found = locks.find(parameterId);
    return found != locks.end() ? found->second : juce::String();
}

void SynthAudioProcessor::setLocked(const juce::String& parameterId, bool locked)
{
    if (parameters.getParameter(parameterId) == nullptr || locked == isLocked(parameterId))
        return;
    if (locked)
        locks[parameterId] = lockTypeOf(parameterId); // a lock waiting for another type gives way: one lock a setting
    else
        locks.erase(parameterId);
    ++lockRevision;
    parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads its values again: the padlock with them
}

juce::StringArray SynthAudioProcessor::lockedSettings() const
{
    juce::StringArray ids;
    for (const auto& entry : locks)
        ids.add(entry.first);
    return ids;
}

void SynthAudioProcessor::clearLocks()
{
    if (locks.empty())
        return;
    locks.clear();
    ++lockRevision;
    parameterChanges.fetch_add(1, std::memory_order_relaxed);
}

std::map<juce::String, float> SynthAudioProcessor::lockedValues() const
{
    std::map<juce::String, float> values;
    for (const auto& entry : locks)
        if (auto* p = parameters.getParameter(entry.first))
            values[entry.first] = p->getValue();
    return values;
}

void SynthAudioProcessor::keepLocked(const std::map<juce::String, float>& before)
{
    // each locked setting back to its value before the load; a slot's own setting only where the slot holds the type it
    // was locked on (Cutoff is Ladder's: another type's first setting is another thing)
    for (const auto& [id, type] : locks)
        if (const auto value = before.find(id); value != before.end())
            if (auto* p = parameters.getParameter(id); p != nullptr && (type.isEmpty() || lockTypeOf(id) == type) && p->getValue() != value->second)
                p->setValueNotifyingHost(value->second);
}

void SynthAudioProcessor::setLayerSound(int layer, int program, const juce::File& mySound, const juce::String& name)
{
    auto& sound = layerSounds[layer == 1 ? 1u : 0u];
    sound = {};
    sound.program = program >= 0 && program < coolsynth::presets::getFactoryPresetCount() ? program : -1;
    sound.mySound = mySound;
    sound.name = name;
    layerSounds[0].combination = layerSounds[1].combination = false; // a copy, not a combination
    updatePatchName();
    noteLoadedLayer(layer, nullptr); // Revert: the layer as pasted
}

void SynthAudioProcessor::swapLayers()
{
    // locked, Arp and Hold are the player's, not the sound's: the line goes on as over a sound picked (D712)
    std::optional<ArpLineMayCross> line;
    if (isLocked("arpEnabled") && isLocked("arpLatch"))
        line.emplace(*this);
    performUndoableEdit("Swap layers", [&]
    {
        const NewSoundScope newSound(*this);
        swapLayersNow();
    });
    followMacroNames();
}

void SynthAudioProcessor::addLayer(int layer)
{
    static const coolsynth::presets::FactoryPreset init { "Init", "Workshop", {}, {} };
    loadIntoLayer(layer, [&]
    {
        coolsynth::presets::applyFactoryPreset(parameters, init);
        return true;
    }, { -1, {}, "Init" }, init.macroNames);
    followMacroNames();
}

void SynthAudioProcessor::deleteLayer(int layer)
{
    layer = juce::jlimit(0, 1, layer);
    if (! layerHasSound(1 - layer))
        return; // a single layer is always A, and stays
    performUndoableEdit(juce::String("Delete layer ") + (layer == 1 ? "B" : "A"), [&]
    {
        if (layer == 0)
            swapLayersNow(); // layer B becomes layer A
        emptyLayer(1);
        // its effects go with it: an empty layer holds no inserts (they would sound again with the next "+ Layer B")
        const BulkEdit whole(*this);
        for (int s = 1; s <= 6; ++s)
            if (auto* type = parameters.getParameter("pB.i" + juce::String(s) + ".type"); type != nullptr && type->getValue() != 0.0f)
                type->setValueNotifyingHost(0.0f);
    });
    followMacroNames();
}

void SynthAudioProcessor::loadInit()
{
    static const coolsynth::presets::FactoryPreset init { "Init", "Workshop", {}, {} };
    performUndoableEdit("Load Init", [&]
    {
        dropRefusedState();
        setSoloLayer(-1);
        playingFactorySound = false;
        coolsynth::diag::record(coolsynth::diag::Event::presetLoaded, -1, 0, 0.0f, 0.0f, "Init");
        const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true);
        const BulkEdit whole(*this);
        const NewSoundScope newSound(*this);
        const juce::ScopedValueSetter<bool> loading(loadingSound, true);
        coolsynth::presets::applyFactoryPreset(parameters, init);
        clearLocks(); // Init lets go of every lock, as Serum 2's Init Preset does (WP11)
        playingMySoundFile = juce::File();
        setPatchIdentity(init.name, false);
        layerSounds[0] = { -1, {}, init.name, false };
        layerSounds[1] = {};
        soundMacroNames = init.macroNames;
        currentSoundKind = init.kind;
        dropPinWrites();
        setPins({});
        clearHeldMacros(0);
        clearHeldMacros(1);
        noteLoadedNow();
        loadsCounted.fetch_add(1, std::memory_order_relaxed);
    });
    followMacroNames();
}

void SynthAudioProcessor::swapLayersNow()
{
    {
        const BulkEdit whole(*this);
        const auto now = captureNormalisedValues();
        auto target = now;
        for (std::size_t i = 0; i < now.size(); ++i)
            if (const int twin = otherLayerIndex[i]; twin >= 0)
                target[i] = now[static_cast<std::size_t>(twin)];
        writeValues(target); // each slot's type before its settings (WP14 F9)
        restoreUserFiles(filesSwapped(userFilesText())); // each layer's own files go with it (WP14 F2)
        std::swap(layerSounds[0], layerSounds[1]);
        layerSounds[0].combination = layerSounds[1].combination = false;
        for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k) // what each layer holds goes with it (D390)
        {
            auto& a = heldMacros[0][static_cast<std::size_t>(k)];
            auto& b = heldMacros[1][static_cast<std::size_t>(k)];
            const float kept = a.load(std::memory_order_relaxed);
            a.store(b.load(std::memory_order_relaxed), std::memory_order_relaxed);
            b.store(kept, std::memory_order_relaxed);
        }
        auto pins = pinTable; // the pins go with their layer (WP31): Cutoff A's knob is Cutoff B's now
        for (auto& pin : pins)
            if (pin.parameterId.startsWith("pA.") || pin.parameterId.startsWith("pB."))
                pin.parameterId = (pin.parameterId.startsWith("pA.") ? "pB." : "pA.") + pin.parameterId.substring(3);
        setPins(pins);
        updatePatchName();
        moveLoadedLayer(0, 1, true); // Revert: each layer as loaded, where it is now (WP14 F6)
    }
}

void SynthAudioProcessor::doubleLayer(int from)
{
    from = juce::jlimit(0, 1, from);
    const int to = 1 - from;
    performUndoableEdit("Double layer", [&]
    {
        const BulkEdit whole(*this);
        copyLayerValues(from, to);
        layerSounds[static_cast<std::size_t>(to)] = layerSounds[static_cast<std::size_t>(from)];
        layerSounds[0].combination = layerSounds[1].combination = false; // a copy, not a combination
        auto set = [&](const juce::String& id, float value)
        {
            if (auto* p = parameters.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(value));
        };
        const juce::String a = from == 1 ? "pB." : "pA.", b = to == 1 ? "pB." : "pA.";
        const float level = parameters.getRawParameterValue(a + "mix.level")->load() - 3.0f;
        set(a + "mix.level", level);
        set(b + "mix.level", level);
        set(coolsynth::parameters::v3::layerDetuneParameterId, 14.0f);
        set(coolsynth::parameters::v3::layerSpreadParameterId, 0.5f);
        layerCopied(to, from);
        updatePatchName();
        moveLoadedLayer(from, to, false);
    });
    followMacroNames(); // the host hears the names that went (WP15 E6)
}

void SynthAudioProcessor::octaveLayer(int from, int semitones)
{
    from = juce::jlimit(0, 1, from);
    const int to = 1 - from;
    performUndoableEdit("Octave layer", [&]
    {
        const BulkEdit whole(*this);
        copyLayerValues(from, to);
        layerSounds[static_cast<std::size_t>(to)] = layerSounds[static_cast<std::size_t>(from)];
        layerSounds[0].combination = layerSounds[1].combination = false; // a copy, not a combination
        const juce::String a = from == 1 ? "pB." : "pA.", b = to == 1 ? "pB." : "pA.";
        if (auto* transpose = parameters.getParameter(b + "mix.transpose"))
            transpose->setValueNotifyingHost(transpose->convertTo0to1(parameters.getRawParameterValue(a + "mix.transpose")->load()
                                                                      + static_cast<float>(semitones)));
        if (auto* level = parameters.getParameter(b + "mix.level"))
            level->setValueNotifyingHost(level->convertTo0to1(parameters.getRawParameterValue(a + "mix.level")->load() - 6.0f));
        layerCopied(to, from);
        updatePatchName();
        moveLoadedLayer(from, to, false);
    });
    followMacroNames(); // the host hears the names that went (WP15 E6)
}

void SynthAudioProcessor::resetSound()
{
    clearLocks(); // Reset lets go of every lock (WP11)
    setSoloLayer(-1);
    if (const int start = startSoundIndex(); start >= 0)
        applyProgram(start); // every parameter to its default first, then the sound: layer B empty, all centred
    const BulkEdit whole(*this);
    for (const char* id : { coolsynth::parameters::ids::volumeFx, coolsynth::parameters::ids::volumeMaster })
        if (auto* fader = parameters.getParameter(id); fader != nullptr && fader->getValue() != 1.0f)
            fader->setValueNotifyingHost(1.0f); // at the top: the sound as designed (D184)
    if (auto* boost = parameters.getParameter(coolsynth::parameters::ids::masterBoost); boost != nullptr && boost->getValue() != 0.0f)
        boost->setValueNotifyingHost(0.0f); // and no boost over it (D225)
    undoHistory.clear();
}

void SynthAudioProcessor::emptyLayer(int layer)
{
    layer = juce::jlimit(0, 1, layer);
    const juce::String prefix = layer == 1 ? "pB" : "pA";
    const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true);
    const BulkEdit whole(*this);
    NewSoundScope newSound(*this, layer);
    if (! layerHasSound(layer))
        newSound.onlyIfChanged(); // empty already
    const unsigned marksBefore = editedParts();
    // Its knobs (D380): the ones it read, and its own place's (A 1 to 4, B 5 to 8), unless the layer still playing reads
    // them or a pin elsewhere holds them (WP31); the pins into it go with their renames
    dropLayerPins(layer);
    std::array<bool, coolsynth::synth::v3::macroCount> its {};
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        its[static_cast<std::size_t>(k)] = (k / 4 == layer || layerReadsMacro(layer, k)) && ! layerReadsMacro(1 - layer, k)
                                           && pinTable[static_cast<std::size_t>(k)].empty();
    for (int s = 1; s <= 3; ++s)
        for (const char* kind : { ".g", ".p" })
            if (auto* type = parameters.getParameter(prefix + kind + juce::String(s) + ".type"); type != nullptr && type->getValue() != 0.0f)
                type->setValueNotifyingHost(0.0f);
    layerSounds[static_cast<std::size_t>(layer)] = {};
    // ... and gives their names back: a knob no routing reads and with no name is free again.
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        if (its[static_cast<std::size_t>(k)])
            soundMacroNames[static_cast<std::size_t>(k)] = {};
    clearHeldMacros(layer);
    noteLoadedLayer(layer, nullptr); // Revert: the layer stays empty (WP14)
    // its edits go with it; the other layer's and the rest stay marked (D425)
    updatePatchName(marksBefore & ~(layer == 1 ? static_cast<unsigned>(editedB) : static_cast<unsigned>(editedA)));
}

void SynthAudioProcessor::layerCopied(int to, int from)
{
    to = juce::jlimit(0, 1, to);
    if (from == 0 || from == 1)
        copyHeldMacros(from, to);
    else
        clearHeldMacros(to);
    // the pins into the layer copied over go: a copy carries none (WP31)
    dropLayerPins(to);
    // a name on a knob that moves nothing goes, as emptyLayer gives names back (WP15 E6); a pin's rename stays (WP31)
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        if (soundMacroNames[static_cast<std::size_t>(k)].isNotEmpty() && pinTable[static_cast<std::size_t>(k)].empty()
            && ! layerReadsMacro(0, k) && ! layerReadsMacro(1, k))
            soundMacroNames[static_cast<std::size_t>(k)] = {};
}

void SynthAudioProcessor::copyHeldMacros(int from, int to) noexcept
{
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        heldMacros[static_cast<std::size_t>(juce::jlimit(0, 1, to))][static_cast<std::size_t>(k)]
            .store(heldMacros[static_cast<std::size_t>(juce::jlimit(0, 1, from))][static_cast<std::size_t>(k)].load(std::memory_order_relaxed),
                   std::memory_order_relaxed);
}

bool SynthAudioProcessor::layerReadsMacro(int layer, int macro) const
{
    if (! layerHasSound(layer))
        return false; // an empty layer plays nothing: its rows move nothing
    if (! std::isnan(heldMacro(layer, macro)))
        return false; // held at its own value (D390): the knob does not move it
    const juce::String prefix = layer == 1 ? "pB." : "pA.";
    for (auto* base : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(base); p != nullptr && isRoutingSourceId(p->paramID, prefix)
            && macroOfSource(juce::roundToInt(p->convertFrom0to1(p->getValue()))) == macro)
            return true;
    return false;
}

void SynthAudioProcessor::sayRetiredSources(const juce::String& soundName)
{
    // D590: one plain line in the notice line; the file stays as it is
    if (const auto said = coolsynth::plugin::retiredSourcesNotice(retiredFound, soundName); said.isNotEmpty())
        stateNotice = said;
    retiredFound = {};
}

void SynthAudioProcessor::sayNewer(const juce::String& words)
{
    // 1.0: a newer version's project or sound read as far as this version knows, said once, before anything else said
    stateNotice = stateNotice.isEmpty() ? words : words + " " + stateNotice;
}

juce::String SynthAudioProcessor::takeStateNotice()
{
    return std::exchange(stateNotice, {});
}

void SynthAudioProcessor::startFlightRecorderIfWanted()
{
    // The standalone app and the plugin record; tools and tests only when asked (COOLSYNTH_FLIGHT_LOG). A plugin in a
    // test program's host (COOLSYNTH_TEST_HOST, D228) does not, so the player's own logs are not crowded out.
    const bool testHost = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_TEST_HOST", {}).isNotEmpty();
    if ((madeByHostOrApp() && ! testHost) || juce::SystemStats::getEnvironmentVariable("COOLSYNTH_FLIGHT_LOG", {}).isNotEmpty())
    {
        auto& recorder = coolsynth::diag::FlightRecorder::instance();
        const bool first = ! recorder.running();
        recorder.start();
        if (first)
            coolsynth::diag::record(coolsynth::diag::Event::sessionStart, 0, 0, 0.0f, 0.0f,
                                    coolsynth::build::getBuildIdentity().toRawUTF8());
    }
}

coolsynth::ui::InterfaceModel& SynthAudioProcessor::getInterfaceModel()
{
    if (interfaceModel == nullptr)
        interfaceModel = std::make_unique<coolsynth::ui::InterfaceModel>(*this);
    return *interfaceModel;
}

coolsynth::ui::ModRoutings& SynthAudioProcessor::getModRoutings()
{
    if (modRoutings == nullptr)
        modRoutings = std::make_unique<coolsynth::ui::ModRoutings>(*this);
    return *modRoutings;
}

void SynthAudioProcessor::rememberViewState(bool saveNow)
{
    ++viewStateAsks;
    if (! madeByHostOrApp())
        return; // a test or a tool: this computer's options stay as they are
    coolsynth::ui::storeViewState(viewState, pluginOptions());
    if (saveNow)
        pluginOptions().saveIfNeeded();
}

void SynthAudioProcessor::chooseWindowSize(int percent)
{
    windowSizeChosen = juce::jlimit(75, 200, percent);
    keepEditorScale(windowSizeChosen / 100.0);
    if (! madeByHostOrApp())
        return;
    pluginOptions().setValue("panel.windowSize", windowSizeChosen);
    pluginOptions().saveIfNeeded();
}

void SynthAudioProcessor::choosePanelTheme(int theme)
{
    panelThemeChosen = juce::jlimit(0, lastPanelTheme(), theme);
    if (! madeByHostOrApp())
        return;
    pluginOptions().setValue("panel.theme", panelThemeChosen);
    pluginOptions().saveIfNeeded();
}

float SynthAudioProcessor::internalTempo() const noexcept
{
    if (isApp())
        return static_cast<float>(appTempoNow.load(std::memory_order_relaxed));
    return parameterValues.arpInternalTempoBpm != nullptr ? parameterValues.arpInternalTempoBpm->load() : 120.0f;
}

void SynthAudioProcessor::chooseAppTempo(double bpm)
{
    appTempoNow.store(juce::jlimit(40.0, 240.0, std::round(bpm * 10.0) / 10.0), std::memory_order_relaxed);
    parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads again
    if (! madeByHostOrApp() || ! isApp())
        return;
    pluginOptions().setValue("app.tempo", appTempo());
    // a drag sets it many times a second: written at most once a second, and the options file saves the last at exit
    if (const auto now = juce::Time::getMillisecondCounter(); now - appTempoSaved >= 1000u)
    {
        appTempoSaved = now;
        pluginOptions().saveIfNeeded();
    }
}

std::optional<double> SynthAudioProcessor::tapAppTempo(double milliseconds)
{
    // as TAP on the top bar (PlayStrip): the app's tempo, never a host's
    if (! isApp())
        return std::nullopt;
    const auto bpm = appTaps.tap(milliseconds);
    if (bpm.has_value())
        chooseAppTempo(*bpm);
    return bpm;
}

void SynthAudioProcessor::chooseMidiClockIn(int mode)
{
    clockInMode.store(juce::jlimit(0, 2, mode), std::memory_order_relaxed);
    parameterChanges.fetch_add(1, std::memory_order_relaxed); // the panel reads again
    if (! madeByHostOrApp())
        return;
    pluginOptions().setValue("clock.in", midiClockIn());
    pluginOptions().saveIfNeeded();
}

void SynthAudioProcessor::followClockTempo()
{
    // the clock's reading moves in 0.1 steps; the app's tempo takes each, and keeps the last when the clock stops
    const double clock = followedClockTempo();
    if (! isApp() || clock <= 0.0 || std::abs(clock - appTempo()) < 0.05)
        return;
    chooseAppTempo(clock);
}

void SynthAudioProcessor::keepTempoWithSound(bool on)
{
    auto* flag = parameters.getParameter(soundOwnTempoId);
    if (flag == nullptr)
        return;
    auto* tempo = parameters.getParameter(coolsynth::parameters::ids::arpInternalTempoBpm);
    // the tempo in use: the app's (a followed clock's is the app's too, followClockTempo), or the host's
    const float inUse = tempo != nullptr ? tempo->getNormalisableRange().snapToLegalValue(tempoToKeep()) : 0.0f;
    const bool tempoMoves = on && tempo != nullptr && std::abs(tempo->convertFrom0to1(tempo->getValue()) - inUse) >= 0.05f;
    const bool flagMoves = (flag->getValue() >= 0.5f) != on;
    if (! tempoMoves && ! flagMoves)
        return;
    performUndoableEdit(on ? "Own tempo on" : "Own tempo off", [&]
    {
        if (tempoMoves)
            tempo->setValueNotifyingHost(tempo->convertTo0to1(inUse));
        if (flagMoves)
            flag->setValueNotifyingHost(on ? 1.0f : 0.0f);
    });
}

void SynthAudioProcessor::followSoundTempo()
{
    const auto loads = loadsMade();
    if (loads == soundTempoLoadsSeen)
        return;
    soundTempoLoadsSeen = loads;
    // an audition's sound is not the one kept; the clock's tempo wins while one is followed (D235)
    if (! isApp() || ! soundBringsTempo() || previewKeeps() || followedClockTempo() > 0.0
        || parameterValues.arpInternalTempoBpm == nullptr)
        return;
    const double own = parameterValues.arpInternalTempoBpm->load(std::memory_order_relaxed);
    if (std::abs(own - appTempo()) >= 0.05)
        chooseAppTempo(own);
}

void SynthAudioProcessor::chooseComputerKeys(bool on)
{
    computerKeysChosen = on;
    if (! madeByHostOrApp())
        return;
    pluginOptions().setValue("keys.computer", on);
    pluginOptions().saveIfNeeded();
}

void SynthAudioProcessor::choosePanelValueMarks(bool on)
{
    panelValueMarksChosen = on;
    if (! madeByHostOrApp())
        return;
    pluginOptions().setValue("panel.valueMarks", on);
    pluginOptions().saveIfNeeded();
}

void SynthAudioProcessor::choosePreviewOnPick(bool on)
{
    previewOnPickChosen = on;
    if (! on)
        stopPreviewedPick();
    if (! madeByHostOrApp())
        return;
    pluginOptions().setValue("browser.preview", on);
    pluginOptions().saveIfNeeded();
}

void SynthAudioProcessor::playPhraseAfterPick(int sound)
{
    // the picked sound's own kind: a sound loaded into one layer leaves the whole sound's as it was
    pickedForPreview = sound;
    const auto kind = sound >= 0 && sound < coolsynth::presets::getFactoryPresetCount() ? coolsynth::presets::getFactoryPreset(sound).kind
                                                                                        : getInterfaceModel().kindOfSound(sound);
    phrases.playAfterPick(coolsynth::preview::phraseIndexFor(kind), soundLoads(), juce::Time::getMillisecondCounter());
}

juce::AudioProcessorEditor* SynthAudioProcessor::createEditor()
{
    // D684: the web editor, the only one (docs/design/screen.md, "The web editor in the plugin")
    return coolsynth::screen::makeEditor(*this);
}

// ---- CLAP host modulation (0.30.0) ------------------------------------------------------------------------------

void SynthAudioProcessor::bindHostModulation()
{
    namespace pv3 = coolsynth::parameters::v3;
    const auto counts = clapHost.build(*this, parameters);
    for (std::size_t part = 0; part < hostReads.parts.size(); ++part)
        hostReads.parts[part] = pv3::bindPartPointers(clapHost, part == 0 ? pv3::Part::a : pv3::Part::b);
    hostReads.masterEffects = pv3::bindMasterEffectPointers(clapHost);
    hostReads.arp = coolsynth::synth::bindArpPointers(clapHost);
    hostReads.chord = pv3::bindChordPointers(clapHost);
    for (auto& [id, memberPtr] : coolsynth::synth::kGlobalParamPtrBindings)
        hostReads.globals.*memberPtr = clapHost.getRawParameterValue(id);
    hostReads.layerBalance = clapHost.getRawParameterValue(pv3::layerBalanceParameterId);
    hostReads.layerDetune = clapHost.getRawParameterValue(pv3::layerDetuneParameterId);
    hostReads.layerSpread = clapHost.getRawParameterValue(pv3::layerSpreadParameterId);
    synthEngine.setHostModulation(&clapHost.table());
    juce::ignoreUnused(counts);
}

bool SynthAudioProcessor::supportsDirectEvent(uint16_t spaceId, uint16_t type)
{
    // the host's notes with their ids, and its offsets; everything else (MIDI, values, transport) as the wrapper does it
    return spaceId == CLAP_CORE_EVENT_SPACE_ID
        && (type == CLAP_EVENT_NOTE_ON || type == CLAP_EVENT_NOTE_OFF || type == CLAP_EVENT_NOTE_CHOKE || type == CLAP_EVENT_PARAM_MOD);
}

void SynthAudioProcessor::handleDirectEvent(const clap_event_header_t* event, int sampleOffset)
{
    if (event == nullptr || event->space_id != CLAP_CORE_EVENT_SPACE_ID)
        return;
    const int time = static_cast<int>(event->time) - sampleOffset;
    switch (event->type)
    {
        case CLAP_EVENT_NOTE_ON:
        {
            const auto* note = reinterpret_cast<const clap_event_note*>(event);
            clapHost.noteOn(note->note_id, note->port_index, note->channel, note->key, note->velocity, time);
            break;
        }
        case CLAP_EVENT_NOTE_OFF:
        case CLAP_EVENT_NOTE_CHOKE: // a choke ends the note as a key let go does: its release, never a cut that clicks
        {
            const auto* note = reinterpret_cast<const clap_event_note*>(event);
            clapHost.noteOff(note->note_id, note->port_index, note->channel, note->key, note->velocity, time);
            break;
        }
        case CLAP_EVENT_PARAM_MOD:
        {
            const auto* mod = reinterpret_cast<const clap_event_param_mod*>(event);
            auto* variant = static_cast<JUCEParameterVariant*>(mod->cookie);
            if (variant == nullptr)
                variant = findParameterByParameterId(mod->param_id);
            if (variant != nullptr && variant->processorParam != nullptr)
                clapHost.modulate(variant->processorParam->getParameterIndex(), mod->note_id, mod->port_index, mod->channel,
                                  mod->key, mod->amount);
            break;
        }
        default:
            break;
    }
}

bool SynthAudioProcessor::voiceInfoGet(clap_voice_info* info)
{
    if (info == nullptr)
        return false;
    // both layers' voices, each note its own (a unison stack is one note's)
    constexpr auto voices = static_cast<uint32_t>(coolsynth::synth::v3::Part::maxVoices * coolsynth::synth::v3::partCount);
    info->voice_count = voices;
    info->voice_capacity = voices;
    info->flags = CLAP_VOICE_INFO_SUPPORTS_OVERLAPPING_NOTES;
    return true;
}

void SynthAudioProcessor::addOutboundEventsToQueue(const clap_output_events* out, const juce::MidiBuffer&, int sampleOffset)
{
    // the notes that ended in the block just played, at its start (CLAP_EVENT_NOTE_END); nothing else goes out
    clapHost.pushEnded(out, static_cast<uint32_t>(std::max(0, sampleOffset)));
}

// ---- CLAP remote control pages (D216) ---------------------------------------------------------------------------

uint32_t SynthAudioProcessor::remoteControlsPageCount() noexcept
{
    if (remotePagesNow.empty())
        remotePagesNow = coolsynth::plugin::remotePages(getInterfaceModel());
    return static_cast<uint32_t>(remotePagesNow.size());
}

bool SynthAudioProcessor::remoteControlsPageFill(uint32_t pageIndex, juce::String& sectionName, uint32_t& pageID,
                                                 juce::String& pageName,
                                                 std::array<juce::AudioProcessorParameter*, CLAP_REMOTE_CONTROLS_COUNT>& params) noexcept
{
    if (remotePagesNow.empty())
        remotePagesNow = coolsynth::plugin::remotePages(getInterfaceModel());
    if (pageIndex >= remotePagesNow.size())
        return false;
    const auto& page = remotePagesNow[pageIndex];
    sectionName = page.section;
    pageID = page.id;
    pageName = page.name;
    for (std::size_t knob = 0; knob < params.size(); ++knob)
    {
        const auto& id = knob < page.parameterIds.size() ? page.parameterIds[knob] : juce::String();
        params[knob] = id.isEmpty() ? nullptr : parameters.getParameter(id);
    }
    return true;
}

void SynthAudioProcessor::renameMacro(int macro, const juce::String& name)
{
    if (! juce::isPositiveAndBelow(macro, coolsynth::synth::v3::macroCount))
        return;
    const auto clean = name.replaceCharacter(',', ' ').trim(); // the saved list is comma-separated (joinNames)
    auto& now = soundMacroNames[static_cast<std::size_t>(macro)];
    if (clean == now)
        return;
    // one undo step (the snapshot keeps the names); the sound reads (edited), as a macro's own value does (D425)
    performUndoableEdit("Rename Macro " + juce::String(macro + 1), [this, &now, &clean]
    {
        now = clean;
        setEditedParts(editedParts() | editedGlobal);
    });
    followMacroNames(); // the host's name for it
    structureChanged(); // the panel names it again
}

void SynthAudioProcessor::clearMacro(int macro, const juce::String& label, const std::function<void()>& edit)
{
    if (! juce::isPositiveAndBelow(macro, coolsynth::synth::v3::macroCount))
        return;
    performUndoableEdit(label, [&]
    {
        if (edit)
            edit();
        soundMacroNames[static_cast<std::size_t>(macro)] = {};
        if (auto* knob = parameters.getParameter(coolsynth::parameters::v3::macroParameterId(macro + 1)))
            knob->setValueNotifyingHost(knob->convertTo0to1(0.0f));
        setEditedParts(editedParts() | editedGlobal);
    });
    followMacroNames(); // the host's name for it
    structureChanged(); // the panel reads the place again: Free, its "+"
}

void SynthAudioProcessor::followMacroNames()
{
    // The knobs' targets first (WP31): a pin's or a default's name is its setting's
    followPins();
    // The sound's 8 names (D375, D380); a knob without one keeps its plain name. A pin or a default: its setting's own,
    // unless renamed ("1 Cutoff", "5 Glide A", WP31).
    bool changed = false;
    for (std::size_t m = 0; m < soundMacroNames.size(); ++m)
        if (auto* macro = macroParameters[m])
            changed = macro->setSoundName(knobName(static_cast<int>(m))) || changed;
    if (changed)
    {
        parameterNamesChanged.store(true, std::memory_order_release);
        structureChanged();
    }
}

// ---- The eight knobs: pins, macros or free (0.10.3, WP31) -------------------------------------------------------------

namespace
{
    bool isKnobId(const juce::String& id) { return id.length() == 6 && id.startsWith("macro"); }

    /** A routing's own setting (the Matrix's rows, an effect's routes): "pA.mod3.amount", "pB.fx1.via". */
    bool isRoutingId(const juce::String& id)
    {
        if (! id.startsWith("pA.") && ! id.startsWith("pB."))
            return false;
        const auto rest = id.substring(3);
        for (const char* lead : { "mod", "fx" })
            if (rest.startsWith(lead) && juce::CharacterFunctions::isDigit(rest[static_cast<int>(std::strlen(lead))]))
                return true;
        return false;
    }

    juce::String pinText(const SynthAudioProcessor::Pin& pin) { return pin.parameterId + "=" + pin.slotType; }
}

const SynthAudioProcessor::Pin& SynthAudioProcessor::pinOf(int knob) const noexcept
{
    static const Pin none {};
    return juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount) ? pinTable[static_cast<std::size_t>(knob)] : none;
}

int SynthAudioProcessor::pinnedKnobOf(const juce::String& parameterId) const
{
    if (parameterId.isEmpty())
        return -1;
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        if (pinTable[static_cast<std::size_t>(k)].parameterId == parameterId)
            return k;
    return -1;
}

bool SynthAudioProcessor::canPin(const juce::String& parameterId) const
{
    auto* p = parameters.getParameter(parameterId);
    if (p == nullptr || isKnobId(parameterId) || isRoutingId(parameterId))
        return false; // the eight themselves, the Matrix's amounts and "Scaled by" (Fork 1 A)
    if (parameterId.endsWith(".type") || dynamic_cast<juce::AudioParameterBool*>(p) != nullptr)
        return false; // a slot's type and the switches have no knob
    return true;
}

void SynthAudioProcessor::pinToKnob(const juce::String& parameterId, int knob)
{
    if (! canPin(parameterId) || ! juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount))
        return;
    const auto k = static_cast<std::size_t>(knob);
    if (pinTable[k].parameterId == parameterId)
        return;
    auto* setting = parameters.getParameter(parameterId);
    // one undo step that replaces whatever was there (Part 11 A): a macro's routings and its name go, the setting's pin
    // on another knob moves here
    performUndoableEdit("Pin " + coolsynth::parameters::v3::settingNameOf(*setting) + " to knob " + juce::String(knob + 1), [&]
    {
        const auto source = static_cast<int>(coolsynth::synth::v3::macroSource(knob));
        for (auto* base : getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(base); r != nullptr
                && (isRoutingSourceId(r->paramID, "pA.") || isRoutingSourceId(r->paramID, "pB."))
                && juce::roundToInt(r->convertFrom0to1(r->getValue())) == source)
                r->setValueNotifyingHost(r->getDefaultValue()); // the row's source back to none
        auto table = pinTable;
        if (const int was = pinnedKnobOf(parameterId); was >= 0)
            table[static_cast<std::size_t>(was)] = {};
        table[k] = { parameterId, lockTypeOf(parameterId) };
        soundMacroNames[k] = {}; // a macro's name goes with it; a pin is named by its setting
        setPins(table);
        setEditedParts(editedParts() | editedGlobal);
    });
    followMacroNames();
}

void SynthAudioProcessor::unpinKnob(int knob)
{
    if (! juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount) || pinTable[static_cast<std::size_t>(knob)].empty())
        return;
    const auto k = static_cast<std::size_t>(knob);
    auto* setting = parameters.getParameter(pinTable[k].parameterId);
    performUndoableEdit("Unpin " + (setting != nullptr ? coolsynth::parameters::v3::settingNameOf(*setting) : juce::String("knob"))
                            + " from knob " + juce::String(knob + 1), [&]
    {
        auto table = pinTable;
        table[k] = {};
        soundMacroNames[k] = {}; // the rename goes with the pin
        setPins(table);
        setEditedParts(editedParts() | editedGlobal);
    });
    followMacroNames();
}

void SynthAudioProcessor::setPins(const Pins& table)
{
    if (table == pinTable)
    {
        followPins(); // the same pins over another sound: a default's Glide may be B's now
        return;
    }
    pinTable = table;
    ++pinRevision;
    pinTargetsSeen.clear(); // worked out again now
    followPins();
    structureChanged();
}

const SynthAudioProcessor::KnobState& SynthAudioProcessor::knobState() const
{
    // What reads each macro is a scan of every setting: worked out once per change of the structure (a routing's source,
    // a slot's type, a load), the pins or the names, not each time a knob is asked about
    const auto key = juce::String(structureEpoch()) + "|" + juce::String(pinRevision) + "|" + joinNames(soundMacroNames);
    if (key == knobStateCache.key)
        return knobStateCache;
    knobStateCache.key = key;
    for (int knob = 0; knob < coolsynth::synth::v3::macroCount; ++knob)
    {
        const auto k = static_cast<std::size_t>(knob);
        knobStateCache.free[k] = pinTable[k].empty() && soundMacroNames[k].isEmpty() && ! layerReadsMacro(0, knob) && ! layerReadsMacro(1, knob);
        // WP40 (D566): a free knob stays empty; the four defaults (Glide, Brightness, Space, Volume) that filled knobs
        // 5 to 8 went, on the panel, the controller and the host's lanes alike
        knobStateCache.fallback[k] = {};
    }
    return knobStateCache;
}

bool SynthAudioProcessor::knobIsFree(int knob) const
{
    return juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount) && knobState().free[static_cast<std::size_t>(knob)];
}

juce::String SynthAudioProcessor::defaultPinOf(int knob) const
{
    return juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount) ? knobState().fallback[static_cast<std::size_t>(knob)] : juce::String();
}

juce::RangedAudioParameter* SynthAudioProcessor::knobTarget(int knob) const
{
    if (! juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount))
        return nullptr;
    const auto& pin = pinTable[static_cast<std::size_t>(knob)];
    if (! pin.empty())
    {
        // a slot's setting only while its slot holds the type it was pinned on
        if (pin.slotType.isNotEmpty() && lockTypeOf(pin.parameterId) != pin.slotType)
            return nullptr;
        return parameters.getParameter(pin.parameterId);
    }
    const auto fallback = defaultPinOf(knob);
    return fallback.isNotEmpty() ? parameters.getParameter(fallback) : nullptr;
}

juce::String SynthAudioProcessor::knobName(int knob) const
{
    if (! juce::isPositiveAndBelow(knob, coolsynth::synth::v3::macroCount))
        return {};
    const auto& own = soundMacroNames[static_cast<std::size_t>(knob)];
    if (own.isNotEmpty() || ! pinTable[static_cast<std::size_t>(knob)].empty())
    {
        if (own.isNotEmpty())
            return own; // the player's rename, or a macro's name
        if (auto* p = parameters.getParameter(pinTable[static_cast<std::size_t>(knob)].parameterId))
        {
            auto name = coolsynth::parameters::v3::settingNameOf(*p);
            for (const auto* lead : { "Amp Env ", "Filter Env ", "Env 3 ", "Voice LFO 1 ", "Voice LFO 2 " }) // its slot is in its tag (0.34.0's names)
                if (name.startsWith(lead))
                {
                    name = name.substring(static_cast<int>(std::strlen(lead)));
                    break;
                }
            return name;
        }
        return {};
    }
    const auto fallback = defaultPinOf(knob);
    if (fallback.isEmpty())
        return {};
    if (knob == 4)
        return fallback.startsWith("pB.") ? "Glide B" : "Glide A";
    return knob == 5 ? "Brightness" : knob == 6 ? "Space" : "Volume";
}

void SynthAudioProcessor::followPins()
{
    // What the targets hang on: the pins, the names, what reads each macro and what each layer plays, all of which move
    // the structure epoch (or the pins' own count); worked out again only when one of them moved
    const auto seen = juce::String(structureEpoch()) + "|" + juce::String(pinRevision) + "|" + joinNames(soundMacroNames);
    if (seen == pinTargetsSeen)
        return;
    pinTargetsSeen = seen;
    for (int m = 0; m < coolsynth::synth::v3::macroCount; ++m)
        if (auto* proxy = macroParameters[static_cast<std::size_t>(m)])
        {
            auto* now = knobTarget(m);
            if (now != proxy->target())
            {
                (void) proxy->takePending(); // a write meant for the knob's last target is not this one's
                proxy->setTarget(now);
                parameterNamesChanged.store(true, std::memory_order_release); // the lane's default is the new target's (0.10.4)
            }
        }
}

void SynthAudioProcessor::swapPinnedSlots(const juce::String& prefixA, const juce::String& prefixB)
{
    auto table = pinTable;
    for (auto& pin : table)
    {
        const auto slot = pin.parameterId.upToLastOccurrenceOf(".", false, false);
        const auto field = pin.parameterId.fromLastOccurrenceOf(".", false, false);
        if (slot == prefixA)
            pin.parameterId = prefixB + "." + field;
        else if (slot == prefixB)
            pin.parameterId = prefixA + "." + field;
    }
    setPins(table);
}

void SynthAudioProcessor::dropStalePins()
{
    auto table = pinTable;
    for (auto& pin : table)
        if (! pin.empty() && (parameters.getParameter(pin.parameterId) == nullptr
                              || (pin.slotType.isNotEmpty() && lockTypeOf(pin.parameterId) != pin.slotType)))
            pin = {};
    setPins(table);
}

void SynthAudioProcessor::dropLayerPins(int layer)
{
    const juce::String prefix = layer == 1 ? "pB." : "pA.";
    auto table = pinTable;
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        if (table[static_cast<std::size_t>(k)].parameterId.startsWith(prefix))
        {
            table[static_cast<std::size_t>(k)] = {};
            soundMacroNames[static_cast<std::size_t>(k)] = {}; // its rename with it
        }
    setPins(table);
}

void SynthAudioProcessor::writePins(juce::XmlElement& element, const Pins& table) const
{
    // one attribute per pinned knob, "pin1" to "pin8", the grammar of "locks" with one entry; none for the rest, so a
    // sound with no pin saves as 0.10.2 did, and 0.9.7 and older pass the attributes over (WP31 "The saved format")
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        if (const auto& pin = table[static_cast<std::size_t>(k)]; ! pin.empty())
            element.setAttribute("pin" + juce::String(k + 1), pinText(pin));
}

SynthAudioProcessor::Pins SynthAudioProcessor::pinsAsWritten(const juce::XmlElement& element)
{
    Pins table {};
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
        if (const auto text = element.getStringAttribute("pin" + juce::String(k + 1)); text.isNotEmpty())
            table[static_cast<std::size_t>(k)] = { text.upToFirstOccurrenceOf("=", false, false).trim(),
                                                   text.fromFirstOccurrenceOf("=", false, false).trim() };
    return table;
}

SynthAudioProcessor::Pins SynthAudioProcessor::readPins(const juce::XmlElement* element, bool logDropped) const
{
    Pins table {};
    if (element == nullptr)
        return table;
    const auto drop = [logDropped](int k, const juce::String& text, const char* why)
    {
        if (logDropped)
            coolsynth::diag::record(coolsynth::diag::Event::message, k + 1, 0, 0.0f, 0.0f,
                                    ("pin" + juce::String(k + 1) + " " + text + " dropped: " + why).substring(0, 60).toRawUTF8());
    };
    for (int k = 0; k < coolsynth::synth::v3::macroCount; ++k)
    {
        const auto text = element->getStringAttribute("pin" + juce::String(k + 1));
        if (text.isEmpty())
            continue;
        const Pin pin { text.upToFirstOccurrenceOf("=", false, false).trim(), text.fromFirstOccurrenceOf("=", false, false).trim() };
        if (! canPin(pin.parameterId))
            drop(k, text, "no such setting");
        else if (pin.slotType.isNotEmpty() ? lockTypeOf(pin.parameterId) != pin.slotType : lockTypeOf(pin.parameterId).isNotEmpty())
            drop(k, text, "its slot holds another type");
        else if ((layerReadsMacro(0, k) && std::isnan(heldMacro(0, k))) || (layerReadsMacro(1, k) && std::isnan(heldMacro(1, k))))
            drop(k, text, "a routing reads the knob");
        else if (std::any_of(table.begin(), table.end(), [&pin](const Pin& p) { return p.parameterId == pin.parameterId; }))
            drop(k, text, "on a lower knob already");
        else
            table[static_cast<std::size_t>(k)] = pin;
    }
    return table;
}

void SynthAudioProcessor::dropPinWrites() noexcept
{
    for (auto* proxy : macroParameters)
        if (proxy != nullptr)
            (void) proxy->takePending();
}

void SynthAudioProcessor::mirrorPins() noexcept
{
    // D534: no listener is told here. JUCE's parameter listeners sit behind a lock, and an audio block takes none (D222):
    // the write is stored as the value the engine reads, as applyLatePinWrites stores it, and tellPinMoves tells the host
    for (std::size_t m = 0; m < macroParameters.size(); ++m)
    {
        auto* proxy = macroParameters[m];
        if (proxy == nullptr)
            continue;
        auto* target = proxy->target();
        if (target == nullptr)
            continue;
        const float written = proxy->takePending();
        if (std::isnan(written))
            continue;
        // the knob was touched: the setting follows in this block
        target->setValue(written);
        const int index = target->getParameterIndex();
        if (juce::isPositiveAndBelow(index, static_cast<int>(rawValueOf.size())) && rawValueOf[static_cast<std::size_t>(index)] != nullptr)
            rawValueOf[static_cast<std::size_t>(index)]->store(target->convertFrom0to1(target->getValue()), std::memory_order_relaxed);
        lastPublished[m].store(target->getValue(), std::memory_order_relaxed); // what it wrote: no echo back on the knob
        informTarget[m].store(true, std::memory_order_relaxed);               // its own lane hears it from tellPinMoves
        parameterChanges.fetch_add(1, std::memory_order_relaxed);
        // "(edited)", as the listener marks a change (D425)
        if (! applyingPatch.load(std::memory_order_relaxed) && juce::isPositiveAndBelow(index, static_cast<int>(parameterPart.size())))
            if (const unsigned part = parameterPart[static_cast<std::size_t>(index)]; part != 0u)
            {
                editedMarks.fetch_or(part, std::memory_order_relaxed);
                patchDirty.store(true, std::memory_order_relaxed);
            }
        if (! applyingPatch.load(std::memory_order_relaxed))
            settingMoveCount.fetch_add(1, std::memory_order_relaxed); // a knob's move handed on a block later (0.12.2)
    }
}

void SynthAudioProcessor::tellPinMoves()
{
    // The host told off the audio thread (D534): the same parameters and values the audio block's mirror told before,
    // no write handed on here, and the processor's own listener hands no knob's value on again (MirrorScope). In a host
    // on PinTeller's thread, so JUCE's VST3 wrapper sends them as values, not as edits (WP31)
    const MirrorScope mirror;
    for (std::size_t m = 0; m < macroParameters.size(); ++m)
    {
        auto* proxy = macroParameters[m];
        if (proxy == nullptr)
            continue;
        auto* target = proxy->target();
        // a host's load under way: the host reads the lane after it, and the load's end counts it as told
        const bool hostReadsLane = hostLoadingState.load(std::memory_order_acquire);
        if (target == nullptr)
        {
            // no longer a pin: its lane told its own value again, once
            if (! hostReadsLane && ! std::isnan(lastPublished[m].load(std::memory_order_relaxed)))
            {
                lastPublished[m].store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
                proxy->sendValueChangedMessageToListeners(proxy->getValue());
            }
            continue;
        }
        const float value = target->getValue();
        if (informTarget[m].exchange(false, std::memory_order_relaxed))
            target->sendValueChangedMessageToListeners(value); // a block or the fallback set it quietly: its lane hears it now
        if (! hostReadsLane && value != lastPublished[m].load(std::memory_order_relaxed))
        {
            // the setting moved another way (its own knob, its lane, an undo, a load): the knob's lane follows
            lastPublished[m].store(value, std::memory_order_relaxed);
            proxy->sendValueChangedMessageToListeners(value);
        }
    }
}

void SynthAudioProcessor::applyLatePinWrites()
{
    // No block took a write for 50 ms (the app with no audio device, a host that stopped processing): the setting set
    // with setValue alone, which tells no host of an edit; the host hears of it from tellPinMoves (WP31's fallback)
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (std::size_t m = 0; m < macroParameters.size(); ++m)
    {
        auto* proxy = macroParameters[m];
        if (proxy == nullptr || std::isnan(proxy->pending()) || now - pendingSince[m].load(std::memory_order_relaxed) < 50.0)
            continue;
        auto* target = proxy->target();
        const float written = proxy->takePending();
        if (target == nullptr || std::isnan(written))
            continue;
        target->setValue(written);
        const int index = target->getParameterIndex();
        if (juce::isPositiveAndBelow(index, static_cast<int>(rawValueOf.size())) && rawValueOf[static_cast<std::size_t>(index)] != nullptr)
            rawValueOf[static_cast<std::size_t>(index)]->store(target->convertFrom0to1(target->getValue()), std::memory_order_relaxed);
        lastPublished[m].store(target->getValue(), std::memory_order_relaxed);
        informTarget[m].store(true, std::memory_order_relaxed);
        parameterChanges.fetch_add(1, std::memory_order_relaxed);
        if (juce::isPositiveAndBelow(index, static_cast<int>(parameterPart.size())))
            if (const unsigned part = parameterPart[static_cast<std::size_t>(index)]; part != 0u)
                setEditedParts(editedParts() | part);
        settingMoveCount.fetch_add(1, std::memory_order_relaxed); // as mirrorPins (0.12.2)
    }
}

bool SynthAudioProcessor::followProgramChange()
{
    const int program = heardProgram.exchange(-1, std::memory_order_acq_rel);
    if (program < 0 || ! isApp())
        return false;
    // the factory bank as the host's program list numbers it; a number past its end loads nothing and says so
    if (program >= coolsynth::presets::getFactoryPresetCount())
    {
        stateNotice = "Program change " + juce::String(program + 1) + ": the bank has " + juce::String(coolsynth::presets::getFactoryPresetCount())
                      + " sounds.";
        return false;
    }
    loadProgram(program); // one undo step, a retired place says so (D590)
    return true;
}

bool SynthAudioProcessor::tellHostOfProgram()
{
    // A load from the panel moves the program; the host's preset field reads it again only when told (JUCE's VST3
    // wrapper then sets its program list's value; one the host set itself is equal and nothing is sent).
    // A sound of the player's own in layer A (a saved sound, or one a project named that the bank has not): the list's
    // last entry, named for it (0.9.3), so the field no longer names the last factory sound.
    const auto& a = layerSounds[0];
    const bool own = a.program < 0 && a.name.isNotEmpty();
    ownSoundForHost.store(own, std::memory_order_relaxed);
    if (own && a.name != ownNameToldToHost)
    {
        const juce::SpinLock::ScopedLockType lock(ownNameLock);
        ownNameForHost = a.name;
    }
    const int program = getCurrentProgram();
    if (program == programToldToHost && (! own || a.name == ownNameToldToHost))
        return false;
    programToldToHost = program;
    ownNameToldToHost = own ? a.name : juce::String();
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withProgramChanged(true));
    return true;
}

void SynthAudioProcessor::followRemoteControls()
{
    // Only a CLAP host reads the pages; and only when the panel changed (it counts its changes).
    if (! is_clap)
        return;
    auto& model = getInterfaceModel();
    // the lid too: closed, the knobs hold the macros (WP11 bundle 4)
    const int seen = model.revision() * 2 + (getViewState().lidOpen ? 1 : 0);
    if (seen == remoteModelRevision)
        return;
    remoteModelRevision = seen;
    auto pages = coolsynth::plugin::remotePages(model);
    if (! coolsynth::plugin::samePages(pages, remotePagesNow))
    {
        // the other layer, or a slot of another type: other pages
        remotePagesNow = std::move(pages);
        remotePageShown = -1;
        remoteControlsChanged();
    }
    const int open = coolsynth::plugin::openRemotePage(model, remotePagesNow);
    if (open >= 0 && open != remotePageShown)
    {
        remotePageShown = open;
        suggestRemoteControlsPage(remotePagesNow[static_cast<std::size_t>(open)].id);
    }
}

void SynthAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // A refused project stays as it came until the player loads or edits (K1): a host's next save, or its autosave,
    // would otherwise write the start sound over it. A save on another thread copies them under the lock a load on the
    // message thread lets them go under (TODO 60).
    {
        const juce::ScopedLock hold(refusedStateLock);
        if (refusedState.getSize() > 0)
        {
            destData = refusedState;
            return;
        }
    }
    // An audition is never saved (K2): on the message thread it ends first; elsewhere the sound in work it keeps is
    // what is written, as the end of the audition gives it back.
    if (previewKeeps())
    {
        if (juce::MessageManager::existsAndIsCurrentThread())
            (void) endPreview();
        else
        {
            destData = previewState;
            return;
        }
    }
    writeOwnState(destData);
}

void SynthAudioProcessor::dropRefusedState() noexcept
{
    juce::MemoryBlock gone;
    {
        const juce::ScopedLock hold(refusedStateLock);
        if (refusedState.getSize() == 0)
            return;
        refusedState.swapWith(gone);
    }
} // gone is freed here, outside the lock

void SynthAudioProcessor::writeOwnState(juce::MemoryBlock& destData)
{
    if (auto xml = createProcessorStateXml())
        copyXmlToBinary(*xml, destData);
}

int SynthAudioProcessor::stateFormatVersion() noexcept { return stateVersionNow; }

void SynthAudioProcessor::setStateFormatVersionForTesting(int version) noexcept
{
    stateVersionNow = version > 0 ? version : processorStateFormatVersion;
}

bool SynthAudioProcessor::isOldDefaultState(const juce::XmlElement& root)
{
    return ! root.hasAttribute("layerA") && root.getStringAttribute(processorStateMySoundProperty).isEmpty()
           && isUntouchedDefault(root.getStringAttribute(processorStatePatchNameProperty, "Init"),
                                 root.getBoolAttribute(processorStatePatchDirtyProperty, false));
}

void SynthAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    // A whole sound: the host reads every name again (D228), the macros' too (D248). A CLAP host is told at once when
    // the state loads on the message thread, as it checks right after the load. A VST3 host hears it from the timer,
    // after the load: Ableton Live ignores renamed titles told from inside setState (Steinberg forum, 2025; Serum 2
    // works around the same).
    parameterNamesChanged.store(true, std::memory_order_release);
    structureChanged();
    // A host's load (not the Undo row's or an audition's own): the host reads every lane after it, the pinned knobs'
    // too, so none is told on the pins' thread meanwhile, and each counts as told at the end (D636's repair)
    const bool hostReadsLanes = pinTeller != nullptr && ! restoringOwnState;
    if (hostReadsLanes)
        hostLoadingState.store(true, std::memory_order_release);
    const juce::ScopeGuard tellHost { [this, hostReadsLanes]
    {
        followMacroNames();
        if (hostReadsLanes)
        {
            for (std::size_t m = 0; m < macroParameters.size(); ++m)
                if (auto* proxy = macroParameters[m])
                {
                    auto* target = proxy->target();
                    lastPublished[m].store(target != nullptr ? target->getValue() : std::numeric_limits<float>::quiet_NaN(),
                                           std::memory_order_relaxed);
                }
            hostLoadingState.store(false, std::memory_order_release);
        }
        if (is_clap && juce::MessageManager::existsAndIsCurrentThread()
            && parameterNamesChanged.exchange(false, std::memory_order_acq_rel))
            updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));
    } };
    // A host's restore is a new start (K6): the Undo row's kept edit and an audition's kept sound are of the sound
    // before it. The Undo row and the end of an audition restore their own state and keep both.
    if (! restoringOwnState)
    {
        editRecall.reset();
        editRecallSound.clear();
        if (previewState.getSize() > 0)
        {
            phrases.stop();
            previewState.reset();
            previewRecall.reset();
            previewRecallName.clear();
            previewUndo = {};
        }
    }
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (! xml->hasTagName(processorStateRootTag))
            return;

        // A state this CoolSynth cannot read is kept as it came and handed back by getStateInformation until the player
        // loads or edits (K1); CoolSynth stays on the sound it has, and says so.
        const auto refuse = [&](const juce::String& why)
        {
            if (! restoringOwnState)
            {
                juce::MemoryBlock kept(data, static_cast<std::size_t>(sizeInBytes));
                const juce::ScopedLock hold(refusedStateLock);
                refusedState.swapWith(kept); // the bytes before, if any, go when kept leaves, after the lock
            }
            stateNotice = why;
        };
        // This version's state, or an older one from 0.9.0's on (K1); older than 0.9.0 (before WP07) refused. A newer one
        // loads what this version knows when it says this version may read it (1.0, "readableFrom"), else is refused.
        const int version = xml->getIntAttribute(processorStateVersionProperty, 0);
        const bool newer = version > stateFormatVersion();
        if (version < oldestLoadableStateVersion
            || (newer && xml->getIntAttribute(processorStateReadableFromProperty, version) > stateFormatVersion()))
        {
            refuse(juce::String("Project made with ") + (version > stateFormatVersion() ? "a newer" : "an older")
                   + " CoolSynth version: not loaded, kept untouched.");
            return;
        }

        const auto expectedStateType = getParameterStateTypeName();
        const juce::String unreadable = "Project's sound could not be read: not loaded, kept untouched.";
        if (xml->getStringAttribute(processorStateStateTypeProperty) != expectedStateType)
        {
            refuse(unreadable);
            return;
        }

        auto* found = findSingleMatchingChild(*xml, expectedStateType);
        if (found == nullptr)
        {
            refuse(unreadable);
            return;
        }
        const juce::XmlElement parameterStateXml(*found);

        const AtomicFlagScope applying(applyingPatch, true);
        const BulkEdit whole(*this);
        // A whole new sound (D158), the same one again too; a state refused is none.
        NewSoundScope newSound(*this);
        const juce::ScopedValueSetter<bool> loading(loadingSound, true);
        suppressGestureSnapshots = true;
        const bool applied = applyParameterStateXml(parameterStateXml, version < stateFormatVersion() || newer);
        suppressGestureSnapshots = false;
        if (! applied)
        {
            newSound.onlyIfChanged();
            refuse(unreadable);
        }

        if (applied)
        {
            dropRefusedState();
            sayRetiredSources(xml->getStringAttribute(processorStatePatchNameProperty, {})); // D590
            // A state's own learned controls (before D211) are not read: the controller setup is the computer's now.
            setPatchIdentity(xml->getStringAttribute(processorStatePatchNameProperty, "Init"),
                             xml->getBoolAttribute(processorStatePatchDirtyProperty, false));
            restorePlayingSound(getPatchName(), xml->getStringAttribute("layerARoom"), xml->getStringAttribute(processorStateMySoundProperty));
            if (xml->hasAttribute("layerA")) // each layer's own sound (D194), by its name and room (WP14 F1)
            {
                bool missing = false, back = false;
                for (int layer = 0; layer < 2; ++layer)
                {
                    const juce::String key = layer == 0 ? "layerA" : "layerB";
                    LayerSound sound;
                    sound.name = xml->getStringAttribute(key);
                    const auto path = xml->getStringAttribute(key + "File");
                    if (path.isNotEmpty() && coolsynth::isFullPathHere(path))
                        if (const juce::File file(path); file.existsAsFile())
                        {
                            sound.mySound = file;
                            // saved while it was gone, here again: named as saved (TODO 60)
                            back = back || withoutFileMissing(sound.name) != sound.name;
                            sound.name = withoutFileMissing(sound.name);
                        }
                    sound.combination = xml->getBoolAttribute(key + "Combination", false);
                    if (path.isNotEmpty() && sound.mySound == juce::File() && sound.name.isNotEmpty())
                    {
                        // a saved sound whose file is not here is never taken for a factory sound of its name (K7);
                        // its path is kept and saved again, so the project finds the file when it is back (TODO 60)
                        sound.name = withFileMissing(sound.name);
                        sound.missingFile = path;
                        missing = true;
                    }
                    else if (sound.mySound == juce::File() && sound.name.isNotEmpty())
                        sound.program = programNamed(sound.name, xml->getStringAttribute(key + "Room"), layer, sound.combination);
                    layerSounds[static_cast<std::size_t>(layer)] = sound;
                }
                if (missing || back)
                {
                    // the whole sound's name as updatePatchName joins it, its edit marks as they are
                    const auto& sa = layerSounds[0];
                    const auto& sb = layerSounds[1];
                    const bool a = sa.name.isNotEmpty(), b = sb.name.isNotEmpty();
                    const bool one = sa.combinedWith(sb) || (sa.combination && sb.combination && sa.name == sb.name); // a saved sound of both layers
                    setPatchIdentity(a && b && ! one ? sa.name + " + " + sb.name : a ? sa.name : sb.name, isPatchDirty());
                    if (! layerSounds[0].mySound.existsAsFile() && layerSounds[0].program < 0)
                        playingFactorySound = false;
                }
            }
            if (const int program = layerSounds[0].program; program >= 0 && playingFactorySound)
                currentProgram = program; // the host's program and the arrows follow layer A's room too
            soundMacroNames = splitNames(xml->getStringAttribute(processorStateMacrosProperty)); // the sound's 8 (D380)
            currentSoundKind = xml->getStringAttribute(processorStateKindProperty);            // its kind (D415)
            // the project's locked settings (WP11): those it names, none when it names none
            locks.clear();
            for (const auto& entry : juce::StringArray::fromTokens(xml->getStringAttribute(processorStateLocksProperty), ";", ""))
                if (const auto id = entry.upToFirstOccurrenceOf("=", false, false); parameters.getParameter(id) != nullptr)
                    locks[id] = entry.fromFirstOccurrenceOf("=", false, false);
            ++lockRevision;
            // WP10 chunk 6: what is edited (D425), a layer's held macros (D390); a state without them: all edited as
            // one, no macro held
            if (isPatchDirty() && xml->hasAttribute("editedParts"))
                setEditedParts(static_cast<unsigned>(xml->getIntAttribute("editedParts")) & 7u);
            if (isPatchDirty() && editedParts() == 0u)
                setEditedParts(editedGlobal);
            readHeldMacros(0, xml->getStringAttribute("heldMacrosA"));
            readHeldMacros(1, xml->getStringAttribute("heldMacrosB"));
            // the knobs' pins (WP31): those it names by the load rules, none when it names none (0.10.2 and older); after
            // the held macros, which a layer's routings read instead of a pinned knob
            dropPinWrites();
            setPins(readPins(xml.get(), true));
            // The window as the project left it, when the state says (the keeping paper) and no window is open: an open
            // one keeps what the player sees. The app opens with the lid closed as ever (D375); its scale is kept.
            if (! restoringOwnState && getActiveEditor() == nullptr)
            {
                if (xml->hasAttribute("panelScale"))
                    keepEditorScale(xml->getDoubleAttribute("panelScale", 1.0));
                if (wrapperType != wrapperType_Standalone && xml->hasAttribute("panelLid"))
                {
                    viewState.lidOpen = xml->getBoolAttribute("panelLid", false);
                    viewState.playOpen = ! viewState.lidOpen; // 0.32.0 (D647): the pair, exactly one on
                    viewState.showTab(xml->getIntAttribute("panelTab", 0));
                    if (viewState.tab < 2)
                        getInterfaceModel().followTab(viewState.tab); // as a click on the tab: one layer in view
                }
                // the browser's Load into (0.9.6, TODO 62), optional: a project before it has none and keeps Whole
                if (wrapperType != wrapperType_Standalone && xml->hasAttribute("panelInto"))
                    getInterfaceModel().setLoadTarget(xml->getIntAttribute("panelInto", -1));
            }
            // What Revert goes back to (WP14): the state's snapshot; a 0.9.0 state's record of loads played once to make
            // it; else, or not edited, the sound as it is
            if (! readLoadedXml(xml->getChildByName("REVERT"), captureNormalisedValues()))
                if (! isPatchDirty() || ! loadedFromSteps(xml->getStringAttribute("loaded")))
                    noteLoadedNow();
            loadsCounted.fetch_add(1, std::memory_order_relaxed);
            undoHistory.clear();
            // Never "Init" (D198): the untouched default an older version saved gives way to the start sound; a saved
            // sound the player named "Init" stays (K4).
            if ((madeByHostOrApp() || oldDefaultSwapForTesting) && isOldDefaultState(*xml))
                if (const int start = startSoundIndex(); start >= 0)
                    applyProgram(start);
            // A newer version's project read as far as this version knows (1.0): said once, and handed back to the host
            // as it came until the player loads or edits, as a refused one (K1), so its newer settings are not lost
            if (newer)
            {
                if (! restoringOwnState)
                {
                    juce::MemoryBlock kept(data, static_cast<std::size_t>(sizeInBytes));
                    const juce::ScopedLock hold(refusedStateLock);
                    refusedState.swapWith(kept);
                }
                sayNewer(newerProjectNotice);
            }
        }
    }
}

// ---- My Sounds (D180) ------------------------------------------------------------------------------------

SynthAudioProcessor::SaveResult SynthAudioProcessor::saveMySound(const juce::String& rawName, bool replace)
{
    using coolsynth::presets::MySounds;
    const auto name = MySounds::cleanName(rawName);
    if (name.isEmpty())
        return SaveResult::failed;
    const auto file = MySounds::fileFor(name);
    if (file.existsAsFile() && ! replace)
        return SaveResult::exists;
    auto stateXml = createParameterStateXml();
    if (stateXml == nullptr)
        return SaveResult::failed;
    auto patch = coolsynth::presets::createWrappedPatchXml(*stateXml, getParameterStateTypeName());
    patch->setAttribute("name", name);
    patch->setAttribute(mySoundMacrosProperty, joinNames(soundMacroNames)); // the sound's 8 (D380)
    patch->setAttribute(mySoundKindProperty, currentSoundKind);           // its kind, empty when not known (D415)
    writePins(*patch, pinTable); // pin1 to pin8 (WP31): 0.9.7 and older read the file as before and pass them over
    for (int layer = 0; layer < 2; ++layer) // a layer's own held macros (D390): only when it holds some, an older file has none
        if (const auto held = heldMacrosText(layer); held.isNotEmpty())
            patch->setAttribute(layer == 0 ? "heldMacrosA" : "heldMacrosB", held);
    // The pills as the browser shows them, worked out by the same rules from the sound as it is now.
    const auto pills = coolsynth::ui::enginePillsOf([this](const juce::String& id, const juce::String& otherwise)
    {
        auto* p = parameters.getParameter(id);
        return p != nullptr ? p->getCurrentValueAsText() : otherwise;
    });
    patch->setAttribute("pills", pills.joinIntoString(","));
    if (! file.getParentDirectory().createDirectory() || ! coolsynth::presets::writePatchFile(file, *patch).succeeded())
        return SaveResult::failed;
    playingMySoundFile = file;
    const bool both = layerHasSound(0) && layerHasSound(1);
    layerSounds[0] = { -1, file, name, both }; // the saved sound plays now, in its layers (D194)
    layerSounds[1] = layerHasSound(1) ? LayerSound { -1, file, name, both } : LayerSound {};
    setPatchIdentity(name, false);
    noteLoadedNow(); // Revert goes back to the sound as saved
    return SaveResult::saved;
}

SynthAudioProcessor::SaveResult SynthAudioProcessor::renameMySound(const juce::File& file, const juce::String& rawName, bool replace)
{
    using coolsynth::presets::MySounds;
    const auto name = MySounds::cleanName(rawName);
    if (name.isEmpty() || ! file.existsAsFile())
        return SaveResult::failed;
    const auto target = MySounds::fileFor(name);
    // the same file under another case is a rename of its own (the folder's names are not case-sensitive on Windows)
    const bool sameFile = target.getFullPathName().equalsIgnoreCase(file.getFullPathName());
    if (! sameFile && target.existsAsFile())
    {
        if (! replace)
            return SaveResult::exists;
        if (! MySounds::moveToBin(target)) // the sound it replaces to the Recycle Bin (D427, D429)
            return SaveResult::failed;
        for (auto& s : layerSounds)
            if (s.mySound == target)
                s.mySound = juce::File();
        for (auto& s : loaded.sounds)
            if (s.mySound == target)
                s.mySound = juce::File();
    }
    if (! MySounds::rename(file, target, name))
        return SaveResult::failed;
    // what plays it follows it
    for (auto& s : layerSounds)
        if (s.mySound == file)
        {
            s.mySound = target;
            s.name = name;
        }
    if (playingMySoundFile == file)
        playingMySoundFile = target;
    for (auto& s : loaded.sounds) // and so does what Revert brings back
        if (s.mySound == file)
        {
            s.mySound = target;
            s.name = name;
        }
    if (loaded.playingFile == file)
        loaded.playingFile = target;
    updatePatchName(editedParts());
    return SaveResult::saved;
}

bool SynthAudioProcessor::deleteMySound(const juce::File& file)
{
    if (! coolsynth::presets::MySounds::moveToBin(file))
        return false; // the file stays (D425)
    for (auto& s : layerSounds)
        if (s.mySound == file)
            s.mySound = juce::File(); // plays on, from no file now
    for (auto& s : loaded.sounds)
        if (s.mySound == file)
            s.mySound = juce::File();
    if (playingMySoundFile == file)
        playingMySoundFile = juce::File();
    if (loaded.playingFile == file)
        loaded.playingFile = juce::File();
    return true;
}

bool SynthAudioProcessor::mySoundLoadsWhole(const juce::File& file)
{
    auto result = coolsynth::presets::readPatchFile(file, getParameterStateTypeName());
    if (! result.succeeded() || result.parameterStateXml == nullptr)
        return false;
    bool a = false, b = false;
    for (auto* child : result.parameterStateXml->getChildWithTagNameIterator(apvtsParameterChildType))
    {
        const auto id = child->getStringAttribute(apvtsParameterIdProperty);
        if ((id.matchesWildcard("p?.g?.type", true) || id.matchesWildcard("p?.p?.type", true))
            && juce::roundToInt(child->getDoubleAttribute(apvtsParameterValueProperty)) != 0)
        {
            a = a || id.startsWith("pA.");
            b = b || id.startsWith("pB.");
        }
    }
    return b || ! a; // as loadMySoundIntoLayer decides
}

bool SynthAudioProcessor::loadMySound(const juce::File& file)
{
    if (replayingLoads)
        return loadMySoundWhole(file);
    // one undo step of the history the player has, which it no longer clears (WP14 F3)
    bool done = false;
    performUndoableEdit("Load " + file.getFileNameWithoutExtension(), [&] { done = loadMySoundWhole(file); });
    return done;
}

bool SynthAudioProcessor::loadMySoundWhole(const juce::File& file)
{
    auto result = coolsynth::presets::readPatchFile(file, getParameterStateTypeName());
    if (! result.succeeded() || result.parameterStateXml == nullptr)
        return false;
    const auto root = juce::parseXML(file);
    // The faders stay where the player has them (D184): a saved sound brings its own levels, not the player's volumes.
    // The layers' volumes are the sound's own since 0.34.0 (D664): a load sets them.
    std::vector<std::pair<juce::RangedAudioParameter*, float>> faders;
    for (const char* id : { coolsynth::parameters::ids::volumeFx, coolsynth::parameters::ids::volumeMaster,
                            coolsynth::parameters::ids::masterBoost })
        if (auto* p = parameters.getParameter(id))
            faders.emplace_back(p, p->getValue());

    const AtomicFlagScope applying(applyingPatch, true);
    const BulkEdit whole(*this);
    NewSoundScope newSound(*this);
    const juce::ScopedValueSetter<bool> loading(loadingSound, true);
    const auto held = lockedValues();
    const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true);
    if (! applyParameterStateXml(*result.parameterStateXml, result.olderVersion)) // K1
    {
        newSound.onlyIfChanged();
        return false;
    }
    for (const auto& [p, value] : faders)
        p->setValueNotifyingHost(value);
    keepLocked(held); // a locked setting keeps its value (WP11)
    setSoloLayer(-1); // heard whole (U6)

    playingMySoundFile = file;
    soundMacroNames = splitNames(root != nullptr ? root->getStringAttribute(mySoundMacrosProperty) : juce::String()); // its 8 (D380)
    currentSoundKind = root != nullptr ? root->getStringAttribute(mySoundKindProperty) : juce::String(); // D415
    dropPinWrites();
    setPins(readPins(root.get(), true)); // its pins by the load rules, none from a file before 0.10.3 (WP31)
    const auto name = root != nullptr ? root->getStringAttribute("name", file.getFileNameWithoutExtension()) : file.getFileNameWithoutExtension();
    const bool both = layerHasSound(0) && layerHasSound(1);
    layerSounds[0] = { -1, file, name, both };
    layerSounds[1] = layerHasSound(1) ? LayerSound { -1, file, name, both } : LayerSound {};
    coolsynth::diag::record(coolsynth::diag::Event::presetLoaded, -1, 0, 0.0f, 0.0f, ("my sound: " + name).toRawUTF8());
    sayRetiredSources(name); // D590
    if (result.newerVersion)
        sayNewer(newerSoundNotice);
    setPatchIdentity(name, false);
    // a layer's own held macros (D390), when the file has them; an older file has none
    readHeldMacros(0, root != nullptr ? root->getStringAttribute("heldMacrosA") : juce::String());
    readHeldMacros(1, root != nullptr ? root->getStringAttribute("heldMacrosB") : juce::String());
    noteLoadedNow(); // Revert's snapshot (WP14)
    loadsCounted.fetch_add(1, std::memory_order_relaxed);
    return true;
}

juce::StringArray SynthAudioProcessor::mySoundPills(const juce::File& file)
{
    if (const auto root = juce::parseXML(file))
        return juce::StringArray::fromTokens(root->getStringAttribute("pills"), ",", "");
    return {};
}

juce::ValueTree SynthAudioProcessor::parameterStateAsPlayed() const
{
    auto& apvts = const_cast<SynthAudioProcessor*>(this)->parameters;
    auto state = apvts.copyState(); // a copy: the values set below touch nothing live
    // a knob's write no block has taken yet: its setting's value as written (WP31's pins)
    std::vector<float> waiting(rawValueOf.size(), std::numeric_limits<float>::quiet_NaN());
    for (auto* proxy : macroParameters)
        if (proxy != nullptr)
            if (auto* target = proxy->target())
                if (const float w = proxy->pending(); ! std::isnan(w))
                    if (const int index = target->getParameterIndex(); juce::isPositiveAndBelow(index, static_cast<int>(waiting.size())))
                        waiting[static_cast<std::size_t>(index)] = target->convertFrom0to1(juce::jlimit(0.0f, 1.0f, w));
    for (auto child : state)
    {
        if (! child.hasType(apvtsParameterChildType))
            continue;
        const auto at = indexOfId.find(child.getProperty(apvtsParameterIdProperty).toString());
        if (at == indexOfId.end() || ! juce::isPositiveAndBelow(at->second, static_cast<int>(rawValueOf.size())))
            continue;
        const auto i = static_cast<std::size_t>(at->second);
        float value = waiting[i];
        if (std::isnan(value) && rawValueOf[i] != nullptr)
            value = rawValueOf[i]->load(std::memory_order_relaxed); // the value the engine reads
        if (std::isnan(value))
            continue;
        if (! child.hasProperty(apvtsParameterValueProperty)
            || static_cast<float>(child.getProperty(apvtsParameterValueProperty)) != value)
            child.setProperty(apvtsParameterValueProperty, value, nullptr);
    }
    return state;
}

std::unique_ptr<juce::XmlElement> SynthAudioProcessor::createParameterStateXml()
{
    auto state = parameterStateAsPlayed(); // 0.23.0: a move just before the save is in it
    auto xml = state.createXml();
    if (xml != nullptr)
    {
        addSampleNames(parameters, *xml); // a Sample slot's instrument by name (WP15 bundle 7)
        keepOwnMacroValues(*xml, macroParameters);
    }
    return xml;
}

void SynthAudioProcessor::restorePlayingSound(const juce::String& name, const juce::String& room, const juce::String& mySoundPath)
{
    // The state keeps the parameters, the sound's name and, for a saved sound, its file; the browser's "playing"
    // mark comes from the program number, which a state did not keep: after a restart the screen named program 0
    // whatever played (D193). Now the sound is found again, by its file or its name; old names are read as renamed. A
    // sound the bank does not have is no factory sound, rather than the wrong one. The macro names the state keeps.
    playingMySoundFile = juce::File();
    playingMissingFile = {};
    layerSounds = {};
    const bool bPlays = layerHasSound(1);
    if (mySoundPath.isNotEmpty())
    {
        if (coolsynth::isFullPathHere(mySoundPath))
            if (const juce::File file(mySoundPath); file.existsAsFile())
            {
                // a project saved while the file was gone, opened with it back: named as saved (TODO 60)
                const auto plain = withoutFileMissing(name);
                if (plain != name)
                    setPatchIdentity(plain, isPatchDirty());
                playingMySoundFile = file;
                layerSounds[0] = { -1, file, plain, bPlays };
                if (bPlays)
                    layerSounds[1] = { -1, file, plain, true };
                return;
            }
        // A saved sound whose file is not here (another computer, renamed in Explorer) is named as saved, with "(file
        // missing)", and never taken for the factory sound of the same name (K7): its settings are the state's. Its
        // path is kept and saved again with the project, which finds the file when it is back (TODO 60).
        playingFactorySound = false;
        playingMissingFile = mySoundPath;
        const auto shown = withFileMissing(name);
        setPatchIdentity(shown, isPatchDirty());
        layerSounds[0] = { -1, {}, shown, bPlays, mySoundPath };
        if (bPlays)
            layerSounds[1] = { -1, {}, shown, true, mySoundPath };
        return;
    }

    auto wanted = name;
    if (wanted.startsWith("Init ")) // the Workshop's plain sounds were Init until D193
        wanted = "Basic " + wanted.fromFirstOccurrenceOf("Init ", false, false);
    else if (wanted == "Contact Opening II Grit")
        wanted = "Contact";
    playingFactorySound = false;
    if (const int i = programNamed(wanted, room, 0, bPlays); i >= 0) // by its room too (WP14 F1)
    {
        currentProgram = i;
        playingFactorySound = true;
        if (wanted != name)
            setPatchIdentity(wanted, isPatchDirty());
        layerSounds[0] = { i, {}, wanted, bPlays };
        if (bPlays)
            layerSounds[1] = { i, {}, wanted, true };
    }
}

std::unique_ptr<juce::XmlElement> SynthAudioProcessor::createProcessorStateXml() const
{
    auto root = std::make_unique<juce::XmlElement>(processorStateRootTag);
    root->setAttribute(processorStateVersionProperty, stateFormatVersion());
    root->setAttribute(processorStateReadableFromProperty, processorStateReadableFrom); // 1.0
    root->setAttribute(processorStateProductProperty, "CoolSynth");
    root->setAttribute(processorStateStateTypeProperty, parameters.state.getType().toString());
    root->setAttribute(processorStatePatchNameProperty, getPatchName());
    root->setAttribute(processorStatePatchDirtyProperty, isPatchDirty());
    if (playingMySoundFile != juce::File())
        root->setAttribute(processorStateMySoundProperty, playingMySoundFile.getFullPathName()); // D193
    else if (playingMissingFile.isNotEmpty() && layerSounds[0].missingFile == playingMissingFile)
        root->setAttribute(processorStateMySoundProperty, playingMissingFile); // a missing file's path kept (TODO 60)
    for (int layer = 0; layer < 2; ++layer) // what each layer plays (D194)
    {
        const auto& sound = layerSounds[static_cast<std::size_t>(layer)];
        const juce::String key = layer == 0 ? "layerA" : "layerB";
        root->setAttribute(key, sound.name);
        if (const auto room = roomOf(sound.program); room.isNotEmpty() && sound.mySound == juce::File() && sound.missingFile.isEmpty())
            root->setAttribute(key + "Room", room); // WP14 F1: a name can be in two rooms; optional, 0.9.0 has none
        if (sound.mySound != juce::File())
            root->setAttribute(key + "File", sound.mySound.getFullPathName());
        else if (sound.missingFile.isNotEmpty())
            root->setAttribute(key + "File", sound.missingFile); // its file not here: the path kept (TODO 60)
        root->setAttribute(key + "Combination", sound.combination);
    }
    root->setAttribute(processorStateMacrosProperty, joinNames(soundMacroNames)); // the sound's 8 (D380)
    root->setAttribute(processorStateKindProperty, currentSoundKind);            // its kind (D415)
    if (! locks.empty())                                                        // the locked settings (WP11)
    {
        juce::StringArray entries;
        for (const auto& [id, type] : locks)
            entries.add(id + "=" + type);
        root->setAttribute(processorStateLocksProperty, entries.joinIntoString(";"));
    }
    writePins(*root, pinTable); // the knobs' pins (WP31): the format version stays, an older CoolSynth passes them over
    root->setAttribute("editedParts", static_cast<int>(editedParts()));         // D425
    for (int layer = 0; layer < 2; ++layer)                                     // D390
        if (const auto held = heldMacrosText(layer); held.isNotEmpty())
            root->setAttribute(layer == 0 ? "heldMacrosA" : "heldMacrosB", held);
    // The window as the project left it (the keeping paper): the lid, the tab, the browser's Into (0.9.6) and the scale;
    // optional, 0.9.0 has none
    root->setAttribute("panelLid", viewState.lidOpen);
    root->setAttribute("panelTab", viewState.tab);
    root->setAttribute("panelInto", interfaceModel != nullptr ? interfaceModel->loadTarget() : -1);
    root->setAttribute("panelScale", editorScale);

    auto parameterState = parameterStateAsPlayed(); // 0.23.0: a move just before the save is in it
    if (auto xml = parameterState.createXml())
    {
        addSampleNames(parameters, *xml); // a Sample slot's instrument by name (WP15 bundle 7)
        keepOwnMacroValues(*xml, macroParameters);
        root->addChildElement(xml.release());
    }
    // What Revert goes back to (WP14): a child of its own, which 0.9.0 passes over (it reads its one parameter child)
    if (auto revert = loadedXml(captureNormalisedValues()))
        root->addChildElement(revert.release());
    return root;
}

bool SynthAudioProcessor::applyParameterStateXml(const juce::XmlElement& stateXml, bool missingAtDefault)
{
    if (!stateXml.hasTagName(parameters.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml(stateXml);
    if (!tree.isValid())
        return false;

    juce::ValueTree sanitizedTree;
    if (!buildSanitizedParameterStateTree(tree, sanitizedTree, missingAtDefault))
        return false;
    const BulkEdit whole(*this); // the state arrives whole (D157)

    // Written here first, each slot's type before its settings (WP14 F9): JUCE writes a state's values in the order of its
    // children, which is the order of their ids, so a slot's first setting came before its type and snapped under the
    // type still there (the Kick's, until it left in 0.21.0): the end of a preview, the list's Undo row and a project could
    // give back Timpani for a Glockenspiel. The state then finds every value in place.
    auto target = captureNormalisedValues();
    for (const auto& child : sanitizedTree)
        if (const auto at = indexOfId.find(child.getProperty(apvtsParameterIdProperty).toString()); at != indexOfId.end())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(getParameters()[at->second]))
                target[static_cast<std::size_t>(at->second)]
                    = p->getNormalisableRange().convertTo0to1(static_cast<float>(child.getProperty(apvtsParameterValueProperty)));
    writeValues(target);
    parameters.replaceState(sanitizedTree);
    return true;
}

bool SynthAudioProcessor::buildSanitizedParameterStateTree(const juce::ValueTree& incomingState,
                                                           juce::ValueTree& sanitizedState, bool missingAtDefault)
{
    if (!incomingState.isValid() || !incomingState.hasType(parameters.state.getType()))
        return false;

    sanitizedState = parameters.copyState();
    int appliedParameterCount = 0;
    std::vector<bool> seenKnownParameters(static_cast<size_t>(knownParameterIds.size()), false);

    // Several hundred parameters: look IDs up instead of scanning the lists for each one.
    std::map<juce::String, int> knownIndexById;
    for (int i = 0; i < knownParameterIds.size(); ++i)
        knownIndexById.emplace(knownParameterIds[i], i);
    std::map<juce::String, juce::ValueTree> sanitizedChildById;
    for (auto sanitizedChild : sanitizedState)
        sanitizedChildById.emplace(sanitizedChild.getProperty(apvtsParameterIdProperty).toString(), sanitizedChild);
    std::set<juce::String> seenParameterIds;

    for (auto incomingChild : incomingState)
    {
        if (!incomingChild.hasType(apvtsParameterChildType)
            || !incomingChild.hasProperty(apvtsParameterIdProperty)
            || !incomingChild.hasProperty(apvtsParameterValueProperty))
        {
            continue;
        }

        const auto parameterId = incomingChild.getProperty(apvtsParameterIdProperty).toString();
        if (parameterId.isEmpty())
            continue;

        if (! seenParameterIds.insert(parameterId).second)
            return false;

        const auto known = knownIndexById.find(parameterId);
        if (known == knownIndexById.end())
            continue;

        seenKnownParameters[static_cast<size_t>(known->second)] = true;

        if (auto sanitizedChild = sanitizedChildById.find(parameterId); sanitizedChild != sanitizedChildById.end())
        {
            sanitizedChild->second.setProperty(apvtsParameterValueProperty,
                                               incomingChild.getProperty(apvtsParameterValueProperty),
                                               nullptr);
            ++appliedParameterCount;
        }
    }

    // A state of this version names every setting. One of an older version may not name those added since (K1): they
    // take their defaults; it must still name most of them, or it is not CoolSynth's.
    if (missingAtDefault)
    {
        if (appliedParameterCount * 2 < knownParameterIds.size())
            return false;
        for (int i = 0; i < knownParameterIds.size(); ++i)
            if (! seenKnownParameters[static_cast<size_t>(i)])
                if (auto* p = parameters.getParameter(knownParameterIds[i]))
                    if (auto child = sanitizedChildById.find(knownParameterIds[i]); child != sanitizedChildById.end())
                        child->second.setProperty(apvtsParameterValueProperty, p->convertFrom0to1(coolsynth::parameters::v3::ownDefaultOf(*p)), nullptr);
    }
    else
    {
        if (appliedParameterCount != knownParameterIds.size())
            return false;

        for (const auto seen : seenKnownParameters)
        {
            if (! seen)
                return false;
        }
    }

    // A Sample slot's instrument by the name saved beside its fraction (WP15 bundle 7): an instrument added to the list
    // moves no saved choice. A fraction saved without a name (before 22 for a sound, 23 for a project) is 0.9.0's list's.
    {
        namespace keys = coolsynth::presets::sampleKeys;
        const auto names = incomingState.getChildWithName(keys::tag);
        for (const auto& s : sampleSlots(parameters))
        {
            const auto type = sanitizedChildById.find(s.prefix + ".type");
            const auto first = sanitizedChildById.find(s.prefix + ".p1");
            if (type == sanitizedChildById.end() || first == sanitizedChildById.end() || seenParameterIds.count(s.prefix + ".p1") == 0
                || ! s.isSample(juce::roundToInt(static_cast<double>(type->second.getProperty(apvtsParameterValueProperty)))))
                continue;
            // the first setting's range is 0 to 1 as it is
            const float saved = juce::jlimit(0.0f, 1.0f, static_cast<float>(first->second.getProperty(apvtsParameterValueProperty)));
            const auto name = names.isValid() ? names.getProperty(keys::keyOf(s.layerB, s.slot)).toString() : juce::String();
            if (const float now = keys::fractionFor(saved, name); now != saved)
                first->second.setProperty(apvtsParameterValueProperty, now, nullptr);
        }
    }

    // A source that left CoolSynth in 0.21.0 (D590, D593): its slot plays on its stand-in, in memory only; the loads
    // that have the sound's name say so (sayRetiredSources).
    retiredFound = coolsynth::plugin::convertRetiredSources(
        [&](const juce::String& id)
        {
            const auto child = sanitizedChildById.find(id);
            return child != sanitizedChildById.end() ? static_cast<float>(child->second.getProperty(apvtsParameterValueProperty)) : 0.0f;
        },
        [&](const juce::String& id, float value)
        {
            if (auto child = sanitizedChildById.find(id); child != sanitizedChildById.end())
                child->second.setProperty(apvtsParameterValueProperty, value, nullptr);
        });

    // 0.23.0 (D596): a state saved before it, which names none of its settings, plays as it did: EG int towards pitch
    // on its new curve (after the Kick's conversion above, whose EG int is a straight line's), and every Diode on LP,
    // whatever fifth value its slot carried (presets/EgIntConversion.h). In memory only.
    if (missingAtDefault && seenParameterIds.count(coolsynth::presets::egIntCurveMarkerId) == 0)
    {
        const auto valueOf = [&](const juce::String& id)
        {
            const auto child = sanitizedChildById.find(id);
            return child != sanitizedChildById.end() ? static_cast<float>(child->second.getProperty(apvtsParameterValueProperty)) : 0.0f;
        };
        const auto set = [&](const juce::String& id, float value)
        {
            if (auto child = sanitizedChildById.find(id); child != sanitizedChildById.end())
                child->second.setProperty(apvtsParameterValueProperty, value, nullptr);
        };
        auto* egInt = parameters.getParameter("pA.voice.env2ToP1");
        (void) coolsynth::presets::convertEgIntForCurve(valueOf, set, [egInt](float v)
        {
            return egInt != nullptr ? egInt->convertFrom0to1(egInt->convertTo0to1(v)) : v;
        });
        (void) coolsynth::presets::convertDiodeModes(valueOf, set);
    }

    // 0.29.0: a state saved before it (it names no Offset) keeps its plain arp settings: Rate as the same division in
    // Div's new order, Rotation as Offset (minus the rotation, within the loop's length), the note loop as the trigger
    // loop, so Euclid plays as it did on the arp's own clock. Latch is Hold and Rhythm is Euclid, the same settings; a
    // Learned chord is Custom 1, at the same place. What was removed (Ratchet, Accent, New patterns, a layer's own arp
    // and chord) is not read. In memory only.
    if (missingAtDefault && seenParameterIds.count(coolsynth::parameters::ids::arpOffset) == 0)
    {
        namespace ids = coolsynth::parameters::ids;
        const auto valueOf = [&](const juce::String& id)
        {
            const auto child = sanitizedChildById.find(id);
            return child != sanitizedChildById.end() ? juce::roundToInt(static_cast<double>(child->second.getProperty(apvtsParameterValueProperty))) : 0;
        };
        const auto set = [&](const juce::String& id, int value)
        {
            if (auto child = sanitizedChildById.find(id); child != sanitizedChildById.end())
                child->second.setProperty(apvtsParameterValueProperty, static_cast<float>(value), nullptr);
        };
        int rotation = 0;
        for (const auto& incomingChild : incomingState)
            if (incomingChild.getProperty(apvtsParameterIdProperty).toString() == "arpEuclideanRotation")
                rotation = juce::roundToInt(static_cast<double>(incomingChild.getProperty(apvtsParameterValueProperty)));
        set(ids::arpRateDivision, static_cast<int>(coolsynth::parameters::arpRateFromBefore0290(valueOf(ids::arpRateDivision))));
        const int steps = juce::jlimit(1, 16, valueOf(ids::arpEuclideanSteps));
        set(ids::arpNoteSteps, steps);
        set(ids::arpNotePulses, juce::jlimit(1, 16, valueOf(ids::arpEuclideanPulses)));
        const int r = ((rotation % steps) + steps) % steps;
        set(ids::arpOffset, r <= 8 ? -r : steps - r);
    }

    // 0.35.0: a state saved before it (it names no effect's P13) had the three-gain EQ: each EQ slot's Low, Tilt and High
    // (P1 to P3) become the four bands that play the same (EqInsert::oldEqAsBands), and a route to one of them moves to
    // the band's Gain, scaled from the old range to the bands' (Tilt's half that rises on a free route of the layer's).
    // In memory only.
    if (missingAtDefault && seenParameterIds.count("pA.i1.p13") == 0)
        coolsynth::presets::convertOldEqs([&](const juce::String& id)
                      {
                          const auto child = sanitizedChildById.find(id);
                          return child != sanitizedChildById.end() ? static_cast<float>(child->second.getProperty(apvtsParameterValueProperty)) : 0.0f;
                      },
                      [&](const juce::String& id, float value)
                      {
                          if (auto child = sanitizedChildById.find(id); child != sanitizedChildById.end())
                              child->second.setProperty(apvtsParameterValueProperty, value, nullptr);
                      });

    // 0.31.0: a state saved before it (it names no Arp Layers) is converted in memory:
    // - the arp's layers from 0.29.0's two switches: A's on alone plays A, B's on alone B, both on or both off A+B
    //   (a switch not named was on);
    // - the chord: Off was the Chord knob's first choice, now the Chord switch; every other choice one place down;
    // - EG Target by position: Pitch 2 becomes Pitch and Cutoff + Pitch 2 becomes C + P (D641), the amount unchanged.
    if (missingAtDefault && seenParameterIds.count(coolsynth::parameters::ids::arpLayers) == 0)
    {
        namespace ids = coolsynth::parameters::ids;
        namespace pv3 = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        const auto saved = [&](const juce::String& id, double fallback)
        {
            for (const auto& incomingChild : incomingState)
                if (incomingChild.getProperty(apvtsParameterIdProperty).toString() == id)
                    return static_cast<double>(incomingChild.getProperty(apvtsParameterValueProperty));
            return fallback;
        };
        const auto set = [&](const juce::String& id, int value)
        {
            if (auto child = sanitizedChildById.find(id); child != sanitizedChildById.end())
                child->second.setProperty(apvtsParameterValueProperty, static_cast<float>(value), nullptr);
        };
        const bool aOn = saved(ids::arpLayerABefore0310, 1.0) >= 0.5, bOn = saved(ids::arpLayerBBefore0310, 1.0) >= 0.5;
        set(ids::arpLayers, aOn == bOn ? ids::arpLayerChoice::both : aOn ? ids::arpLayerChoice::a : ids::arpLayerChoice::b);

        // the chord and EG Target as the conversions above left them (the retired Kick's sets its Target)
        const auto now = [&](const juce::String& id)
        {
            const auto child = sanitizedChildById.find(id);
            return child != sanitizedChildById.end() ? static_cast<double>(child->second.getProperty(apvtsParameterValueProperty)) : 0.0;
        };
        const int chord = juce::roundToInt(now(pv3::soundChordParameterId("type")));
        set(pv3::soundChordParameterId("on"), chord > 0 ? 1 : 0);
        set(pv3::soundChordParameterId("type"), juce::jlimit(0, sv3::chordType::count - 1, chord - 1));

        for (const auto part : { pv3::Part::a, pv3::Part::b })
        {
            const auto id = pv3::voiceParameterId(part, "env2Target");
            const int target = juce::roundToInt(now(id));
            set(id, target == 2 ? sv3::env2Target::pitch : target == 3 ? sv3::env2Target::cutoffPitch : juce::jlimit(0, sv3::env2Target::count - 1, target));
        }
    }

    // 0.34.0 (D664): one volume per layer. A state or saved sound before it names the layer faders `volumeA` and `volumeB`
    // beside each layer's level: the two added into the level, the fader's dB (its cube taper) on top of the level, within
    // -60 (off) and +6 dB. A fader at the top changes nothing, bit for bit; a fader at the bottom, or a level off, is off.
    // In memory only.
    if (missingAtDefault)
    {
        namespace ids = coolsynth::parameters::ids;
        for (const auto& [fader, level] : { std::pair { ids::volumeABefore0340, ids::layerVolumeA }, std::pair { ids::volumeBBefore0340, ids::layerVolumeB } })
        {
            const auto saved = incomingState.getChildWithProperty(apvtsParameterIdProperty, juce::String(fader));
            const auto child = sanitizedChildById.find(level);
            if (! saved.isValid() || child == sanitizedChildById.end())
                continue;
            const float gain = coolsynth::synth::faderGain(static_cast<float>(static_cast<double>(saved.getProperty(apvtsParameterValueProperty))));
            if (gain >= 1.0f)
                continue;
            const double before = static_cast<double>(child->second.getProperty(apvtsParameterValueProperty));
            const double now = gain <= 0.0f || before <= -60.0 ? -60.0 : juce::jlimit(-60.0, 6.0, before + 20.0 * std::log10(static_cast<double>(gain)));
            child->second.setProperty(apvtsParameterValueProperty, now, nullptr);
        }
    }

    // The user's own files the state names come with it (a state without them names none).
    namespace pv3 = coolsynth::parameters::v3;
    sanitizedState.removeChild(sanitizedState.getChildWithName(pv3::userFilesTag), nullptr);
    if (const auto files = incomingState.getChildWithName(pv3::userFilesTag); files.isValid())
        sanitizedState.appendChild(files.createCopy(), nullptr);
    // 0.33.0 (D655): the Arp card's state comes with the sound; a sound without one shows it normal
    sanitizedState.removeChild(sanitizedState.getChildWithName(arpCardTag), nullptr);
    if (const auto card = incomingState.getChildWithName(arpCardTag); card.isValid())
        sanitizedState.appendChild(card.createCopy(), nullptr);
    // 0.35.0 (D672): the arp's own notes come with the sound; a sound without them (every one saved before) has none
    sanitizedState.removeChild(sanitizedState.getChildWithName(arpNotesTag), nullptr);
    if (const auto notes = incomingState.getChildWithName(arpNotesTag); notes.isValid())
        sanitizedState.appendChild(notes.createCopy(), nullptr);
    // 0.39.0: the drawn LFOs' grids come with the sound; a sound without them shows each at its start
    sanitizedState.removeChild(sanitizedState.getChildWithName(lfoGridsTag), nullptr);
    if (const auto grids = incomingState.getChildWithName(lfoGridsTag); grids.isValid())
        sanitizedState.appendChild(grids.createCopy(), nullptr);
    return true;
}

juce::String SynthAudioProcessor::getParameterStateTypeName() const
{
    return parameters.state.getType().toString();
}

void SynthAudioProcessor::applyNormalizedParameterValue(juce::RangedAudioParameter& parameter,
                                                        float normalizedValue)
{
    parameter.beginChangeGesture();
    parameter.setValueNotifyingHost(normalizedValue);
    parameter.endChangeGesture();
}

void SynthAudioProcessor::resetAutomatableParametersToDefaults()
{
    for (auto* parameterBase : getParameters())
        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*>(parameterBase))
            applyNormalizedParameterValue(*parameter, coolsynth::parameters::v3::ownDefaultOf(*parameter)); // a knob its own start, not its pin's
    // The init patch plays no file of the user's.
    parameters.state.removeChild(parameters.state.getChildWithName(coolsynth::parameters::v3::userFilesTag), nullptr);
    parameters.state.removeChild(parameters.state.getChildWithName(arpCardTag), nullptr); // 0.33.0: the Arp card normal
    parameters.state.removeChild(parameters.state.getChildWithName(arpNotesTag), nullptr); // 0.35.0: every step the order's
    parameters.state.removeChild(parameters.state.getChildWithName(lfoGridsTag), nullptr); // 0.39.0: the grids at their start
}

// ---- Undo and patch identity ---------------------------------------------------

void SynthAudioProcessor::parameterValueChanged(int parameterIndex, float newValue)
{
    // The parameter epoch (D375): one relaxed add, no lock, no allocation, no message. Any thread.
    parameterChanges.fetch_add(1, std::memory_order_relaxed);
    // A write to a knob that is a pin or shows a default waits for the next block, which hands it to the setting (any
    // thread: a host's automation, the strip, the MiniLab). Not while a state, a sound or an undo step sets the values
    // itself: the setting takes its own saved value then. A knob's lane told of its setting by the mirror is no edit of
    // its own (WP31).
    for (int m = 0; m < coolsynth::synth::v3::macroCount; ++m)
        if (macroIndex[static_cast<std::size_t>(m)] == parameterIndex)
        {
            if (mirroringPins)
                return;
            auto* proxy = macroParameters[static_cast<std::size_t>(m)];
            if (proxy == nullptr || proxy->target() == nullptr)
                break;
            const bool bulk = applyingPatch.load(std::memory_order_relaxed)
                              || (juce::MessageManager::existsAndIsCurrentThread() && loadingSound);
            if (! bulk)
            {
                proxy->setPending(newValue);
                pendingSince[static_cast<std::size_t>(m)].store(juce::Time::getMillisecondCounterHiRes(), std::memory_order_relaxed);
            }
            return; // the setting marks the sound edited when it moves
        }
    // Learn or the chord moved: Learn over a built-in chord turns itself off on the message thread (0.29.0). Any thread.
    if (parameterIndex >= 0 && (parameterIndex == chordLearnIndex || parameterIndex == chordTypeIndex || parameterIndex == chordOnIndex))
        mappedActionBridge.triggerAsyncUpdate();
    // A slot's type: its parameters' names change; the host is told on the message thread (D228). Any thread.
    if (parameterIndex >= 0 && static_cast<std::size_t>(parameterIndex) < slotTypeParameter.size()
        && slotTypeParameter[static_cast<std::size_t>(parameterIndex)])
    {
        parameterNamesChanged.store(true, std::memory_order_release);
        structureChanged();
        followSlotType(parameterIndex);
    }
    else if (parameterIndex >= 0 && static_cast<std::size_t>(parameterIndex) < structureParameter.size()
             && structureParameter[static_cast<std::size_t>(parameterIndex)])
        structureChanged();
    // Every change made on the panel, a controller or Learn, as the screen shows it, so a note in the flight log can
    // be matched to the settings it played with (the user's test pass, D224). Not a preset's own values (it is
    // logged by name), and not the host's automation, which arrives on the audio thread.
    if (! applyingPatch.load(std::memory_order_relaxed) && juce::MessageManager::existsAndIsCurrentThread())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(getParameters()[parameterIndex]))
        {
            const auto text = (withId->paramID + " " + withId->getText(newValue, 24)).substring(0, 47);
            coolsynth::diag::record(coolsynth::diag::Event::parameter, parameterIndex, 0, newValue, 0.0f, text.toRawUTF8());
        }
    // "(edited)" (D425): the part the setting belongs to; the faders and the Boost mark nothing. Any thread.
    if (! applyingPatch.load(std::memory_order_relaxed) && parameterIndex >= 0
        && static_cast<std::size_t>(parameterIndex) < parameterPart.size())
        if (const unsigned part = parameterPart[static_cast<std::size_t>(parameterIndex)]; part != 0u)
        {
            editedMarks.fetch_or(part, std::memory_order_relaxed);
            patchDirty.store(true, std::memory_order_relaxed);
        }
    // A setting moved, the faders and the Boost too, by the panel, a controller or the host's automation: the notice's
    // Undo button ends (0.12.2). Not the values a patch writes, nor a knob's lane told of a move already counted. Any
    // thread.
    if (! applyingPatch.load(std::memory_order_relaxed) && ! mirroringPins)
        settingMoveCount.fetch_add(1, std::memory_order_relaxed);
}

void SynthAudioProcessor::followSlotType(int typeIndex)
{
    // A slot's setting whose range depends on its type (the Kick's Model snapped to 808 or Modern, D365, until 0.21.0) keeps the value it
    // had under the type before; the knob reads it through the new type, the engine read the stored number: Succession
    // 808 showed 808 and played the 909 (WP15 E2). Written again as the new type reads it, the two agree.
    if (typeIndex < 0 || static_cast<std::size_t>(typeIndex) >= slotSettingsOf.size())
        return;
    const auto& all = getParameters();
    for (const int i : slotSettingsOf[static_cast<std::size_t>(typeIndex)])
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(all[i]); p != nullptr && rawValueOf[static_cast<std::size_t>(i)] != nullptr)
            if (const float shown = p->getValue();
                p->getNormalisableRange().convertTo0to1(rawValueOf[static_cast<std::size_t>(i)]->load(std::memory_order_relaxed)) != shown)
                p->setValueNotifyingHost(shown);
}

void SynthAudioProcessor::writeValues(const std::vector<float>& target, const std::function<bool(std::size_t)>& wanted, bool gestures)
{
    const auto& all = getParameters();
    const auto count = std::min(target.size(), static_cast<std::size_t>(all.size()));
    for (int pass = 0; pass < 2; ++pass) // each slot's type, then the rest
        for (std::size_t i = 0; i < count; ++i)
            if (slotTypeParameter[i] == (pass == 0) && (! wanted || wanted(i)))
            {
                auto* p = all[static_cast<int>(i)];
                // a knob's own value (WP31): set as the macro's, never handed to its pin or its default as a turn
                auto* knob = dynamic_cast<coolsynth::parameters::v3::MacroParameter*>(p);
                if ((knob != nullptr ? knob->convertTo0to1(knob->ownValue()) : p->getValue()) == target[i])
                    continue;
                std::optional<MirrorScope> own;
                if (knob != nullptr && knob->target() != nullptr)
                {
                    own.emplace();
                    for (std::size_t m = 0; m < macroParameters.size(); ++m)
                        if (macroParameters[m] == knob)
                            lastPublished[m].store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed); // its lane told its setting's again
                }
                if (gestures)
                    p->beginChangeGesture();
                p->setValueNotifyingHost(target[i]);
                if (gestures)
                    p->endChangeGesture();
            }
}

void SynthAudioProcessor::parameterGestureChanged(int parameterIndex, bool gestureIsStarting)
{
    // Gestures come from this plugin's own UI, so they arrive on the message thread;
    // anything else (and the bulk edits below) must not open snapshots.
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;
    // each parameter's open gestures, the bulk edits' too: an edit inside a drag adds none of its own (WP15)
    if (parameterIndex >= 0)
    {
        if (gesturesOpen.size() <= static_cast<std::size_t>(parameterIndex))
            gesturesOpen.resize(static_cast<std::size_t>(getParameters().size()), 0);
        if (static_cast<std::size_t>(parameterIndex) < gesturesOpen.size())
        {
            auto& open = gesturesOpen[static_cast<std::size_t>(parameterIndex)];
            open = gestureIsStarting ? open + 1 : std::max(0, open - 1);
        }
    }
    if (suppressGestureSnapshots)
        return;

    if (gestureIsStarting)
    {
        dropRefusedState(); // an edit on purpose: the sound played is the player's now, not a refused project's (K1)
        if (activeGestureCount++ == 0)
        {
            // the step named by its layer, its slot and its setting (WP15 E9): "B · P1 Ladder · Cutoff"
            heldStepName = stepNameOf(parameterIndex);
            if (joinNextGesture && ! undoHistory.isEditPending())
                undoHistory.reopenNewest(); // a run of nudges: one step (D375)
            else
                undoHistory.beginEdit(captureSnapshot(heldStepName));
        }
        return;
    }

    if (activeGestureCount > 0 && --activeGestureCount == 0)
        lastGestureMadeStep = undoHistory.commitEdit(captureNormalisedValues());
}

bool SynthAudioProcessor::gestureOpenOn(const juce::AudioProcessorParameter& parameter) const
{
    const int i = parameter.getParameterIndex();
    return i >= 0 && static_cast<std::size_t>(i) < gesturesOpen.size() && gesturesOpen[static_cast<std::size_t>(i)] > 0;
}

juce::String SynthAudioProcessor::stepNameOf(int parameterIndex) const
{
    auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*>(getParameters()[parameterIndex]);
    if (parameter == nullptr)
        return {};
    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
    const auto id = parameter->paramID;
    auto name = coolsynth::parameters::v3::settingNameOf(*parameter);
    const auto first = id.upToFirstOccurrenceOf(".", false, false);              // "pA", "f2", "macro1", "part"
    const auto second = id.fromFirstOccurrenceOf(".", false, false).upToFirstOccurrenceOf(".", false, false);
    // a slot ("g1", "p3", "i2", "f6"): its code and the type it holds, as the knob's menu heads it (D448)
    const auto slotCode = [](const juce::String& s)
    {
        return s.length() == 2 && juce::String("gpif").containsChar(s[0]) && juce::CharacterFunctions::isDigit(s[1]) ? s.toUpperCase() : juce::String();
    };
    // the setting's own name, without the layer and slot its host name carries ("A Source 1 On" is "On",
    // "Master Effect 3 On" is "On", "A Glide" is "Glide")
    const auto hostPlace = coolsynth::parameters::v3::hostPlaceOf(id);
    const auto bare = [&name, &hostPlace](const juce::String& layer)
    {
        for (const auto& lead : { hostPlace + " ", layer + " " })
            if (lead.trim().isNotEmpty() && name.startsWith(lead))
                return name.substring(lead.length());
        return name;
    };
    if (first == "pA" || first == "pB")
    {
        const auto layer = first.getLastCharacters(1);
        // the slot by its name, "B · Ladder · Cutoff" (0.11.0, WP34 bundle 3), the layer's lead kept
        if (const auto code = slotCode(second); code.isNotEmpty())
            return coolsynth::ui::names::placeOf(parameters, first + "." + second) + dot + bare(layer);
        return layer + dot + bare(layer);
    }
    if (const auto code = slotCode(first); code.startsWith("F"))
        return coolsynth::ui::names::placeOf(parameters, first) + dot + bare({}); // "Master · Reverb 2 · Mix"
    return name;
}

void SynthAudioProcessor::setAsJoinedStep(juce::RangedAudioParameter& parameter, float normalised, double joinMilliseconds)
{
    runAsJoinedStep(&parameter, joinMilliseconds, [&]
    {
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, normalised));
        parameter.endChangeGesture();
    });
}

void SynthAudioProcessor::runAsJoinedStep(const void* key, double joinMilliseconds, const std::function<void()>& edit)
{
    jassert(juce::MessageManager::existsAndIsCurrentThread());
    const double now = juce::Time::getMillisecondCounterHiRes();
    const auto& last = lastJoinedStep;
    // Joins only the step this made last, while it is still the newest and no other gesture is open.
    joinNextGesture = key != nullptr && last.parameter == key && now - last.milliseconds < joinMilliseconds
                      && last.revision == undoHistory.revision() && undoHistory.canUndo()
                      && activeGestureCount == 0 && ! undoHistory.isEditPending();
    lastGestureMadeStep = false;
    edit();
    joinNextGesture = false;
    if (lastGestureMadeStep)
        lastJoinedStep = { key, now, undoHistory.revision() };
    else
        lastJoinedStep = {};
}

std::vector<float> SynthAudioProcessor::captureNormalisedValues() const
{
    std::vector<float> values;
    const auto& allParameters = getParameters();
    values.reserve(static_cast<size_t>(allParameters.size()));
    for (auto* parameter : allParameters)
        if (auto* knob = dynamic_cast<const coolsynth::parameters::v3::MacroParameter*>(parameter))
            values.push_back(knob->convertTo0to1(knob->ownValue())); // the macro's own, not its pin's (WP31)
        else
            values.push_back(parameter->getValue());
    return values;
}

coolsynth::plugin::ParameterUndoHistory::Snapshot SynthAudioProcessor::captureSnapshot(juce::String label) const
{
    // With the values, what each layer plays and the macros' names, so undoing a load into a layer puts it back whole
    // (D380): the same attributes a state keeps.
    juce::XmlElement sound("SOUND");
    for (int layer = 0; layer < 2; ++layer)
    {
        const auto& s = layerSounds[static_cast<std::size_t>(layer)];
        const juce::String key = layer == 0 ? "layerA" : "layerB";
        sound.setAttribute(key, s.name);
        sound.setAttribute(key + "Program", s.program);
        sound.setAttribute(key + "File", s.mySound.getFullPathName());
        sound.setAttribute(key + "Missing", s.missingFile); // TODO 60
        sound.setAttribute(key + "Combination", s.combination);
    }
    sound.setAttribute(processorStateMacrosProperty, joinNames(soundMacroNames));
    writePins(sound, pinTable); // the pins as at this step (WP31)
    sound.setAttribute(processorStateMySoundProperty, playingMySoundFile.getFullPathName());
    sound.setAttribute("editedParts", static_cast<int>(editedParts())); // WP10 chunk 6: as the state keeps them
    sound.setAttribute("heldMacrosA", heldMacrosText(0));
    sound.setAttribute("heldMacrosB", heldMacrosText(1));
    sound.setAttribute("userFiles", userFilesText()); // each slot's own file and its levelling gain (WP10 chunk 11)
    sound.setAttribute("arpNotes", arpStepNotesText()); // 0.35.0: the arp steps' own notes
    auto values = captureNormalisedValues();
    if (auto revert = loadedXml(values)) // what Revert goes back to, as at this step (WP14)
        sound.addChildElement(revert.release());
    return { std::move(label), std::move(values), getPatchName(), isPatchDirty(), sound.toString(juce::XmlElement::TextFormat().singleLine()), {}, soundNumbers() };
}

void SynthAudioProcessor::restoreSnapshot(const coolsynth::plugin::ParameterUndoHistory::Snapshot& snapshot)
{
    const AtomicFlagScope applying(applyingPatch, true);
    const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true);
    const BulkEdit whole(*this);

    // the pins first (WP31): no knob hands a value of the step on to a setting the step sets itself
    const auto sound = juce::parseXML(snapshot.sound);
    // A step that gives back another sound in a layer (a load, a Revert, a swap, a Clear layer undone or redone) is a new
    // sound, as the load was: the one playing fades out, nothing of it hangs (0.10.4). Another load of the same sound is
    // another sound (D719). An edit's step morphs the notes, as a knob does.
    std::optional<NewSoundScope> newSound;
    if (sound != nullptr)
    {
        const auto numbersNow = soundNumbers();
        std::array<bool, 2> another {};
        for (int layer = 0; layer < 2; ++layer)
        {
            const juce::String key = layer == 0 ? "layerA" : "layerB";
            const auto& s = layerSounds[static_cast<std::size_t>(layer)];
            another[static_cast<std::size_t>(layer)] = snapshot.soundNumbers[static_cast<std::size_t>(layer)] != numbersNow[static_cast<std::size_t>(layer)]
                                                       || sound->getStringAttribute(key) != s.name
                                                       || sound->getIntAttribute(key + "Program", -1) != s.program
                                                       || sound->getStringAttribute(key + "File") != s.mySound.getFullPathName();
        }
        if (another[0] || another[1])
        {
            newSound.emplace(*this, another[0] && another[1] ? -1 : another[0] ? 0 : 1);
            setSoundNumbers(snapshot.soundNumbers); // the steps before and after it know the sound by this
        }
    }
    dropPinWrites();
    if (sound != nullptr)
        setPins(pinsAsWritten(*sound));

    writeValues(snapshot.normalisedValues, {}, true); // each slot's type first (WP14 F9, WP15 E2)

    setPatchIdentity(snapshot.patchName, snapshot.patchDirty);
    if (sound != nullptr)
    {
        for (int layer = 0; layer < 2; ++layer)
        {
            const juce::String key = layer == 0 ? "layerA" : "layerB";
            auto& s = layerSounds[static_cast<std::size_t>(layer)];
            s.name = sound->getStringAttribute(key);
            s.program = sound->getIntAttribute(key + "Program", -1);
            const auto path = sound->getStringAttribute(key + "File");
            s.mySound = path.isNotEmpty() && coolsynth::isFullPathHere(path) ? juce::File(path) : juce::File();
            s.missingFile = sound->getStringAttribute(key + "Missing"); // TODO 60
            s.combination = sound->getBoolAttribute(key + "Combination");
        }
        // the host's program and the arrows follow the sound the step gives back (a program change undone, WP14)
        if (const int program = layerSounds[0].program; program >= 0)
            currentProgram = program;
        soundMacroNames = splitNames(sound->getStringAttribute(processorStateMacrosProperty));
        const auto playing = sound->getStringAttribute(processorStateMySoundProperty);
        playingMySoundFile = playing.isNotEmpty() && coolsynth::isFullPathHere(playing) ? juce::File(playing) : juce::File();
        if (snapshot.patchDirty && sound->hasAttribute("editedParts") && sound->getIntAttribute("editedParts") != 0)
            setEditedParts(static_cast<unsigned>(sound->getIntAttribute("editedParts")) & 7u);
        readLoadedXml(sound->getChildByName("REVERT"), snapshot.normalisedValues); // none: Revert's record stays as it is
        readHeldMacros(0, sound->getStringAttribute("heldMacrosA"));
        readHeldMacros(1, sound->getStringAttribute("heldMacrosB"));
        // each slot's own file with its levelling gain, as the step found them (WP10 chunk 11)
        if (sound->hasAttribute("userFiles"))
            restoreUserFiles(sound->getStringAttribute("userFiles"));
        if (sound->hasAttribute("arpNotes")) // 0.35.0: the arp steps' own notes as the step found them
            restoreArpStepNotes(sound->getStringAttribute("arpNotes"));
        noteLevelledForms();
        // a file the step kept while it was still being measured comes back without its gain: measured now (WP15)
        levelFilesWithoutGain();
        structureChanged();
    }
    followMacroNames(); // the knobs' targets and names as the step's routings and pins give them (WP31)
    // a learn's or a Remove's step: the controller's mapping as the step found it (0.9.3)
    if (snapshot.controllers.isNotEmpty())
        coolsynth::midi::ControllerSetup::instance().setMap(coolsynth::midi::ControllerMap::fromVar(juce::JSON::parse(snapshot.controllers)));
}

void SynthAudioProcessor::performUndoableEdit(const juce::String& label, const std::function<void()>& edit)
{
    jassert(juce::MessageManager::existsAndIsCurrentThread());
    dropRefusedState(); // a load or an edit on purpose ends the keeping of a refused project (K1)

    // A gesture that is still open would otherwise swallow this edit into its step: its moves so far are a step, the
    // edit one of its own, and a drag held through it goes on as a step of its own (WP15).
    const bool held = closeOpenStep();
    undoHistory.beginEdit(captureSnapshot(label));
    const auto filesBefore = userFilesText();
    const auto namesBefore = shownNames();
    const auto pinsBefore = pinTable;
    const auto arpNotesBefore = arpStepNotesText(); // 0.35.0
    const auto numbersBefore = soundNumbers();
    {
        const juce::ScopedValueSetter<bool> suppress(suppressGestureSnapshots, true);
        const BulkEdit whole(*this);
        edit();
        // a slot that holds another type now, by a type change, a clear or a paste, takes its pins along in the same
        // step (WP31)
        dropStalePins();
    }
    // a slot's own file chosen with its values as they were (a file for a file, WP10 chunk 11) is a step too, and so is
    // a change of the names alone (a load of a sound whose settings are the same, WP14), or of the pins alone (WP31)
    if (! undoHistory.commitEdit(captureNormalisedValues(),
                                 userFilesText() != filesBefore || shownNames() != namesBefore || pinTable != pinsBefore
                                     || arpStepNotesText() != arpNotesBefore))
        setSoundNumbers(numbersBefore); // a load that left no step: the steps there are still of this sound (D719)
    reopenHeldStep(held);
}

namespace
{
    juce::String controllerMappingText()
    {
        return juce::JSON::toString(coolsynth::midi::ControllerSetup::instance().map().toVar(), true);
    }
}

void SynthAudioProcessor::performUndoableControllerEdit(const juce::String& label, const std::function<void()>& edit)
{
    jassert(juce::MessageManager::existsAndIsCurrentThread());
    const bool held = closeOpenStep();
    auto before = captureSnapshot(label);
    before.controllers = controllerMappingText();
    const auto mappingBefore = before.controllers;
    undoHistory.beginEdit(std::move(before));
    edit();
    undoHistory.commitEdit(captureNormalisedValues(), controllerMappingText() != mappingBefore);
    reopenHeldStep(held);
}

bool SynthAudioProcessor::closeOpenStep()
{
    const bool held = activeGestureCount > 0;
    if (undoHistory.isEditPending())
        undoHistory.commitEdit(captureNormalisedValues());
    if (! held)
        activeGestureCount = 0;
    return held;
}

void SynthAudioProcessor::reopenHeldStep(bool held)
{
    if (held && activeGestureCount > 0 && ! undoHistory.isEditPending())
        undoHistory.beginEdit(captureSnapshot(heldStepName));
}

bool SynthAudioProcessor::undo()
{
    // a held drag is one step: Ctrl+Z waits until the mouse is let go (WP15), as the panel says
    if (! undoHistory.canUndo() || gestureHeld())
        return false;

    if (undoHistory.isEditPending())
        undoHistory.commitEdit(captureNormalisedValues());
    activeGestureCount = 0;

    auto now = captureSnapshot({});
    if (undoHistory.undoHasControllers()) // a learn's or a Remove's step: the mapping as it is now goes to redo
        now.controllers = controllerMappingText();
    restoreSnapshot(undoHistory.popUndo(std::move(now)));
    return true;
}

bool SynthAudioProcessor::redo()
{
    if (! undoHistory.canRedo() || gestureHeld())
        return false;

    auto now = captureSnapshot({});
    if (undoHistory.redoHasControllers())
        now.controllers = controllerMappingText();
    restoreSnapshot(undoHistory.popRedo(std::move(now)));
    return true;
}

void SynthAudioProcessor::setPatchIdentity(juce::String name, bool dirty)
{
    {
        const juce::ScopedLock lock(patchIdentityLock);
        patchName = std::move(name);
    }
    // edited: the parts already marked, or the rest as a whole when none is (a state or a test saying so)
    const unsigned marks = editedParts();
    setEditedParts(dirty ? (marks != 0u ? marks : static_cast<unsigned>(editedGlobal)) : 0u);
}

juce::String SynthAudioProcessor::getPatchName() const
{
    const juce::ScopedLock lock(patchIdentityLock);
    return patchName;
}

void SynthAudioProcessor::enqueueControllerEvent(const coolsynth::midi::ControllerEvent& event) noexcept
{
    {
        // The write is finished (the scope's end) before the message thread is told: told first, it could look
        // before the event is there, and the event would wait for the next one (the review of D211).
        const auto scope = controllerEvents.write(1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
        {
            droppedControllerEventCount.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        controllerEventSlots[static_cast<size_t>(scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)] = event;
    }
    mappedActionBridge.triggerAsyncUpdate();
}

void SynthAudioProcessor::dispatchPendingControllerEvents()
{
    // Read in turns so a controller sending on and on never holds the message thread for long.
    for (int round = 0; round < 8; ++round)
    {
        const auto scope = controllerEvents.read(controllerEvents.getNumReady());
        if (scope.blockSize1 + scope.blockSize2 == 0)
            return;
        scope.forEach([this](int index)
        {
            getControllerInput().handle(controllerEventSlots[static_cast<size_t>(index)]);
        });
    }
    // Still more after the turns: the next tick takes them, rather than the next controller message.
    if (controllerEvents.getNumReady() > 0)
        mappedActionBridge.triggerAsyncUpdate();
}

coolsynth::ui::ControllerInput& SynthAudioProcessor::getControllerInput()
{
    if (controllerInput == nullptr)
        controllerInput = std::make_unique<coolsynth::ui::ControllerInput>(getInterfaceModel());
    return *controllerInput;
}

void SynthAudioProcessor::startMiniLabDriver()
{
    // A plugin's own driver (D211), made on the message thread a moment after the plugin is: hosts may make plugins
    // elsewhere. The app (wrapperType_Standalone) makes its own with its devices; tests and tools (Undefined) none.
    if (miniLabStarted)
        return;
    miniLabStarted = true;
    // A test program hosting the plugin (COOLSYNTH_TEST_HOST, D228) leaves the player's MiniLab alone.
    if (inDaw() && juce::SystemStats::getEnvironmentVariable("COOLSYNTH_TEST_HOST", {}).isEmpty())
        miniLab = std::make_unique<coolsynth::ui::MiniLab3Driver>(getInterfaceModel(), *this, nullptr);
}

void SynthAudioProcessor::claimMiniLab()
{
    startMiniLabDriver();
    if (miniLab != nullptr)
        miniLab->claim();
}

bool SynthAudioProcessor::chordLearning() const noexcept
{
    const auto& c = soundChordValues;
    return c.on != nullptr && c.type != nullptr && c.learn != nullptr && c.learn->load() >= 0.5f && c.on->load() >= 0.5f
           && coolsynth::synth::v3::chordType::isCustom(juce::roundToInt(c.type->load()));
}

bool SynthAudioProcessor::toggleLearnKey(int note, float velocity)
{
    showHeardKeys(); // a key played just before the click counted first
    followLearnKeys();
    if (! chordLearning())
        return false;
    note = juce::jlimit(0, 127, note);
    learnKeys.any = true;
    if (learnKeys.clicked.erase(note) == 0)
    {
        learnKeys.clicked.insert(note);
        const juce::ScopedValueSetter<bool> clicking(clickingLearnKey, true);
        keyboardState.noteOn(1, note, velocity);
        return true;
    }
    learnKeys.played.erase(note);
    keyboardState.noteOff(1, note, 0.5f);
    if (! learnKeyDown())
        learnKeys.played.clear(); // the last key taken out with none held: the chord starts afresh, as after a chord played
    return true;
}

bool SynthAudioProcessor::learnKeyDown() const noexcept
{
    bool down = ! learnKeys.clicked.empty();
    for (int n = 0; n < 128 && ! down; ++n)
        down = keyboardState.isNoteOnForChannels(0xffff, n);
    return down;
}

std::uint32_t SynthAudioProcessor::learnKeysPacked() const noexcept
{
    namespace sv3 = coolsynth::synth::v3;
    std::array<int, sv3::learnedIntervalCount> intervals {};
    std::size_t used = 0;
    int root = -1;
    for (int n = 0; n < 128; ++n)
    {
        if (learnKeys.clicked.count(n) == 0 && learnKeys.played.count(n) == 0)
            continue;
        if (root < 0)
            root = n;
        else if (n - root <= sv3::maxLearnedInterval && used < intervals.size())
            intervals[used++] = n - root;
    }
    return root < 0 ? 0u : sv3::packLearnedChord(intervals);
}

bool SynthAudioProcessor::storeLearnKeys()
{
    showHeardKeys();
    followLearnKeys();
    if (learnKeys.clicked.empty())
        return false;
    writeLearnedChord(learnKeysPacked());
    releaseLearnKeys(); // after Learn went off, so the engine stores nothing of its own at their release
    return true;
}

void SynthAudioProcessor::releaseLearnKeys()
{
    const auto down = std::exchange(learnKeys.clicked, {});
    learnKeys.played.clear();
    for (const int n : down)
        keyboardState.noteOff(1, n, 0.5f);
}

void SynthAudioProcessor::followLearnKeys()
{
    const auto loads = std::exchange(learnKeys.loads, loadsMade());
    const bool learning = chordLearning();
    if (! learning || loads != learnKeys.loads)
        releaseLearnKeys();
    if (! learning)
        learnKeys.any = false;
}

void SynthAudioProcessor::applyPendingLearnedChord()
{
    namespace pv3 = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    followLearnKeys();
    const int type = soundChordValues.type != nullptr ? juce::roundToInt(soundChordValues.type->load()) : 0;

    // The chord both layers learned at once is one chord: the first layer's (0.29.0, one chord for the sound).
    std::uint32_t packed = 0;
    for (auto& pending : pendingLearnedChord)
        if (const auto p = pending.exchange(0, std::memory_order_acq_rel); p != 0 && packed == 0)
            packed = p;

    // Into the custom chord the Chord knob is on (the designer's note item 8); on a built-in chord, or with the chord
    // switched off (0.31.0), Learn does nothing and turns itself off (a host or the MCP may have switched it on), and a
    // chord collected meanwhile is dropped.
    const bool chordOn = soundChordValues.on != nullptr && soundChordValues.on->load() >= 0.5f;
    if (! chordOn || ! sv3::chordType::isCustom(type))
    {
        if (auto* learn = parameters.getParameter(pv3::soundChordParameterId("learn")); learn != nullptr && learn->getValue() >= 0.5f)
            learn->setValueNotifyingHost(0.0f);
        return;
    }
    if (packed == 0 || ! chordLearning()) // Learn off meanwhile: the clicked keys' chord is stored already, or none is wanted
        return;
    if (learnKeys.any)
    {
        // Keys were clicked: the engine's chord may hold one clicked off again, so its answer only says that its last
        // key went up. Stored now if keys were played and none is down; clicked ones wait for Learn.
        showHeardKeys();
        packed = learnKeyDown() ? 0u : learnKeysPacked();
        if (packed == 0)
            return;
    }
    writeLearnedChord(packed);
}

void SynthAudioProcessor::writeLearnedChord(std::uint32_t packed)
{
    namespace pv3 = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    auto set = [this](const juce::String& id, float plainValue)
    {
        if (auto* parameter = parameters.getParameter(id))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
            parameter->endChangeGesture();
        }
    };

    const auto id = [](const juce::String& field) { return pv3::soundChordParameterId(field); };
    const int type = juce::roundToInt(soundChordValues.type->load());
    const int custom = type - sv3::chordType::custom1 + 1;
    const auto intervals = sv3::unpackLearnedChord(packed);
    // a step of its own (WP15 E9): Ctrl+Z after it takes the chord back and Learn on again, not the knob turned
    // while Learn waited
    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
    performUndoableEdit("Chord" + dot + "Custom " + juce::String(custom), [&]
    {
        for (std::size_t i = 0; i < intervals.size(); ++i)
            set(id(pv3::customChordNoteField(custom, static_cast<int>(i) + 1)), static_cast<float>(intervals[i]));
        set(id("learn"), 0.0f);
    });
    learnKeys.played.clear(); // the next chord starts afresh, Learn clicked on again before the next tick too
    learnKeys.any = false;
}

void SynthAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    // JUCE's own cleared the output and dropped the keys: notes hung, and voices went on mid-wave when it ended.
    if (! hostBypassed)
    {
        hostBypassed = true;
        bypassFading = true;
        bypassStopWanted = true;
    }
    const bool fading = bypassFading;
    inBypassedBlock = true;
    processBlock(buffer, midiMessages);
    inBypassedBlock = false;
    if (! fading)
        buffer.clear(); // faded out: silent while bypassed, the keys still reaching the engine
    bypassFading = synthEngine.killFading();
}

void SynthAudioProcessor::requestPanic() noexcept
{
    panicRequested.store(true, std::memory_order_release);
}

double SynthAudioProcessor::getTailLengthSeconds() const
{
    // The longest tail among the master effect slots (a synced delay at the internal tempo).
    std::array<coolsynth::synth::v3::InsertSettings, coolsynth::parameters::v3::masterEffectSlots> slots {};
    coolsynth::parameters::v3::readMasterEffects(masterEffectValues, slots);
    const double bpm = parameterValues.arpInternalTempoBpm != nullptr ? internalTempo() : 120.0;
    double tail = 0.0;
    for (const auto& slot : slots)
        tail = std::max(tail, coolsynth::synth::v3::insertTailSeconds(slot, bpm));
    return tail;
}

namespace
{
    bool decodeBool(float rawValue) noexcept
    {
        return rawValue >= 0.5f;
    }

}

const coolsynth::synth::v3::EngineSettings& SynthAudioProcessor::makeEngineSettings() noexcept
{
    // A seqlock over the bulk edits: read only when none is under way, and keep what was read only if none began
    // meanwhile. Otherwise the last whole settings play on, one more block (D157).
    const auto before = settingsSequence.load(std::memory_order_acquire);
    if ((before & 1u) != 0u && settingsPrimed)
        return settingsBuffers[static_cast<std::size_t>(liveSettings)];
    auto& next = settingsBuffers[static_cast<std::size_t>(1 - liveSettings)];
    fillEngineSettings(next, clapHost.refresh()); // a CLAP host's offsets, while any is set (0.30.0)
    settingsCarrySince[static_cast<std::size_t>(1 - liveSettings)] = arpCarrySince.load(std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    if (settingsSequence.load(std::memory_order_relaxed) != before && settingsPrimed)
        return settingsBuffers[static_cast<std::size_t>(liveSettings)];
    liveSettings = 1 - liveSettings;
    settingsPrimed = true;
    return next;
}

void SynthAudioProcessor::fillEngineSettings(coolsynth::synth::v3::EngineSettings& settings, bool hostOffsets) const noexcept
{
    // The settings themselves, or while a CLAP host modulates any, the same with its offsets added (0.30.0)
    const auto& partValues = hostOffsets ? hostReads.parts : partParameterValues;
    const auto& masterValues = hostOffsets ? hostReads.masterEffects : masterEffectValues;
    const auto& arpValues = hostOffsets ? hostReads.arp : soundArpValues;
    const auto& chordValues = hostOffsets ? hostReads.chord : soundChordValues;
    const auto* balanceValue = hostOffsets ? hostReads.layerBalance : layerBalanceValue;
    const auto* detuneValue = hostOffsets ? hostReads.layerDetune : layerDetuneValue;
    const auto* spreadValue = hostOffsets ? hostReads.layerSpread : layerSpreadValue;
    for (std::size_t part = 0; part < partValues.size(); ++part)
    {
        coolsynth::parameters::v3::readPartSettings(partValues[part], settings.parts[part]);
        coolsynth::parameters::v3::readPartMix(partValues[part], settings.mix[part]);
        coolsynth::parameters::v3::readPartInserts(partValues[part], settings.inserts[part]);
    }
    settings.partMode = static_cast<coolsynth::synth::v3::PartMode>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(partModeValue != nullptr ? partModeValue->load() : 0.0f))));
    settings.velocitySplit = static_cast<int>(std::lround(velocitySplitValue->load()));
    settings.velocityFade = static_cast<int>(std::lround(velocityFadeValue->load()));
    // The Layers page (D196): balance, detune and spread between the layers; at 0 they leave the mix as it is.
    // They act only while both layers sound: a layer soloed, or alone beside an empty one, plays as it is (D200).
    const int soloed = soloLayerValue.load(std::memory_order_relaxed);
    const bool bothSound = soloed < 0 && ! coolsynth::synth::v3::layerEmpty(settings.parts[0])
                           && ! coolsynth::synth::v3::layerEmpty(settings.parts[1]);
    if (const float balance = balanceValue->load(); bothSound && balance != 0.0f)
    {
        // toward B, layer A goes quieter along a quarter cosine (and the other way round); at the end it is off
        const float gain = std::cos(std::abs(balance) * juce::MathConstants<float>::halfPi);
        settings.mix[balance > 0.0f ? 0u : 1u].levelDb += juce::Decibels::gainToDecibels(gain, -100.0f);
    }
    if (const float detune = detuneValue->load(); bothSound && detune != 0.0f)
    {
        settings.mix[0].fineCents -= 0.5f * detune;
        settings.mix[1].fineCents += 0.5f * detune;
    }
    if (const float spread = spreadValue->load(); bothSound && spread != 0.0f)
    {
        settings.mix[0].pan = juce::jlimit(-1.0f, 1.0f, settings.mix[0].pan - spread);
        settings.mix[1].pan = juce::jlimit(-1.0f, 1.0f, settings.mix[1].pan + spread);
    }
    if (const int solo = soloLayerValue.load(std::memory_order_relaxed); solo == 0 || solo == 1)
        settings.mix[static_cast<std::size_t>(1 - solo)].levelDb = -100.0f; // the other layer silent while one is soloed

    const auto& v = hostOffsets ? hostReads.globals : parameterValues;
    auto index = [](const std::atomic<float>* p) { return static_cast<int>(std::lround(p->load())); };

    // The sound's 8 macros, the same for both parts (D375, D380), but where a layer holds its own (D390).
    for (std::size_t p = 0; p < settings.parts.size(); ++p)
    {
        auto& part = settings.parts[p];
        for (std::size_t k = 0; k < part.macros.size(); ++k)
        {
            const float held = p < heldMacros.size() && k < heldMacros[p].size() ? heldMacros[p][k].load(std::memory_order_relaxed)
                                                                                 : std::numeric_limits<float>::quiet_NaN();
            // the macro's own value (WP31): a knob that is a pin or shows a default answers the host with its setting's
            part.macros[k] = ! std::isnan(held) ? held : macroParameters[k] != nullptr ? macroParameters[k]->ownValue() : macroValues[k]->load(std::memory_order_relaxed);
            // a CLAP host's offset on a macro knob that is no pin (0.30.0; a pin's goes to its setting)
            if (hostOffsets)
                if (const float offset = clapHost.macroOffset(static_cast<int>(k)); offset != 0.0f)
                    part.macros[k] = juce::jlimit(0.0f, 1.0f, part.macros[k] + offset);
        }
    }

    // Both layers play the sound's chord, and its arp where the Arp row's layer choice names the layer (0.31.0, D640;
    // 0.29.0's per-layer switches before); the tempo while no host plays is the sound's (the app's own in the app,
    // 0.9.5). The engine is handed one arp and one chord per part as before.
    const int layersChoice = juce::jlimit(0, coolsynth::parameters::ids::arpLayerChoice::count - 1, juce::roundToInt(arpLayersValue->load()));
    for (int layer = 0; layer < coolsynth::synth::v3::partCount; ++layer)
    {
        const auto& a = arpValues;
        coolsynth::parameters::v3::readChord(chordValues, settings.parts[static_cast<std::size_t>(layer)].chord);
        auto& arp = settings.parts[static_cast<std::size_t>(layer)].arp;
        arp.enabled = decodeBool(a.enabled->load()) && coolsynth::parameters::ids::arpPlaysLayer(layersChoice, layer);
        arp.internalTempoBpm = internalTempo(); // the app's own tempo in the app (0.9.5), the sound's elsewhere
        arp.rate = static_cast<coolsynth::parameters::ArpRateChoice>(index(a.rateDivision));
        arp.pattern = static_cast<coolsynth::parameters::ArpPatternChoice>(index(a.pattern));
        arp.octaveRange = index(a.octaveRange);
        arp.gateLength = a.gate->load();
        arp.swingAmount = a.swing->load();
        arp.chance = a.chance->load();
        arp.rhythm = static_cast<coolsynth::parameters::ArpRhythmChoice>(index(a.rhythm));
        arp.euclideanPulses = index(a.euclideanPulses);
        arp.euclideanSteps = index(a.euclideanSteps);
        arp.notePulses = index(a.notePulses);
        arp.noteSteps = index(a.noteSteps);
        arp.offset = index(a.offset);
        // 0.33.0 (D658): the step lanes
        arp.steps = a.steps != nullptr ? juce::jlimit(1, coolsynth::synth::maxArpSteps, index(a.steps)) : coolsynth::synth::maxArpSteps;
        for (std::size_t i = 0; i < arp.stepOn.size(); ++i)
        {
            arp.stepOn[i] = a.stepOn[i] == nullptr || decodeBool(a.stepOn[i]->load());
            arp.stepVelocity[i] = a.stepVelocity[i] != nullptr ? a.stepVelocity[i]->load() : 1.0f;
            arp.stepLength[i] = a.stepLength[i] != nullptr ? a.stepLength[i]->load() : 1.0f;
            // 0.35.0 (D672): a step's own note, from the sound's ARP_NOTES (no parameter): one relaxed load
            const int own = arpStepNoteCodes[i].load(std::memory_order_relaxed);
            arp.stepNote[i] = static_cast<std::int8_t>(own <= 0 ? -1 : (own - 1) / 8);
            arp.stepOctave[i] = static_cast<std::int8_t>(own <= 0 ? 0 : (own - 1) % 8 - 2);
        }
        arp.latch = decodeBool(a.latch->load()); // the screen's Hold is this parameter while the arp is on (0.43.0)
    }

    coolsynth::parameters::v3::readMasterEffects(masterValues, settings.master);

    // The user's own sounds the generator slots play, by their UserLibrary handles.
    for (int part = 0; part < coolsynth::synth::v3::partCount; ++part)
        for (int slot = 0; slot < coolsynth::parameters::v3::partGeneratorSlots; ++slot)
        {
            auto& generator = settings.parts[static_cast<std::size_t>(part)].voice.generators[static_cast<std::size_t>(slot)];
            const auto handle = static_cast<std::size_t>(part * coolsynth::parameters::v3::partGeneratorSlots + slot);
            generator.userSound = userSoundHandles[handle].load(std::memory_order_relaxed);
            // the file's levelling gain, while the slot's Normalize is on (D446); off, the file at its own level
            const auto* normalize = partValues[static_cast<std::size_t>(part)].generators[static_cast<std::size_t>(slot)].normalize;
            generator.userGainDb = normalize == nullptr || normalize->load(std::memory_order_relaxed) >= 0.5f
                                     ? userSoundGains[handle].load(std::memory_order_relaxed) : 0.0f;
            // Tune Auto (0.26.0): the file from the note found in it; Off, or no note, from its own root as before
            const auto& own = partValues[static_cast<std::size_t>(part)].generators[static_cast<std::size_t>(slot)];
            const bool tuned = own.tune != nullptr && own.tune->load(std::memory_order_relaxed) >= 0.5f;
            generator.userRootNote = tuned ? userSoundNotes[handle].load(std::memory_order_relaxed) : -1.0f;
            // a folder's Files: Kit, 0, as before
            generator.filesMode = own.files != nullptr
                                    ? juce::jlimit(0, coolsynth::synth::v3::folderMode::count - 1, static_cast<int>(std::lround(own.files->load(std::memory_order_relaxed))))
                                    : 0;
            // a Sample's End (0.28.0): 100 %, the default, as before
            generator.end = own.end != nullptr ? juce::jlimit(0.0f, 1.0f, own.end->load(std::memory_order_relaxed)) : 1.0f;
        }

    settings.masterGainLinear = juce::Decibels::decibelsToGain(v.masterGainDb->load());
    // The faders (D184), volumes over the sound as designed: the share through the effects and the master, each times
    // its fader's taper. At the top, the sound as designed, bit for bit. A layer's volume is its Layer Volume
    // (`mix.level`, 0.34.0, D664), the sound's own; the layer faders show it.
    for (auto& mix : settings.mix)
        mix.fx *= coolsynth::synth::faderGain(v.volumeFx->load());
    settings.masterGainLinear *= coolsynth::synth::faderGain(v.volumeMaster->load());
    settings.masterGainLinear *= juce::Decibels::decibelsToGain(juce::jlimit(0.0f, 12.0f, v.masterBoost->load())); // D225
    // Knobs 7 and 8 (D176): Brightness moves every filter's cutoff by up to 1.5 octaves either way (0.15 of the
    // cutoff's 20 Hz - 20 kHz range, ten octaves); Space makes every reverb, delay and room up to twice or half as wet.
    for (auto& part : settings.parts)
        part.voice.brightness = brightnessRangeNormalised * juce::jlimit(-1.0f, 1.0f, v.brightness->load());
    settings.space = juce::jlimit(-1.0f, 1.0f, v.space->load());
    for (std::size_t part = 0; part < settings.parts.size(); ++part)
        settings.parts[part].soundGeneration = layerGeneration[part].load(std::memory_order_acquire);
}

coolsynth::synth::GlobalParameterPointers SynthAudioProcessor::bindParameterPointers(APVTS& state)
{
    coolsynth::synth::GlobalParameterPointers pointers;
    for (auto& [id, memberPtr] : coolsynth::synth::kGlobalParamPtrBindings)
        pointers.*memberPtr = state.getRawParameterValue(id);
    return pointers;
}

// Static creation function required by JUCE
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynthAudioProcessor();
}
