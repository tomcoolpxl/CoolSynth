#pragma once

#include <juce_core/juce_core.h>

class SynthAudioProcessor;

namespace coolsynth::ui { class InterfaceModel; }

/*
    The on-screen keys and their two wheels, the same in every editor: which keys show, a wheel's words, the Pitch
    wheel's MIDI bend.
*/
namespace coolsynth::ui::keysRules
{
    /** The first key shown at no octave shift and how many keys after it show: C0 to A6 (0.31.0, the designer's point
        10; C1 to A7 before), his 48 white keys (D619). */
    inline constexpr int firstKey = 12, shownSpan = 81;
    /** The last first key: the keys move by whole octaves, so the first key stays a C (C-1 to C2). */
    inline constexpr int lastStart = (127 - shownSpan) / 12 * 12;

    /** The first key shown (a C): C0 moved by the octave shift, or with a MiniLab as far as its keys need; the keys show
        it and shownSpan keys after it. */
    [[nodiscard]] int firstShown(const InterfaceModel&);
    /** A wheel's words on the hint line (D406, D414), no mouse words: "Pitch bend: +1.5 st" by the bend range of the
        layer in view, "0" at rest; "Mod wheel: 40 %". shown: Pitch -1 to 1, Mod 0 to 1. */
    [[nodiscard]] juce::String wheelWords(bool pitch, float shown, float bendRange);
    /** The Pitch wheel's MIDI bend, 0 to 16383, for its place -1 to 1. */
    [[nodiscard]] int bendOf(float shown) noexcept;
    /** The bend range in semitones of the layer in view (D414): the tab's, or the layer tab last in view; the Pitch
        wheel words its bend by it. */
    [[nodiscard]] float bendRangeInView(SynthAudioProcessor&);
}
