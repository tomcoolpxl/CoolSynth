#include "ui/kit/Fonts.h"

#include "KitFonts.h"

#include <map>
#include <utility>

namespace coolsynth::kit
{
    namespace
    {
        /** The typefaces and the fonts made from them, kept once (CoolSynth 303's ui/Theme.cpp; a font made anew
            cost some 22 us, D306) and deleted with JUCE's shutdown: plain statics hung the 808 on quitting. */
        struct KeptFonts final : public juce::DeletedAtShutdown
        {
            KeptFonts()
            {
                const auto make = [](const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, static_cast<size_t>(size)); };
                // the 303's table (ui/Theme.cpp, typefaceOf), its head here called title
                // 0.13.0 (D560): the designer's Inter and JetBrains Mono; the title stays Archivo ExtraBold
                typefaces[Face::label] = make(KitFonts::InterMedium_ttf, KitFonts::InterMedium_ttfSize);
                typefaces[Face::labelBold] = make(KitFonts::InterSemiBold_ttf, KitFonts::InterSemiBold_ttfSize);
                typefaces[Face::title] = make(KitFonts::ArchivoExtraBold_ttf, KitFonts::ArchivoExtraBold_ttfSize);
                typefaces[Face::body] = make(KitFonts::InterRegular_ttf, KitFonts::InterRegular_ttfSize);
                typefaces[Face::stencil] = typefaces[Face::labelBold];
                typefaces[Face::mono] = make(KitFonts::JetBrainsMonoRegular_ttf, KitFonts::JetBrainsMonoRegular_ttfSize);
                typefaces[Face::monoBold] = make(KitFonts::JetBrainsMonoMedium_ttf, KitFonts::JetBrainsMonoMedium_ttfSize);
                typefaces[Face::measure] = make(KitFonts::ArchivoSemiCondensedSemiBold_ttf, KitFonts::ArchivoSemiCondensedSemiBold_ttfSize);
                typefaces[Face::measureBold] = make(KitFonts::ArchivoSemiCondensedBold_ttf, KitFonts::ArchivoSemiCondensedBold_ttfSize);
            }

            ~KeptFonts() override { clearSingletonInstance(); }

            std::map<Face, juce::Typeface::Ptr> typefaces;
            std::map<std::pair<int, int>, juce::Font> fonts;

            JUCE_DECLARE_SINGLETON_SINGLETHREADED_INLINE(KeptFonts, false)
        };
    }

    juce::Font fontOf(Face face, float heightInDesignPixels)
    {
        auto* kept = KeptFonts::getInstance();
        const auto key = std::make_pair(static_cast<int>(face), juce::roundToInt(heightInDesignPixels * 100.0f));
        if (const auto found = kept->fonts.find(key); found != kept->fonts.end())
            return found->second;
        const auto font = juce::Font(juce::FontOptions().withTypeface(kept->typefaces[face]).withHeight(heightInDesignPixels));
        kept->fonts.emplace(key, font);
        return font;
    }

    juce::Font cssFont(Face face, float cssPixels, float letterSpacingEm)
    {
        const auto font = fontOf(face, cssPixels / fontOf(face, cssPixels).getHeightToPointsFactor());
        if (letterSpacingEm == 0.0f)
            return font;
        // JUCE's extra kerning is a share of the font's height; CSS's letter-spacing a share of its em
        return font.withExtraKerningFactor(letterSpacingEm * cssPixels / font.getHeight());
    }
}
