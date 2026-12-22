#pragma once

#include <array>
#include <string_view>
#include <utility>

#include "synth/ArpChoices.h" // the arpeggiator's choices live with the engine (D265)

/*
    IDs of the parameters outside a V3 part's slot paths: the sound's 8 macros, the sound's arpeggiator and chord with
    the layers' switches for the arp (0.29.0), the tempo and the output. A part's own
    parameters (generator and processor slots, envelopes, voice and play settings) and the master
    effect slots F1..F6 ("f1.type", "f1.p1") are built from slot paths in parameters/v3 and are not
    listed here.
*/
namespace coolsynth::parameters::ids
{
    inline constexpr int parameterVersionHint = 2;
    inline constexpr int parameterVersionHintV3 = 3;
    inline constexpr int parameterVersionHintV4 = 4;
    inline constexpr int parameterVersionHintV5 = 5;
    inline constexpr int parameterVersionHintV6 = 6;
    inline constexpr int parameterVersionHintV7 = 7;

    // The arpeggiator, one for the sound (CoolSynth 0.29.0, the designer's note item 12; before, D194 and D380 gave each
    // layer an own arp too), with a switch per layer for whether it plays that layer. Host names follow the panel's
    // words: Div, Hold, Euclid, Offset, the trigger loop's Length and Triggers, the note loop's.
    inline constexpr char arpEnabled[] = "arpEnabled";
    inline constexpr char arpRateDivision[] = "arpRateDivision"; // Div
    inline constexpr char arpPattern[] = "arpPattern";
    inline constexpr char arpOctaveRange[] = "arpOctaveRange";   // Oct
    inline constexpr char arpGate[] = "arpGate";
    inline constexpr char arpSwing[] = "arpSwing";
    inline constexpr char arpChance[] = "arpChance";
    inline constexpr char arpOffset[] = "arpOffset";             // -8 to +8 steps, both loops; "Arp Rotate" since 0.34.0
    inline constexpr char arpRhythm[] = "arpRhythm";             // Euclid: Straight (off) or Euclidean (on)
    inline constexpr char arpEuclideanSteps[] = "arpEuclideanSteps";   // the trigger loop's Length
    inline constexpr char arpEuclideanPulses[] = "arpEuclideanPulses"; // the trigger loop's Triggers
    inline constexpr char arpNoteSteps[] = "arpNoteSteps";             // the note loop's Length
    inline constexpr char arpNotePulses[] = "arpNotePulses";           // the note loop's Triggers
    inline constexpr char arpLatch[] = "arpLatch";                     // Hold
    // The step lanes (0.33.0, D658): Steps, the pattern's length (1 to 16), and each step's on or off, velocity and
    // length, 1 to 16. A sound saved before has none: all on, at full velocity and length, as it played.
    inline constexpr char arpSteps[] = "arpSteps";
    inline constexpr int arpStepCount = 16;
    inline constexpr std::array<const char*, arpStepCount> arpStepOnIds {
        "arpStepOn1", "arpStepOn2", "arpStepOn3", "arpStepOn4", "arpStepOn5", "arpStepOn6", "arpStepOn7", "arpStepOn8",
        "arpStepOn9", "arpStepOn10", "arpStepOn11", "arpStepOn12", "arpStepOn13", "arpStepOn14", "arpStepOn15", "arpStepOn16",
    };
    inline constexpr std::array<const char*, arpStepCount> arpStepVelocityIds {
        "arpStepVelocity1", "arpStepVelocity2", "arpStepVelocity3", "arpStepVelocity4", "arpStepVelocity5", "arpStepVelocity6", "arpStepVelocity7", "arpStepVelocity8",
        "arpStepVelocity9", "arpStepVelocity10", "arpStepVelocity11", "arpStepVelocity12", "arpStepVelocity13", "arpStepVelocity14", "arpStepVelocity15", "arpStepVelocity16",
    };
    inline constexpr std::array<const char*, arpStepCount> arpStepLengthIds {
        "arpStepLength1", "arpStepLength2", "arpStepLength3", "arpStepLength4", "arpStepLength5", "arpStepLength6", "arpStepLength7", "arpStepLength8",
        "arpStepLength9", "arpStepLength10", "arpStepLength11", "arpStepLength12", "arpStepLength13", "arpStepLength14", "arpStepLength15", "arpStepLength16",
    };
    // Which layers the arp plays (0.31.0, D640; 0.29.0's two per-layer switches before): A, B or A+B. A layer it plays
    // has its keys go through the arp; the other plays them as they are.
    inline constexpr char arpLayers[] = "arpLayers";
    namespace arpLayerChoice
    {
        inline constexpr int a = 0;
        inline constexpr int b = 1;
        inline constexpr int both = 2;
        inline constexpr int count = 3;
    }
    /** Whether the choice `choice` (arpLayerChoice) has the arp play `layer` (0 A, 1 B). */
    [[nodiscard]] inline constexpr bool arpPlaysLayer(int choice, int layer) noexcept
    {
        return choice == arpLayerChoice::both || choice == (layer == 1 ? arpLayerChoice::b : arpLayerChoice::a);
    }
    // 0.29.0's per-layer switches, read only to convert a state or sound saved before 0.31.0
    inline constexpr char arpLayerABefore0310[] = "pA.arpLayer";
    inline constexpr char arpLayerBBefore0310[] = "pB.arpLayer";
    // The tempo while no host plays, one for the sound: the arp and the synced effects follow it.
    inline constexpr char arpInternalTempoBpm[] = "arpInternalTempoBpm";

