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
                // the 303's table (ui/Theme.cpp, typefaceOf): label, labelBold, head (here title), mono, monoBold, body
                typefaces[Face::label] = make(KitFonts::ArchivoSemiCondensedSemiBold_ttf, KitFonts::ArchivoSemiCondensedSemiBold_ttfSize);
                typefaces[Face::labelBold] = make(KitFonts::ArchivoSemiCondensedBold_ttf, KitFonts::ArchivoSemiCondensedBold_ttfSize);
                typefaces[Face::title] = make(KitFonts::ArchivoExtraBold_ttf, KitFonts::ArchivoExtraBold_ttfSize);
                typefaces[Face::body] = make(KitFonts::ArchivoMedium_ttf, KitFonts::ArchivoMedium_ttfSize);
                typefaces[Face::mono] = make(KitFonts::IBMPlexMonoMedium_ttf, KitFonts::IBMPlexMonoMedium_ttfSize);
                typefaces[Face::monoBold] = make(KitFonts::IBMPlexMonoSemiBold_ttf, KitFonts::IBMPlexMonoSemiBold_ttfSize);
                // GAP (WP01, a question for the user): the 303's seventh face is "stencil", ArchivoCondensed-SemiBold;
                // the package names a face bodyMedium instead, which no file of the 303's table is. Until it is
                // settled bodyMedium is Archivo Medium, the 303's body, and the condensed file is embedded unused.
                typefaces[Face::bodyMedium] = typefaces[Face::body];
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
}
