#pragma once

#include <array>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

/*
    The four main knobs of every card (D375, WP06), as one table of data: docs/design/interface-packages/
    WP06-main-knobs.md, a proposal the user is still correcting. A corrected line there is one changed line in
    MainKnobs.cpp. A name is the setting's own name in its type (the engine's descriptor), or for a source one of the
    slot's own settings: Level, Pan, Octave, Fine, Semitone, Key Track, Combine, Amount. An empty name leaves its place
    empty. Message thread.
*/
namespace coolsynth::ui::mainKnobs
{
    // eg: the Filter Env lane's card (WP34), Env 2; layer: a card of the Layer lane (0.34.0, D665)
    enum class Kind { source, filter, effect, amp, notes, eg, layer };

    struct Line
    {
        Kind kind;
        const char* type;                 // the type's name as the engine has it ("VA", "FM4")
        std::array<const char*, 4> knobs; // "" for an empty place
        /** WP38 (Q4 B): the settings that follow the main four, in this order, before the rest in their own order;
            none (null) for most lines. VA: Level, Pan, Unison, Detune. */
        std::array<const char*, 4> then {};
    };

    /** Every line of the table, in the order of WP06-main-knobs.md. */
    [[nodiscard]] const std::vector<Line>& table();
    /** The line of a type, or null when the table has none. */
    [[nodiscard]] const Line* find(Kind, const juce::String& type);

    /** One setting a card shows: its parameter and the name printed under its knob. */
    struct Setting
    {
        juce::String id, name;
        /** A file or sample the slot reads in (a Sample slot's Sample and Style, a Grain slot's Sample): chosen from a
            list, never turned, so no instrument is read in at every step of a drag. */
        bool chooser = false;
        /** The name as the card letters it under its knob when the whole one is too long (D383, shortNames); empty:
            the name. The hint line and a controller's display keep the whole name. */
        juce::String lettered;
        bool operator==(const Setting&) const = default;
    };

    /** A short name a card letters in place of a setting's whole name (D383): each one the user's, none made up here. */
    struct ShortName
    {
        Kind kind;
        const char* type;
        const char* setting;
        const char* lettered;
    };
    [[nodiscard]] const std::vector<ShortName>& shortNames();
    /** A setting's short name on a card of a type, or empty when it keeps its whole name: the type's own (shortNames),
        else the panel's for every type (panelShortName). */
    [[nodiscard]] juce::String shortNameOf(Kind, const juce::String& type, const juce::String& setting);
    /** WP37 (the layout draft): the short name the panel letters for a setting of any type, on a card, an opened card
        and the Pinned strip: "Oct" for Octave, "Res" for Resonance; empty for any other. */
    [[nodiscard]] juce::String panelShortName(const juce::String& setting);

    /** What a card shows: its four (an empty id leaves a place empty) and the rest, in the order the unfolded card
        stands them (first the line's `then`, WP38; the type's other settings in the type's own order; for a source then Level when it is not among
        the four, Pan, Octave, Fine, Semitone, Key Track, Normalize on a Sample or Grain card (D446), and on G2 and G3
        Combine and Amount). */
    struct Settings
    {
        std::array<Setting, 4> main;
        std::vector<Setting> rest;
        bool operator==(const Settings&) const = default;
    };

