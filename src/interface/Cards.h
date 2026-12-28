#pragma once

#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/CardSettings.h"
#include "interface/Pictures.h"

class SynthAudioProcessor;

/*
    A card as data: what a card of the rack shows (its slot, its type, its settings), its little screen's plan and line,
    and a setting's words for the hint line. Served by the web editor's link (LinkBridge), as the old panel's rack
    drew them. No drawing here; message thread.
*/
namespace coolsynth::ui
{
    /** One setting's place on a card: as the card shows it, what moves it, and its words for the hint line. */
    struct Place
    {
        mainKnobs::Setting setting;
        juce::String where; // "A · G1 VA", "Master · F1 Delay"
    };

    /** A setting's words for the hint line, of the synth alone, so the web editor's link says what the old panel's Rack
        said: describe the line before the mouse's words ("A · Ladder · Cutoff: 12.0 kHz · mod: Warmth -35 %"); envMoves
        what Env 2 moves through a layer's Env knob ("Cutoff"); gainWords and ownFileWords a source slot's player's file
        words (the old Rack's members of the same names called them). */
    namespace settingWords
    {
        [[nodiscard]] juce::String describe(SynthAudioProcessor&, const Place&);
        [[nodiscard]] juce::String envMoves(SynthAudioProcessor&, int layer);
        [[nodiscard]] juce::String gainWords(SynthAudioProcessor&, const Place&);
        [[nodiscard]] juce::String ownFileWords(SynthAudioProcessor&, const Place&);
        /** The Notes card's knobs that are the sound's, not the layer's (WP15 E10): with Own arp off its arp and chord
            settings play both layers; their hint says so and their names are lettered dim. Empty for any other. */
        [[nodiscard]] juce::String soundWideWords(const juce::String& id);
        /** A layer's Env knob, how far Env 2 moves the filters (WP34 bundle 2): "pA.voice.env2ToP1". */
        [[nodiscard]] juce::String envKnobId(int layer);
    }

    /** A card as it shows: its slot and what it holds. Compared on "look again"; a difference makes it anew. */
    struct CardView
    {
        juce::String code;              // "G1", "AMP" (Amp EG), "EG", "I3", "F2"
        juce::String owner;             // "A", "B", or "M" for a master effect
        int layer = 0;                  // the layer tab it shows on
        int section = -1, slot = -1;    // InterfaceModel's section and slot; -1 for the Amp and Notes cards
        juce::String typeId, typeName;  // the slot's type parameter and its type ("VA"); the Amp's "Env 1", the Notes' "Voices"
        juce::String label;             // its head's name (WP29): the type, numbered where its group holds two ("VA 2"); "Amp", "Notes"
        juce::String named;             // its name in words (0.11.0, WP34 bundle 3, names::nameOf): "VA 2", "Grain FX", "Source 2"
        bool empty = true;
        mainKnobs::Kind kind = mainKnobs::Kind::source;
        mainKnobs::Settings settings;
        int layerArp = -1;              // the Notes card's Arp switch (0.29.0; gone with 0.31.0's layer choice): always -1
        juce::String modulator;         // 0.35.0: the "MOD" card's modulator ("env3", "chaos"): a modulator's big screen
        [[nodiscard]] juce::String where() const;
        /** Its MCP name: "card.A.G1"; the Amp Env card "card.A.AMPEG" (WP34; its code stays "AMP"); a Layer lane card
            "layer.output", "layer.range", "layer.voices", "layer.layers" (0.34.0, D665: the lane shows one layer). */
        [[nodiscard]] juce::String nameBase() const
        {
            if (code == "MOD") // 0.35.0: a modulator's big screen, modrow.big.opened.*
                return "modrow.big";
            if (kind == mainKnobs::Kind::layer)
                return "layer." + code.toLowerCase();
            return "card." + owner + "." + (code == "AMP" ? juce::String("AMPEG") : code);
        }
        bool operator==(const CardView&) const = default;
    };

