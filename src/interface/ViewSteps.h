#pragma once

#include <juce_core/juce_core.h>

class SynthAudioProcessor;

/*
    The view's changes of state, the same from every editor: the four views shown or hidden, the tab picked, a card
    folded, layer B added. Each changes the synth's view state (ViewState.h), follows the layer picked where it must, and
    keeps the state per computer at once (SynthAudioProcessor::rememberViewState), so a change made in any editor
    outlives the app. An editor that draws the change does its own drawing after it. Message thread.
*/
namespace coolsynth::ui::viewSteps
{
    /** The keys shown or hidden; false when they already were. */
    bool showKeys(SynthAudioProcessor&, bool shown);
    /** The Controls view (the pinned row) shown or hidden; false when it already was. */
    bool showControls(SynthAudioProcessor&, bool shown);
    /** The pop-up hints on or off (0.35.0, D672: the hint line's "?"); false when they already were. */
    bool showPopupHints(SynthAudioProcessor&, bool shown);
    /** Play and Editor, a pair (0.32.0, D647): exactly one shown, the Editor with `editor`; false when it already was. */
    bool showPair(SynthAudioProcessor&, bool editor);
    /** A tab picked: 0 layer A, 1 layer B, 2 the Matrix. A layer's tab puts that layer in view (InterfaceModel::followTab),
        and a tab picked while the Editor is hidden shows it (D604). True when the Editor was shown by it. */
    bool showTab(SynthAudioProcessor&, int tab);
    /** A card folded or opened by the player (`card` its view state key, "A.G1"): 2 folded; opened, its lane's rule
        again. False when it already was. */
    bool foldCard(SynthAudioProcessor&, const juce::String& card, bool folded);
    /** "+ Layer B" (0.32.0, D647): the Init layer into layer B, one undo step; the notice's words. The caller picks
        layer B's tab after it (showTab). */
    juce::String addLayerB(SynthAudioProcessor&);
    /** Delete layer (a layer's menu): the layer gone, one undo step; the picked layer follows, layer A after either, the
        Matrix stays shown. The notice's words, an undo offer. */
    juce::String deleteLayer(SynthAudioProcessor&, int layer);
    /** Preferences' Reset sound (D199): the default sound, layer B cleared; layer A's tab again where sounds load after
        a reset (D404), the view as a new sound's. */
    void resetSound(SynthAudioProcessor&);
}
