#pragma once

#include <unordered_map>
#include <utility>

#include <juce_graphics/juce_graphics.h>

/*
    Text shaped once and kept, as CoolSynth 808's src/ui/Text.h and 303's ui/Text.h (CoolSynth's D306). JUCE shapes a
    string each time it draws or measures it (40 to 140 us a time), and the panel draws a few hundred words a paint.
    Drawing a kept shape costs about 5 us. The panel draws and measures its words through these; they place the words
    exactly as Graphics::drawText does, and hand a word too wide for its box to drawText, which cuts it as before.
    Message thread only.

    The lettering's grade (silver, TODO 42): dark letters on a light ground look thinner than light on dark. A variable
    font's grade axis adds weight without changing widths; the kit's faces are static, so the grade is drawn: each word's
    outline, widened by the grade in ems (half each side), over its glyphs. The advances, the places and the line boxes
    are unchanged, so nothing moves (D406). Zero: the glyphs alone.
*/
namespace coolsynth::kit
{
    namespace detail
    {
        struct Shaped
        {
            juce::GlyphArrangement glyphs;
            juce::Rectangle<float> box; // with the font's ascent and descent, as justifyGlyphs measures it
            float em = 0.0f;            // the font's em in its pixels
            mutable juce::Path graded;  // the outline widened by the grade, made the first time it is drawn
            mutable float gradedFor = 0.0f;
        };

        inline float& letteringGrade() noexcept
        {
            static float grade = 0.0f;
            return grade;
        }

        /** The next word's ink is dark (set by wordInk, taken by the word): only dark letters, on a light ground, get
            the grade; light letters on silver's dark glass and screens stay as on graphite. */
        inline bool& darkInk() noexcept
        {
            static bool dark = false;
            return dark;
        }

        /** The kept shapes, deleted with JUCE's shutdown: as a plain static they outlived JUCE's fonts, and the
            program hung on quitting. */
        struct ShapedCache final : public juce::DeletedAtShutdown
        {
            std::unordered_map<juce::String, Shaped> map;
            ~ShapedCache() override { clearSingletonInstance(); }
            JUCE_DECLARE_SINGLETON_SINGLETHREADED_INLINE(ShapedCache, false)
        };

        inline const Shaped& shapedOf(const juce::Font& font, const juce::String& text)
        {
            auto& cache = ShapedCache::getInstance()->map;
            const auto key = text + juce::String::charToString(0x1f)
                           + juce::String::toHexString(static_cast<juce::pointer_sized_int>(reinterpret_cast<std::uintptr_t>(font.getTypefacePtr().get())))
                           + "|" + juce::String(font.getHeight(), 4) + "|" + juce::String(font.getExtraKerningFactor(), 4)
                           + "|" + juce::String(font.getHorizontalScale(), 4);
            if (const auto found = cache.find(key); found != cache.end())
                return found->second;
            if (cache.size() > 4000) // a bound, should text ever change without end
                cache.clear();
            Shaped s;
            s.glyphs.addLineOfText(font, text, 0.0f, 0.0f);
            s.box = s.glyphs.getBoundingBox(0, -1, true);
            s.em = font.getHeight() * font.getHeightToPointsFactor();
            return cache.emplace(key, std::move(s)).first->second;
        }

        /** The word's outline widened by the grade, kept with its shape. */
        inline const juce::Path& gradedOf(const Shaped& s, float grade)
        {
            if (s.gradedFor != grade)
            {
                juce::Path outline;
                s.glyphs.createPath(outline);
                s.graded.clear();
                juce::PathStrokeType(grade * s.em, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath(s.graded, outline);
                s.gradedFor = grade;
            }
            return s.graded;
        }
    }

    /** The lettering's grade in ems, for every word drawn after it (the board sets it with its theme). */
    inline void setLetteringGrade(float em) noexcept { detail::letteringGrade() = juce::jmax(0.0f, em); }
    [[nodiscard]] inline float letteringGrade() noexcept { return detail::letteringGrade(); }
    /** Silver's grade: what brings its dark lettering's weight, as the eye grades grey (CIE L*), to graphite's light
        lettering's on the panel's pictures (0.84 to 0.89 of it with none, 0.99 to 1.01 with this; one weight step of
        Archivo SemiCondensed adds about 0.013 em to a stem). Adobe and Material lower the grade of light-on-dark
        type for the same reason; here the dark-on-light is raised, as the panel was drawn on graphite. */
    inline constexpr float silverLetteringGrade = 0.026f;

    /** g.setColour for the next word drawn: a dark ink takes the lettering's grade (a word drawn without it never does). */
    inline void wordInk(juce::Graphics& g, juce::Colour ink)
    {
        g.setColour(ink);
        detail::darkInk() = ink.getPerceivedBrightness() < 0.5f;
    }

    /** As g.drawText(text, area, justification, ellipses) in the current font and colour, from the kept shape. */
    inline void shapedText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification justification, bool ellipses = true)
    {
        const bool dark = std::exchange(detail::darkInk(), false);
        if (text.isEmpty() || ! area.intersects(g.getClipBounds().toFloat()))
            return;
        const auto& s = detail::shapedOf(g.getCurrentFont(), text);
        if (s.box.getWidth() > area.getWidth() + 0.01f)
        {
            g.drawText(text, area, justification, ellipses);
            return;
        }
        const auto delta = justification.appliedToRectangle(s.box, area).getPosition() - s.box.getPosition();
        s.glyphs.draw(g, juce::AffineTransform::translation(delta));
        if (const auto grade = detail::letteringGrade(); dark && grade > 0.0f)
            g.fillPath(detail::gradedOf(s, grade), juce::AffineTransform::translation(delta));
    }

    inline void shapedText(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, juce::Justification justification, bool ellipses = true)
    {
        shapedText(g, text, area.toFloat(), justification, ellipses);
    }

    inline void shapedText(juce::Graphics& g, const juce::String& text, int x, int y, int w, int h, juce::Justification justification, bool ellipses = true)
    {
        shapedText(g, text, juce::Rectangle<int>(x, y, w, h).toFloat(), justification, ellipses);
    }

    /** As GlyphArrangement::getStringWidth, from the kept shape. */
    inline float shapedWidth(const juce::Font& font, const juce::String& text)
    {
        return text.isEmpty() ? 0.0f : detail::shapedOf(font, text).box.getWidth();
    }
}
