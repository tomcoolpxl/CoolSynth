#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/*
    What one control of the new panel shows of one parameter (D375, docs/design/INTERFACE_ARCHITECTURE.md): read on a
    frame when the processor's parameter epoch moved, never by listening. Message thread.
*/
namespace coolsynth::ui
{
    /** What one control shows of one parameter. Read by polling on a frame, never by listening. */
    struct Binding
    {
        juce::RangedAudioParameter* parameter = nullptr;
        float shown = -1.0f;      // the normalised value last read
        juce::String text;        // its value as text, made again only when `shown` changes
        /** Reads the parameter. True when the value differs from `shown`; `shown` and `text` are then updated. */
        bool refresh()
        {
            if (parameter == nullptr)
                return false;
            const float value = parameter->getValue();
            if (value == shown)
                return false;
            shown = value;
            text = parameter->getText(value, 1024);
            return true;
        }
    };
}
