#pragma once

#include <juce_graphics/juce_graphics.h>

#include <functional>
#include <map>

namespace coolsynth::kit
{
    /** Still pictures drawn once and kept at the scale they are shown at (CoolSynth 303's drawKept, CoolSynth's
        D306), owned by whoever draws them. A kept image is never written to after it is made. Message thread only. */
    class KeptImages
    {
    public:
        /** Draws `paint` into an image the first time a key is asked for at this size and scale, and the kept image after that.
            `opaque`: `paint` covers every pixel, so the image is kept without alpha and copied rather than blended (WP05:
            a section away from the frame's round corners). */
        void draw(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                  const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque = false);
        void clear();

    private:
        std::map<juce::String, juce::Image> images;
    };
}
