#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <type_traits>

#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/HostModulatable.h"
#include "parameters/SparedChoice.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Module.h"

/*
    V3 slot parameters (docs/design/DESIGN_V3.md section 9.1).

    Every slot exposes one type choice and twelve generic floats in normalised 0..1 form whose
    names, ranges, skews and units come from the descriptor of the slot's current type. Generator
    slots add fixed parameters (level, pan, octave, semitone, fine, key tracking, combine). IDs
    follow the slot path, never the type: pA.g1.type, pA.g1.p1 .. pA.g1.p12, pA.g1.level, ...
*/
namespace coolsynth::parameters::v3
{
    inline constexpr int parameterVersionHint = 8;
    inline constexpr int genericParameterCount = coolsynth::synth::v3::maxSlotParameters;
    /** CoolSynth 0.35.0: an effect slot (a layer's insert, a master effect) has five more, "pA.i1.p13" .. "f6.p17", for
        the four-band EQ's band types and Output; after P12 in the slot's group. */
    inline constexpr int effectParameterCount = coolsynth::synth::v3::maxEffectParameters;

    enum class Part { a, b };
    enum class SlotKind { generator, processor, insert, master };

    struct SlotPath
    {
        Part part = Part::a;      // ignored for master slots
        SlotKind kind = SlotKind::generator;
        int index = 1;            // 1-based, as shown to the user
    };

    /** How many generic values a kind of slot has: twelve, an effect slot seventeen (0.35.0). */
    [[nodiscard]] constexpr int genericCountOf(SlotKind kind) noexcept
    {
        return kind == SlotKind::insert || kind == SlotKind::master ? effectParameterCount : genericParameterCount;
    }

    [[nodiscard]] juce::String slotPrefix(const SlotPath& path);                       // "pA.g1", "f3"
    [[nodiscard]] juce::String typeParameterId(const SlotPath& path);                  // "pA.g1.type"
    [[nodiscard]] juce::String genericParameterId(const SlotPath& path, int oneBased); // "pA.g1.p1"
    [[nodiscard]] juce::String fixedParameterId(const SlotPath& path, const char* suffix);

    using CombineMode = coolsynth::synth::v3::Combine;
    // New modes only at the end: a saved state keeps the choice's index.
    inline const juce::StringArray combineModeNames { "Off", "Sync", "Ring", "FM", "AM", "Live" };
    inline constexpr int octaveMin = -2, octaveMax = 2;
    inline constexpr int semitoneMin = -12, semitoneMax = 12;
    inline constexpr float fineCentsMin = -50.0f, fineCentsMax = 50.0f;

    /** The source types that left CoolSynth in 0.21.0 (D590): the Kick (11), the TB-303 (12) and the three 808 kit
        sources (13 to 15). A type number is fixed for good: these stay in the host's Type list at their places and are
        never given to another type; new types still come only at the end. They are in no menu, a layer reads them as
        Off, and a saved sound or project on one loads as its stand-in (SynthAudioProcessor, retired sources). */
    [[nodiscard]] constexpr bool isRetiredSourceType(int type) noexcept { return type >= 11 && type <= 15; }

    /** The host lists' lengths from 1.0 on (SparedChoice.h): the real entries, then spares to these totals. A list
        never grows past its total; a later entry takes a spare's place (docs/architecture.md, "What 1.0 keeps"). */
    namespace listTotals
    {
        inline constexpr int sourceType = 32;      // Off, 10 sources, the 5 retired ones' places: 16 spares
        inline constexpr int processorType = 24;   // Off and 8 filters and shapers: 15 spares
        inline constexpr int effectType = 32;      // Off and 16 effects, a layer's and the master's: 15 spares
        inline constexpr int modSource = 48;       // a route's Source and Scaled by, matrix and effect routes: 17 spares
        inline constexpr int modDestination = 128; // the matrix's Target: 30 spares
        inline constexpr int effectDestination = 192; // an effect route's Target: 47 spares
        inline constexpr int modCurve = 12;        // a route's Curve: 6 spares
        inline constexpr int lfoShape = 16;        // 9 shapes: 7 spares
        inline constexpr int lfoDivision = 24;     // an LFO's and the step sequencer's Division, 16: 8 spares
        inline constexpr int arpDivision = 16;     // 13: 3 spares
        inline constexpr int arpPattern = 32;      // 19: 13 spares
        inline constexpr int chordType = 24;       // 15: 9 spares
    }
    /** A slot's type the menus offer: every one but a source slot's retired ones (D590) and the spares (1.0). Its ID
        tells the kind. */
    [[nodiscard]] bool offersType(const juce::AudioParameterChoice& typeParameter, int type);
    /** A choice a setting's list offers: every one but the play mode's Kit, which only the 808 kit sources used (D590),
        a sound saved in Kit still loading in it, and a list's spares (1.0). */
    [[nodiscard]] bool offersChoice(const juce::RangedAudioParameter& parameter, int choice);

