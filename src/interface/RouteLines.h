#pragma once

#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ModRoutings.h"
#include "interface/MenuSpec.h"

namespace coolsynth::ui { class InterfaceModel; }

/*
    The routes as the Matrix lists them, shared by every view of them: the panel's Matrix (Matrix.cpp) and the web
    trial's link (the topic routes, LinkBridge.cpp). The lines and their groups, the target's words, the one order the
    sources are offered in (the knob menu's Modulate with, the Matrix's Source and Scaled by), a source's colour, and a
    route's Source, Scaled by and Curve menus and their doing. Message thread.
*/
namespace coolsynth::ui::routes
{
    /** One routing as the Matrix shows it. */
    struct Line
    {
        coolsynth::ui::RoutingRow row;
        int group = 0;          // 0 layer A, 1 layer B, 2 and 3 layer A's and B's effects (their insert routes),
                                // 4 the master effects (the routes to a master effect; 0.12.2)
        juce::String source;    // "Warmth", "LFO 1"
        juce::String via;       // what scales it, or empty
        juce::String curve;     // "Linear"
        juce::String owner;     // "A", "B" or "M": the grid's letter over its target
        juce::String key;       // its parameters' prefix, "pA.mod3", "pB.fx2"; a fixed one "pA.fixed1" (keyOf)
        bool fixed = false;     // a connection the engine always makes
        [[nodiscard]] juce::String target() const; // "Ladder · Cutoff", "Pitch"
        [[nodiscard]] bool sameStill(const Line&) const;
    };

    /** The groups, in their order: "Layer A", "Layer B", "Layer A effects", "Layer B effects", "Master effects". */
    inline constexpr int groupTotal = 5;
    [[nodiscard]] juce::String groupName(int group);
    /** A group of effect routes (a layer's effects or the master effects), not of matrix rows. */
    [[nodiscard]] constexpr bool effectGroup(int group) noexcept { return group >= 2; }
    /** The layer a group's routes are in, 0 or 1; -1 for the master effects'. */
    [[nodiscard]] constexpr int groupLayer(int group) noexcept { return group == groupTotal - 1 ? -1 : group % 2; }
    /** Whether a group's layer is there: a layer's groups while it has a sound (InterfaceModel::layerEmpty, the one or
        two layers the strip shows), the master effects' always. */
    [[nodiscard]] bool layerThere(const coolsynth::ui::InterfaceModel&, int group);
    /** 0.22.0: a group's head shows: a layer's only while that layer is there (layerThere), an effects group only with a
        route in it. */
    [[nodiscard]] constexpr bool groupShown(int group, int routes, bool layerIsThere) noexcept
    {
        return layerIsThere && (! effectGroup(group) || routes > 0);
    }
    /** The list's head line, a word over each column of a row: its source, amount, target, what scales it, its curve
        (0.25.0, D604: his "Modulator" and "Moves"; Scaled by kept, D591). The panel's list letters the first four. */
    inline constexpr const char* columnWords[] { "Modulator", "Amount", "Moves", "Scaled by", "Curve" };
    /** How many routes a group holds at most: a layer's matrix rows (24); 0 for an effects group, which counts its
        routes alone. */
    [[nodiscard]] int groupRoom(int group);
    /** A group's head: "Layer A · 5 of 24", an effects group's "Master effects · 2". */
    [[nodiscard]] juce::String headWords(int group, int routes);
    /** A layer's fold of the connections the engine always makes (D378): "6 fixed". */
    [[nodiscard]] juce::String fixedWords(int count);
    /** The list with no routing at all. */
    [[nodiscard]] juce::String emptyWords();
    /** D404: why a routing moves nothing now, "idle: slot empty" (its target's slot is Off), else empty. */
    [[nodiscard]] juce::String idleWords(const coolsynth::ui::RoutingRow&);

