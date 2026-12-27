#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;

/*
    The web editor (D684, docs/design/web-ui-trial.md, "The web editor in the plugin"): the plugin's own editor, the
    VST3's and the standalone's main window's, the page src/webtrial/page-play. The C++ panel in its place only while
    it is still built (remove-panel stage 6): for the program's own tests, or on a developer's word,
    COOLSYNTH_PANEL_EDITOR=1 in the environment when the editor is made. Each editor has its own view, bridge and log
    lines (WebTrialView.h).
*/
namespace coolsynth::webtrial
{
    /** COOLSYNTH_PANEL_EDITOR is 1: the C++ panel is wanted in the web editor's place. */
    [[nodiscard]] bool panelChosen();

    /** The web editor for this processor; the host or the app owns it. */
    [[nodiscard]] juce::AudioProcessorEditor* makeEditor(SynthAudioProcessor&);
}
