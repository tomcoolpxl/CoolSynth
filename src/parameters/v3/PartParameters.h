#pragma once

#include <array>
#include <atomic>
#include <limits>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "SlotParameters.h"
#include "parameters/TextToValue.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Part.h"

/*
    V3 part parameters (docs/design/DESIGN_V3.md section 9.1): every parameter of one part, built from slot
    paths, and the lock-free reader that turns them into PartSettings once per block.

        pA.g1 .. pA.g3      generator slots (G1 defaults to VA)
        pA.p1 .. pA.p3      processor slots (P1 defaults to the ladder)
        pA.env1 .. env3     delay, attack, hold, decay, sustain, release (ms), curves, velocity,
                            keyTime, loop, oneShot; env1 drives the amplifier; times, a factor on
                            all its times at once (D382), last in the list so nothing moves
        pA.lfo1, pA.lfo2    local LFOs: shape, rate (Hz), sync, division, phase (degrees),
                            retrigger, delay and fade (ms), oneShot
        pA.glfo1, pA.glfo2  global LFOs, the same fields; synced and free-running by default
        pA.mod1 .. mod24    matrix slots: src, dst, amount (-1..1), via, curve
        pA.genv.*           global envelope: delay .. release (ms), curves, loop, sync, trigger; times
                            (D388), last in the list
        pA.step.*           s1 .. s16 (-1..1), slide1 .. slide16, division, length, glide, retrigger
        pA.chaos.rate       the chaos source's rate (Hz)
        pA.voice.*          env2ToP1, velToP1, glide (ms), glideMode, glideDown, drift (cents), wheelToLfo1
        pA.play.*           mode, priority, voices, unison, unisonDetune, unisonSpread, voiceSpread,
                            bendRange, glideLegato
        pA.chord.*          type, strum (ms, negative downwards), n1 .. n5 (the learned chord:
                            semitones above the key, 0 unused), learn
        pA.mix.*            level (dB), pan, transpose, fine (cents), keyLow, keyHigh, velLow,
                            velHigh, fx (the share through the effects), arp
        pA.i1 .. pA.i3      insert slots: type, p1 .. p8 (named and ranged by the type)

    Part B has the same parameters under "pB.". Belonging to the patch as a whole:
        macro1 .. macro8    the sound's macros, 0..1, read by both parts (D375, D380)
        chord.*             the sound's chord, as a part's; a part whose Own arp is off plays it (D380)
        part.mode           A, Layer, Split, B
        f1 .. f6            the master effect slots: type, p1 .. p12 (named and ranged by the type),
                            a chain in slot order after the parts are mixed (decision D135)
*/
namespace coolsynth::parameters::v3
{
    inline constexpr int partGeneratorSlots = 3;
    inline constexpr int partProcessorSlots = 3;
    inline constexpr int partInsertSlots = coolsynth::synth::v3::insertSlotCount;
    inline constexpr int masterEffectSlots = coolsynth::synth::v3::masterSlotCount;
    inline constexpr int partEnvelopes = 3;
    inline constexpr int partLocalLfos = 2;
    inline constexpr int partGlobalLfos = 2;

