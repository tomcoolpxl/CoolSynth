#include "interface/KeysRules.h"

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui::keysRules
{
    int firstShown(const InterfaceModel& model)
    {
        // C0 to A6 (0.31.0; C1 to A7 from 0.25.1). Without a MiniLab the octave shifts them; with one they move, by whole octaves, only as far
        // as needed to keep its 25 keys in sight (the old panel's D192); the first key a C, from C-1 to C2
        int start = juce::jlimit(0, lastStart, firstKey + 12 * model.octaveShift());
        if (model.hardwareConnected())
        {
            const int low = model.keyboardLowKey(), high = low + model.keyboardKeySpan();
            start = firstKey;
            while (high > start + shownSpan && start + 12 <= lastStart)
                start += 12;
            while (low < start && start >= 12)
                start -= 12;
        }
        return start;
    }

    int bendOf(float shown) noexcept { return juce::jlimit(0, 16383, 8192 + juce::roundToInt(shown * 8191.0f)); }

    juce::String wheelWords(bool pitch, float shown, float bendRange)
    {
        // the bend in semitones as the engine bends (the MIDI value from the middle over 8192, times the range), one decimal
        if (! pitch)
            return "Mod wheel: " + juce::String(juce::roundToInt(shown * 100.0f)) + " %";
        const float semitones = static_cast<float>(bendOf(shown) - 8192) / 8192.0f * bendRange;
        const auto tenths = juce::roundToInt(semitones * 10.0f);
        return "Pitch bend: " + (tenths == 0 ? juce::String("0") : (tenths > 0 ? "+" : "") + juce::String(static_cast<float>(tenths) / 10.0f, 1) + " st");
    }

    float bendRangeInView(SynthAudioProcessor& synth)
    {
        // the bend range of the layer in view (D414): the tab's, or the layer tab last in view
        const auto part = synth.getViewState().layerInView() == 1 ? coolsynth::parameters::v3::Part::b : coolsynth::parameters::v3::Part::a;
        const auto* range = synth.getValueTreeState().getRawParameterValue(coolsynth::parameters::v3::playParameterId(part, "bendRange"));
        return range != nullptr ? range->load() : 2.0f;
    }
}