    // The sound's arp settings in the host's order, the panel's.
    inline constexpr auto arpIds = std::to_array<const char*>({ arpEnabled, arpLayers, arpLatch, arpRateDivision, arpPattern, arpOctaveRange,
                                                                arpGate, arpSwing, arpChance, arpOffset, arpRhythm, arpEuclideanSteps,
                                                                arpEuclideanPulses, arpNoteSteps, arpNotePulses });

    // The sound's 8 macros (D375, D380), the first eight parameters a host sees (D216).
    inline constexpr std::array<const char*, 8> macroIds { "macro1", "macro2", "macro3", "macro4",
                                                           "macro5", "macro6", "macro7", "macro8" };
    // The sound's chord (D380), one for the sound since 0.29.0: Custom 1's notes are "chord.n1" to "chord.n5" (the
    // Learned chord's before), Custom 2's "chord.c2.n1" on, Custom 3's "chord.c3.n1" on.
    inline constexpr auto soundChordIds = std::to_array<const char*>({
        "chord.on", "chord.type", "chord.strum", "chord.n1", "chord.n2", "chord.n3", "chord.n4", "chord.n5",
        "chord.c2.n1", "chord.c2.n2", "chord.c2.n3", "chord.c2.n4", "chord.c2.n5",
        "chord.c3.n1", "chord.c3.n2", "chord.c3.n3", "chord.c3.n4", "chord.c3.n5", "chord.learn" });
    inline constexpr char masterGainDb[] = "masterGainDb";
    inline constexpr char brightness[] = "brightness"; // knob 7: every filter of the sound, -1..1 (D176)
    inline constexpr char space[] = "space";           // knob 8: every reverb, delay and room, -1..1 (D176)
    // The FX and Master faders (D184): volumes over the sound as designed, 0..1, 1 at the top (as designed). Kept when
    // the sound changes: a preset never sets them. The layers' faders move each layer's Layer Volume, `pA.mix.level` and
    // `pB.mix.level`, the sound's own (0.34.0, D664; the faders `volumeA` and `volumeB` before, read only to convert an
    // older state).
    inline constexpr char volumeABefore0340[] = "volumeA";
    inline constexpr char volumeBBefore0340[] = "volumeB";
    inline constexpr char layerVolumeA[] = "pA.mix.level";
    inline constexpr char layerVolumeB[] = "pB.mix.level";
    inline constexpr char volumeFx[] = "volumeFx";
    inline constexpr char volumeMaster[] = "volumeMaster";
    // Above the Master fader's top, 0 to +12 dB (D225): louder than the sound as designed, only when asked for.
    inline constexpr char masterBoost[] = "masterBoost";
    // The standalone app saves its state when one of these moves (D187): the FX and Master faders, and the Boost (0.12.2)
    inline constexpr std::array<const char*, 3> savedOnMove { volumeFx, volumeMaster, masterBoost };

}

namespace coolsynth::parameters
{
    inline constexpr auto allParameterIds = std::to_array<const char*>({
        "macro1", "macro2", "macro3", "macro4", "macro5", "macro6", "macro7", "macro8", // ids::macroIds
        // the sound's arp (ids::arpIds) and its chord (ids::soundChordIds)
        "arpEnabled", "arpLayers", "arpLatch", "arpRateDivision", "arpPattern", "arpOctaveRange", "arpGate", "arpSwing", "arpChance",
        "arpOffset", "arpRhythm", "arpEuclideanSteps", "arpEuclideanPulses", "arpNoteSteps", "arpNotePulses",
        // 0.33.0: the step lanes (ids::arpSteps, arpStepOnIds, arpStepVelocityIds, arpStepLengthIds)
        "arpSteps",
        "arpStepOn1", "arpStepOn2", "arpStepOn3", "arpStepOn4", "arpStepOn5", "arpStepOn6", "arpStepOn7", "arpStepOn8",
        "arpStepOn9", "arpStepOn10", "arpStepOn11", "arpStepOn12", "arpStepOn13", "arpStepOn14", "arpStepOn15", "arpStepOn16",
        "arpStepVelocity1", "arpStepVelocity2", "arpStepVelocity3", "arpStepVelocity4", "arpStepVelocity5", "arpStepVelocity6", "arpStepVelocity7", "arpStepVelocity8",
        "arpStepVelocity9", "arpStepVelocity10", "arpStepVelocity11", "arpStepVelocity12", "arpStepVelocity13", "arpStepVelocity14", "arpStepVelocity15", "arpStepVelocity16",
        "arpStepLength1", "arpStepLength2", "arpStepLength3", "arpStepLength4", "arpStepLength5", "arpStepLength6", "arpStepLength7", "arpStepLength8",
        "arpStepLength9", "arpStepLength10", "arpStepLength11", "arpStepLength12", "arpStepLength13", "arpStepLength14", "arpStepLength15", "arpStepLength16",
        "chord.on", "chord.type", "chord.strum", "chord.n1", "chord.n2", "chord.n3", "chord.n4", "chord.n5",
        "chord.c2.n1", "chord.c2.n2", "chord.c2.n3", "chord.c2.n4", "chord.c2.n5",
        "chord.c3.n1", "chord.c3.n2", "chord.c3.n3", "chord.c3.n4", "chord.c3.n5", "chord.learn",
        ids::arpInternalTempoBpm,
        ids::masterGainDb,
        ids::brightness,
        ids::space,
        ids::volumeFx,
        ids::volumeMaster,
        ids::masterBoost,
    });

    /** The fixed parameters MIDI learn accepts; part parameters are accepted by their slot-path prefix. */
    inline constexpr auto learnableParameterIds = allParameterIds;
}