    [[nodiscard]] juce::String partPrefix(Part part);
    [[nodiscard]] juce::String envelopeParameterId(Part part, int oneBasedEnvelope, const char* field);
    [[nodiscard]] juce::String voiceParameterId(Part part, const char* field);
    [[nodiscard]] juce::String playParameterId(Part part, const char* field);
    /** Custom 1 to 3's note field of the sound's chord (0.29.0): "n1" .. "n5" for Custom 1, "c2.n1" for Custom 2's first. */
    [[nodiscard]] juce::String customChordNoteField(int custom, int oneBasedNote);
    [[nodiscard]] const juce::StringArray& chordTypeNames();
    [[nodiscard]] juce::String mixParameterId(Part part, const juce::String& field);
    [[nodiscard]] const juce::StringArray& mixFields();
    /** A layer envelope's name, the same on the cards, in the Matrix and in the host's list (0.34.0, D664): 1 "Amp Env",
        2 "Filter Env", 3 "Env 3" (Amp EG, EG and Env 3 before). The layer's own envelope is layerEnvelopeName. */
    [[nodiscard]] juce::String envelopeName(int oneBasedEnvelope);
    inline constexpr char layerEnvelopeName[] = "Layer Env"; // "Layer env" before 0.34.0
    /** Env 2's amount, `voice.env2ToP1` (0.34.0, D664; "EG Int" before). */
    inline constexpr char envAmountName[] = "Env Amount";
    /** A layer's volume, `mix.level`, the one volume of the layer since 0.34.0 (D664): -60 dB (off) to +6 dB with the
        layer fader's feel, plain dB = 20 log10(2 p^3), 0 dB at p = cbrt(0.5), about 0.794, as the Master's four fifths. */
    [[nodiscard]] juce::NormalisableRange<float> layerVolumeRange();
    inline constexpr char partModeParameterId[] = "part.mode";
    inline constexpr char velocitySplitParameterId[] = "part.velSplit"; // D190
    inline constexpr char velocityFadeParameterId[] = "part.velFade";
    // The Layers page (D196): between the layers; at 0 each changes nothing.
    inline constexpr char layerBalanceParameterId[] = "part.balance"; // -1 layer A alone .. 0 both .. 1 layer B alone
    inline constexpr char layerDetuneParameterId[] = "part.detune";   // cents between the layers, half each way
    inline constexpr char layerSpreadParameterId[] = "part.spread";   // A to the left, B to the right
    [[nodiscard]] const juce::StringArray& partModeNames();
    /** lfo is "lfo1", "lfo2", "glfo1" or "glfo2". */
    [[nodiscard]] juce::String lfoParameterId(Part part, const juce::String& lfo, const char* field);
    /** The fields of every LFO, in parameter order. */
    [[nodiscard]] const juce::StringArray& lfoFields();

    [[nodiscard]] juce::String matrixParameterId(Part part, int oneBasedSlot, const char* field);
    /** Choice names of the matrix: sources by ModSource, destinations by destination number, curves by ModCurve. Since
        0.31.0 in the panel's words, as the host's names (D638): "Voice LFO 1", "Layer LFO 1", "Layer Env", "Step Seq";
        "Source 1 Level", "Filter 2 Param 3", "Voice Pitch" ("Amp Pitch" before 0.43.0), "Amp Env Times" (the envelopes by envelopeName since 0.34.0:
        "Amp Env", "Filter Env"; "Env 1", "Env 2" before). A saved sound stores the choice's place, not its text. */
    [[nodiscard]] const juce::StringArray& modSourceNames();
    [[nodiscard]] const juce::StringArray& modDestinationNames();
    [[nodiscard]] const juce::StringArray& modCurveNames();
    /** The texts before 0.31.0, in the same order: "LFO 1", "GLFO 1", "G1 Param 3", "P2 Param 1". A slot's code and
        what is inside it ("P2 " and "Param 1"), for the slot clipboard; and read as choices still (a bank's or a
        player's old words). */
    [[nodiscard]] const juce::StringArray& modSourceCodes();
    [[nodiscard]] const juce::StringArray& modDestinationCodes();
    /** A matrix row's or an effect route's amount (-1 to 1) as its setting reads it (D378): "-35 %", "15 %", "0.6 %". */
    [[nodiscard]] juce::String routingAmountText(float amount);
    /** The same of a row that moves a pitch: "12 st", "-2.5 st", and under a semitone "20 ct" (1 is the engine's 48
        semitones, D6). The value stored is -1 to 1 as any row's. */
    [[nodiscard]] juce::String pitchAmountText(float amount);

    /** The effect routes (D179): "pA.fx1.src" and so on; their destinations, "Off", "Effect 1 Param 1" .. "Master
        Effect 6 Param 12" (0.31.0; "I1 Param 1" .. "F6 Param 12", effectDestinationCodes, before). */
    [[nodiscard]] juce::String effectRouteParameterId(Part part, int oneBasedRoute, const char* field);
    [[nodiscard]] const juce::StringArray& effectDestinationNames();
    [[nodiscard]] const juce::StringArray& effectDestinationCodes();

