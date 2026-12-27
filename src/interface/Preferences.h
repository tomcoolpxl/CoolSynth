#pragma once

#include <juce_core/juce_core.h>

class SynthAudioProcessor;

/*
    Preferences' words that change (D399, D400), the same for every editor: the panel's Preferences card shows them, the
    link serves them to the page (the topic prefs). Message thread.
*/
namespace coolsynth::ui::prefs
{
    /** MIDI controller's row: "None", "MiniLab 3 (driver)", "<map> (detected)", "Custom mapping", with the driver's. */
    [[nodiscard]] juce::String controllerWords(SynthAudioProcessor&);
    /** Keyboard size's line: the MiniLab's keys when it is there. */
    [[nodiscard]] juce::String keyboardWords(SynthAudioProcessor&);
    /** The lines under Multicore, Quality, Velocity curve and MIDI clock in. */
    [[nodiscard]] juce::String multicoreWords(SynthAudioProcessor&);
    [[nodiscard]] juce::String qualityWords(SynthAudioProcessor&);
    [[nodiscard]] juce::String curveWords(SynthAudioProcessor&);
    [[nodiscard]] juce::String clockWords(SynthAudioProcessor&);
    /** The MCP server's line, the app's (empty elsewhere). */
    [[nodiscard]] juce::String mcpWords(SynthAudioProcessor&);
    /** The foot's two CPU lines: "Load 4 % · peak 9 % · workers 3 %", "8 cores · 16 threads · 4 worker threads". */
    [[nodiscard]] juce::String cpuLoadWords(SynthAudioProcessor&);
    [[nodiscard]] juce::String cpuCoresWords();
    /** "Version 0.35.3": the foot's and About's. */
    [[nodiscard]] juce::String versionWords();
}
