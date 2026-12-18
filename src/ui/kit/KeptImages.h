#pragma once

#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cstdint>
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
        /** Makes the image `draw` would make for these arguments now, drawing nothing (the lid's new sections made before
            the window grows, so the first frame at the new size only copies); true when it was not kept yet. */
        bool make(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                  const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque = false);
        void clear();
        /** At most `count` images are kept; a new one past that drops the one drawn longest ago (WP08: the effects row
            keeps the pictures of its last layouts). */
        void keepAtMost(int count) noexcept { limit = std::max(1, count); }
        [[nodiscard]] int count() const noexcept { return static_cast<int>(images.size()); }
        /** Tests ("Panel: Direct2D costs"): every kept image drawn anew so far, in every window. */
        static inline int madeForTesting = 0;

    private:
        struct Kept
        {
            juce::Image image;
            std::uint64_t lastDrawn = 0;
        };
        std::map<juce::String, Kept>::iterator find(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                                                     const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque,
                                                     bool& made);
        std::map<juce::String, Kept> images;
        std::uint64_t draws = 0;
        int limit = 201;
    };
}