    /** A route's Source, Target or Scaled by (0.31.0): its choices in the panel's words; a Target's "Param n" read as
        the slot's setting now ("Filter 2 Cutoff", "Effect 1 (unused 7)", the host's names of D638 without the layer)
        once the processor gives `find`; the texts before 0.31.0 (`codes`) taken as choices too. */
    class RouteChoiceParameter final : public SparedChoice, public PlacedName
    {
    public:
        /** Off (the first) by default; spares to `total` entries, a spare playing as Off (1.0, SparedChoice.h). */
        RouteChoiceParameter(const juce::ParameterID& id, const juce::String& name, const juce::StringArray& choices,
                             const juce::StringArray& codes, int total);
        juce::String getName(int maximumStringLength) const override;
        juce::String settingName() const override { return juce::AudioParameterChoice::getName(1024); }
        juce::String getText(float normalisedValue, int maximumStringLength) const override;
        float getValueForText(const juce::String& text) const override;
        /** The choice at `index` as the host reads it: "Filter 2 Cutoff" for "Filter 2 Param 1" on a Ladder. */
        [[nodiscard]] juce::String textOf(int index) const;
        /** The plugin's parameter by id ("pA.p2.p1"), for the slot's setting's name now; empty: the choice's own text.
            Set once, before a host or the panel reads it. */
        std::function<const juce::AudioProcessorParameter*(const juce::String& id)> find;

    private:
        juce::StringArray codes;
    };

    /** The global envelope's fields, the step modulator's fixed fields, in parameter order. */
    [[nodiscard]] const juce::StringArray& globalEnvelopeFields();
    [[nodiscard]] const juce::StringArray& stepFields();
    [[nodiscard]] juce::String globalEnvelopeParameterId(Part part, const char* field);
    [[nodiscard]] juce::String stepParameterId(Part part, const juce::String& field);
    /** The sound's macro 1 to 8 (D375): "macro1" .. "macro8". */
    [[nodiscard]] juce::String macroParameterId(int oneBasedMacro);
    [[nodiscard]] juce::String chaosParameterId(Part part);
    /** The sound's chord (D380): "chord.type", "chord.strum", Custom 1's "chord.n1" .. "chord.n5", Custom 2's "chord.c2.n1" on,
        Custom 3's "chord.c3.n1" on, "chord.learn". */
    [[nodiscard]] juce::String soundChordParameterId(const juce::String& field);
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeSoundChordGroup();

    /** A layer's parameters. withControls false leaves out its Glide: layer A's is in the Controls group, after the
        sound's macros, for DAWs that map a controller's first knobs (D216). */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makePartGroup(Part part, bool withControls = true);
    /** A layer's three "Times" (D382), one per envelope: at the end of the host's list, after every other parameter,
        so none of them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeEnvelopeTimesGroup(Part part);
    /** The layer's global envelope's Times (D388), "pA.genv.times": after the six above. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeGlobalEnvelopeTimesGroup(Part part);
    /** Every slot's on and off switch (WP10, D390): layer A's G1 to G3, P1 to P3, I1 to I6, then layer B's, then F1 to
        F6. The last of the list, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeSlotSwitchesGroup();
    /** Every source slot's Normalize (D446), "pA.g1.norm" .. "pB.g3.norm": one group after the switches. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeNormalizeGroup();
    /** Every matrix row's and effect route's Bypass (WP16), "pA.mod1.bypass", "pA.fx1.bypass": layer A's 24 rows and 8
        routes, then layer B's; one group after the Normalize switches, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeRoutingBypassGroup();
    /** 0.19.0 (D582): each layer's EG Target ("pA.voice.env2Target": Cutoff, Pitch, Cutoff + Pitch since 0.31.0) and Wheel on Global LFO 1
        ("pA.voice.wheelToGlfo1", 0 to 1), layer A's then layer B's; one group after the Bypass group, so nothing before
        them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeEgTargetWheelGroup();
    /** 0.20.0 (D588): each layer's Accent ("pA.voice.accent", 0 to 1), Accent Threshold ("pA.voice.accentThreshold", a
        velocity 1 to 127) and Slide ("pA.voice.slide", 0 to 500 ms), layer A's then layer B's; one group after the EG
        Target and Wheel group, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeAccentSlideGroup();
    /** 0.23.0: each layer's accent per step of the step sequencer ("pA.step.accent1" to "pA.step.accent16", on or off),
        layer A's then layer B's; one group after the Accent and Slide group, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeStepAccentGroup();
    /** Every source slot's Tune and Files (0.26.0), "pA.g1.tune", "pA.g1.files" .. "pB.g3.files": one group at the very end
        of the list, after Own Tempo, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeOwnRecordingsGroup();
    /** Each layer's envelope follower (0.27.0): "pA.follow.input" (This layer, Other layer), ".attack" (ms), ".release" (ms),
        ".gain" (dB), then pB's; one group at the very end of the list, after Tune and Files, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeFollowerGroup();
    /** Every source slot's End (0.28.0), "pA.g1.end" .. "pB.g3.end": one group at the very end of the list, after the
        followers, so nothing before them moves. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeSampleEndGroup();
    /** field: "input", "attack", "release" or "gain". */
    [[nodiscard]] juce::String followerParameterId(Part part, const char* field);
    [[nodiscard]] const juce::StringArray& followerInputNames();

