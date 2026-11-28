#pragma once

#include <juce_graphics/juce_graphics.h>

/*
    The interface's typefaces (D375, WP01): the seven files of CoolSynth 303 and 808, byte for byte, in
    resources/fonts, embedded as KitFonts. Archivo for lettering, IBM Plex Mono for numbers; both SIL OFL.
*/
namespace coolsynth::kit
{
    enum class Face { label, labelBold, title, body, bodyMedium, mono, monoBold };

    /** A face at a height in design pixels, JUCE's height (ascent plus descent, as the 303's fontOf), made once
        and kept. */
    [[nodiscard]] juce::Font fontOf(Face face, float heightInDesignPixels);
}