    /** A pan as a card shows it, two decimals (WP06): "0.00", "-0.25", never "-0.00". */
    [[nodiscard]] juce::String panText(float pan);
    /** A fine tune in cents with one decimal (WP06): "0.0 ct", "-12.5 ct", never "-0.0 ct". */
    [[nodiscard]] juce::String centsText(float cents);

    /** The place a host's name starts with (K16, 0.9.6), from the ID alone, in the panel's words (0.30.0): "A Source 1",
        "B Filter 2", "A Effect 3" for a layer's slot, "Master Effect 1" for a master effect's, "A" or "B" for a layer's
        other settings, empty for the sound's own. The slot's number, never its type. */
    [[nodiscard]] juce::String hostPlaceOf(const juce::String& parameterId);
    /** The name a host lists (K16, the user's option A): the place, then the setting, "A Filter 2 Cutoff"; a name that
        already starts with its place ("A Source 1 On", D391) as it was. Under 12 characters of room the setting alone, cut
        to the room ("Cutoff" for VST3's short title of 8, not "A Filter"). */
    [[nodiscard]] juce::String hostNameOf(const juce::String& parameterId, const juce::String& setting, int maximumStringLength);

    /** A switch's host name (0.31.0): as hostNameOf where the whole name fits; where it does not, a short name that still
        says whose switch it is, of whole words, the first that fits: the place without its layer ("Filter 2 On"), the
        place in the usual short words (Src, Flt, FX, MFX: "A Flt 2 On", "Flt 2 On", "MFX 3 On"), then the setting alone
        ("On" only where nothing longer fits). `name` may start with its place ("A Filter 2 On", D391). */
    [[nodiscard]] juce::String switchHostNameOf(const juce::String& parameterId, const juce::String& name, int maximumStringLength);

    /** An on/off switch whose name carries its own place ("A Source 1 On", D391) or none ("Arp On"); its short host name
        keeps its owner (switchHostNameOf, 0.31.0). */
    class SwitchParameter final : public juce::AudioParameterBool
    {
    public:
        using juce::AudioParameterBool::AudioParameterBool;
        juce::String getName(int maximumStringLength) const override
        {
            return switchHostNameOf(paramID, juce::AudioParameterBool::getName(1024), maximumStringLength);
        }
    };

    /** A parameter whose host name carries its place: the setting alone, as the panel shows it ("Cutoff"). */
    class PlacedName
    {
    public:
        virtual ~PlacedName() = default;
        [[nodiscard]] virtual juce::String settingName() const = 0;
    };

    /** The setting's name as the panel, the Matrix, the undo list and the MCP show it, without the place a host gets:
        "Cutoff", "Amp Env Attack", "Unused 7" for a slot's unused one. Any other parameter's own name. */
    [[nodiscard]] juce::String settingNameOf(const juce::AudioProcessorParameter& parameter);

    /** A layer's or a master effect's parameter of JUCE's kinds whose host name is placed (K16); `Base` keeps its
        constructors, its own name is the setting. */
    template <typename Base>
    class Placed final : public Base, public PlacedName
    {
    public:
        using Base::Base;
        juce::String getName(int maximumStringLength) const override
        {
            if constexpr (std::is_base_of_v<juce::AudioParameterBool, Base>) // a switch keeps its owner when short (0.31.0)
                return switchHostNameOf(this->paramID, Base::getName(1024), maximumStringLength);
            else
                return hostNameOf(this->paramID, Base::getName(1024), maximumStringLength);
        }
        juce::String settingName() const override { return Base::getName(1024); }
    };

    /** Lower case without spaces, '-', '_' or '/': how option names and choices are compared. */
    [[nodiscard]] juce::String normaliseOptionName(const juce::String& name);

    /** Text for a descriptor value in its unit, e.g. "632.5 Hz", "25 %", "-3.0 dB", "Saw", "Saw > Pulse 40 %". */
    [[nodiscard]] juce::String formatDescriptorValue(const coolsynth::synth::v3::ParameterDescriptor& descriptor,
                                                     float units);
    /** Parses an option name or the number in text, honouring "kHz" and "s" multipliers; false when there is neither. */
    [[nodiscard]] bool parseDescriptorValue(const coolsynth::synth::v3::ParameterDescriptor& descriptor,
                                            const juce::String& text,
                                            float& units);
    /** A value that blends between its named positions (VA's Shape: Sine, Triangle, Saw, Pulse, with "Saw > Pulse 40 %"
        between two): names for the whole positions of a continuous value, not a stepped choice (Unit::choice). */
    [[nodiscard]] bool blendsBetweenNames(const coolsynth::synth::v3::ParameterDescriptor& descriptor) noexcept;
    /** A setting that blends between named positions: a slot's generic value whose current type's descriptor does. */
    [[nodiscard]] bool blendsBetweenNames(const juce::RangedAudioParameter& parameter);

