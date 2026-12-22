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
        int index = 1; // G1 to G3, P1 to P3, I1 to I6, F1 to F6, Env 1 to 3, LFO 1 and 2, Layer LFO 1 and 2 (the global LFOs); else 1

        /** Its parameters' common start: "pA.g1", "f2", "pA.env1", "pA.genv", "pA.lfo2", "pA.glfo1", "pA.step". */
        [[nodiscard]] juce::String prefix() const;
        /** As the cards and the chips name it: "G1", "F2", "Amp Env", "Layer Env", "Voice LFO 2", "Layer LFO 1", "Step Seq". */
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
        /** A slot from its parameters' start ("pA.g1", "pB.p2", "pA.i3", "f2"); none for anything else. */
        [[nodiscard]] static std::optional<Spot> ofPrefix(const juce::String& prefix);
    };

    /** The routings that end in a slot (matrix rows, or effect routes in both layers for a master effect) taken away,
        inside performUndoableEdit; how many (WP15 E3: a row's destination is a number, so a new type would take it on
        its own setting of that number). */
    int removeRoutingsEndingIn(SynthAudioProcessor&, const Spot&);
    /** A layer's P1 that is no filter now: the engine's fixed connections to it set to 0 (WP15 E3), and the words of
        what went, or nothing. Nothing since 0.34.0 (D664): Env Amount and Velocity to Cutoff pass a slot without a
        cutoff by. */
    juce::String letFixedConnectionsGo(SynthAudioProcessor&, const Spot&);
    /** "1 modulation removed", "3 modulations removed", or nothing. */
    [[nodiscard]] juce::String removedWords(int count);
    /** Whether a routing's source means the same thing in another layer (WP15 E5): the playing sources and the macros
        a layer follows do; a layer's own envelopes, LFOs, global LFOs, global envelope, step sequencer and chaos, and
        a macro the target layer holds at its own value (D390), do not. Always within one layer. */
    [[nodiscard]] bool sourceTravels(SynthAudioProcessor&, int source, int fromLayer, int toLayer);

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
    /** Why the text does not paste into the spot, in a few words for the card menu's idle Paste (0.33.0): "nothing
        copied", "an effect copied", "takes no Ladder"; empty when it fits. */
    [[nodiscard]] juce::String pasteRefusal(SynthAudioProcessor&, const juce::String& text, const Spot&);
    /** Pastes it, one undo step; `said` the notice's words, as "Pasted A · P2 Ladder into B · P1" or why not. Modulations
        go into the layer's free rows; any left over for want of a row, or whose source means another thing in this
        layer, are counted in `said`. A slot of another type than the one pasted loses the routings that ended in it,
        counted too (WP15 E3). A pasted layer holds no macros: its rows follow the knobs (WP15 E6). */
    bool paste(SynthAudioProcessor&, const juce::String& text, const Spot&, juce::String& said);
    bool pasteLayer(SynthAudioProcessor&, const juce::String& text, int layer, juce::String& said);

    /** The same place on the other layer: A · P2 for B · P2. */
    [[nodiscard]] Spot acrossOf(const Spot&);
    /** Copy to B and Copy to A (0.16.0, the designer's tab row): a layer's card into the same place on the other layer,
        not through the clipboard; its settings, type, on or off and file, as Copy has them (no routes, no pins). What
        held that place is replaced as Paste replaces it: another type's routings go, counted in `said`
        ("Copied A · Ladder into B · Filter 1"). One undo step. False, with `said`, for a master effect or a modulator. */
    bool copyAcross(SynthAudioProcessor&, const Spot& from, juce::String& said);

    /** Duplicate's place (0.33.0, the card menu as Bitwig's): the first empty slot of the same kind on the same layer (a
        master effect's among the master's) after it, else before it; none when every one is taken, or for a modulator
        (the modulator row picks its own). */
    [[nodiscard]] std::optional<Spot> duplicateSlot(SynthAudioProcessor&, const Spot&);
    /** The spot's copy pasted into `to` as Paste does it, the clipboard left as it is; one undo step; `said`
        "Duplicated A · Ladder into A · Filter 2" or why not. */
    bool duplicate(SynthAudioProcessor&, const Spot& from, const Spot& to, juce::String& said);

    /** The slots a slot may swap with (D448): the same kind in both layers, sources with sources, filters and shapers
        with theirs, effects with effects (a layer's and the master's), itself left out; none for a modulator. */
    [[nodiscard]] std::vector<Spot> swapPartners(const Spot&);
    /** Swaps two slots' types, settings and files, one undo step; the modulations follow their slot (a row moving to
        the other layer takes a free row there, and only with a source that means the same there; a master effect's
        rows stay in their layer; `said` counts any left out). A source's Combine and Amount, the link to the slot
        before it, stay with the place (WP15 E5). False, with `said`, when a type does not fit. */
    bool swap(SynthAudioProcessor&, const Spot&, const Spot&, juce::String& said);
    /** 0.35.0 (the drawing loose-ends-2026-12-23, part 1): a slot moved to place `toIndex` among the slots of its own
        kind and owner (a layer's sources, filters or effects, the master's effects); the slots between move one place
        along. Types, settings, files, pinned knobs and modulations go with their slot; a source takes its Combine and
        Amount with it, and the source now first gets Combine Off (no slot before it). One undo step. False, with `said`,
        when nothing moves. */
    bool move(SynthAudioProcessor&, const Spot& from, int toIndex, juce::String& said);
    /** Its type's defaults, the type kept; a source's own file let go. One undo step. */
    void reset(SynthAudioProcessor&, const Spot&);
    /** The slot empty (type Off) at its defaults, the routings that end in it taken away with it (WP15 E3: no next
        type wakes them on its own settings). One undo step. Returns what it did beside that for its notice ("1
        modulation removed"), or nothing. */
    juce::String clear(SynthAudioProcessor&, const Spot&);
}