    /** A macro whose host name is the playing sound's name for it, "1 Bite" (D248), or "Macro 1" without one. The
        processor sets the name on the message thread and tells the host (JUCE's parameter-info notice, as D228). */
    class MacroParameter final : public coolsynth::parameters::FloatParameter
    {
    public:
        MacroParameter(const juce::ParameterID& parameterId, const juce::String& fixedName, juce::String layerPrefix);
        /** The sound's name for this macro, or empty for the fixed name. True when the name changed. */
        bool setSoundName(const juce::String& soundName);
        juce::String getName(int maximumStringLength) const override;

        /** 0.10.3 (WP31): the setting this knob is a pin to, its own or its default (5 Glide, 6 Brightness, 7 Space, 8
            Volume), or null for a macro or a free knob. Set on the message thread; read on any. While it has one the knob
            is that setting for a host: its value, its text and its typed value are the setting's, and a write to it waits
            in `pending` until the processor hands it on at the next audio block (or its fallback timer). */
        void setTarget(juce::RangedAudioParameter* target) noexcept { pinTarget.store(target, std::memory_order_release); }
        [[nodiscard]] juce::RangedAudioParameter* target() const noexcept { return pinTarget.load(std::memory_order_acquire); }
        /** A write waiting to be handed on, NaN for none. Any thread. */
        void setPending(float normalised) noexcept { pendingValue.store(normalised, std::memory_order_release); }
        [[nodiscard]] float takePending() noexcept { return pendingValue.exchange(std::numeric_limits<float>::quiet_NaN(), std::memory_order_acq_rel); }
        [[nodiscard]] float pending() const noexcept { return pendingValue.load(std::memory_order_acquire); }
        /** Its own stored value, whatever it is a pin to: the macro's for its routings, 0 to 1. */
        [[nodiscard]] float ownValue() const noexcept { return get(); }

        float getValue() const override;
        juce::String getText(float normalised, int maximumStringLength) const override;
        float getValueForText(const juce::String& text) const override;
        /** A pin or a default: its setting's start, so a host's "reset to default" on the lane puts the setting there
            (0.10.4); a macro or a free knob: its own, 0. The processor tells the host when the target changes. */
        float getDefaultValue() const override;
        /** The knob's own start, whatever it is a pin to: what a load or a reset gives its own value. */
        [[nodiscard]] float ownDefaultValue() const noexcept { return convertTo0to1(ownStart); }
        static constexpr float ownStart = 0.0f;

    private:
        const juce::String prefix; // "1 " .. "8 "
        mutable juce::SpinLock nameLock; // hosts may ask for names from any thread
        juce::String soundName;
        std::atomic<juce::RangedAudioParameter*> pinTarget { nullptr };
        std::atomic<float> pendingValue { std::numeric_limits<float>::quiet_NaN() };
    };
    [[nodiscard]] std::unique_ptr<juce::AudioParameterFloat> makeMacroParameter(int oneBasedMacro);
    /** A parameter's own start, what a load or a reset gives it: a knob's own (MacroParameter::ownDefaultValue, never its
        pin's), the rest their getDefaultValue(). */
    [[nodiscard]] float ownDefaultOf(const juce::RangedAudioParameter& p);
    [[nodiscard]] std::unique_ptr<juce::AudioParameterFloat> makeGlideParameter(Part part);
    /** What belongs to the patch as a whole: the part mode. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makePartsGroup();

    /** True for IDs inside a part ("pA." or "pB."), which MIDI learn accepts. */
    [[nodiscard]] bool isPartParameterId(juce::StringRef parameterId) noexcept;

