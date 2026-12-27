#pragma once

#include <juce_core/juce_core.h>

#include "parameters/v3/PartParameters.h"

/*
    The words of the notices every editor shows on its hint line, and how long they stand.
*/
namespace coolsynth::ui
{
    /** A notice for a step that takes something away (after 0.11.0: a cleared slot, a removed modulation, an unpin): its
        words, then " · Undo brings it back". The hint line knows such a notice by these closing words, so the closing can
        give way to an Undo button in the notice without its callers changing. */
    namespace undoNotice
    {
        /** How long a notice that offers Undo stands, its button with it (after 0.11.0, q13 A: about 8 s). */
        inline constexpr int milliseconds = 8000;
        inline juce::String closing() { return juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Undo brings it back"; }
        inline juce::String of(const juce::String& words) { return words + closing(); }
        inline bool offers(const juce::String& notice) { return notice.endsWith(closing()); }
        /** The notice without its closing: the words an Undo button would stand beside. */
        inline juce::String wordsOf(const juce::String& notice) { return offers(notice) ? notice.dropLastCharacters(closing().length()) : notice; }
    }

    /** A modulation's amount in a notice or a menu row: signed, "+25 %" (WP11; the Matrix's own words have no plus). */
    [[nodiscard]] inline juce::String amountWords(float amount)
    {
        return (amount > 0.0f ? "+" : "") + coolsynth::parameters::v3::routingAmountText(amount);
    }
}

// The panel's own name for it while the panel is still built (it goes with the panel, remove-panel stage 6).
namespace coolsynth::panel { namespace undoNotice = coolsynth::ui::undoNotice; }