    /** A slot's card: `kind` source, filter or effect, the slot's type parameter's prefix ("pA.g1", "f2"), its type's
        name. Empty when the slot is Off. */
    [[nodiscard]] Settings settingsOf(juce::AudioProcessorValueTreeState&, Kind, const juce::String& prefix, const juce::String& type);
    /** A slot's settings in the panel's words (0.11.0 repair, D524): a name that holds a slot code reads in words on the
        card, its hint, its box and its menu, the Ladder's "G3 To Cutoff" as "Source 3 To Cutoff", lettered "Src 3 > Cut".
        The controller's and the DAW's pages keep settingsOf's names, the DAW's own. */
    [[nodiscard]] Settings panelWords(Settings, Kind, const juce::String& type);
    /** One setting's name in the panel's words (panelWords' rule): "Source 3 To Cutoff" for the Ladder's "G3 To
        Cutoff", its lettering into `lettered` when given; any other name as it is. */
    [[nodiscard]] juce::String panelName(Kind, const juce::String& type, const juce::String& setting, juce::String* lettered = nullptr);
    /** The Amp card's and the Notes card's, for layer 0 or 1. */
    [[nodiscard]] Settings ampSettings(int layer);
    /** The Notes card: under "more", the sound's arp and chord (0.29.0: a layer has none of its own). */
    [[nodiscard]] Settings notesSettings(int layer);
    /** The Amp Env card (WP34, q6 A; 0.34.0, D665: the envelope alone, the layer's Level, Pan and Pitch on the Layer
        lane's Output card): Env 1's Attack, Decay, Sustain and Release, then Velocity, Times, Delay, Hold, the three
        curves, Key Time, Loop and One Shot (14). */
    [[nodiscard]] Settings ampEgSettings(int layer);
    /** The Filter Env card (WP34; 0.18.1, the designer's four; 0.19.0, D582, his Target): Env 2's Attack, Decay, Env
        Amount (egIntId; "EG int" before 0.34.0), Target (egTargetId, an upright switch), then Sustain, Release, Velocity,
        Times, Delay, Hold, the curves, Key Time, Loop and One Shot (16). */
    [[nodiscard]] Settings egSettings(int layer);
    /** Env Amount's setting: how far Env 2 moves the cutoff of every filter of the layer (`pX.voice.env2ToP1`), or the
        pitch, by Target. Since 0.34.0 (D665) only the Filter Env card has it (P1's card had it second before). */
    [[nodiscard]] juce::String egIntId(int layer);
    /** Env Amount's Target (D582; 0.31.0): what it moves, Cutoff (every filter), Pitch (every source) or both, "C + P"
        (`pX.voice.env2Target`). */
    [[nodiscard]] juce::String egTargetId(int layer);

    /** The Layer lane's cards (0.34.0, D665), in the lane's order. */
    enum class LayerCard { output, range, voices, layers, more }; // more: one layer's all (0.34.0, the strip's low row's ›)
    /** A Layer lane card's settings for layer 0 or 1. Output: Volume (`mix.level`, the layer fader's), Pan, Transpose,
        Fine. Range: Low key, High key, Low vel, High vel. Voices: Mode, Voices, Glide, Bend; while `unison` the
        Unison's Voices, Detune and Spread; then Accent, Threshold, Slide, Glide Mode, Priority. Layers (the sound's,
        both layers'): Mode (`part.mode`), Split (`splitId`: the split note in Split, else `part.velSplit`), Balance,
        then Fade, Detune, Spread. */
    [[nodiscard]] Settings layerSettings(LayerCard, int layer, bool unison = false, bool splitByKey = false);
    /** The Layer lane's four cards in its order. */
    inline constexpr LayerCard laneCards[] { LayerCard::output, LayerCard::range, LayerCard::voices, LayerCard::layers };
    /** A Layer lane card's name: Output, Range, Voices, Layers (Layer for more). */
    [[nodiscard]] const char* layerCardName(LayerCard);
    /** Whether a Layer lane card shows (D665): Output and Voices always; Range and Layers only with two layers (layer B
        holding anything); more, one layer's whole screen, only with one. */
    [[nodiscard]] bool layerCardShown(LayerCard, bool twoLayers);
    /** Whether the layer's Mode (`pX.play.mode`: Poly, Mono, Legato, Unison, Kit) is Unison now, which brings the Voices
        card its Unison settings. */
    [[nodiscard]] bool unisonMode(const juce::AudioProcessorValueTreeState&, int layer);
    /** Whether the Layer Mode (`part.mode`: Layer, Split, Velocity) is Split now, which makes the Split knob the split note. */
    [[nodiscard]] bool splitByKeyMode(const juce::AudioProcessorValueTreeState&);
    /** The Layers card's Split knob's setting: B's Key Low in Split (its travel moves A's Key High with it), else the
        velocity split. */
    [[nodiscard]] juce::String splitId(bool splitByKey);
    /** The Split knob's travel in Split (0.34.0, D665, D673): the split note `at` (B's Key Low's own 0 to 1) as the two
        places it sets, B's Key Low at the note and A's Key High at the note under it, each its own 0 to 1. */
    struct SplitPlaces
    {
        float bLow = 0.0f, aHigh = 0.0f;
    };
    [[nodiscard]] SplitPlaces splitPlaces(const juce::RangedAudioParameter& bLow, const juce::RangedAudioParameter& aHigh, float at);
    /** A's Key High, which the split note moves with B's Key Low. */
    [[nodiscard]] juce::String splitHighId();

