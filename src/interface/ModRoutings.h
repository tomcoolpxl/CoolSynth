#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;
namespace coolsynth::synth::v3
{
    struct LiveFrame;
}

/*
    The routings as a model (D375, docs/design/INTERFACE_ARCHITECTURE.md "The parts"): each layer's 24 matrix rows,
    its 8 effect routes and the connections the engine always makes, as rows with named targets, and "what moves this
    setting". Owned by the processor beside InterfaceModel, so the MiniLab and the MCP work with no window open.
    Message thread.
*/
namespace coolsynth::ui
{
    struct RoutingRow
    {
        enum class Kind { matrix, effectRoute, builtIn };
        Kind kind;
        int layer;              // 0 or 1
        int index;              // the row's number among its kind; -1 for built-in
        int source, via;        // indices into sourceNames(); via 0 is none
        float amount;           // -1 to 1
        int curve;
        juce::String targetId;  // the parameter the row moves, or empty when it moves pitch, loudness or pan as a whole
        juce::String targetName;// "A · G1 VA · Detune", from the slot's current type
        bool stale;             // the slot no longer has that setting, or it cannot be moved
        // The target apart, as the Matrix draws it (WP05): a tag, then the type and the setting ("P2", "Ladder",
        // "Cutoff"). A voice's own pitch, level or pan is "Voice" with no type (0.43.0; "AMP" before); an envelope's times "ENV", "Amp Env",
        // "Times"; an LFO's rate or depth "LFO", "LFO 1", "Rate". All empty for a row with no destination.
        juce::String targetTag {}, targetType {}, targetSetting {};
        bool bypassed = false;  // kept but moving nothing (WP16); built-in rows never are
        bool slotEmpty = false; // stale because the target's slot is Off: "idle: slot empty" on its hint (D404, 0.9.6)
    };

    /** The value in use (the old panel's live dot, WP08, D382; v0.35.1 Rack::liveValueOf), 0 to 1 of the setting's
        travel, from a live record: a generator's or processor's value as its module was given it (after the routings
        and Brightness) while the layer sounds; an insert's and a master effect's after the effect routes and Space; a
        generator's Level, Pan, Amount and pitch (on its Semitone knob), the Amp's Level and Pan, LFO 1 and 2 Rate (none
        with Sync on). None for what the record does not carry (End among them). */
    [[nodiscard]] std::optional<float> valueInUse(const juce::RangedAudioParameter&, const coolsynth::synth::v3::LiveFrame&,
                                                  const juce::AudioProcessorValueTreeState&);

    class ModRoutings
    {
    public:
        explicit ModRoutings(SynthAudioProcessor&);
        /** Layer A's matrix rows in use, its built-in rows, layer B's the same, then A's and B's effect routes. A row
            is in use when it has a source, a destination or an amount; it is kept, `stale`, when the engine would
            ignore its target. Rebuilt when an epoch moved. */
        [[nodiscard]] const std::vector<RoutingRow>& rows();                                   // rebuilt when an epoch moved
        /** Every row whose target is this setting, built-in rows included, whatever their amount. */
        [[nodiscard]] std::vector<RoutingRow> movers(const juce::String& parameterId);        // what moves this setting
        /** True when a matrix row or an effect route can reach the setting and the engine would move it now. */
        [[nodiscard]] bool canBeMoved(const juce::String& parameterId) const;
        /** Rows with no source, destination or amount; built-in rows are never free. */
        [[nodiscard]] int freeRows(int layer, RoutingRow::Kind) const;

