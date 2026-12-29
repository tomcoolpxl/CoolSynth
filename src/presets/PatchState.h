#pragma once

#include <memory>

#include <juce_core/juce_core.h>

namespace coolsynth::presets
{
    inline constexpr char patchRootTag[] = "COOLSYNTH_PATCH";
    // 16: the SVF's modes (D233). 17: the sound's 8 macros and its own arp and chord, each layer's Own arp (D375, D380).
    // 18: each envelope's Times (D382). 19: each slot's switch, the sound's kind ("kind", empty when not known) and a
    // user file's levelling gain (with the file in USER_FILES, "pA_g1_gainDb", 0 dB when absent) (WP10, D415). 20: each
    // source slot's Normalize (D446). This version and older ones from 20 on (0.9.0's) load, a setting an older one does
    // not name at its default (K1); older than 20 or newer is refused, with no migration (D375).
    // 21: a routing's bypass (WP16), optional on load. 22: a Sample slot's choice by name beside its fraction (SAMPLES in
    // the parameter state, SampleKeys.h; WP15 bundle 7), optional on load.
    // 23: each layer's EG Target and Wheel on Global LFO 1 (D582), optional on load: at Cutoff and 0 when absent.
    // 24: each layer's Accent, Accent Threshold and Slide (D588), optional on load: off when absent.
    // 25 (0.23.0): each layer's accent per step, optional on load (off when absent); EG int towards pitch on its curve, an
    // older sound's converted on load so it plays as before (EgIntConversion.h); the settings 0.23.0 adds besides.
    // 26 (0.26.0): each source slot's Tune and Files, optional on load: Off and Kit when absent, the sound it had; a user
    // file's note beside its gain in USER_FILES ("pA_g1_note", "pA_g1_noteBy").
    // 27 (0.27.0): each layer's envelope follower, optional on load: at its defaults when absent, read by nothing.
    // 28 (0.28.0): each source slot's End, optional on load: 100 % when absent, the sound it had.
    // 29 (0.29.0): one arp for the sound, its Div in a new order, Offset, the note loop, a switch per layer, Custom 1 to 3;
    // an older sound's plain arp settings carried over on load, Ratchet, Accent, New patterns and a layer's own arp and
    // chord not read.
    // 30 (0.31.0): the arp's Layers for the two layer switches, Chord On beside a Chord with no Off, the EG Target's three
    // choices; an older sound converted on load so it plays as it did.
    // 31 (0.33.0): the arp's step lanes and its card's state, each LFO's drawn shape and Smooth (D661).
    // 32 (0.34.0): one volume per layer (D664): the layer faders `volumeA` and `volumeB` gone, each layer's Layer Volume
    // (`mix.level`) the one; an older sound's fader added into its level on load.
    // 33 (0.35.0): the four-band EQ, an effect slot's P13 to P17; an older sound's three-gain EQ (and a route to it)
    // converted on load to the four bands that play it the same (EqConversion.h).
    inline constexpr int patchFormatVersion = 33;
    inline constexpr int oldestLoadablePatchVersion = 20; // 0.9.0's
    // 1.0: the oldest format whose CoolSynth can read this sound ("readableFrom"). A newer sound this version may read
    // loads what this version knows, a setting it does not name at its default; a later version raises it only when a
    // stored value's meaning changes, never for an addition (docs/architecture.md, "What 1.0 keeps"). A sound without
    // one is readable from its own format alone.
    inline constexpr int patchReadableFrom = 33;
    inline constexpr char patchReadableFromProperty[] = "readableFrom";
    inline constexpr char defaultPatchExtension[] = ".cspatch";

    enum class PatchStateError : uint8_t
    {
        none,
        fileReadFailed,
        fileWriteFailed,
        invalidXmlDocument,
        invalidRootTag,
        unsupportedFormatVersion,
        missingParameterState,
        ambiguousParameterState,
        unexpectedStateType,
        applyFailed,
    };

    struct PatchIoResult
    {
        PatchStateError error = PatchStateError::none;
        juce::String message;

        bool succeeded() const noexcept
        {
            return error == PatchStateError::none;
        }
    };

    struct PatchLoadResult : PatchIoResult
    {
        std::unique_ptr<juce::XmlElement> parameterStateXml;
        bool olderVersion = false; // saved by an older version: settings it does not name take their defaults (K1)
        bool newerVersion = false; // saved by a newer version that this one may read (1.0): loaded as olderVersion, said once
    };

    std::unique_ptr<juce::XmlElement> createWrappedPatchXml(const juce::XmlElement& parameterStateXml,
                                                            juce::StringRef stateType);

    PatchLoadResult parseWrappedPatchXml(const juce::XmlElement& patchXml,
                                         juce::StringRef expectedStateType);

    PatchIoResult writePatchFile(const juce::File& destination,
                                 const juce::XmlElement& patchXml);

    PatchLoadResult readPatchFile(const juce::File& source,
                                  juce::StringRef expectedStateType);
}
