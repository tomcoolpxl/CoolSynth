#include "ui/kit/KeptImages.h"

namespace coolsynth::kit
{
    std::map<juce::String, KeptImages::Kept>::iterator KeptImages::find(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                                                                        const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint,
                                                                        bool opaque, bool& made)
    {
        const float scale = std::max(1.0f, pixelScale);
        const auto name = key + "|" + juce::String(area.getWidth(), 1) + "x" + juce::String(area.getHeight(), 1) + "@" + juce::String(scale, 3)
                          + (opaque ? "|rgb" : "");
        auto found = images.find(name);
        made = found == images.end();
        if (made)
        {
            ++madeForTesting;
            // a bound, should the window's scale keep changing: the one drawn longest ago goes
            while (! images.empty() && static_cast<int>(images.size()) >= limit)
                images.erase(std::min_element(images.begin(), images.end(),
                                              [](const auto& a, const auto& b) { return a.second.lastDrawn < b.second.lastDrawn; }));
            juce::Image image(opaque ? juce::Image::RGB : juce::Image::ARGB, std::max(1, juce::roundToInt(area.getWidth() * scale)),
                              std::max(1, juce::roundToInt(area.getHeight() * scale)), true);
            {
                juce::Graphics c(image);
                c.addTransform(juce::AffineTransform::scale(scale));
                paint(c, area.withPosition(0.0f, 0.0f));
            }
            found = images.emplace(name, Kept { image, 0 }).first;
        }
        found->second.lastDrawn = ++draws;
        return found;
    }

    void KeptImages::draw(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                          const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque)
    {
        bool made = false;
        const auto found = find(area, key, pixelScale, paint, opaque, made);
        const float scale = std::max(1.0f, pixelScale);
        g.drawImageTransformed(found->second.image, juce::AffineTransform::scale(1.0f / scale).translated(area.getX(), area.getY()));
    }

    bool KeptImages::make(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                          const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque)
    {
        bool made = false;
        (void) find(area, key, pixelScale, paint, opaque, made);
        return made;
    }

    void KeptImages::clear() { images.clear(); }
}
