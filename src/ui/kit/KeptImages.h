#pragma once

#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>

namespace coolsynth::kit
{
    /** True when the graphics card held the only copy of a picture drawn on it and has lost it (D577): a Direct2D image
        kept without JUCE's copy in main memory, its graphics device gone (a remote session ended, the display adapter
        changed or removed). JUCE's own word for it (juce_Image.h, ImagePixelDataBackupExtensions): main memory out of
        date and no up-to-date copy in graphics memory. Never true for a software image (Mac, Linux, the tests' own). */
    [[nodiscard]] inline bool contentLost(const juce::Image& image)
    {
        if (const auto data = image.getPixelData())
            if (const auto* backup = static_cast<const juce::ImagePixelData&>(*data).getBackupExtensions())
                return backup->needsBackup() && ! backup->canBackup();
        return false;
    }

    /** Still pictures drawn once and kept at the scale they are shown at (CoolSynth 303's drawKept, CoolSynth's
        D306), owned by whoever draws them. A kept image is written to again only by redrawPart. Message thread only.
        D577: kept on the graphics card without JUCE's copy in main memory (making one waited for the card, a third of
        a rack row's picture); a picture whose card copy was lost is drawn anew where it is next drawn. */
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
        /** D577: `part` (in `area`'s units, from its top left) of the image kept for these arguments drawn again, cleared
            first as a new image starts: the same pixels as the whole image made anew, for a change that `part` holds alone
            (the Matrix list's scroll). False, drawing nothing, when no such image is kept. */
        bool redrawPart(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                        const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque, juce::Rectangle<float> part);
        void clear();
        /** At most `count` images are kept; a new one past that drops the one drawn longest ago (WP08: the effects row
            keeps the pictures of its last layouts). */
        void keepAtMost(int count) noexcept { limit = std::max(1, count); }
        [[nodiscard]] int count() const noexcept { return static_cast<int>(images.size()); }
        /** The pixels held by the kept images (four bytes each), for the memory they take. */
        [[nodiscard]] std::int64_t pixels() const;
        /** Tests ("Panel: Direct2D costs"): every kept image drawn anew so far, in every window. */
        static inline int madeForTesting = 0;
        /** Tests: every part drawn again in place so far (redrawPart). */
        static inline int partsRedrawnForTesting = 0;
        /** Tests: every kept image found lost and drawn anew so far. */
        static inline int lostForTesting = 0;
        /** Tests: every image kept now counts as lost on the graphics card at its next use, as after a device is gone. */
        void loseAllForTesting();

    private:
        struct Kept
        {
            juce::Image image;
            std::uint64_t lastDrawn = 0;
            bool lostForTesting = false;
        };
        std::map<juce::String, Kept>::iterator find(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                                                     const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque,
                                                     bool& made);
        static juce::String nameOf(juce::Rectangle<float> area, const juce::String& key, float scale, bool opaque);
        std::map<juce::String, Kept> images;
        std::uint64_t draws = 0;
        int limit = 201;
    };
}
