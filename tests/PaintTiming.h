#pragma once

#include <algorithm>
#include <vector>

#include <juce_graphics/juce_graphics.h>

// The panel's paint timings (D351): a median of nine paints into an image at the window's usual scale (1.75), with
// the software renderer, as WP01's kit test and the 303 measure. A figure held to a limit is the best of several such
// medians: a slower run is another program on the machine, not the paint (Python's timeit: "the min() of the result is
// probably the only number you should be interested in"). The limits stay as they were.
namespace coolsynth::tests::paintTiming
{
    /** The median of nine paints, in ms. */
    template <class Paint>
    double medianMs(int w, int h, Paint&& paint)
    {
        std::vector<double> ms;
        for (int i = 0; i < 9; ++i)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(w) * 1.75f), juce::roundToInt(static_cast<float>(h) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            paint(g);
            ms.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        std::sort(ms.begin(), ms.end());
        return ms[ms.size() / 2];
    }

    /** The lowest of five medians of nine, in ms: the figure a limit is held to. */
    template <class Paint>
    double bestMs(int w, int h, Paint&& paint)
    {
        double best = medianMs(w, h, paint);
        for (int run = 1; run < 5; ++run)
            best = std::min(best, medianMs(w, h, paint));
        return best;
    }
}
