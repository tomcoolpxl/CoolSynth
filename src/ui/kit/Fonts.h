#pragma once

#include <juce_graphics/juce_graphics.h>

/*
    The interface's typefaces (D375, WP01; 0.13.0, D560: the outside designer's look): static files in resources/fonts,
    embedded as KitFonts. Inter for lettering, JetBrains Mono for values and numbers, Archivo ExtraBold for the title;
    all SIL OFL 1.1. The Inter files are instances of the kit's InterVariable at the weights the look uses.
*/
namespace coolsynth::kit
{
    /** label: Inter Medium (500); labelBold: Inter SemiBold (600), buttons, tags and names; title: Archivo ExtraBold;
        body: Inter Regular (400), the hint line and the dialogs' sentences; stencil: Inter SemiBold; mono: JetBrains
        Mono Regular (400); monoBold: JetBrains Mono Medium (500), the pin numbers and badges. measure and measureBold:
        the label and labelBold faces before 0.13.0 (Archivo SemiCondensed SemiBold and Bold), never drawn: the widths
        a part takes from its words are measured in them, so the new lettering moves and resizes nothing (D560, the
        look without the layout). */
    enum class Face { label, labelBold, title, body, stencil, mono, monoBold, measure, measureBold };

    /** A face at a height in design pixels, JUCE's height (ascent plus descent, as the 303's fontOf), made once
        and kept. */
    [[nodiscard]] juce::Font fontOf(Face face, float heightInDesignPixels);

    /** A face as a style sheet sizes it (its em, `font-size`), with CSS's letter-spacing in ems, for lettering read
        off the approved drawings (WP04). */
    [[nodiscard]] juce::Font cssFont(Face face, float cssPixels, float letterSpacingEm = 0.0f);
}