    /** A card with no slot of its own (no slot menu, no fold, no x): Amp Env, Filter Env, Notes, the Layer lane's. */
    [[nodiscard]] bool slotless(const CardView&);
    /** A slot's card as the rack shows it: `row` 0 sources, 1 filters, 2 effects (6 to 11 the master's), of `layer`. */
    [[nodiscard]] CardView slotCardView(SynthAudioProcessor&, int row, int place, int layer);
    /** A slot's card by its prefix ("pA.g1", "f2"); an empty view (no typeId) for none. */
    [[nodiscard]] CardView slotCardOf(SynthAudioProcessor&, const juce::String& prefix);

    /** A layer's Amp Env card (amp) or Filter Env card as the rack shows it (the old panel's Rack::viewOf's), for
        the web editor's link, so its picture's plan is the old panel's. */
    [[nodiscard]] CardView envelopeCardView(int layer, bool amp);

    /** A card's little screen as data: which settings its picture reads and the line it draws from their values (the
        card's RackScreen draws by these, and the web trial's link serves the same picture from them). Message thread. */
    namespace cardScreen
    {
        enum class Drawing { none, wave, filter, delay, reverb, envelope, voices, type, layer, modulator };
        struct Plan
        {
            Drawing drawing = Drawing::none;
            int kind = 0;                // 0 a source, 1 a filter or shaper, 2 an effect (screens::pictureOf's)
            juce::String type;           // the card's type ("VA")
            std::vector<juce::String> ids; // the settings read, in order
            juce::StringArray names;     // their names, where the picture reads them by name
            int envelopeIndex = 0;       // the envelope drawn: 0 Env 1 (Amp EG), 1 Env 2 (EG)
            int layerPicture = 0;        // a Layer card's: 0 Output, 1 Range, 2 Voices, 3 Layers
        };
        /** The picture's plan for a card: its drawing and the settings it reads (a delay's tempo is appended to the
            values, twice, after them). */
        [[nodiscard]] Plan planOf(const CardView&);
        /** Whether a picture reads a setting of that name by its words ("Mode", "Loop", "Curve", "Grid"). */
        [[nodiscard]] bool readsWords(const juce::String& name);
        /** A setting's value as a number in its own units (a slot's value in its type's). */
        [[nodiscard]] float unitsOf(const juce::RangedAudioParameter&);
        /** A setting's value at a place (0 to 1 of its travel) as a number in its own units: a slot's value in its type's
            units, any other as JUCE has it. */
        [[nodiscard]] float unitsAt(const juce::RangedAudioParameter&, float place);
        /** unitsAt turned round: the place (0 to 1 of its travel) of a value in its own units. */
        [[nodiscard]] float placeOfUnits(const juce::RangedAudioParameter&, float units);
        /** A plan's values as the card's screen reads them: each setting's place and its value in its units, in pairs. */
        [[nodiscard]] std::vector<float> valuesOf(juce::AudioProcessorValueTreeState&, const Plan&);
        /** An envelope's settings from the values of an envelope plan (place, units pairs). */
        [[nodiscard]] screens::Envelope envelopeOf(const std::vector<float>& values);
        /** A reading of values (place, units pairs, in the order of `names`) and the choices' words, for
            screens::pictureOf; it refers to its arguments, which outlive it. */
        [[nodiscard]] screens::Reading readingOf(const juce::StringArray& names, const std::vector<float>& values, const juce::StringArray& texts);
        /** The line of the seven drawn screens (all but `type`, `layer` and `modulator`) from values; `joined` a combined
            source's cycle. */
        [[nodiscard]] screens::Picture lineOf(Drawing, const juce::String& type, const std::vector<float>& values, const juce::StringArray& texts,
                                              const std::optional<juce::Path>& joined);
        inline constexpr float envelopeX0 = 4.0f, envelopeX1 = 92.0f, envelopeTop = 8.0f, envelopeFoot = 64.0f;
    }
}
