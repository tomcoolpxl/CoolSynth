// The interface kit (D375, WP01): shaped text and kept images.

#include <algorithm>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/KeptImages.h"
#include "ui/kit/Skin.h"
#include "ui/kit/Text.h"

namespace
{
    using namespace coolsynth::kit;

    // cssFont, a face at a CSS size with CSS letter-spacing, moved into the kit (Fonts.h) by WP04

    /** A run's width as the browser lays it out: letter-spacing after every letter, the last included. */
    float cssWidth(const juce::Font& font, const juce::String& text)
    {
        const float spacing = font.getExtraKerningFactor() * font.getHeight();
        const float trailingInJuce = shapedWidth(font, "I") - shapedWidth(font.withExtraKerningFactor(0.0f), "I");
        return shapedWidth(font, text) + (trailingInJuce > spacing * 0.5f ? 0.0f : spacing);
    }

    /** The slice's lettering, as .sk-etched sets it. */
    struct SliceFonts
    {
        juce::Font cap = cssFont(Face::labelBold, 10.0f, 0.08f);       // .cap
        juce::Font kn = cssFont(Face::labelBold, 9.0f, 0.03f);         // .kn
        juce::Font kv = cssFont(Face::mono, 10.0f);                    // .kv
        juce::Font ty = cssFont(Face::labelBold, 12.0f, 0.08f);        // .ty
        juce::Font more = cssFont(Face::labelBold, 10.5f, 0.08f);      // .more
        juce::Font chip = cssFont(Face::labelBold, 10.0f, 0.08f);      // .chip span
        juce::Font barName = cssFont(Face::labelBold, 10.5f, 0.08f);   // .bar span
        juce::Font barValue = cssFont(Face::mono, 10.0f);              // .bar em
    };

    class KitTests final : public juce::UnitTest
    {
    public:
        KitTests() : juce::UnitTest("Interface kit", "CoolSynth") {}

        void runTest() override
        {
            beginTest("text_kept_shaped_measures_as_juce_measures_it");
            {
                for (const auto& font : { fontOf(Face::labelBold, 10.0f), fontOf(Face::label, 11.0f), fontOf(Face::mono, 11.0f), fontOf(Face::monoBold, 9.0f),
                                          fontOf(Face::title, 13.0f), fontOf(Face::body, 11.0f), fontOf(Face::stencil, 11.0f), cssFont(Face::labelBold, 9.0f, 0.03f), tagFont() })
                    for (const juce::String text : { "WARMTH", "42%", "5.1 kHz", "RESONANCE", "G1", "A CARD, OPEN" })
                    {
                        expectWithinAbsoluteError(shapedWidth(font, text), juce::GlyphArrangement::getStringWidth(font, text), 0.01f);
                        expectWithinAbsoluteError(shapedWidth(font, text), juce::GlyphArrangement::getStringWidth(font, text), 0.01f); // kept
                    }
                // 0.13.0 (D560): the designer's Inter and JetBrains Mono; the title stays Archivo
                expect(fontOf(Face::labelBold, 10.0f).getTypefaceName().startsWith("Inter"), fontOf(Face::labelBold, 10.0f).getTypefaceName());
                expect(fontOf(Face::mono, 10.0f).getTypefaceName().startsWith("JetBrains Mono"), fontOf(Face::mono, 10.0f).getTypefaceName());
                expect(fontOf(Face::title, 10.0f).getTypefaceName().startsWith("Archivo"), fontOf(Face::title, 10.0f).getTypefaceName());
                // beside the browser's widths of the same words (the slice at scale 1), for the report
                const SliceFonts f;
                logMessage("widths, the kit's against the mock-up's: WARMTH " + juce::String(cssWidth(f.kn, "WARMTH"), 2) + " / 39.08, RESONANCE "
                           + juce::String(cssWidth(f.kn, "RESONANCE"), 2) + " / 54.55, 5.1 kHz " + juce::String(cssWidth(f.kv, "5.1 kHz"), 2) + " / 42.00, VA "
                           + juce::String(cssWidth(f.ty, "VA"), 2) + " / 16.56, LADDER " + juce::String(cssWidth(f.ty, "LADDER"), 2) + " / 50.55, 8 MORE "
                           + juce::String(cssWidth(f.more, "8 MORE"), 2) + " / 41.33, RESONANCE (bar) " + juce::String(cssWidth(f.barName, "RESONANCE"), 2)
                           + " / 68.36, A CARD, OPEN " + juce::String(cssWidth(f.cap, "A CARD, OPEN"), 2) + " / 73.72");
                // a tag's box: its lettering's width plus 5 each side; the mock-up's (system-ui bold) for comparison
                logMessage("tags, the kit's box against the mock-up's: G1 " + juce::String(cssWidth(tagFont(), "G1") + 10.0f, 2) + " / 22.88, P1 "
                           + juce::String(cssWidth(tagFont(), "P1") + 10.0f, 2) + " / 21.91, P2 " + juce::String(cssWidth(tagFont(), "P2") + 10.0f, 2) + " / 21.91");
            }

            beginTest("a_kept_image_is_painted_once_per_key_and_scale");
            {
                KeptImages kept;
                int painted = 0;
                const auto paint = [&painted](juce::Graphics& g, juce::Rectangle<float> r) { ++painted; g.fillRect(r); };
                juce::Image target(juce::Image::ARGB, 200, 100, true);
                juce::Graphics g(target);
                kept.draw(g, { 10, 10, 50, 30 }, "plate", 2.0f, paint);
                kept.draw(g, { 10, 10, 50, 30 }, "plate", 2.0f, paint);
                expectEquals(painted, 1);
                kept.draw(g, { 10, 10, 50, 30 }, "plate", 1.75f, paint);
                expectEquals(painted, 2);
                kept.clear();
                kept.draw(g, { 10, 10, 50, 30 }, "plate", 2.0f, paint);
                expectEquals(painted, 3);
            }
        }
    };

    KitTests kitTests;
}