    /** The user's own sound a generator slot plays (decision D137) is not a parameter but a file name, kept in a
        child of the parameter state named userFilesTag, one property per slot ("pA_g1"); bank files write it as
        a generator's "file" setting, which becomes the entry "pA.g1.file". */
    inline constexpr char userFilesTag[] = "USER_FILES";
    [[nodiscard]] juce::String userFileKey(Part part, int oneBasedGenerator);
    /** "pA.g1.file" to "pA_g1"; empty when the ID is not a generator's file entry. */
    [[nodiscard]] juce::String userFileKeyForEntry(const juce::String& entryId);

    /** The master effect slots F1..F6, each "Effect n": its type and p1 .. p12. */
    [[nodiscard]] std::unique_ptr<juce::AudioProcessorParameterGroup> makeMasterEffectsGroup();
    /** True for IDs of a master effect slot ("f1.type" .. "f6.p12"), which MIDI learn accepts. */
    [[nodiscard]] bool isMasterEffectParameterId(juce::StringRef parameterId) noexcept;

    using MasterEffectPointers = std::array<SlotParameterPointers, masterEffectSlots>;
    [[nodiscard]] MasterEffectPointers bindMasterEffectPointers(juce::AudioProcessorValueTreeState& state);
    [[nodiscard]] MasterEffectPointers bindMasterEffectPointers(const RawValues& state); // 0.30.0: a host's modulated copies
    void readMasterEffects(const MasterEffectPointers& pointers,
                           std::array<coolsynth::synth::v3::InsertSettings, masterEffectSlots>& slots) noexcept;

    struct EnvelopePointers
    {
        std::atomic<float>* delay = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* hold = nullptr;
        std::atomic<float>* decay = nullptr;
        std::atomic<float>* sustain = nullptr;
        std::atomic<float>* release = nullptr;
        std::atomic<float>* attackCurve = nullptr;
        std::atomic<float>* decayCurve = nullptr;
        std::atomic<float>* releaseCurve = nullptr;
        std::atomic<float>* velocity = nullptr;
        std::atomic<float>* keyTime = nullptr;
        std::atomic<float>* loop = nullptr;
        std::atomic<float>* oneShot = nullptr;
        std::atomic<float>* times = nullptr; // D382; the global envelope's since D388
    };

    struct LfoPointers
    {
        std::atomic<float>* shape = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* sync = nullptr;
        std::atomic<float>* division = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* retrigger = nullptr;
        std::atomic<float>* delay = nullptr;
        std::atomic<float>* fade = nullptr;
        std::atomic<float>* oneShot = nullptr;
        // 0.33.0: the Drawn shape
        std::atomic<float>* smooth = nullptr;
        std::atomic<float>* points = nullptr;
        std::array<std::atomic<float>*, coolsynth::synth::v3::LfoDrawnShape::mostPoints> pointX {}, pointLevel {};
        std::array<std::atomic<float>*, coolsynth::synth::v3::LfoDrawnShape::mostPoints - 1> lineBend {}, lineStep {};
    };

    struct MatrixSlotPointers
    {
        std::atomic<float>* source = nullptr;
        std::atomic<float>* destination = nullptr;
        std::atomic<float>* amount = nullptr;
        std::atomic<float>* via = nullptr;
        std::atomic<float>* curve = nullptr;
        std::atomic<float>* bypass = nullptr; // WP16: on, the row reaches the engine with no amount
    };

    struct GlobalModulatorPointers
    {
        EnvelopePointers envelope {}; // velocity and keyTime unused
        std::atomic<float>* envelopeSync = nullptr;
        std::atomic<float>* envelopeTrigger = nullptr;
        std::array<std::atomic<float>*, coolsynth::synth::v3::stepCount> stepValues {};
        std::array<std::atomic<float>*, coolsynth::synth::v3::stepCount> stepSlides {};
        std::array<std::atomic<float>*, coolsynth::synth::v3::stepCount> stepAccents {}; // 0.23.0
        std::atomic<float>* stepDivision = nullptr;
        std::atomic<float>* stepLength = nullptr;
        std::atomic<float>* stepGlide = nullptr;
        std::atomic<float>* stepRetrigger = nullptr;
        std::atomic<float>* chaosRate = nullptr;
        // 0.27.0: the layer's envelope follower
        std::atomic<float>* followInput = nullptr;
        std::atomic<float>* followAttack = nullptr;
        std::atomic<float>* followRelease = nullptr;
        std::atomic<float>* followGain = nullptr;
    };

