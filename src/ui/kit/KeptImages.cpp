#include "ui/kit/KeptImages.h"

namespace coolsynth::kit
{
    void KeptImages::draw(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                          const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque)
    {
        const float scale = std::max(1.0f, pixelScale);
        const auto name = key + "|" + juce::String(area.getWidth(), 1) + "x" + juce::String(area.getHeight(), 1) + "@" + juce::String(scale, 3)
                          + (opaque ? "|rgb" : "");
        auto found = images.find(name);
        if (found == images.end())
        {
            if (images.size() > 200)
                images.clear(); // a bound, should the window's scale keep changing
            juce::Image image(opaque ? juce::Image::RGB : juce::Image::ARGB, std::max(1, juce::roundToInt(area.getWidth() * scale)),
                              std::max(1, juce::roundToInt(area.getHeight() * scale)), true);
            {
                juce::Graphics c(image);
                c.addTransform(juce::AffineTransform::scale(scale));
                paint(c, area.withPosition(0.0f, 0.0f));
            }
            found = images.emplace(name, image).first;
        }
        g.drawImageTransformed(found->second, juce::AffineTransform::scale(1.0f / scale).translated(area.getX(), area.getY()));
    }

    void KeptImages::clear() { images.clear(); }
}
