#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;

/*
    The web editor (D684, docs/design/screen.md, "The web editor in the plugin"): the plugin's own editor, the
    VST3's, the CLAP's, the AU's and the standalone's window's, the page src/screen/page-play; the only editor. Each
    editor has its own view, bridge and log lines (ScreenView.h).
*/
namespace coolsynth::screen
{
    /** The web editor for this processor; the host or the app owns it. */
    [[nodiscard]] juce::AudioProcessorEditor* makeEditor(SynthAudioProcessor&);
    /** The web editor holding `within` takes its processor's kept size now (Preferences' Window size chosen), as one
        opening at it would; nothing where `within` lies in no web editor. Message thread. */
    void fitToWindowSize(juce::Component* within);
}