    struct ChordPointers
    {
        std::atomic<float>* on = nullptr; // 0.31.0: the Chord switch
        std::atomic<float>* type = nullptr;
        std::atomic<float>* strum = nullptr;
        std::array<std::array<std::atomic<float>*, coolsynth::synth::v3::learnedIntervalCount>, coolsynth::synth::v3::chordType::customCount> notes {};
        std::atomic<float>* learn = nullptr;
    };
    /** The sound's chord memory's pointers (D380; the only chord since 0.29.0). */
    [[nodiscard]] ChordPointers bindChordPointers(juce::AudioProcessorValueTreeState& state);
    [[nodiscard]] ChordPointers bindChordPointers(const RawValues& state);
    void readChord(const ChordPointers& pointers, coolsynth::synth::v3::ChordSettings& chord) noexcept;

    struct MixPointers
    {
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* transpose = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* keyLow = nullptr;
        std::atomic<float>* keyHigh = nullptr;
        std::atomic<float>* velLow = nullptr;
        std::atomic<float>* velHigh = nullptr;
        std::atomic<float>* fx = nullptr;
    };

    struct PartParameterPointers
    {
        std::array<SlotParameterPointers, partGeneratorSlots> generators {};
        std::array<SlotParameterPointers, partProcessorSlots> processors {};
        std::array<SlotParameterPointers, partInsertSlots> inserts {};
        std::array<EnvelopePointers, partEnvelopes> envelopes {};
        std::array<LfoPointers, partLocalLfos> lfos {};
        std::array<LfoPointers, partGlobalLfos> globalLfos {};
        std::array<MatrixSlotPointers, coolsynth::synth::v3::matrixSlotCount> matrix {};
        std::array<MatrixSlotPointers, coolsynth::synth::v3::effectRouteCount> effectRoutes {}; // D179
        GlobalModulatorPointers global {};
        std::atomic<float>* wheelToLfo1 = nullptr;
        std::atomic<float>* env2ToP1 = nullptr;
        std::atomic<float>* env2Target = nullptr;   // D582: what env2ToP1 moves, Cutoff, Pitch, Cutoff + Pitch (0.31.0)
        std::atomic<float>* wheelToGlfo1 = nullptr; // D582: how far the wheel opens Global LFO 1 (the panel's Layer LFO 1)
        std::atomic<float>* accent = nullptr;          // D588: Accent, 0 to 1
        std::atomic<float>* accentThreshold = nullptr; // D588: the velocity from which a note is accented, 1 to 127
        std::atomic<float>* slide = nullptr;           // D588: Slide, ms
        std::atomic<float>* velToP1 = nullptr;
        std::atomic<float>* glide = nullptr;
        std::atomic<float>* glideMode = nullptr;
        std::atomic<float>* glideDown = nullptr;
        std::atomic<float>* drift = nullptr;
        std::atomic<float>* mode = nullptr;
        std::atomic<float>* priority = nullptr;
        std::atomic<float>* voices = nullptr;
        std::atomic<float>* unison = nullptr;
        std::atomic<float>* unisonDetune = nullptr;
        std::atomic<float>* unisonSpread = nullptr;
        std::atomic<float>* voiceSpread = nullptr;
        std::atomic<float>* bendRange = nullptr;
        std::atomic<float>* glideLegato = nullptr;
        MixPointers mix {};
    };

    [[nodiscard]] PartParameterPointers bindPartPointers(juce::AudioProcessorValueTreeState& state, Part part);
    [[nodiscard]] PartParameterPointers bindPartPointers(const RawValues& state, Part part);

    /** Fills everything except settings.arp, which lives outside the part, and the macros, which are the sound's; the
        chord is the part's own (the processor gives a part whose Own arp is off the sound's). */
    void readPartSettings(const PartParameterPointers& pointers, coolsynth::synth::v3::PartSettings& settings) noexcept;
    void readPartMix(const PartParameterPointers& pointers, coolsynth::synth::v3::PartMix& mix) noexcept;
    void readPartInserts(const PartParameterPointers& pointers,
                         std::array<coolsynth::synth::v3::InsertSettings, partInsertSlots>& inserts) noexcept;
}
