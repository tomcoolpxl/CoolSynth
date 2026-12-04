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

    // cssFont, a face at a CSS size with CSS letter-spacing, moved into the kit (Fonts.h) by WP04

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
                expect(fontOf(Face::labelBold, 10.0f).getTypefaceName().startsWith("Archivo"), fontOf(Face::labelBold, 10.0f).getTypefaceName());
                expect(fontOf(Face::mono, 10.0f).getTypefaceName().startsWith("IBM Plex Mono"), fontOf(Face::mono, 10.0f).getTypefaceName());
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

            beginTest("every_palette_colour_is_the_one_picked");
            {
                // A colour the user picked is never changed (the user, WP01): each as the mock-ups give it, byte for byte.
                using C = juce::Colour;
                struct Picked { const char* name; C graphite, silver; };
                const auto dark = graphite(), light = silver();
                const auto field = [](const Palette& p, const juce::String& n) -> C {
                    if (n == "desk") return p.desk; if (n == "panel") return p.panel; if (n == "panelEdge") return p.panelEdge; if (n == "panelLit") return p.panelLit;
                    if (n == "plate") return p.plate; if (n == "strip") return p.strip; if (n == "plateEdge") return p.plateEdge; if (n == "line") return p.line;
                    if (n == "ink") return p.ink; if (n == "dim") return p.dim; if (n == "number") return p.number; if (n == "screen") return p.screen;
                    if (n == "barGround") return p.barGround; if (n == "barFill") return p.barFill; if (n == "knobLit") return p.knobLit; if (n == "knobMid") return p.knobMid;
                    if (n == "knobDark") return p.knobDark; if (n == "knobEdge") return p.knobEdge; if (n == "pointer") return p.pointer; if (n == "live") return p.live;
                    if (n == "tick") return p.tick; if (n == "paleLine") return p.paleLine; if (n == "trace") return p.trace; if (n == "lampOn") return p.lampOn;
                    if (n == "lampOff") return p.lampOff; if (n == "onTag") return p.onTag; if (n == "source") return p.source; if (n == "filter") return p.filter;
                    if (n == "effect") return p.effect; if (n == "valueBand") return p.valueBand; if (n == "macro1") return p.macro[0]; if (n == "macro2") return p.macro[1];
                    if (n == "macro3") return p.macro[2]; if (n == "macro4") return p.macro[3]; if (n == "macro5") return p.macro[4];
                    if (n == "macro6") return p.macro[5]; if (n == "macro7") return p.macro[6]; if (n == "macro8") return p.macro[7];
                    if (n == "envelope") return p.envelope; if (n == "lfo") return p.lfo; if (n == "barTint") return p.barTint;
                    return {};
                };
                const Picked picked[] = {
                    { "desk", C(0xff0b0c0e), C(0xff0b0c0e) }, { "panel", C(0xff26272a), C(0xffc3c6c9) }, { "panelEdge", C(0xff0d0d0e), C(0xff7c8187) },
                    { "panelLit", C(0xff3a3b3f), juce::Colours::white.withAlpha(0.6f) }, { "plate", C(0xff1b1c1f), C(0xffe2e4e6) }, { "strip", C(0xff1f2023), C(0xffd5d8db) },
                    { "plateEdge", C(0xff3a362f), C(0xff8a8f95) }, { "line", C(0xff3a362f), C(0xff8a8f95) }, { "ink", C(0xffe9e4d8), C(0xff16181b) },
                    { "dim", C(0xff9a917f), C(0xff41464d) }, { "number", C(0xffe8a15c), C(0xff9a4a06) }, { "screen", C(0xff0e0e0f), C(0xff0e0e0f) },
                    { "barGround", C(0xff0e0e0f), C(0xfff1f2f3) }, { "barFill", C(0xff4a4438), C(0xffbcc0c5) }, { "knobLit", C(0xff3b3b3d), C(0xff3b3b3d) },
                    { "knobMid", C(0xff161617), C(0xff161617) }, { "knobDark", C(0xff0a0a0a), C(0xff0a0a0a) }, { "knobEdge", C(0xff050505), C(0xff050505) },
                    { "pointer", C(0xfff4f1ea), C(0xfff4f1ea) }, { "live", C(0xfff4f1ea), C(0xff16181b) }, { "tick", C(0xffb9ad94), C(0xff5d6268) },
                    { "paleLine", C(0xffb9ad94), C(0xff5d6268) }, { "trace", C(0xff8a6f45), C(0xff8f949a) }, { "lampOn", C(0xffff3b28), C(0xffff3b28) },
                    { "lampOff", C(0xff5a2a20), C(0xff8b6f66) }, { "onTag", C(0xff1a120c), C(0xff1a120c) }, { "source", C(0xffe8742a), C(0xffe8742a) },
                    { "filter", C(0xffe3b341), C(0xffe3b341) }, { "effect", C(0xffd8553a), C(0xffd8553a) }, { "valueBand", C(0xffe8742a), C(0xffe8742a) },
                    { "macro1", C(0xff6db7ff), C(0xff2a84ff) }, { "macro2", C(0xff9fd06a), C(0xff2fb24a) }, { "macro3", C(0xff7fd3e8), C(0xff10a8d8) },
                    // 4 to 8 as approved on coolsynth-etched-macros.html (D380)
                    { "macro4", C(0xfff060e8), C(0xffc81ac0) }, { "macro5", C(0xffff8496), C(0xffd8304e) }, { "macro6", C(0xffffb890), C(0xff96582a) },
                    { "macro7", C(0xfff2ea6a), C(0xff7d7d00) }, { "macro8", C(0xff7ef0b4), C(0xff008f66) },
                    { "envelope", C(0xffb3a1f2), C(0xff6548c8) }, { "lfo", C(0xff5cc4b8), C(0xff0a756d) },
                    // a compact card's bar fill, rgba(232,116,42,.30) in both themes (D414)
                    { "barTint", C(0x4de8742au), C(0x4de8742au) },
                };
                for (const auto& p : picked)
                {
                    expect(field(dark, p.name) == p.graphite, juce::String("graphite ") + p.name + ": " + field(dark, p.name).toDisplayString(true));
                    expect(field(light, p.name) == p.silver, juce::String("silver ") + p.name + ": " + field(light, p.name).toDisplayString(true));
                }

                // the lettering's contrast on what it prints on, measured only (WCAG asks 4.5 for small text)
                for (const auto* palette : { &dark, &light })
                {
                    const auto& p = *palette;
                    juce::String ratios;
                    const auto ratio = [&](const char* pair, C ink, C ground) { ratios << pair << " " << juce::String(contrastRatio(ink, ground), 2) << ", "; };
                    ratio("ink on panel", p.ink, p.panel); ratio("ink on plate", p.ink, p.plate); ratio("ink on strip", p.ink, p.strip); ratio("ink on bar", p.ink, p.barGround);
                    ratio("dim on panel", p.dim, p.panel); ratio("dim on plate", p.dim, p.plate); ratio("dim on strip", p.dim, p.strip);
                    ratio("number on plate", p.number, p.plate); ratio("number on strip", p.number, p.strip); ratio("number on bar", p.number, p.barGround);
                    ratio("tag on source", p.onTag, p.source); ratio("tag on filter", p.onTag, p.filter); ratio("tag on effect", p.onTag, p.effect);
                    logMessage(juce::String(p.light ? "silver" : "graphite") + " contrast: " + ratios);
                }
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
                // the frame as the architecture draws it is what is held to a limit; the fresh paint is measured only
                expect(keptMs < 5.0, "a frame of the slice, still from a kept image and moving over it: " + juce::String(keptMs, 2) + " ms, over 5");
            }
        }
    };

    KitTests kitTests;
}
