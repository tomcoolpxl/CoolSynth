#pragma once

#include <array>

#include <juce_core/juce_core.h>

class SynthAudioProcessor;

/*
    Preferences' words that change (D399, D400), the same for every editor: the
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

    /** Window size's choices in per cent, the size new windows open at (the old panel's Prefs, D483). */
    inline constexpr std::array<int, 5> windowSizes { 75, 100, 125, 150, 200 };
    /** The choice a window kept at `scale` shows lit: the size within half a per cent of it, else 0 (a corner drag). */
    [[nodiscard]] int windowSizeOf(double scale);
    /** Window size's line: "In per cent. New windows open at it.", then the sizes a page `pageHeight` high at 100 %
        would be taller than `room` at ("Too large here: 150, 200."); no such part where either is unknown (0). */
    [[nodiscard]] juce::String windowSizeWords(int pageHeight, int room);
    /** Those sizes alone (the page dims their choices), none where either is unknown (0). */
    [[nodiscard]] juce::Array<int> windowSizesTooLarge(int pageHeight, int room);
}
