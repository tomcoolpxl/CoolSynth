#include "ui/kit/KeptImages.h"

namespace coolsynth::kit
{
    juce::String KeptImages::nameOf(juce::Rectangle<float> area, const juce::String& key, float scale, bool opaque)
    {
        return key + "|" + juce::String(area.getWidth(), 1) + "x" + juce::String(area.getHeight(), 1) + "@" + juce::String(scale, 3) + (opaque ? "|rgb" : "");
    }

    std::map<juce::String, KeptImages::Kept>::iterator KeptImages::find(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                                                                        const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint,
                                                                        bool opaque, bool& made)
    {
        const float scale = std::max(1.0f, pixelScale);
        const auto name = nameOf(area, key, scale, opaque);
        auto found = images.find(name);
        if (found != images.end() && (found->second.lostForTesting || contentLost(found->second.image)))
        {
            // its only copy was on a graphics device that is gone: drawn anew below (D577)
            ++lostForTesting;
            images.erase(found);
            found = images.end();
        }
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
            // D577: no copy back to main memory after drawing (JUCE waits for the graphics card to make it); a lost
            // picture is found by contentLost and drawn anew. A software image has no such copy: nothing changes there
            (void) image.setBackupEnabled(false);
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

    bool KeptImages::redrawPart(juce::Rectangle<float> area, const juce::String& key, float pixelScale,
                                const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint, bool opaque, juce::Rectangle<float> part)
    {
        const float scale = std::max(1.0f, pixelScale);
        const auto found = images.find(nameOf(area, key, scale, opaque));
        if (found == images.end() || found->second.lostForTesting || contentLost(found->second.image))
            return false;
        auto& image = found->second.image;
        // the part's whole pixels, cleared as a new image starts (transparent; an opaque one's black), then drawn as the
        // whole picture is: inside them the same pixels as a picture made anew
        const auto pixels = (part * scale).getSmallestIntegerContainer().getIntersection(image.getBounds());
        if (pixels.isEmpty())
            return true;
        {
            juce::Graphics c(image);
            c.reduceClipRegion(pixels);
            c.getInternalContext().setFill(juce::Colours::transparentBlack);
            c.getInternalContext().fillRect(pixels, true);
            c.addTransform(juce::AffineTransform::scale(scale));
            paint(c, area.withPosition(0.0f, 0.0f));
        }
        ++partsRedrawnForTesting;
        found->second.lastDrawn = ++draws;
        return true;
    }

    void KeptImages::clear() { images.clear(); }

    std::int64_t KeptImages::pixels() const
    {
        std::int64_t n = 0;
        for (const auto& [name, kept] : images)
            n += static_cast<std::int64_t>(kept.image.getWidth()) * kept.image.getHeight();
        return n;
    }

    void KeptImages::loseAllForTesting()
    {
        for (auto& [name, kept] : images)
            kept.lostForTesting = true;
    }
}