    /** Every routing of the sound as lines: ModRoutings::rows() under their groups, in the groups' order. */
    [[nodiscard]] std::vector<Line> linesOf(coolsynth::ui::ModRoutings&);
    /** A row's parameters' prefix ("pA.mod3", "pA.fx2"); empty for a connection the engine always makes. */
    [[nodiscard]] juce::String keyOf(coolsynth::ui::RoutingRow::Kind, int layer, int index);
    [[nodiscard]] juce::String keyOf(const coolsynth::ui::RoutingRow&);
    /** The setting that holds a row's amount ("pA.mod3.amount"); empty for a connection the engine always makes. */
    [[nodiscard]] juce::String amountId(const coolsynth::ui::RoutingRow&);

    /** A slot's code as a target's tag: "G2", "P1", "I3", "F2" (not "AMP", "ENV", "LFO"). */
    [[nodiscard]] bool slotTag(const juce::String& tag);
    /** The tag's words (0.11.0, WP34 bundle 3): a slot by its name as the rule gives it, "VA 2", "Reverb 2"; any other
        tag as it is ("AMP", "ENV", "LFO"). */
    [[nodiscard]] juce::String tagWords(const juce::AudioProcessorValueTreeState&, const Line&);
    /** A slot's setting in the panel's words (0.11.0 repair, MainKnobs::panelName): the Ladder's "G3 To Cutoff" as
        "Source 3 To Cutoff"; any other line's setting as it is. */
    [[nodiscard]] juce::String settingWords(const juce::AudioProcessorValueTreeState&, const Line&);
    /** What follows the tag: the setting alone under a slot's name (its type is in the name), else the target. */
    [[nodiscard]] juce::String afterTag(const juce::AudioProcessorValueTreeState&, const Line&);

    /** The sources in the one order every menu offers them (the knob menu's Modulate with, the Matrix's Source and
        Scaled by): the source strip's families, then the macros. `rest` marks the group a source no group names joins. */
    struct SourceGroup
    {
        juce::String name;
        std::vector<int> sources; // the engine's ModSource
        bool rest = false;
    };
    [[nodiscard]] const std::vector<SourceGroup>& sourceGroups();
    /** A source's place in that order; one no group names after them by its number (the grid's columns). */
    [[nodiscard]] int sourceRank(int source);

    /** A source's colour by meaning, as its chip has it: a macro its own, the envelopes', the LFOs', the step
        sequencer's lime (with Chaos and Drift), else the ink. */
    enum class Hue { macro, envelope, lfo, seq, ink };
    [[nodiscard]] Hue hueOf(int source);
    /** The macro a source is, 0 to 7, else -1. */
    [[nodiscard]] int macroOf(int source);

    /** A row's menus: its source, what scales it, its curve. */
    enum class Field { source, via, curve };
    /** The menu of a row's field, a choice with the current one lit: each row's id the choice plus 1 (0 is never a
        row's). Source and Scaled by in sourceGroups()' columns ("None" above them on Scaled by), Curve one column. */
    [[nodiscard]] menu::Spec menuOf(coolsynth::ui::ModRoutings&, const coolsynth::ui::RoutingRow&, Field);
    /** A row's field set to `choice` (a source, a scaling source with 0 none, a curve), one undo step; the pinned
        knob's refusal as ModRoutings' own. */
    void choose(coolsynth::ui::ModRoutings&, const coolsynth::ui::RoutingRow&, Field, int choice);

    /** Modulations taken off a setting (WP15 E13: a knob menu's Remove and Remove all, a ring's double-click), one undo
        step named by them; fixed connections stay. The notice's words ("Modulation removed: LFO 1 → A · P2 Ladder ·
        Cutoff", "2 modulations removed from A · P2 Ladder · Cutoff"), empty when nothing was removed. */
    juce::String removeFrom(coolsynth::ui::ModRoutings&, const std::vector<coolsynth::ui::RoutingRow>&);
    /** The words while a layer's modulation slots for `parameterId` are all in use ("Layer A: all 24 mod slots in use."). */
    [[nodiscard]] juce::String slotsFullWords(coolsynth::ui::ModRoutings&, int layer, const juce::String& parameterId);
}

// The panel's own name for it while the panel is still built (it goes with the panel, remove-panel stage 6).
namespace coolsynth::panel { namespace routes = coolsynth::ui::routes; }