    /** D439, the user's short forms: a long list value or a blend on a compact bar, used only where its full text does
        not fit on its own. A blend of materials or waves takes both words short, set close, with its percentage
        ("Metal > Glass 85 %" as "Mtl>Glss 85%"); Formant's blends fit and keep their form. Anything else has none
        (empty). The Rack's bars and the web trial's link. */
    [[nodiscard]] juce::String shortForm(const juce::String& value);

    /** The panel's short words for long values of its knobs (WP30 and after), per part: a knob letters the short word in
        place of the whole one; the hint line, the menu and read_screen keep the whole word. `arp` the Arp's eleven knobs
        (ArpBox), `chord` the Chord's two, `card` a rack card's knob (Rack.cpp shapeCardKnob; `id` its setting, as two
        words belong to one setting each), `modulator` a modulator's knob (Sources.cpp). */
    enum class ShortWords { arp, chord, card, modulator };
    [[nodiscard]] juce::StringPairArray shortWords(ShortWords, const juce::String& id = {});
    /** Strum's value printed its own way (WP30): whole ms from 100 ("-200 ms"), so it keeps to 8 characters; empty for
        any other text. */
    [[nodiscard]] juce::String strumShort(const juce::String& wholeText);
    /** A setting's short value, for a control too narrow for its whole text (the web trial's link): its part's short word
        (shortWords; the part found by the setting's id), Strum's (strumShort), else shortForm; empty when it has none. */
    [[nodiscard]] juce::String shortValueOf(const juce::String& id, const juce::String& text);

    /** The Arp's eleven knobs, left to right as the designer's page has them (ArpBox): the name printed, the whole name
        (the hint line, read_screen), the MCP's name (the bank's before 0.29.0; Rotation's became Offset's). */
    struct ArpKnob
    {
        const char* id;
        const char* name;
        const char* whole;
        const char* mcp;
    };
    inline constexpr int arpKnobCount = 11;
    [[nodiscard]] const std::array<ArpKnob, arpKnobCount>& arpKnobs();

    /** The Play view's Arp and Chord cards as the panel's ArpBox lays them out (its layout notes at the top of ArpBox.cpp),
        for a page that draws them from data: their settings left to right in groups, a hair line between two groups,
        a group's caption where the panel prints one ("Trigger loop"). The Arp: Arp, Plays and Hold; Div to Chance; Euclid
        and Rotate; the trigger loop; the note loop. The Chord: Chord; Learn (a lamp: `lamp`), Chord and Strum. */
    enum class PlayCard { arp, chord };
    struct Group
    {
        juce::String caption;
        std::vector<Setting> settings;
        std::vector<bool> lamp; // per setting: drawn as a lamp button (the Chord's Learn), not a switch or a knob
    };
    [[nodiscard]] std::vector<Group> playCardGroups(PlayCard);

    /** What is wrong with the table, one line each: a type of the engine with no line, a line for no type, a name its
        type does not have. Empty when the table is whole (the package's check). */
    [[nodiscard]] juce::StringArray problems();
}

// The panel's own name for it while the panel is still built (it goes with the panel, remove-panel stage 6).
namespace coolsynth::panel { namespace mainKnobs = coolsynth::ui::mainKnobs; }
