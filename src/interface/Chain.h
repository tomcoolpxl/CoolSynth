#pragma once

#include <array>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "synth/v3/LiveTap.h"

class SynthAudioProcessor;

namespace coolsynth::ui { class InterfaceModel; }

/*
    The chain: the stages that sound in each layer and the master, in order, with the words their chips letter and the
    scope's code for each. Shared by the panel's Play strip (panel/PlayStrip.h, which draws it) and the web editor's
    link (LinkBridge's chain topic). No drawing here.
*/
namespace coolsynth::ui::chain
{
    /** One stage of the chain: its tag (empty for Amp), its colour, its name (its type), its trace. */
    struct Block
    {
        juce::String code, name;
        int colour = 0; // 0 a source, 1 a filter or shaper, 2 an effect, 3 the amp
        int wave = -1;  // its waveform in the live record: a layer's traces 0 to 12, the master's 0 to 5
        // its chip's second line (WP29): an SVF's or a Ladder's Mode, a VA's shape, the item the card prints; empty
        // for every other type
        juce::String mode;
        // K15 (0.9.6): a source whose own file is not there: its path; the chip reads "! Missing" in the red
        juce::String missing;
        // WP34 (0.11.0): a source's combine mode while it acts on the source before it ("Sync", "Ring", "FM", "AM",
        // "Live"), printed in the "+"'s place; empty: the "+"
        juce::String join;
        // 0.11.0 (WP34 bundle 3): its type as shown ("Saturator", "Distortion"; empty: `name`) and its place in
        // words by the one rule ("A · VA 2", "A · Grain FX", "Master · Reverb 2"; empty: from its code)
        juce::String word, place;
        // 0.25.0 (D604): a source's name as the panel numbers it (sourceNameOf: "VA 1" while the layer holds two
        // VAs, "VA" while one), its chip's one word; empty for the rest
        juce::String numbered;
        // 0.32.0 (D647): the main value the largest tile shows, its name and its value as the knob says it (a
        // source's Level, a filter's Cutoff, an effect's Mix, the Amp's Level); empty when the type has none
        juce::String valueName, value;
        bool operator==(const Block&) const = default;
    };
    struct Picture
    {
        std::array<std::vector<Block>, 2> layers; // each layer's stages that sound: sources, filters and shapers, Amp, inserts
        std::vector<Block> effects;               // the master effects that sound
        juce::StringArray off;                    // the filled slots switched off, left out (D417): "A G2 Noise", "Master F1 Delay"
        int muted = -1;                           // the layer not heard while the other is soloed, darkened (U6); -1 none
        bool opening = false;                     // 0.32.0: the opening's words show in layer B's place: one layer stays a row high
        bool operator==(const Picture&) const = default;
    };

    /** The scope's stage while it shows the main output (the Play strip's chosenStage()). */
    inline const juce::String outputCard { "OUT" };

    /** The scope's frequency as the line under its box says it: "329.6 Hz". */
    [[nodiscard]] juce::String hzWords(float hz);
    /** The words under the scope's box for a record's scope: "E4 · 329.6 Hz", "on E4 · 329.6 Hz" for all voices,
        "E4 · no pitch"; "No note" at rest. The scope's own and the web trial's link (its scope topic). */
    [[nodiscard]] juce::String scopeWords(const coolsynth::synth::v3::LiveScope&);

    /** A combine mode's word as the bridge letters it (the designer's: Sync "Syn", Ring "Rng", the rest whole). */
    [[nodiscard]] juce::String bridgeWordOf(const juce::String& mode);
    /** The chain's rows as they sound now (D412, D417: a slot switched off left out), each block with its words, mode,
        missing file and combine join (pictureNow's; the web trial's link reads the same, LinkBridge::chain). */
    [[nodiscard]] Picture pictureOf(SynthAudioProcessor&, coolsynth::ui::InterfaceModel&);
    /** A chip's word (0.11.0, WP34 bundle 3): its type as shown, "Amp" for the Amp, Lo-Fi lettered "LoFi". */
    [[nodiscard]] juce::String chipWordOf(const Block&);
    /** The mode its one line adds after its name ("Ladder · LP24"): a filter's or shaper's; none for a numbered
        source (D604) or a missing file (K15). */
    [[nodiscard]] juce::String chipModeOf(const Block&);
    /** Its card, "A.P1", "B.AMP", "M.F2" (row 0 layer A, 1 layer B, 2 the master's). */
    [[nodiscard]] juce::String chipCardOf(int row, const Block&);
    /** What stands before line[i] (D605): its combine mode's word ("FM", "Sync") where it acts on the source before,
        "+" between two sources simply mixed, empty for a chevron (and for the first). */
    [[nodiscard]] juce::String joinBefore(const std::vector<Block>& line, std::size_t i);
    /** The scope's words for a block ("A · Ladder", "Master · Delay", "B · Amp"), as its head and "Locked to ..." say it. */
    [[nodiscard]] juce::String stageWordsOf(int row, const Block&);
    /** LiveTap::askScope's code for a block (a layer's at layer x 16 + its trace, the master's from liveScopeMaster), -1
        for none. */
    [[nodiscard]] int scopeCodeOf(int row, const Block&);

    /** A chip's second line (WP29): the SVF's and the Ladder's Mode (D442 view 2), a VA's shape, the list setting
        found in the slot's descriptor by its id; null for every other type. `prefix` is the slot's, "pA.p1". */
    [[nodiscard]] juce::RangedAudioParameter* modeSettingOf(juce::AudioProcessorValueTreeState&, const juce::String& prefix, const juce::String& type);
}
