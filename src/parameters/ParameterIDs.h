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
    inline constexpr char arpOffset[] = "arpOffset";             // -8 to +8 steps, both loops
    inline constexpr char arpRhythm[] = "arpRhythm";             // Euclid: Straight (off) or Euclidean (on)
    inline constexpr char arpEuclideanSteps[] = "arpEuclideanSteps";   // the trigger loop's Length
    inline constexpr char arpEuclideanPulses[] = "arpEuclideanPulses"; // the trigger loop's Triggers
    inline constexpr char arpNoteSteps[] = "arpNoteSteps";             // the note loop's Length
    inline constexpr char arpNotePulses[] = "arpNotePulses";           // the note loop's Triggers
    inline constexpr char arpLatch[] = "arpLatch";                     // Hold
    // Whether the arp plays layer A, layer B (0.29.0): on, the layer's keys go through the arp; off, it plays them as
    // they are.
    inline constexpr char arpLayerA[] = "pA.arpLayer";
    inline constexpr char arpLayerB[] = "pB.arpLayer";
    [[nodiscard]] inline const char* arpLayerOf(int layer) noexcept { return layer == 1 ? arpLayerB : arpLayerA; }
    // The tempo while no host plays, one for the sound: the arp and the synced effects follow it.
    inline constexpr char arpInternalTempoBpm[] = "arpInternalTempoBpm";

    // The sound's arp settings in the host's order, the panel's.
    inline constexpr auto arpIds = std::to_array<const char*>({ arpEnabled, arpLatch, arpRateDivision, arpPattern, arpOctaveRange,
                                                                arpGate, arpSwing, arpChance, arpOffset, arpRhythm, arpEuclideanSteps,
                                                                arpEuclideanPulses, arpNoteSteps, arpNotePulses });

    // The sound's 8 macros (D375, D380), the first eight parameters a host sees (D216).
    inline constexpr std::array<const char*, 8> macroIds { "macro1", "macro2", "macro3", "macro4",
                                                           "macro5", "macro6", "macro7", "macro8" };
    // The sound's chord (D380), one for the sound since 0.29.0: Custom 1's notes are "chord.n1" to "chord.n5" (the
    // Learned chord's before), Custom 2's "chord.c2.n1" on, Custom 3's "chord.c3.n1" on.
    inline constexpr auto soundChordIds = std::to_array<const char*>({
        "chord.type", "chord.strum", "chord.n1", "chord.n2", "chord.n3", "chord.n4", "chord.n5",
        "chord.c2.n1", "chord.c2.n2", "chord.c2.n3", "chord.c2.n4", "chord.c2.n5",
        "chord.c3.n1", "chord.c3.n2", "chord.c3.n3", "chord.c3.n4", "chord.c3.n5", "chord.learn" });
    inline constexpr char masterGainDb[] = "masterGainDb";
    inline constexpr char brightness[] = "brightness"; // knob 7: every filter of the sound, -1..1 (D176)
    inline constexpr char space[] = "space";           // knob 8: every reverb, delay and room, -1..1 (D176)
    // The four faders (D184): volumes over the sound as designed, 0..1, 1 at the top (as designed). Kept when the
    // sound changes: a preset never sets them.
    inline constexpr char volumeA[] = "volumeA";
    inline constexpr char volumeB[] = "volumeB";
    inline constexpr char volumeFx[] = "volumeFx";
    inline constexpr char volumeMaster[] = "volumeMaster";
    // Above the Master fader's top, 0 to +12 dB (D225): louder than the sound as designed, only when asked for.
    inline constexpr char masterBoost[] = "masterBoost";
    // The standalone app saves its state when one of these moves (D187): the four faders, and the Boost (0.12.2)
    inline constexpr std::array<const char*, 5> savedOnMove { volumeA, volumeB, volumeFx, volumeMaster, masterBoost };

}

namespace coolsynth::parameters
{
    inline constexpr auto allParameterIds = std::to_array<const char*>({
        "macro1", "macro2", "macro3", "macro4", "macro5", "macro6", "macro7", "macro8", // ids::macroIds
        // the sound's arp (ids::arpIds), the layers' switches, and its chord (ids::soundChordIds)
        "arpEnabled", "arpLatch", "arpRateDivision", "arpPattern", "arpOctaveRange", "arpGate", "arpSwing", "arpChance",
        "arpOffset", "arpRhythm", "arpEuclideanSteps", "arpEuclideanPulses", "arpNoteSteps", "arpNotePulses",
        ids::arpLayerA,
        ids::arpLayerB,
        "chord.type", "chord.strum", "chord.n1", "chord.n2", "chord.n3", "chord.n4", "chord.n5",
        "chord.c2.n1", "chord.c2.n2", "chord.c2.n3", "chord.c2.n4", "chord.c2.n5",
        "chord.c3.n1", "chord.c3.n2", "chord.c3.n3", "chord.c3.n4", "chord.c3.n5", "chord.learn",
        ids::arpInternalTempoBpm,
        ids::masterGainDb,
        ids::brightness,
        ids::space,
        ids::volumeA,
        ids::volumeB,
        ids::volumeFx,
        ids::volumeMaster,
        ids::masterBoost,
    });

    /** The fixed parameters MIDI learn accepts; part parameters are accepted by their slot-path prefix. */
    inline constexpr auto learnableParameterIds = allParameterIds;
}
