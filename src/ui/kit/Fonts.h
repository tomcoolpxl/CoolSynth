#pragma once

#include <juce_graphics/juce_graphics.h>

/*
    The interface's typefaces (D375, WP01): the seven files of CoolSynth 303 and 808, byte for byte, in
    resources/fonts, embedded as KitFonts. Archivo for lettering, IBM Plex Mono for numbers; both SIL OFL.
*/
namespace coolsynth::kit
{
    enum class Face { label, labelBold, title, body, stencil, mono, monoBold };

    /** A face at a height in design pixels, JUCE's height (ascent plus descent, as the 303's fontOf), made once
        and kept. */
    [[nodiscard]] juce::Font fontOf(Face face, float heightInDesignPixels);

    /** A face as a style sheet sizes it (its em, `font-size`), with CSS's letter-spacing in ems, for lettering read
        off the approved drawings (WP04). */
    [[nodiscard]] juce::Font cssFont(Face face, float cssPixels, float letterSpacingEm = 0.0f);
}