    /**
        A generic slot parameter. Stored normalised 0..1; its name and text follow the descriptor
        of the type currently selected in the slot's type parameter.
    */
    class GenericSlotParameter final : public juce::AudioParameterFloat, public PlacedName, public coolsynth::parameters::HostModulatable
    {
    public:
        /** The default value is the default of this parameter for the slot's default type. */
        GenericSlotParameter(const juce::ParameterID& parameterId,
                             int zeroBasedIndex,
                             coolsynth::synth::v3::SlotTypeTable typeTable,
                             const juce::AudioParameterChoice& typeParameter,
                             int defaultType = 0);

        /** The host's name (K16, 0.30.0): "A Filter 2 Cutoff"; an unused one "A Filter 3 (unused 7)"; under 12 characters the
            setting alone. */
        juce::String getName(int maximumStringLength) const override;
        juce::String getText(float normalisedValue, int maximumStringLength) const override;
        float getValueForText(const juce::String& text) const override;
        /** The current type's name for it, "Cutoff"; "Unused 7" when the type does not use it. */
        juce::String settingName() const override;

        [[nodiscard]] const coolsynth::synth::v3::ModuleDescriptor& currentDescriptor() const noexcept;
        [[nodiscard]] bool isUsedByCurrentType() const noexcept;
        /** A host's offset moves it (0.30.0): the current type uses it as a continuous value a Matrix row may move, not a
            choice. Any thread. */
        [[nodiscard]] bool takesHostOffset() const noexcept;

        /** Text in the current type's units to a normalised value; false if it is not a value or lies outside the range. */
        [[nodiscard]] bool tryNormalisedForText(const juce::String& text, float& normalised) const;

        /** The current type's default for this parameter, normalised; 0 when the type does not use it. */
        [[nodiscard]] float currentTypeDefault() const noexcept;
        /** The start a reset goes to, for the panel and a host alike (WP15 E1): the current type's, not the type the
            slot had when the plugin was made. */
        float getDefaultValue() const override;
        /** Its name were the slot of type `typeIndex` ("Cutoff" for a Ladder), empty when that type does not use it. */
        [[nodiscard]] juce::String nameForType(int typeIndex) const;

    private:
        const int index;
        const coolsynth::synth::v3::SlotTypeTable table;
        const juce::AudioParameterChoice& typeChoice;
    };

    /** Builds the parameter group of one slot: type, p1..p12 and, for generators, the fixed parameters. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeSlotGroup(const SlotPath& path,
                                                                                    coolsynth::synth::v3::SlotTypeTable typeTable,
                                                                                    const juce::String& groupName,
                                                                                    int defaultType = 0);

    /** Number of parameters makeSlotGroup() creates for a kind. */
    [[nodiscard]] int parameterCountForKind(SlotKind kind) noexcept;

    /** Raw value pointers of one slot, resolved by ID once after the tree exists. Null where the kind has no such parameter. */
    struct SlotParameterPointers
    {
        std::atomic<float>* type = nullptr;
        std::array<std::atomic<float>*, effectParameterCount> p {}; // a source's or filter's last five null
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* octave = nullptr;
        std::atomic<float>* semitone = nullptr;
        std::atomic<float>* fineCents = nullptr;
        std::atomic<float>* keyTrack = nullptr;
        std::atomic<float>* combine = nullptr;
        std::atomic<float>* amount = nullptr;
        std::atomic<float>* on = nullptr; // the slot's switch (WP10, D390): "pA.g1.on", at the end of the host's list
        std::atomic<float>* normalize = nullptr; // a source slot's Normalize (D446): "pA.g1.norm", after the switches
        std::atomic<float>* tune = nullptr;  // a source slot's Tune (0.26.0): "pA.g1.tune", Off or Auto, at the end of the list
        std::atomic<float>* files = nullptr; // a source slot's Files (0.26.0): "pA.g1.files", Kit, Keymap, Round Robin or Random
        std::atomic<float>* end = nullptr;   // a source slot's End (0.28.0): "pA.g1.end", 0 to 1, a Sample's
    };

