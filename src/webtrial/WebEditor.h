#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;

/*
    The web editor (D684, docs/design/web-ui-trial.md, "The web editor in the plugin"): the plugin's own editor, the
    VST3's, the CLAP's, the AU's and the standalone's window's, the page src/webtrial/page-play; the only editor. Each
    editor has its own view, bridge and log lines (WebTrialView.h).
*/
namespace coolsynth::webtrial
{
    /** The web editor for this processor; the host or the app owns it. */
    [[nodiscard]] juce::AudioProcessorEditor* makeEditor(SynthAudioProcessor&);
}