        /** Whether a modulation from `source` can be made on a setting in a layer (D389, D415; WP09 "The model"):
            yes; already, a row of any kind has that source on that setting (a master effect's: in either layer);
            full, the layer has no free row of the kind the setting takes; cannot, the setting cannot be moved now
            (canBeMoved), the source is none or not offered (sources::offered, D722), or the setting takes only an effect
            route and the source is a voice's (EffectRoutes.h, isPartWideSource: the engine would ignore it). */
        enum class Reach { yes, already, full, cannot };
        [[nodiscard]] Reach reach(int layer, int source, const juce::String& parameterId);
        /** The kind of row a setting takes in a layer (a matrix row or an effect route); false when none reaches it. */
        [[nodiscard]] bool rowKindFor(int layer, const juce::String& parameterId, RoutingRow::Kind& kind) const;
        /** A setting's name as the Matrix names a target, "A · P2 Ladder · Cutoff"; empty when no row reaches it. */
        [[nodiscard]] juce::String targetName(int layer, const juce::String& parameterId) const;

        /** Each is one undo step. `add` returns the new row's index, or -1 when reach() is not yes: a drop or the
            Matrix's grid never makes a dead or a doubled row. */
        int add(int layer, int source, const juce::String& parameterId, float amount);
        /** A routing made by a drag (a Matrix socket's, 0.9.6): the row written at 0 inside a gesture opened on its
            amount, which `held` gets; the drag sets the amount and ends the gesture, so the add and the turn are one
            undo step. The row's index, or -1 as add's. */
        int addHeld(int layer, int source, const juce::String& parameterId, juce::RangedAudioParameter*& held);
        /** One undo step alone; inside an open drag of the row's amount parameter (InterfaceModel::beginDrag) the
            whole drag is one, and one host gesture: none of its own inside the drag's (WP15). A built-in row sets the
            parameter that holds its amount, where one does. */
        void setAmount(const RoutingRow&, float amount);          // inside a drag: see beginDrag
        void setSource(const RoutingRow&, int source);
        void setVia(const RoutingRow&, int via);
        void setCurve(const RoutingRow&, int curve);
        /** A matrix row or effect route on or off (WP16): bypassed, it stays but the engine gets no amount. */
        void setBypass(const RoutingRow&, bool bypassed);
        void remove(const RoutingRow&);
        /** Rows taken out together, one undo step named `label` (WP15 E13: the knob menu's Remove and Remove all, a
            ring's double-click); built-in rows are left. */
        void remove(const std::vector<RoutingRow>&, const juce::String& label);
        /** A macro's menu's Clear (after 0.11.0), inside an edit the caller opened: every row with `source` as its source
            taken out, in both layers and the master's effect routes, and every "scaled by" naming it set back to none.
            The rows taken out; `scalings` gets the "scaled by" set back. */
        int clearSource(int source, int& scalings);
        [[nodiscard]] juce::StringArray sourceNames() const;
        /** A source's name as a player reads it on a layer: a macro by the name its sound gives it ("Warmth"), the
            rest as the source strip names its chips (D405; 0.16.0: "Layer LFO 1", "Step Seq", "Rel Velocity", "Random"),
            else as sourceNames() (the host's names) has them. */
        [[nodiscard]] juce::String sourceName(int layer, int source) const;

    private:
        struct Destination
        {
            RoutingRow::Kind kind = RoutingRow::Kind::matrix;
            int number = 0; // the matrix's or the effect routes' destination number
        };
        [[nodiscard]] bool destinationOf(int layer, const juce::String& parameterId, Destination& found) const;
        [[nodiscard]] juce::String rowParameterId(const RoutingRow&, const char* field) const;
        [[nodiscard]] juce::String builtInAmountId(const RoutingRow&) const;
        void rebuild();

        /** The knob (1 to 8) a source is when that knob is pinned (WP31), 0 otherwise. */
        [[nodiscard]] int pinnedKnobOfSource(int source) const;
        /** A routing from a pinned knob refused with the hint "Knob N is a pin: unpin it first"; true when refused. */
        bool refusePinnedKnob(int source);
        SynthAudioProcessor& synth;
        std::vector<RoutingRow> cache;
        bool built = false;
        std::uint32_t seenParameterEpoch = 0, seenStructureEpoch = 0;
    };
}
