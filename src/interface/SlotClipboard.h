#pragma once

#include <optional>
#include <vector>

#include <juce_core/juce_core.h>

class SynthAudioProcessor;

/*
    Copy, Paste, Swap, Reset and Clear of a slot, a modulator or a layer (WP11 bundle 2, D235, D448): what the slot
    menu, the modulator row's menu, the tab menu and Ctrl+C and Ctrl+V do, with no window. Each change is one step of
    the processor's undo history (performUndoableEdit).

    A copy is text on the system clipboard, so it pastes into another CoolSynth in another host: the saved sound's own
    words, an element with a PARAM per setting (its id inside the slot and its value as the saved sound keeps it), the
    slot's type by name, a source's own file, and with "Copy with modulation" a ROUTE per matrix row or effect route
    that ends in the slot. Only this version's copies paste, as only this version's sounds load (D375).

    Message thread.
*/
namespace coolsynth::ui::clip
{
    /** A slot or a modulator of a layer, or a master effect. */
    struct Spot
    {
        enum class Kind { source, filter, insert, master, envelope, globalEnvelope, lfo, globalLfo, step };
        Kind kind = Kind::source;
        int layer = 0; // 0 A, 1 B; a master effect's is ignored
        int index = 1; // G1 to G3, P1 to P3, I1 to I6, F1 to F6, Env 1 to 3, LFO 1 and 2, Global LFO 1 and 2; else 1

        /** Its parameters' common start: "pA.g1", "f2", "pA.env1", "pA.genv", "pA.lfo2", "pA.glfo1", "pA.step". */
        [[nodiscard]] juce::String prefix() const;
        /** As the cards and the chips name it: "G1", "F2", "Env 1", "Global Env", "LFO 2", "Global LFO 1", "Step Seq". */
        [[nodiscard]] juce::String code() const;
        /** With its owner: "A · P2", "Master · F2", "B · LFO 1". */
        [[nodiscard]] juce::String label() const;
        /** What pastes into it: "source", "filter or shaper", "effect", "envelope", "global envelope", "LFO", "step sequencer". */
        [[nodiscard]] juce::String family() const;
        /** A slot of the rack (it has a type), not a modulator. */
        [[nodiscard]] bool slot() const noexcept { return kind == Kind::source || kind == Kind::filter || kind == Kind::insert || kind == Kind::master; }
        [[nodiscard]] bool operator==(const Spot&) const = default;

        /** A card's slot from its code ("G1", "P2", "I3", "F2") on a layer; none for the Amp and Notes cards. */
        [[nodiscard]] static std::optional<Spot> ofCard(const juce::String& code, int layer);
        /** A source strip's key ("env1", "genv", "lfo2", "glfo1", "step") on a layer; none for a source with no settings
            of its own to copy (the hands, chaos). */
        [[nodiscard]] static std::optional<Spot> ofSource(const juce::String& key, int layer);
    };

    /** The clipboard: the system's; for tests, a text kept in this program, so a test never touches the computer's. */
    void setText(const juce::String&);
    [[nodiscard]] juce::String text();
    void keepInProgramForTesting();

    /** The spot as clipboard text; with modulation, each matrix row or effect route that ends in it (a slot only). */
    [[nodiscard]] juce::String copy(SynthAudioProcessor&, const Spot&, bool withModulation);
    /** A whole layer as clipboard text: every setting of the layer, its own files and the name its tab shows. */
    [[nodiscard]] juce::String copyLayer(SynthAudioProcessor&, int layer);
    /** What a clipboard text holds, as Spot::family() names it, or "layer"; empty when it is no copy of this version's. */
    [[nodiscard]] juce::String familyOf(const juce::String& text);
    /** Whether the text pastes into the spot: the same family, and a slot's type is one the spot takes. */
    [[nodiscard]] bool fits(SynthAudioProcessor&, const juce::String& text, const Spot&);
    /** Pastes it, one undo step; `said` the notice's words, as "Pasted A · P2 Ladder into B · P1" or why not. Modulations
        go into the layer's free rows; any left over for want of a row are counted in `said`. */
    bool paste(SynthAudioProcessor&, const juce::String& text, const Spot&, juce::String& said);
    bool pasteLayer(SynthAudioProcessor&, const juce::String& text, int layer, juce::String& said);

    /** The slots a slot may swap with (D448): the same kind in both layers, sources with sources, filters and shapers
        with theirs, effects with effects (a layer's and the master's), itself left out; none for a modulator. */
    [[nodiscard]] std::vector<Spot> swapPartners(const Spot&);
    /** Swaps two slots' types, settings and files, one undo step; the modulations follow their slot (a row moving to
        the other layer takes a free row there; `said` counts any left out). False, with `said`, when a type does not fit. */
    bool swap(SynthAudioProcessor&, const Spot&, const Spot&, juce::String& said);
    /** Its type's defaults, the type kept; a source's own file let go. One undo step. */
    void reset(SynthAudioProcessor&, const Spot&);
    /** The slot empty (type Off) at its defaults. One undo step. Its modulations stay, as the Matrix's rows of a
        slot turned Off do. */
    void clear(SynthAudioProcessor&, const Spot&);
}
