// The interface kit (D375, WP01): shaped text, kept images, the skin's two palettes, and a picture of every
// primitive laid out as the slice of docs/design/mockups/coolsynth-styles.html, written beside the test program as
// kit-graphite.png and kit-silver.png at twice the size, to lay beside the approved drawings.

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

    /** A face at a CSS size (the em, in px) with CSS letter-spacing in em, as the style sheet gives them. */
    juce::Font cssFont(Face face, float px, float letterSpacingEm = 0.0f)
    {
        const float height = px / fontOf(face, 10.0f).getHeightToPointsFactor();
        auto font = fontOf(face, height);
        return letterSpacingEm == 0.0f ? font : font.withExtraKerningFactor(letterSpacingEm * px / height);
    }

    /** A run's width as the browser lays it out: letter-spacing after every letter, the last included. */
    float cssWidth(const juce::Font& font, const juce::String& text)
    {
        const float spacing = font.getExtraKerningFactor() * font.getHeight();
        const float trailingInJuce = shapedWidth(font, "I") - shapedWidth(font.withExtraKerningFactor(0.0f), "I");
        return shapedWidth(font, text) + (trailingInJuce > spacing * 0.5f ? 0.0f : spacing);
    }

    /** A line of text as CSS sets it: the font's ascent and descent centred in a line box, from its left. */
    void line(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float x, float top, float height)
    {
        g.setFont(font);
        g.setColour(colour);
        shapedText(g, text, juce::Rectangle<float>(x, top, 1000.0f, height), juce::Justification::centredLeft, false);
    }

    void lineCentred(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float centreX, float top, float height)
    {
        line(g, font, colour, text, centreX - cssWidth(font, text) * 0.5f, top, height);
    }

    void lineRight(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float right, float top, float height)
    {
        line(g, font, colour, text, right - cssWidth(font, text), top, height);
    }

    juce::Path svgPath(const juce::String& d) { return juce::Drawable::parseSVGPath(d); }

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

    struct KnobAt
    {
        float x, y, size; // the knob's box (.kb) in the slice
        float value;
        juce::String name, shown;
        juce::Colour band;
        bool macro;
        std::vector<Ring> rings;
        std::optional<float> live;
    };

    /** The slice of coolsynth-styles.html, every place measured from the page at scale 1 (headless Edge, 1180 wide). */
    struct Slice
    {
        static constexpr float width = 1180.0f, height = 258.0f;

        enum class Part { still, moving, both };

        explicit Slice(const Skin& s) : skin(s)
        {
            const auto& p = skin.colours;
            knobs = {
                { 30, 48, 58, 0.42f, "Warmth", "42%", p.macro[0], true, {}, {} },
                { 108, 48, 58, 0.2f, "Thickness", "20%", p.macro[1], true, {}, {} },
                { 186, 48, 58, 0.0f, "Tail", "0%", p.macro[2], true, {}, {} },
                { 440, 73.08f, 44, 0.67f, "Shape", "Saw", p.valueBand, false, {}, {} },
                { 492, 73.08f, 44, 1.0f, "Unison", "7", p.valueBand, false, {}, {} },
                { 544, 73.08f, 44, 0.25f, "Detune", "50 ct", p.valueBand, false, { { p.macro[1], 0.25f, 0.40f } }, 0.31f },
                { 596, 73.08f, 44, 0.85f, "Level", "85%", p.valueBand, false, {}, {} },
                { 778, 73.08f, 44, 0.78f, "Cutoff", "5.1 kHz", p.valueBand, false, { { p.macro[0], 0.78f, 0.43f } }, 0.63f },
                { 830, 73.08f, 44, 0.05f, "Resonance", "5%", p.valueBand, false, {}, {} },
                { 882, 73.08f, 44, 0.0f, "Mode", "LP24", p.valueBand, false, {}, {} },
                { 934, 73.08f, 44, 0.0f, "Drive", "0.0 dB", p.valueBand, false, {}, {} },
            };
        }

        static juce::Point<float> centreOf(const KnobAt& k)
        {
            const float boxWidth = k.size > 50.0f ? k.size + 14.0f : k.size + 4.0f;
            return { k.x + boxWidth * 0.5f, k.y + k.size * 0.5f };
        }

        void paint(juce::Graphics& g, Part part) const
        {
            if (part != Part::moving)
                paintStill(g);
            if (part != Part::still)
                for (const auto& k : knobs)
                    drawKnobMoving(g, skin, centreOf(k), { k.size, k.value, k.band, k.macro }, juce::Span<const Ring>(k.rings.data(), k.rings.size()), k.live);
        }

        void paintStill(juce::Graphics& g) const
        {
            const auto& p = skin.colours;
            const auto frame = juce::Rectangle<float>(0, 0, width, height);
            drawPanel(g, skin, frame);
            {
                // .traces: viewBox 1148 by 300 stretched over the frame's inside
                juce::Graphics::ScopedSaveState s(g);
                const auto inside = frame.reduced(1.0f);
                g.reduceClipRegion(inside.toNearestInt());
                g.addTransform(juce::AffineTransform::scale(inside.getWidth() / 1148.0f, inside.getHeight() / 300.0f).translated(inside.getX(), inside.getY()));
                auto lines = svgPath("M0 22 H250 V8 H520 M0 286 H330 V296 H760 V282 H1148 M600 8 H900 V20 H1148 M8 60 V250");
                for (const auto pad : { juce::Point<float>(250, 22), juce::Point<float>(330, 286), juce::Point<float>(900, 20), juce::Point<float>(760, 282), juce::Point<float>(8, 60) })
                    lines.addEllipse(pad.x - 3.5f, pad.y - 3.5f, 7.0f, 7.0f);
                drawTraces(g, skin, lines);
            }

            // the captions
            const auto cap = [&](const juce::String& t, float x, float y) { line(g, fonts.cap, p.dim, t.toUpperCase(), x, y, 10.0f); };
            cap("Macros", 17, 17);
            cap("Sources", 17, 150.84f);
            cap("A card, open", 331, 17);
            cap("A card, compact", 331, 161);
            cap("A filter with a macro on it", 669, 17);
            cap("The same, compact", 669, 161);

            // the macro strip and every knob's still part, name and value
            drawPlate(g, skin, { 17, 37, 300, 103.84f }, false, true);
            drawPlate(g, skin, { 331, 37, 324, 114 }, true);
            drawPlate(g, skin, { 669, 37, 324, 114 }, true);
            for (const auto& k : knobs)
            {
                const auto c = centreOf(k);
                drawKnobStill(g, skin, c, { k.size, k.value, k.band, k.macro });
                const float nameTop = k.y + k.size + 1.0f;
                lineCentred(g, fonts.kn, p.ink, k.name.toUpperCase(), c.x, nameTop, 9.0f * 1.15f);
                lineCentred(g, fonts.kv, p.number, k.shown, c.x, nameTop + 9.0f * 1.15f + 1.0f, 10.0f * 1.15f);
            }

            // the chips
            struct ChipAt { float x; juce::String name; juce::Colour colour; const char* d; bool inUse; };
            for (const auto& c : { ChipAt { 17, "Env 1", p.envelope, "M4 36 L16 6 L40 14 L68 14 L92 36", true },
                                   ChipAt { 119, "LFO 1", p.lfo, "M0 20 C12 -6 36 -6 48 20 C60 46 84 46 96 20", true },
                                   ChipAt { 221, "LFO 2", p.lfo, "M4 20 H92", false } })
            {
                const auto box = juce::Rectangle<float>(c.x, 170.84f, 96, 58);
                drawChip(g, skin, box, c.colour, c.inUse);
                {
                    juce::Graphics::ScopedSaveState s(g);
                    g.reduceClipRegion(box.reduced(1.0f).toNearestInt());
                    g.setColour(c.inUse ? c.colour : p.line); // .chip.off path: --track
                    g.strokePath(svgPath(c.d), juce::PathStrokeType(2.0f), juce::AffineTransform::scale(94.0f / 96.0f, 1.0f).translated(box.getX() + 1.0f, box.getY() + 1.0f));
                }
                lineCentred(g, fonts.chip, c.inUse ? p.ink : p.dim, c.name.toUpperCase(), box.getX() + 48.0f, box.getY() + 42.0f, 10.0f);
            }

            // the open cards' heads and little screens
            const auto head = [&](float x, const juce::String& code, juce::Colour colour, const juce::String& type, const juce::String& more) {
                const float tagWidth = cssWidth(tagFont(), code) + 10.0f;
                drawTag(g, skin, { x + 9.0f, 42.5f, tagWidth, 16.0f }, code, colour);
                const float tyX = x + 9.0f + tagWidth + 7.0f;
                const auto shownType = type.toUpperCase();
                line(g, fonts.ty, p.ink, shownType, tyX, 44.5f, 12.0f);
                drawLamp(g, skin, { tyX + cssWidth(fonts.ty, shownType) + 7.0f + 3.5f, 50.5f }, true);
                lineRight(g, fonts.more, p.dim, more.toUpperCase(), x + 324.0f - 9.0f, 45.25f, 10.5f);
            };
            head(331, "G1", p.source, "VA", "8 more");
            head(669, "P2", p.filter, "Ladder", "4 more");
            const auto screen = [&](float x, juce::Colour colour, const char* d, bool fill) {
                const auto box = juce::Rectangle<float>(x, 72, 96, 70);
                drawScreen(g, skin, box);
                juce::Graphics::ScopedSaveState s(g);
                juce::Path clip;
                clip.addRoundedRectangle(box, 4.0f);
                g.reduceClipRegion(clip);
                const auto at = juce::AffineTransform::translation(box.getX(), box.getY());
                if (fill)
                {
                    g.setColour(colour.withAlpha(0.18f));
                    g.fillPath(svgPath(juce::String(d) + " V70 H2 Z"), at);
                }
                g.setColour(colour);
                g.strokePath(svgPath(d), juce::PathStrokeType(2.0f), at);
            };
            screen(340, p.source, "M2 50 L24 18 L24 50 L46 18 L46 50 L68 18 L68 50 L90 18", false);
            screen(678, p.filter, "M2 30 H54 C62 30 62 20 67 20 C74 20 76 58 94 64", true);

            // the compact cards
            struct BarAt { juce::String name, shown; float value; std::optional<Ring> ring; };
            const auto compact = [&](float x, const juce::String& code, const juce::String& type, std::initializer_list<BarAt> bars) {
                drawPlate(g, skin, { x, 181, 324, 60 }, false);
                drawTag(g, skin, { x + 9.0f, 194.5f, cssWidth(tagFont(), code) + 10.0f, 16.0f }, code, p.filter);
                line(g, fonts.ty, p.ink, type.toUpperCase(), x + 9.0f, 215.5f, 12.0f);
                int i = 0;
                for (const auto& b : bars)
                {
                    const auto box = juce::Rectangle<float>(x + 101.0f + static_cast<float>(i % 2) * 109.0f, 190.0f + static_cast<float>(i / 2) * 23.0f, 105, 19);
                    drawBar(g, skin, box, b.value, b.ring);
                    juce::Graphics::ScopedSaveState s(g);
                    g.reduceClipRegion(box.reduced(1.0f).toNearestInt());
                    line(g, fonts.barName, p.ink, b.name.toUpperCase(), box.getX() + 6.0f, box.getY() + 1.0f, 17.0f);
                    lineRight(g, fonts.barValue, p.number, b.shown, box.getRight() - 6.0f, box.getY() + 1.0f, 17.0f);
                    ++i;
                }
            };
            compact(331, "P1", "SVF", { { "Cutoff", "120 Hz", 0.26f, {} }, { "Resonance", "10%", 0.1f, {} }, { "Mode", "HP", 0.17f, {} }, { "Drive", "0.0 dB", 0.0f, {} } });
            compact(669, "P2", "Ladder", { { "Cutoff", "5.1 kHz", 0.78f, Ring { p.macro[0], 0.43f, 0.78f } }, { "Resonance", "5%", 0.05f, {} },
                                           { "Mode", "LP24", 0.0f, {} }, { "Drive", "0.0 dB", 0.0f, {} } });
        }

        const Skin& skin;
        SliceFonts fonts;
        std::vector<KnobAt> knobs;
    };

    juce::File besideTheProgram() { return juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory(); }

    void writePng(const juce::Image& image, const juce::File& file)
    {
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }

    /** The median of nine paints, in ms, into an image at the window's usual scale (1.75), with the software renderer. */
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

    class KitTests final : public juce::UnitTest
    {
    public:
        KitTests() : juce::UnitTest("Kit", "CoolSynth") {}

        void runTest() override
        {
            beginTest("text_kept_shaped_measures_as_juce_measures_it");
            {
                for (const auto& font : { fontOf(Face::labelBold, 10.0f), fontOf(Face::label, 11.0f), fontOf(Face::mono, 11.0f), fontOf(Face::monoBold, 9.0f),
                                          fontOf(Face::title, 13.0f), fontOf(Face::body, 11.0f), cssFont(Face::labelBold, 9.0f, 0.03f), tagFont() })
                    for (const juce::String text : { "WARMTH", "42%", "5.1 kHz", "RESONANCE", "G1", "A CARD, OPEN" })
                    {
                        expectWithinAbsoluteError(shapedWidth(font, text), juce::GlyphArrangement::getStringWidth(font, text), 0.01f);
                        expectWithinAbsoluteError(shapedWidth(font, text), juce::GlyphArrangement::getStringWidth(font, text), 0.01f); // kept
                    }
                expect(fontOf(Face::labelBold, 10.0f).getTypefaceName().startsWith("Archivo"), fontOf(Face::labelBold, 10.0f).getTypefaceName());
                expect(fontOf(Face::mono, 10.0f).getTypefaceName().startsWith("IBM Plex Mono"), fontOf(Face::mono, 10.0f).getTypefaceName());
                // beside the browser's widths of the same words (the slice at scale 1), for the report
                const SliceFonts f;
                logMessage("widths, the kit's against the mock-up's: WARMTH " + juce::String(cssWidth(f.kn, "WARMTH"), 2) + " / 39.08, RESONANCE "
                           + juce::String(cssWidth(f.kn, "RESONANCE"), 2) + " / 54.55, 5.1 kHz " + juce::String(cssWidth(f.kv, "5.1 kHz"), 2) + " / 42.00, VA "
                           + juce::String(cssWidth(f.ty, "VA"), 2) + " / 16.56, LADDER " + juce::String(cssWidth(f.ty, "LADDER"), 2) + " / 50.55, 8 MORE "
                           + juce::String(cssWidth(f.more, "8 MORE"), 2) + " / 41.33, RESONANCE (bar) " + juce::String(cssWidth(f.barName, "RESONANCE"), 2)
                           + " / 68.36, G1 (tag) " + juce::String(cssWidth(tagFont(), "G1"), 2) + " / 12.88, A CARD, OPEN " + juce::String(cssWidth(f.cap, "A CARD, OPEN"), 2) + " / 73.72");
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

            beginTest("the_contrast_lifter_keeps_the_picked_lettering");
            {
                // the 303's strengthen runs as a palette is made; the inks as picked already stand 4.5:1 on their grounds
                const auto dark = graphite(), light = silver();
                expect(dark.ink == juce::Colour(0xffe9e4d8) && dark.dim == juce::Colour(0xff9a917f) && dark.number == juce::Colour(0xffe8a15c) && dark.onTag == juce::Colour(0xff1a120c),
                       "graphite: " + dark.ink.toDisplayString(false) + " " + dark.dim.toDisplayString(false) + " " + dark.number.toDisplayString(false) + " " + dark.onTag.toDisplayString(false));
                expect(light.ink == juce::Colour(0xff16181b) && light.dim == juce::Colour(0xff41464d) && light.number == juce::Colour(0xff9a4a06) && light.onTag == juce::Colour(0xff1a120c),
                       "silver: " + light.ink.toDisplayString(false) + " " + light.dim.toDisplayString(false) + " " + light.number.toDisplayString(false) + " " + light.onTag.toDisplayString(false));
            }

            beginTest("the_slice_drawn_in_both_themes");
            {
                for (const auto& [themeName, palette] :{ std::pair { juce::String("graphite"), graphite() }, std::pair { juce::String("silver"), silver() } })
                {
                    Skin skin;
                    skin.colours = palette;
                    auto slice = std::make_unique<Slice>(skin);
                    juce::Image image(juce::Image::ARGB, juce::roundToInt(Slice::width * 2.0f), juce::roundToInt(Slice::height * 2.0f), true, juce::SoftwareImageType());
                    {
                        juce::Graphics g(image);
                        g.addTransform(juce::AffineTransform::scale(2.0f));
                        g.fillAll(skin.colours.desk);
                        slice->paint(g, Slice::Part::both);
                    }
                    const auto file = besideTheProgram().getChildFile("kit-" + themeName + ".png");
                    writePng(image, file);
                    expect(file.existsAsFile(), file.getFullPathName());
                    logMessage("wrote " + file.getFullPathName());
                }
            }

            beginTest("what_the_kit_costs_to_draw");
            {
                // The software renderer at 175 %, as the 303 measures its paints (D351), median of nine.
                Skin skin;
                skin.colours = graphite();
                auto slice = std::make_unique<Slice>(skin);
                const auto& cutoff = slice->knobs[7]; // two rings below
                const std::vector<Ring> rings { { skin.colours.macro[0], 0.78f, 0.43f }, { skin.colours.macro[1], 0.78f, 0.9f } };
                const auto knob = [&](juce::Graphics& g) {
                    drawKnobMoving(g, skin, { 32.0f, 32.0f }, { cutoff.size, cutoff.value, cutoff.band, false }, juce::Span<const Ring>(rings.data(), rings.size()), 0.63f);
                };
                const auto warm = [&](juce::Graphics& g) { slice->paint(g, Slice::Part::both); };
                medianMs(64, 64, knob); // warm the fonts, the shapes and the code once
                medianMs(static_cast<int>(Slice::width), static_cast<int>(Slice::height), warm);
                const double knobMs = medianMs(64, 64, knob);
                const double stillMs = medianMs(static_cast<int>(Slice::width), static_cast<int>(Slice::height), [&](juce::Graphics& g) { slice->paint(g, Slice::Part::still); });
                const double movingMs = medianMs(static_cast<int>(Slice::width), static_cast<int>(Slice::height), [&](juce::Graphics& g) { slice->paint(g, Slice::Part::moving); });
                const double wholeMs = medianMs(static_cast<int>(Slice::width), static_cast<int>(Slice::height), warm);
                // as the architecture puts a section together: its still part a kept image, the moving parts drawn over it
                KeptImages kept;
                const auto frame = [&](juce::Graphics& g) {
                    kept.draw(g, { 0, 0, Slice::width, Slice::height }, "slice", 1.75f, [&](juce::Graphics& c, juce::Rectangle<float>) { slice->paint(c, Slice::Part::still); });
                    slice->paint(g, Slice::Part::moving);
                };
                const double keptMs = medianMs(static_cast<int>(Slice::width), static_cast<int>(Slice::height), frame);
                logMessage("draw, ms (median of 9, software renderer at 175 %): a moving knob with two rings " + juce::String(knobMs, 3) + "; the slice still "
                           + juce::String(stillMs, 2) + ", moving " + juce::String(movingMs, 2) + ", both " + juce::String(wholeMs, 2)
                           + "; the still part from a kept image with the moving parts over it " + juce::String(keptMs, 2));
                {
                    // by primitive, one of each
                    const auto W = static_cast<int>(Slice::width), H = static_cast<int>(Slice::height);
                    const SliceFonts& f = slice->fonts;
                    juce::String parts;
                    const auto add = [&](const char* n, double v) { parts << n << " " << juce::String(v, 3) << ", "; };
                    add("panel", medianMs(W, H, [&](juce::Graphics& g) { drawPanel(g, skin, { 0, 0, Slice::width, Slice::height }); }));
                    add("plate", medianMs(W, H, [&](juce::Graphics& g) { drawPlate(g, skin, { 331, 37, 324, 114 }, true); }));
                    add("chip", medianMs(W, H, [&](juce::Graphics& g) { drawChip(g, skin, { 17, 170.84f, 96, 58 }, skin.colours.lfo, true); }));
                    add("knob still", medianMs(W, H, [&](juce::Graphics& g) { drawKnobStill(g, skin, { 66, 77 }, { 58, 0.42f, skin.colours.macro[0], true }); }));
                    add("bar", medianMs(W, H, [&](juce::Graphics& g) { drawBar(g, skin, { 432, 190, 105, 19 }, 0.26f, {}); }));
                    add("screen", medianMs(W, H, [&](juce::Graphics& g) { drawScreen(g, skin, { 340, 72, 96, 70 }); }));
                    add("tag", medianMs(W, H, [&](juce::Graphics& g) { drawTag(g, skin, { 340, 42.5f, 22.88f, 16 }, "G1", skin.colours.source); }));
                    add("a word", medianMs(W, H, [&](juce::Graphics& g) { line(g, f.kn, skin.colours.ink, "RESONANCE", 826.73f, 118.08f, 10.35f); }));
                    logMessage("by primitive, ms: " + parts);
                }
                expect(knobMs < 0.3,"a moving knob with two rings: " + juce::String(knobMs, 3) + " ms, over 0.3");
                expect(wholeMs < 10.0, "the whole slice still and moving: " + juce::String(wholeMs, 2) + " ms, over 10");
            }
        }
    };

    KitTests kitTests;
}
