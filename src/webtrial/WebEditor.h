#pragma once

#if COOLSYNTH_WEB_TRIAL

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;

/*
    The web editor (docs/design/web-ui-trial.md, "The web editor in the plugin"): the plugin's own editor, the VST3's
    and the standalone's main window's, as the page src/webtrial/page-play in place of the C++ panel. Chosen when the
    editor is made: COOLSYNTH_WEB_EDITOR=1 in the environment, else the C++ panel. Each editor has its own view, bridge
    and log lines (WebTrialView.h). Compiled only with COOLSYNTH_WEB_TRIAL.
*/
namespace coolsynth::webtrial
{
    /** COOLSYNTH_WEB_EDITOR is 1 (or "play", or another page's name): the web editor is wanted. */
    [[nodiscard]] bool webEditorChosen();

    /** The web editor for this processor; the host or the app owns it. */
    [[nodiscard]] juce::AudioProcessorEditor* makeEditor(SynthAudioProcessor&);
}

#endif