    /** A source slot's Normalize (D446), "pA.g1.norm" .. "pB.g3.norm", "A Source 1 Normalize" in a host: on by default; off, a
        player's own file plays at its own level, without the levelling gain the slot measured for it. The Sample and Grain
        cards show it after Key Track. In one group after the switches, so no parameter before it moves. */
    [[nodiscard]] juce::String normalizeParameterId(const SlotPath& path);
    [[nodiscard]] std::unique_ptr<juce::AudioParameterBool> makeSlotNormalize(const SlotPath& path);

    /** A source slot's Tune (0.26.0), "pA.g1.tune" .. "pB.g3.tune", "A Source 1 Tune" in a host: Off (the default, how every sound
        saved before plays) or Auto, the player's one file played from the note found in it when the slot took it. A new
        load turns it to Auto. In one group at the end of the list, so no parameter before it moves. */
    [[nodiscard]] juce::String tuneParameterId(const SlotPath& path);
    [[nodiscard]] std::unique_ptr<juce::AudioParameterChoice> makeSlotTune(const SlotPath& path);
    /** A source slot's Files (0.26.0), "pA.g1.files", "A Source 1 Files": how a folder of the player's files plays, Kit (the
        default, as before), Keymap, Round Robin or Random (FolderPlay.h). Beside Tune, in the same group. */
    [[nodiscard]] juce::String filesParameterId(const SlotPath& path);
    [[nodiscard]] std::unique_ptr<juce::AudioParameterChoice> makeSlotFiles(const SlotPath& path);

    /** A source slot's End (0.28.0), "pA.g1.end" .. "pB.g3.end", "A Source 1 End" in a host: where a Sample stops, 0 to 100 % of
        the sample in the direction it plays, as Start; 100 % (the default, how every sound saved before plays) its end.
        Only the Sample source reads it; the Sample card shows it after Start. In one group at the very end of the list, so
        no parameter before it moves. Modulated as the matrix's "G1 End". */
    [[nodiscard]] juce::String endParameterId(const SlotPath& path);
    [[nodiscard]] std::unique_ptr<juce::AudioParameterFloat> makeSlotEnd(const SlotPath& path);

    /** A slot's on and off switch (WP10, D390, D415), "pA.g1.on" .. "f6.on": on by default; off, a source is silent
        and a filter, shaper or effect is passed by, its settings kept. Not in the slot's group: every switch is in one
        group at the end of the host's list, so no parameter before them moves. */
    [[nodiscard]] juce::String onParameterId(const SlotPath& path);
    [[nodiscard]] std::unique_ptr<juce::AudioParameterBool> makeSlotSwitch(const SlotPath& path);

    /** Where the bind functions find each parameter's value (0.30.0): the tree's own, or the processor's host-modulated
        copy of a setting a CLAP host modulates (src/plugin/HostModulation.h). */
    struct RawValues
    {
        virtual ~RawValues() = default;
        [[nodiscard]] virtual std::atomic<float>* getRawParameterValue(juce::StringRef parameterId) const = 0;
    };
    /** The tree's own values. */
    struct TreeValues final : RawValues
    {
        explicit TreeValues(const juce::AudioProcessorValueTreeState& s) : state(s) {}
        [[nodiscard]] std::atomic<float>* getRawParameterValue(juce::StringRef parameterId) const override
        {
            return state.getRawParameterValue(parameterId);
        }
        const juce::AudioProcessorValueTreeState& state;
    };

    [[nodiscard]] SlotParameterPointers bindSlotPointers(const RawValues& state, const SlotPath& path);
    [[nodiscard]] SlotParameterPointers bindSlotPointers(juce::AudioProcessorValueTreeState& state, const SlotPath& path);

    /** What the voice needs from one slot per block, read lock-free from the pointers. */
    struct SlotTargets
    {
        int typeIndex = 0;
        std::array<float, effectParameterCount> p {}; // a source's or filter's: the first twelve (twelve())
        float level = 1.0f;
        float pan = 0.0f;
        float pitchSemitones = 0.0f;
        bool keyTrack = true;
        CombineMode combine = CombineMode::off;
        float amount = 0.5f;
        bool on = true;

        /** The first twelve values, a source's or a filter's. */
        [[nodiscard]] std::array<float, genericParameterCount> twelve() const noexcept
        {
            std::array<float, genericParameterCount> out {};
            std::copy_n(p.begin(), genericParameterCount, out.begin());
            return out;
        }
    };

    [[nodiscard]] SlotTargets readSlotTargets(const SlotParameterPointers& pointers) noexcept;

    /** Pushes the smoothed targets of a slot into its SlotBase. The type goes to Slot::requestType separately. */
    void applySlotTargets(const SlotTargets& targets, coolsynth::synth::v3::SlotBase& base) noexcept;
}
