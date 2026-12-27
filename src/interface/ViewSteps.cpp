#include "interface/ViewSteps.h"

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui::viewSteps
{
    bool showKeys(SynthAudioProcessor& synth, bool shown)
    {
        auto& view = synth.getViewState();
        if (view.keysFolded != shown)
            return false;
        view.keysFolded = ! shown;
        synth.rememberViewState();
        return true;
    }

    bool showControls(SynthAudioProcessor& synth, bool shown)
    {
        auto& view = synth.getViewState();
        if (view.macrosOpen == shown)
            return false;
        view.macrosOpen = shown; // D604: one Controls view, whatever else shows
        synth.rememberViewState();
        return true;
    }

    bool showPair(SynthAudioProcessor& synth, bool editor)
    {
        auto& view = synth.getViewState();
        if (view.lidOpen == editor && view.playOpen == ! editor)
            return false;
        view.lidOpen = editor;
        view.playOpen = ! editor;
        synth.rememberViewState();
        return true;
    }

    bool showTab(SynthAudioProcessor& synth, int tab)
    {
        auto& view = synth.getViewState();
        view.showTab(tab);
        if (tab == 0 || tab == 1)
            synth.getInterfaceModel().followTab(tab); // one layer in view (WP15 E10): the card pressed last, a controller's knobs, GLIDE
        // D604: a tab picked with the Editor view hidden shows it, on that tab
        if (view.lidOpen)
            return false;
        view.lidOpen = true;
        view.playOpen = false; // 0.32.0 (D647): the pair
        synth.rememberViewState();
        return true;
    }

    bool foldCard(SynthAudioProcessor& synth, const juce::String& card, bool folded)
    {
        auto& sizes = synth.getViewState().cardSizes;
        const auto at = sizes.find(card);
        if (folded ? at != sizes.end() && at->second == 2 : at == sizes.end())
            return false;
        if (folded)
            sizes[card] = 2;
        else
            sizes.erase(at);
        synth.rememberViewState();
        return true;
    }

    juce::String addLayerB(SynthAudioProcessor& synth)
    {
        synth.addLayer(1);
        return "Layer B added: Init";
    }
}
