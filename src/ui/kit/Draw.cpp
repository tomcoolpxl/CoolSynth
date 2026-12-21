#include "ui/kit/Draw.h"

#include "ui/kit/Fonts.h"
#include "ui/kit/KeptImages.h"
#include "ui/kit/Text.h"

#include "KitFonts.h" // the kit's files: its typefaces and the designer's grain (0.13.0, D560)

#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <utility>
#include <vector>

namespace coolsynth::kit
{
    namespace
    {
        const juce::Colour black = juce::Colours::black;

        juce::Path rounded(juce::Rectangle<float> r, float corner)
        {
            juce::Path p;
            p.addRoundedRectangle(r, std::max(0.0f, corner));
            return p;
        }

        /** A CSS inset box-shadow 0 `depth` 0: the part of the box the box moved down does not cover, inside it. */
        void insetTop(juce::Graphics& g, juce::Rectangle<float> box, float corner, float depth, juce::Colour c)
        {
            juce::Path p = rounded(box, corner);
            p.setUsingNonZeroWinding(false);
            p.addRoundedRectangle(box.translated(0.0f, depth), corner);
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(rounded(box, corner));
            g.setColour(c);
            g.fillPath(p);
        }

        /** A CSS box-shadow 0 `dy` 0, solid: the box moved down, seen only below the box itself. */
        void dropBelow(juce::Graphics& g, juce::Rectangle<float> box, float corner, float dy, juce::Colour c)
        {
            juce::Path p = rounded(box.translated(0.0f, dy), corner);
            p.setUsingNonZeroWinding(false);
            p.addRoundedRectangle(box, corner);
            juce::Path below;
            below.addRectangle(box.getX() - 1.0f, box.getCentreY(), box.getWidth() + 2.0f, box.getHeight() * 0.5f + dy + 2.0f);
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(below);
            g.setColour(c);
            g.fillPath(p);
        }

        /** A CSS box-shadow 0 `dy` 2px (0.25.0, the designer's cards and buttons): the box moved down, its blur of 2 (a
            Gaussian of sigma 1) as three rounded boxes 2, 1 and 0 larger, each weighted by the Gaussian's share between
            its edge and the next (7 %, 24 % and 38 % at 1.5, 0.5 and -0.5 from the shadow's edge). Drawn before the box,
            which covers its own area. */
        void softBelow(juce::Graphics& g, juce::Rectangle<float> box, float corner, float dy, juce::Colour c)
        {
            const auto moved = box.translated(0.0f, dy);
            for (const auto& [grow, share] : { std::pair { 2.0f, 0.067f }, std::pair { 1.0f, 0.243f }, std::pair { 0.0f, 0.38f } })
            {
                g.setColour(c.withMultipliedAlpha(share));
                g.fillRoundedRectangle(moved.expanded(grow), std::max(0.0f, corner + grow));
            }
        }

        // ---- the knob, as coolsynth-styles.html's knob(): 0 is 135 degrees left of the top, 1 as far right
        float angleOf(float n) { return juce::degreesToRadians(-135.0f + 270.0f * n); }
        juce::Point<float> pointOf(juce::Point<float> c, float radius, float n)
        {
            const float a = angleOf(n);
            return { c.x + radius * std::sin(a), c.y - radius * std::cos(a) };
        }
        juce::Path arcOf(juce::Point<float> c, float radius, float a, float b)
        {
            if (b < a)
                std::swap(a, b);
            juce::Path p;
            p.addCentredArc(c.x, c.y, radius, radius, 0.0f, angleOf(a), angleOf(b), true);
            return p;
        }
        juce::Rectangle<float> disc(juce::Point<float> c, float radius) { return { c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f }; }

        std::vector<DrawnPart>* drawnList = nullptr;

        // ---- q12's soft shadow (0.11.0 repair): CSS 0 8px 24px. A CSS blur of 24 is a Gaussian of sigma 12; three box
        // blurs of radius r give sigma sqrt(r (r + 1)), so r is the nearest to that at the screen's scale
        constexpr float softDown = 8.0f, softSigma = 12.0f;

        int softRadiusAt(float scale)
        {
            const float sigma = softSigma * scale;
            return juce::jmax(1, juce::roundToInt(std::sqrt(sigma * sigma + 0.25f) - 0.5f));
        }

        /** One line of `count` values `stride` apart blurred by a box 2 r + 1 wide; nothing beyond its ends. */
        void boxPass(float* data, int count, int stride, int r, std::vector<float>& line)
        {
            line.resize(static_cast<std::size_t>(count));
            for (int i = 0; i < count; ++i)
                line[static_cast<std::size_t>(i)] = data[i * stride];
            const float scale = 1.0f / static_cast<float>(2 * r + 1);
            float sum = 0.0f;
            for (int j = 0; j <= r && j < count; ++j)
                sum += line[static_cast<std::size_t>(j)];
            for (int i = 0; i < count; ++i)
            {
                data[i * stride] = sum * scale;
                if (const int in = i + r + 1; in < count)
                    sum += line[static_cast<std::size_t>(in)];
                if (const int out = i - r; out >= 0)
                    sum -= line[static_cast<std::size_t>(out)];
            }
        }

        /** The coverage of a rounded box, 0 to 1 per pixel, in a w by h field. */
        std::vector<float> coverageOf(int w, int h, juce::Rectangle<float> box, float corner)
        {
            juce::Image mask(juce::Image::SingleChannel, w, h, true, juce::SoftwareImageType());
            {
                juce::Graphics g(mask);
                g.setColour(juce::Colours::white);
                g.fillRoundedRectangle(box, corner);
            }
            std::vector<float> out(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0.0f);
            const juce::Image::BitmapData data(mask, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < h; ++y)
            {
                const auto* line = data.getLinePointer(y);
                for (int x = 0; x < w; ++x)
                    out[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]
                        = static_cast<float>(line[x * data.pixelStride]) / 255.0f;
            }
            return out;
        }

        /** The shadow's picture in physical pixels for a plate pw by ph: the plate at (pad, pad), the shadow's box `down`
            under it, blurred, the plate cut out (CSS draws a box-shadow outside the box only), in `colour`. A plate
            longer than the corners and the blur need is made from a short one whose middle line is copied: every line
            there is the same. */
        juce::Image makeSoftShadow(int pw, int ph, float corner, int radius, int down, juce::Colour colour)
        {
            const int reach = 3 * radius, pad = reach + 2;
            const int straight = 2 * reach + 2 * static_cast<int>(std::ceil(corner)) + 3;
            const int tw = juce::jmin(pw, straight), th = juce::jmin(ph, straight);
            const int fw = tw + 2 * pad, fh = th + down + 2 * pad; // the short one's field
            auto shadow = coverageOf(fw, fh, { static_cast<float>(pad), static_cast<float>(pad + down), static_cast<float>(tw), static_cast<float>(th) }, corner);
            std::vector<float> line;
            for (int pass = 0; pass < 3; ++pass)
                for (int y = 0; y < fh; ++y)
                    boxPass(shadow.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(fw), fw, 1, radius, line);
            for (int pass = 0; pass < 3; ++pass)
                for (int x = 0; x < fw; ++x)
                    boxPass(shadow.data() + x, fh, fw, radius, line);
            const auto plate = coverageOf(fw, fh, { static_cast<float>(pad), static_cast<float>(pad), static_cast<float>(tw), static_cast<float>(th) }, corner);
            std::vector<juce::PixelARGB> pixels(shadow.size());
            for (std::size_t i = 0; i < shadow.size(); ++i)
            {
                const float a = juce::jlimit(0.0f, 1.0f, shadow[i] * (1.0f - plate[i])) * colour.getFloatAlpha();
                const int alpha = juce::jlimit(0, 255, juce::roundToInt(a * 255.0f));
                const auto premultiplied = [alpha](juce::uint8 c) { return static_cast<juce::uint8>((static_cast<int>(c) * alpha + 127) / 255); };
                pixels[i].setARGB(static_cast<juce::uint8>(alpha), premultiplied(colour.getRed()), premultiplied(colour.getGreen()), premultiplied(colour.getBlue()));
            }
            // the whole picture: the short one's ends, its middle line repeated between them
            const int w = pw + 2 * pad, h = ph + down + 2 * pad;
            const int midX = pad + tw / 2, midY = pad + down + th / 2;
            const auto fromX = [&](int x) { return tw == pw || x < midX ? x : x >= w - (fw - midX - 1) ? x - (w - fw) : midX; };
            const auto fromY = [&](int y) { return th == ph || y < midY ? y : y >= h - (fh - midY - 1) ? y - (h - fh) : midY; };
            juce::Image picture(juce::Image::ARGB, w, h, true); // the screen's own kind, as the kept pictures (KeptImages)
            {
                const juce::Image::BitmapData data(picture, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < h; ++y)
                {
                    const auto* source = pixels.data() + static_cast<std::size_t>(fromY(y)) * static_cast<std::size_t>(fw);
                    for (int x = 0; x < w; ++x)
                        *reinterpret_cast<juce::PixelARGB*>(data.getPixelPointer(x, y)) = source[fromX(x)];
                }
            }
            return picture;
        }

        // ---- WP36's kept pictures of round parts: the knob's cap and its shadow, the on/off dot. Each made once per
        // size, look and screen scale, drawn 4 times finer and averaged down, its shadows blurred there (three box blurs
        // for CSS's Gaussian, sigma = blur / 2); kept here, never blurred in a paint.

        /** One CSS box-shadow, in CSS pixels at the picture's size. */
        struct RoundShadow { float dx, dy, blur; juce::Colour colour; bool inset; };

        constexpr int fine = 4; // the finer drawing's factor

        /** A disc's coverage (0 to 1) on an n by n field of fine pixels, its middle at (cx, cy), `radius` in them. */
        std::vector<float> discField(int n, float cx, float cy, float radius)
        {
            std::vector<float> out(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    const float d = std::hypot(static_cast<float>(x) + 0.5f - cx, static_cast<float>(y) + 0.5f - cy);
                    out[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)] = juce::jlimit(0.0f, 1.0f, radius - d + 0.5f);
                }
            return out;
        }

        /** Three box blurs of radius r across and down (sigma sqrt(r (r + 1))), as the menus' shadow. */
        void blurField(std::vector<float>& field, int n, float sigma)
        {
            const int r = juce::roundToInt(std::sqrt(sigma * sigma + 0.25f) - 0.5f);
            if (r < 1)
                return;
            std::vector<float> line;
            for (int pass = 0; pass < 3; ++pass)
                for (int y = 0; y < n; ++y)
                    boxPass(field.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(n), n, 1, r, line);
            for (int pass = 0; pass < 3; ++pass)
                for (int x = 0; x < n; ++x)
                    boxPass(field.data() + x, n, n, r, line);
        }

        /** A round part's picture: `half` CSS pixels each side of its middle at `scale`, `radius` its disc; `fill` gives a
            point's colour in CSS pixels from the middle (none: no disc drawn, only its outer shadows), its inset shadows
            over it, its outer ones under and round it (CSS draws an outer shadow outside the box only). First listed on
            top, as CSS stacks them. Premultiplied, the screen's own kind. */
        juce::Image makeRoundPicture(float half, float radius, float scale, const std::function<juce::Colour(float, float)>& fill,
                                     const std::vector<RoundShadow>& shadows)
        {
            const int size = juce::jmax(2, static_cast<int>(std::ceil(2.0f * half * scale)));
            const int n = size * fine;
            const float unit = scale * static_cast<float>(fine); // fine pixels per CSS pixel
            const float mid = static_cast<float>(n) * 0.5f, r = radius * unit;
            const auto count = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
            const auto disc = discField(n, mid, mid, r);
            // premultiplied colour, per fine pixel
            std::vector<float> ca(count, 0.0f), cr(count, 0.0f), cg(count, 0.0f), cb(count, 0.0f);
            const auto over = [&](std::size_t i, juce::Colour c, float a)
            {
                ca[i] = a + ca[i] * (1.0f - a);
                cr[i] = c.getFloatRed() * a + cr[i] * (1.0f - a);
                cg[i] = c.getFloatGreen() * a + cg[i] * (1.0f - a);
                cb[i] = c.getFloatBlue() * a + cb[i] * (1.0f - a);
            };
            // the outer shadows, the last listed first
            for (auto it = shadows.rbegin(); it != shadows.rend(); ++it)
                if (! it->inset)
                {
                    auto f = discField(n, mid + it->dx * unit, mid + it->dy * unit, r);
                    blurField(f, n, it->blur * 0.5f * unit);
                    for (std::size_t i = 0; i < count; ++i)
                        if (const float a = f[i] * (1.0f - disc[i]) * it->colour.getFloatAlpha(); a > 0.0f)
                            over(i, it->colour, a);
                }
            if (fill)
            {
                for (int y = 0; y < n; ++y)
                    for (int x = 0; x < n; ++x)
                    {
                        const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
                        if (disc[i] <= 0.0f)
                            continue;
                        const auto c = fill((static_cast<float>(x) + 0.5f - mid) / unit, (static_cast<float>(y) + 0.5f - mid) / unit);
                        over(i, c, disc[i] * c.getFloatAlpha());
                    }
                for (auto it = shadows.rbegin(); it != shadows.rend(); ++it)
                    if (it->inset)
                    {
                        // the box's outside moved by the offset casts it; inside the disc only
                        auto f = discField(n, mid + it->dx * unit, mid + it->dy * unit, r);
                        for (auto& v : f)
                            v = 1.0f - v;
                        blurField(f, n, it->blur * 0.5f * unit);
                        for (std::size_t i = 0; i < count; ++i)
                            if (const float a = f[i] * disc[i] * it->colour.getFloatAlpha(); a > 0.0f)
                            {
                                // over the disc's own colour, its coverage kept
                                const float keep = ca[i];
                                over(i, it->colour, a);
                                const float scaleBack = ca[i] > 0.0f ? keep / ca[i] : 0.0f;
                                ca[i] = keep;
                                cr[i] *= scaleBack;
                                cg[i] *= scaleBack;
                                cb[i] *= scaleBack;
                            }
                    }
            }
            juce::Image picture(juce::Image::ARGB, size, size, true);
            const juce::Image::BitmapData data(picture, juce::Image::BitmapData::writeOnly);
            const float share = 1.0f / static_cast<float>(fine * fine);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                {
                    float a = 0.0f, rr = 0.0f, gg = 0.0f, bb = 0.0f;
                    for (int fy = 0; fy < fine; ++fy)
                        for (int fx = 0; fx < fine; ++fx)
                        {
                            const auto i = static_cast<std::size_t>(y * fine + fy) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x * fine + fx);
                            a += ca[i];
                            rr += cr[i];
                            gg += cg[i];
                            bb += cb[i];
                        }
                    const auto byte = [share](float v) { return static_cast<juce::uint8>(juce::jlimit(0, 255, juce::roundToInt(v * share * 255.0f))); };
                    auto* px = reinterpret_cast<juce::PixelARGB*>(data.getPixelPointer(x, y));
                    const auto alpha = byte(a);
                    px->setARGB(alpha, juce::jmin(alpha, byte(rr)), juce::jmin(alpha, byte(gg)), juce::jmin(alpha, byte(bb)));
                }
            return picture;
        }

        int picturesMade = 0;
        bool shadowOverArc = false; // WP36's "say which": 1.86 ms more on the whole board (about 12 %), so no shadow over the arc

        /** The kept round pictures: a few dozen at most (sizes, looks, scales, the dot's colours), dropped all at once past
            256 (a host's windows at many scales). */
        juce::Image keptRound(juce::uint64 key, const std::function<juce::Image()>& make)
        {
            static std::map<juce::uint64, juce::Image> kept;
            if (const auto it = kept.find(key); it != kept.end())
                return it->second;
            if (kept.size() >= 256)
                kept.clear();
            ++picturesMade;
            return kept[key] = make();
        }

        juce::uint64 keyOf(std::initializer_list<juce::uint64> parts)
        {
            juce::uint64 hash = 0x4b4e4f42; // "KNOB"
            for (const auto v : parts)
                hash = hash * 1000003u + v;
            return hash;
        }

        juce::uint64 hundredths(float v) { return static_cast<juce::uint64>(juce::jmax(0, juce::roundToInt(v * 100.0f))); }

        /** A colour along a CSS gradient's stops at t (0 to 1), in sRGB as CSS mixes them. */
        juce::Colour alongStops(std::initializer_list<std::pair<float, juce::Colour>> stops, float t)
        {
            auto prev = *stops.begin();
            if (t <= prev.first)
                return prev.second;
            for (const auto& s : stops)
            {
                if (t <= s.first)
                    return prev.second.interpolatedWith(s.second, (t - prev.first) / juce::jmax(1.0e-6f, s.first - prev.first));
                prev = s;
            }
            return prev.second;
        }

        /** The cap's look (the layout draft's .nk-disc on Ice, the first version's dark .nk-disc on Fresh, DraftDark.dc.html
            line 40): its gradient at a point (CSS pixels from its middle) and its shadows, in CSS pixels at the cap's
            radius. Both are the drafts' in their 228-unit knob (the cap 164 units). */
        juce::Colour capColourAt(bool light, float capRadius, float x, float y)
        {
            // along the box's diagonal from its top left (0) to its bottom right (1): CSS's 315 and 135 degrees on a square
            const float t = 0.5f + (x + y) / (4.0f * capRadius);
            if (light) // linear-gradient(315deg, #ffffff 0%, #eeeeee 50%, #d0d0d0 100%): white at the bottom right
                return alongStops({ { 0.0f, juce::Colour(0xffd0d0d0) }, { 0.5f, juce::Colour(0xffeeeeee) }, { 1.0f, juce::Colour(0xffffffff) } }, t);
            // 0.13.0 (D560), the designer's dark cap: linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)
            return alongStops({ { 0.0f, juce::Colour(0xff313b43) }, { 0.5f, juce::Colour(0xff525f69) }, { 1.0f, juce::Colour(0xff7b8892) } }, t);
        }

        /** The cap's shadows: a card's in ems of the cap's radius (the look files' knobStyle), a raised one's (Always and
            the Pinned strip, their knobVariants) in CSS pixels. */
        std::vector<RoundShadow> capShadows(bool light, float capRadius, bool raised)
        {
            if (raised)
            {
                if (light)
                    return { { 0.5f, 0.5f, 0.5f, juce::Colours::white, true },
                             { -0.5f, -0.5f, 0.5f, juce::Colour(110, 110, 110).withAlpha(0.16f), true },
                             { 0.5f, 0.5f, 1.0f, juce::Colour(96, 96, 96).withAlpha(0.14f), false },
                             { 2.2f, 2.8f, 5.0f, juce::Colour(106, 106, 106).withAlpha(0.34f), false } };
                // 0.25.0: the first version's dark .capn, four shadows (DraftDark.dc.html line 42)
                return { { 0.5f, 0.5f, 0.5f, juce::Colours::white.withAlpha(0.28f), true },
                         { -0.5f, -0.5f, 0.5f, juce::Colours::black.withAlpha(0.25f), true },
                         { 0.5f, 0.5f, 1.0f, juce::Colours::black.withAlpha(0.3f), false },
                         { 2.2f, 2.8f, 5.0f, juce::Colours::black.withAlpha(0.55f), false } };
            }
            const float u = capRadius / 82.0f;
            if (light)
                return { { 2.0f * u, 2.0f * u, 1.5f * u, juce::Colour::fromFloatRGBA(1.0f, 1.0f, 1.0f, 1.0f), true },
                         { -2.0f * u, -2.0f * u, 3.0f * u, juce::Colour(110, 110, 110).withAlpha(0.16f), true },
                         { -3.0f * u, -3.0f * u, 10.0f * u, juce::Colour(112, 112, 112).withAlpha(0.07f), false },
                         { 2.0f * u, 3.0f * u, 7.0f * u, juce::Colour(96, 96, 96).withAlpha(0.14f), false },
                         { 16.0f * u, 20.0f * u, 36.0f * u, juce::Colour(106, 106, 106).withAlpha(0.34f), false } };
            // 0.25.0: the first version's dark .nk-disc shadows (DraftDark.dc.html line 40), stronger than before
            return { { 2.0f * u, 2.0f * u, 1.5f * u, juce::Colours::white.withAlpha(0.28f), true },
                     { -2.0f * u, -2.0f * u, 3.0f * u, juce::Colours::black.withAlpha(0.25f), true },
                     { 2.0f * u, 3.0f * u, 7.0f * u, juce::Colours::black.withAlpha(0.3f), false },
                     { 16.0f * u, 20.0f * u, 36.0f * u, juce::Colours::black.withAlpha(0.55f), false } };
        }

        /** How far the cap's outer shadows reach past its middle: the largest offset and three sigma past its edge. */
        float shadowHalf(bool light, float capRadius, bool raised)
        {
            float reach = capRadius + 1.0f;
            for (const auto& s : capShadows(light, capRadius, raised))
                if (! s.inset)
                    reach = juce::jmax(reach, capRadius + juce::jmax(std::abs(s.dx), std::abs(s.dy)) + 1.5f * s.blur + 1.0f);
            return reach;
        }

        float scaleOf(juce::Graphics& g) { return juce::jlimit(0.5f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

        /** The cap's shadow (its outer shadows, the cap cut out) and the cap (its gradient and inset shadows). */
        juce::Image capShadowPicture(bool light, float capRadius, float scale, float& half, bool raised)
        {
            half = shadowHalf(light, capRadius, raised);
            const float h = half;
            return keptRound(keyOf({ 1u, light ? 1u : 0u, hundredths(capRadius), hundredths(scale), raised ? 1u : 0u }),
                             [&] { return makeRoundPicture(h, capRadius, scale, {}, capShadows(light, capRadius, raised)); });
        }

        juce::Image capPicture(bool light, float capRadius, float scale, float& half, bool raised)
        {
            half = capRadius + 4.0f;
            const float h = half;
            return keptRound(keyOf({ 2u, light ? 1u : 0u, hundredths(capRadius), hundredths(scale), raised ? 1u : 0u }), [&]
            {
                std::vector<RoundShadow> insets;
                for (const auto& s : capShadows(light, capRadius, raised))
                    if (s.inset)
                        insets.push_back(s);
                return makeRoundPicture(h, capRadius, scale, [light, capRadius](float x, float y) { return capColourAt(light, capRadius, x, y); }, insets);
            });
        }

        /** A kept picture drawn with its middle on `c`: scaled from the screen's pixels, smoothly, so it lands on the
            same fraction of a pixel as the strokes round it. */
        void drawRound(juce::Graphics& g, const juce::Image& picture, juce::Point<float> c, float scale)
        {
            const float side = static_cast<float>(picture.getWidth()) / scale;
            juce::Graphics::ScopedSaveState s(g);
            g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
            g.setOpacity(1.0f);
            g.drawImageTransformed(picture, juce::AffineTransform::scale(1.0f / scale).translated(c.x - side * 0.5f, c.y - side * 0.5f));
        }
    }

    int knobPicturesMade() { return picturesMade; }
    void setKnobShadowOverArc(bool on) { shadowOverArc = on; }
    bool knobShadowOverArc() { return shadowOverArc; }

    KnobGeometry knobGeometry(const KnobLook& k)
    {
        // the draft's knob: a 38.72 ring (228 units at 0.16982), the cap 164 units, the arc 32; the pointer 14.25 wide
        // from 17.85 to 67.75 units out with round ends (its ends' middles 0.219 and 0.532 of the ring's radius); the pin's
        // circle 13 of the 32 button at 1.21. The small knob (18) keeps its 16.2 ring (its band's outer edge, 8.1).
        const float dial = k.dial > 0.0f ? k.dial : (k.size < 30.0f ? 16.2f : k.size * 0.88f);
        const float outer = dial * 0.5f;
        KnobGeometry geo {};
        geo.outer = outer;
        geo.cap = outer * (164.0f / 228.0f);
        geo.width = outer - geo.cap;
        geo.middle = (outer + geo.cap) * 0.5f;
        geo.pointerWidth = juce::jmax(1.4f, outer * 0.125f);
        geo.pointerFrom = outer * 0.2193f;
        geo.pointerTo = outer * 0.5315f;
        geo.dot = juce::jmax(1.25f, outer * 0.1033f);    // 4 across on the 38.72 ring
        geo.liveDot = juce::jmax(1.5f, outer * 0.1136f); // 4.4 across
        geo.pin = outer * 0.4063f;                       // 15.73 across
        return geo;
    }

    void listDrawnParts(std::vector<DrawnPart>* list) { drawnList = list; }
    bool listingDrawnParts() { return drawnList != nullptr; }

    void noteDrawn(const juce::String& kind, juce::Rectangle<float> area, const juce::String& text)
    {
        if (drawnList != nullptr)
            drawnList->push_back({ kind, area, text });
    }

    void drawPanel(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // WP29: the frame flat in its colour, and the face over it (the board's skin.face, 12 round, 4 above the hint
        // line); no grain, no edge. `area` is the whole board in the caller's pixels.
        // 0.25.0 (D604): as his page draws it (Consolidate.dc.html lines 60 and 61): the panel, top bar, face's gutters,
        // hint line and keys, on the desk (#0d1114), its two lower corners 12 round on the page's ground (his body,
        // #050708); no band of the page's ground round the face
        const auto& p = skin.colours;
        g.setColour(p.page);
        g.fillRect(area);
        juce::Path panel;
        panel.addRoundedRectangle(area.getX(), area.getY(), area.getWidth(), area.getHeight(), 12.0f, 12.0f, false, false, true, true);
        g.setColour(p.desk);
        g.fillPath(panel);
        if (p.panel != p.desk && ! skin.face.isEmpty())
        {
            g.setColour(p.panel);
            g.fillRoundedRectangle(skin.face.translated(area.getX(), area.getY()), 12.0f);
        }
    }

    void drawGrain(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float corner, juce::Point<float> origin)
    {
        // the designer's patternLight.png (798 by 338) and patternDark.png (394 by 178), tiled at their own size from the
        // board's top left (CSS lays it from each lane's; one origin leaves no seam between sections), the dark one at
        // 75 % over its ground; JUCE's image cache keeps the decoded picture (no static: nothing outlives JUCE's shutdown)
        const auto picture = skin.colours.light ? juce::ImageCache::getFromMemory(KitFonts::patternLight_png, KitFonts::patternLight_pngSize)
                                                : juce::ImageCache::getFromMemory(KitFonts::patternDark_png, KitFonts::patternDark_pngSize);
        if (! picture.isValid() || area.isEmpty() || skin.colours.patternOpacity <= 0.0f)
            return;
        juce::Graphics::ScopedSaveState s(g);
        g.setFillType(juce::FillType(picture, juce::AffineTransform::translation(origin.x, origin.y)));
        g.setOpacity(skin.colours.patternOpacity);
        g.fillRoundedRectangle(area, corner);
    }

    void drawTitle(juce::Graphics& g, juce::Rectangle<float> area)
    {
        // 0.25.0 (D606): the screen pixels `area` covers at the context's scale, from the whole pixel at or before its top
        // left; each one the average of the picture's pixels under it, weighted by the share of each it covers (his picture
        // is some 8 times the drawn size at 100 %: a plain resampling would shimmer). Made in main memory, then in the
        // renderer's own kind of image, kept in JUCE's image cache under the size and place (no static outlives JUCE's
        // shutdown), drawn 1 to 1.
        if (area.isEmpty())
            return;
        const float scale = juce::jlimit(0.5f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const auto device = area * scale;
        const int x0 = static_cast<int>(std::floor(device.getX())), y0 = static_cast<int>(std::floor(device.getY()));
        const int w = std::max(1, static_cast<int>(std::ceil(device.getRight())) - x0);
        const int h = std::max(1, static_cast<int>(std::ceil(device.getBottom())) - y0);
        const auto type = g.getInternalContext().getPreferredImageTypeForTemporaryImages();
        juce::uint64 hash = 0x5449544c; // "TITL"
        const auto mix = [&hash](juce::uint64 v) { hash = (hash ^ v) * 0x100000001b3ull; };
        mix(static_cast<juce::uint64>(type->getTypeID()));
        for (const float f : { device.getX(), device.getY(), device.getWidth(), device.getHeight() })
            mix(static_cast<juce::uint64>(static_cast<juce::int64>(std::round(f * 64.0f))));
        const auto key = static_cast<juce::int64>(hash);
        auto picture = juce::ImageCache::getFromHashCode(key);
        if (picture.isValid() && contentLost(picture))
        {
            picture = {};
            juce::ImageCache::releaseUnusedImages();
        }
        if (! picture.isValid())
        {
            const auto source = juce::ImageCache::getFromMemory(KitFonts::title_png, KitFonts::title_pngSize);
            if (! source.isValid())
                return;
            const int sw = source.getWidth(), sh = source.getHeight();
            // the picture's pixels premultiplied, read once
            std::vector<float> pre(static_cast<std::size_t>(sw) * static_cast<std::size_t>(sh) * 4u);
            {
                const juce::Image::BitmapData in(source, juce::Image::BitmapData::readOnly);
                for (int y = 0; y < sh; ++y)
                    for (int x = 0; x < sw; ++x)
                    {
                        const auto c = in.getPixelColour(x, y);
                        const float a = c.getFloatAlpha();
                        float* q = pre.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(sw) + static_cast<std::size_t>(x)) * 4u;
                        q[0] = c.getFloatRed() * a;
                        q[1] = c.getFloatGreen() * a;
                        q[2] = c.getFloatBlue() * a;
                        q[3] = a;
                    }
            }
            const double perX = sw / static_cast<double>(device.getWidth()), perY = sh / static_cast<double>(device.getHeight());
            juce::Image made(juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
            {
                const juce::Image::BitmapData out(made, juce::Image::BitmapData::writeOnly);
                for (int j = 0; j < h; ++j)
                {
                    const double v0 = (y0 + j - static_cast<double>(device.getY())) * perY, v1 = v0 + perY;
                    for (int i = 0; i < w; ++i)
                    {
                        const double u0 = (x0 + i - static_cast<double>(device.getX())) * perX, u1 = u0 + perX;
                        double sum[4] { 0.0, 0.0, 0.0, 0.0 };
                        for (int y = std::max(0, static_cast<int>(std::floor(v0))); y < std::min(sh, static_cast<int>(std::ceil(v1))); ++y)
                        {
                            const double wy = std::min(v1, y + 1.0) - std::max(v0, static_cast<double>(y));
                            if (wy <= 0.0)
                                continue;
                            for (int x = std::max(0, static_cast<int>(std::floor(u0))); x < std::min(sw, static_cast<int>(std::ceil(u1))); ++x)
                            {
                                const double wx = std::min(u1, x + 1.0) - std::max(u0, static_cast<double>(x));
                                if (wx <= 0.0)
                                    continue;
                                const float* q = pre.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(sw) + static_cast<std::size_t>(x)) * 4u;
                                for (int k = 0; k < 4; ++k)
                                    sum[k] += q[k] * wx * wy;
                            }
                        }
                        // outside the picture counts as clear
                        const double alpha = sum[3] / (perX * perY);
                        if (alpha <= 0.0)
                            continue;
                        const auto unmix = [&](int k) { return static_cast<float>(juce::jlimit(0.0, 1.0, sum[k] / sum[3])); };
                        out.setPixelColour(i, j, juce::Colour::fromFloatRGBA(unmix(0), unmix(1), unmix(2), static_cast<float>(juce::jlimit(0.0, 1.0, alpha))));
                    }
                }
            }
            picture = type->convert(made);
            juce::ImageCache::addImageToCache(picture, key);
        }
        juce::Graphics::ScopedSaveState s(g);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImageTransformed(picture, juce::AffineTransform::scale(1.0f / scale).translated(static_cast<float>(x0) / scale, static_cast<float>(y0) / scale));
    }

    void drawTagShadow(juce::Graphics& g, const Skin& skin, const juce::Path& shape)
    {
        if (skin.colours.tagShadow <= 0.0f || shape.isEmpty())
            return;
        // 0.25.0: the newest page's two shadows (Consolidate.dc.html line 28, .tab), the tag turned half round, so his
        // x offsets point left; each: its negative spread, the shape scaled about its middle to that less on each side,
        // moved left, blurred (JUCE's radius taken as CSS's blur, as 6 for the old 5.5), in shadowInk. The farther one
        // first: CSS lays the first listed on top.
        const auto box = shape.getBounds();
        const auto pass = [&](float spread, float left, int radius, float alpha)
        {
            if (box.getWidth() <= 2.0f * spread || box.getHeight() <= 2.0f * spread)
                return;
            juce::Path moved(shape);
            moved.applyTransform(juce::AffineTransform::scale((box.getWidth() - 2.0f * spread) / box.getWidth(), (box.getHeight() - 2.0f * spread) / box.getHeight(),
                                                              box.getCentreX(), box.getCentreY())
                                     .translated(-left, 0.0f));
            drawPathShadow(g, skin.colours.shadowInk.withAlpha(juce::jmin(1.0f, alpha * skin.colours.tagShadow)), radius, moved);
        };
        pass(3.0f, 4.0f, 6, 0.45f);  // 4px 0 6px -3px rgba(31,42,49,.45)
        pass(0.5f, 1.5f, 2, 0.25f);  // 1.5px 0 2px -0.5px rgba(31,42,49,.25)
    }

    namespace
    {
        int pathShadowCount = 0;
    }

    int pathShadowsMade() { return pathShadowCount; }

    void drawPathShadow(juce::Graphics& g, juce::Colour colour, int radius, const juce::Path& path)
    {
        // juce_DropShadowEffect.cpp's drawForPath step by step (JUCE 9), its picture kept: the same area, the same kind of
        // image, the same fill and blur, the same draw
        jassert(radius > 0);
        const auto area = path.getBounds().getSmallestIntegerContainer().expanded(radius + 1).getIntersection(g.getClipBounds().expanded(radius + 1));
        if (area.getWidth() <= 2 || area.getHeight() <= 2)
            return;
        const auto type = g.getInternalContext().getPreferredImageTypeForTemporaryImages();
        // the key: everything the picture is made from (the path's points as written, its winding, the area, the radius,
        // the kind of image); not the colour, which the draw gives
        juce::uint64 hash = 0x50534844; // "PSHD"
        const auto mix = [&hash](juce::uint64 v) { hash = (hash ^ v) * 0x100000001b3ull; };
        const auto bits = [](float f)
        {
            juce::uint32 u = 0;
            std::memcpy(&u, &f, sizeof u);
            return static_cast<juce::uint64>(u);
        };
        mix(static_cast<juce::uint64>(type->getTypeID()));
        mix(static_cast<juce::uint64>(radius));
        mix(static_cast<juce::uint64>(path.isUsingNonZeroWinding() ? 1 : 0));
        for (const int v : { area.getX(), area.getY(), area.getWidth(), area.getHeight() })
            mix(static_cast<juce::uint64>(static_cast<juce::uint32>(v)));
        for (juce::Path::Iterator it(path); it.next();)
        {
            mix(static_cast<juce::uint64>(it.elementType) + 0x10);
            for (const float f : { it.x1, it.y1, it.x2, it.y2, it.x3, it.y3 })
                mix(bits(f));
        }
        const auto key = static_cast<juce::int64>(hash);
        auto picture = juce::ImageCache::getFromHashCode(key);
        if (picture.isValid() && contentLost(picture))
        {
            // its graphics device gone: the cache lets go of the lost one (and of what else no one holds), and it is made again
            picture = {};
            juce::ImageCache::releaseUnusedImages();
        }
        if (! picture.isValid())
        {
            ++pathShadowCount;
            picture = juce::Image(juce::Image::SingleChannel, area.getWidth(), area.getHeight(), true, *type);
            (void) picture.setBackupEnabled(false);
            {
                juce::Graphics g2(picture);
                g2.setColour(juce::Colours::white);
                g2.fillPath(path, juce::AffineTransform::translation(static_cast<float>(-area.getX()), static_cast<float>(-area.getY())));
            }
            picture.getPixelData()->applySingleChannelBoxBlurEffect(radius);
            juce::ImageCache::addImageToCache(picture, key);
        }
        g.setColour(colour);
        g.drawImageAt(picture, area.getX(), area.getY(), true);
    }

    void drawLaneGround(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float corner, juce::Colour colour, juce::Point<float> origin)
    {
        g.setColour(colour);
        g.fillRoundedRectangle(area, corner);
        drawGrain(g, skin, area, corner, origin);
    }

    void drawTraces(juce::Graphics& g, const Skin& skin, const juce::Path& lines)
    {
        // .traces: 1.4 wide at 55 %; each line and pad its own shape, as the mock-up's path and circles are
        g.setColour(skin.colours.trace.withAlpha(0.55f));
        const juce::PathStrokeType stroke(1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
        juce::Path part;
        const auto flush = [&] {
            if (! part.isEmpty())
                g.strokePath(part, stroke);
            part.clear();
        };
        for (juce::Path::Iterator it(lines); it.next();)
        {
            using E = juce::Path::Iterator::PathElementType;
            switch (it.elementType)
            {
                case E::startNewSubPath: flush(); part.startNewSubPath(it.x1, it.y1); break;
                case E::lineTo: part.lineTo(it.x1, it.y1); break;
                case E::quadraticTo: part.quadraticTo(it.x1, it.y1, it.x2, it.y2); break;
                case E::cubicTo: part.cubicTo(it.x1, it.y1, it.x2, it.y2, it.x3, it.y3); break;
                case E::closePath: part.closeSubPath(); break;
            }
        }
        flush();
    }

    void drawPlateShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float cornerRadius)
    {
        // a card: 1 down in the shadow's ink (0.13.0, the designer's 0 1px 2px rgba(31,42,49,.25); 0.25.0: the dark look's
        // rgba(0,0,0,.5), and both blurred by 2 as CSS draws it, no longer a solid band)
        if (skin.colours.plateNear > 0.0f)
            softBelow(g, plate, cornerRadius, 1.0f, skin.colours.shadowInk.withAlpha(skin.colours.plateNear));
    }

    void drawFloatShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float cornerRadius)
    {
        dropBelow(g, plate, cornerRadius, 11.0f, black.withAlpha(skin.colours.floatFar));
        dropBelow(g, plate, cornerRadius, 5.0f, black.withAlpha(skin.colours.floatNear));
    }

    juce::Rectangle<float> softShadowArea(juce::Rectangle<float> plate)
    {
        // 0 8px 24px: the box 8 down, blurred 24 round (CSS's reach); the three box blurs reach 3 r, at most 40, where the
        // shadow is all but gone
        return plate.translated(0.0f, softDown).expanded(40.0f);
    }

    void drawSoftShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float cornerRadius, juce::Image* keep)
    {
        const auto colour = skin.colours.floatShadow;
        if (plate.isEmpty() || colour.isTransparent())
            return;
        // in the screen's pixels: a picture per plate size, corner, blur and colour, blurred once and kept
        const float scale = juce::jlimit(0.5f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int pw = juce::jmax(1, juce::roundToInt(plate.getWidth() * scale)), ph = juce::jmax(1, juce::roundToInt(plate.getHeight() * scale));
        const int radius = softRadiusAt(scale), down = juce::roundToInt(softDown * scale), pad = 3 * radius + 2;
        const float corner = juce::jmax(0.0f, cornerRadius * scale);
        juce::uint64 hash = 0x534f4654; // "SOFT"
        for (const juce::uint64 v : { static_cast<juce::uint64>(pw), static_cast<juce::uint64>(ph), static_cast<juce::uint64>(juce::roundToInt(corner * 4.0f)),
                                      static_cast<juce::uint64>(radius), static_cast<juce::uint64>(down), static_cast<juce::uint64>(colour.getARGB()) })
            hash = hash * 1000003u + v;
        const auto key = static_cast<juce::int64>(hash);
        auto picture = juce::ImageCache::getFromHashCode(key);
        if (! picture.isValid())
        {
            picture = makeSoftShadow(pw, ph, corner, radius, down, colour);
            juce::ImageCache::addImageToCache(picture, key);
        }
        if (keep != nullptr)
            *keep = picture;
        // copied whole pixels: no resampling, the plate's corner on the nearest pixel
        juce::Graphics::ScopedSaveState s(g);
        // the plate's inside is cut out of the picture (nothing there): left out of the clip, so a frame blends only
        // the ring round the box, not the whole box's area
        if (const auto inside = plate.reduced(cornerRadius + 1.0f).toNearestIntEdges().reduced(1); ! inside.isEmpty())
            g.excludeClipRegion(inside);
        g.setOpacity(1.0f);
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        const float back = static_cast<float>(pad) / scale;
        g.drawImageTransformed(picture, juce::AffineTransform::scale(1.0f / scale).translated(plate.getX() - back, plate.getY() - back));
    }

    void drawFloatingBox(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, std::optional<juce::Colour> ground, BoxShadow shadow,
                         float corner)
    {
        // .eC .rbox: border 1px var(--edge2); box-shadow inset 0 1px 0 var(--caplit) and the shadow of what floats
        // WP29's floating plate (the drawing's floatPlate): 6 round (a dialog 10, WP41), its ground, the float shadow; a
        // hairline edge so a menu over a plate of the same tone keeps its outline
        const auto& p = skin.colours;
        noteDrawn("plate", plate);
        if (shadow == BoxShadow::bands)
            drawFloatShadow(g, skin, plate, corner);
        else if (shadow == BoxShadow::soft)
            drawSoftShadow(g, skin, plate, corner);
        g.setColour(ground.value_or(p.floatGround));
        g.fillRoundedRectangle(plate, corner);
        drawRaisedEdge(g, skin, plate, corner);
    }

    void drawMenuPlate(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate)
    {
        // kit.css cs-menu: border-radius 6, background the float ground, box-shadow the float shadow (0 8px 24px) and
        // inset 0 0 0 1px the box's edge
        constexpr float corner = 6.0f;
        const auto& p = skin.colours;
        noteDrawn("plate", plate);
        drawSoftShadow(g, skin, plate, corner);
        g.setColour(p.floatGround);
        g.fillRoundedRectangle(plate, corner);
        g.setColour(p.boxEdge);
        g.drawRoundedRectangle(plate.reduced(0.5f), corner - 0.5f, 1.0f);
    }

    void drawRaisedEdge(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float corner)
    {
        // WP34 (q12 A): two 1 px lines, the dark (Fresh) or light (Ice) one outermost, the other inside it; both inside
        // the box's bounds, so a box keeps its size and place (the drawing's outer line lies 1 outside it)
        const auto& p = skin.colours;
        g.setColour(p.raisedOuter);
        g.drawRoundedRectangle(plate.reduced(0.5f), corner - 0.5f, 1.0f);
        g.setColour(p.raisedInner);
        g.drawRoundedRectangle(plate.reduced(1.5f), juce::jmax(0.0f, corner - 1.5f), 1.0f);
    }

    void drawSetInEdge(juce::Graphics&, const Skin&, juce::Rectangle<float>, float)
    {
        // WP29: a well lies flat; no set-in edge
    }

    void drawPlate(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool, bool strip, std::optional<juce::Colour> ground,
                   std::optional<float> cornerGiven)
    {
        // WP29: a card (6 round, its ground) or a strip's plate (8 round); flat, no border, no title line; a card a
        // hairline of light inside its top (the drawing's inset 0 1px 0 #f3f7f9; 0.25.0: the dark look's white at .07,
        // plateLine) and its 1 px shadow
        const auto& p = skin.colours;
        const float corner = cornerGiven.value_or(strip ? 8.0f : 6.0f);
        noteDrawn(strip ? "strip" : "plate", area);
        drawPlateShadow(g, skin, area, corner);
        g.setColour(ground.value_or(strip ? p.strip : p.plate));
        g.fillRoundedRectangle(area, corner);
        if (! strip && ! p.plateLine.isTransparent())
            insetTop(g, area, corner, 1.0f, p.plateLine);
    }

    juce::Font tagFont()
    {
        // 10 px as CSS sizes a font (its em), in JUCE's height (ascent plus descent)
        return fontOf(Face::labelBold, 10.0f / fontOf(Face::labelBold, 10.0f).getHeightToPointsFactor());
    }

    void drawTag(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, const juce::String& code, juce::Colour colour,
                 std::optional<juce::Colour> ink)
    {
        // .tag: 3 round (WP29's tags), padding 3 by 5, the lettering 10 px on a line of 10
        noteDrawn("tag", area, code);
        g.setColour(colour);
        g.fillRoundedRectangle(area, 3.0f);
        wordInk(g, ink.value_or(skin.colours.onTag));
        g.setFont(tagFont());
        shapedText(g, code, juce::Rectangle<float>(area.getX() + 5.0f, area.getY() + 3.0f, area.getWidth() - 5.0f, 10.0f), juce::Justification::centredLeft, false);
    }

    void drawLamp(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on)
    {
        drawPowerDot(g, skin, centre, on, skin.colours.lampOn);
    }

    void drawPowerDot(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on, juce::Colour colour, std::optional<juce::Colour> ringColour)
    {
        // WP36 (the layout draft's .pw): 12 across with a 1.5 ring; on filled in its colour, off in the card's (Ice) or
        // hollow (Fresh). Ice: the ring in ink, lit at its top left and shaded at its lower right (the draft's DOTSH), a
        // kept picture per colour, state and scale; Fresh flat, its ring its colour, the off ink when off. On and off
        // differ by more than colour: the fill and, on Ice, its brightness.
        constexpr float radius = 6.0f, ringWidth = 1.5f;
        const auto& p = skin.colours;
        noteDrawn("power dot", disc(centre, radius));
        if (p.labelTabs && ! ringColour.has_value())
        {
            // 0.13.0 (D560): both looks the designer's dot, its ring in dotRing; the light look's glow (his dotShadow), the
            // dark look's four shadows (0.25.0, his dark DOTSH)
            const auto fill = on ? colour : p.plate;
            const auto ring = p.dotRing;
            const bool light = p.light;
            const float scale = scaleOf(g);
            constexpr float half = radius + 7.0f;
            const auto picture = keptRound(keyOf({ 3u, static_cast<juce::uint64>(fill.getARGB()), static_cast<juce::uint64>(ring.getARGB()), hundredths(scale), light ? 1u : 0u }), [&]
            {
                const std::vector<RoundShadow> glow = light ? std::vector<RoundShadow> { { -0.5f, -0.5f, 1.5f, juce::Colour(112, 112, 112).withAlpha(0.10f), false },
                                                                                         { 0.5f, 0.75f, 1.5f, juce::Colour(96, 96, 96).withAlpha(0.20f), false },
                                                                                         { -1.0f, -1.0f, 1.5f, juce::Colours::white, false },
                                                                                         { -1.5f, -1.5f, 3.0f, juce::Colours::white.withAlpha(0.95f), false },
                                                                                         { 1.5f, 2.0f, 3.5f, juce::Colour(106, 106, 106).withAlpha(0.40f), false } }
                                                            // 0.25.0: the first version's dark DOTSH (DraftDark.dc.html line 757)
                                                            : std::vector<RoundShadow> { { -0.5f, -0.5f, 1.5f, juce::Colours::black.withAlpha(0.30f), false },
                                                                                         { 0.5f, 0.75f, 1.5f, juce::Colours::black.withAlpha(0.45f), false },
                                                                                         { -1.0f, -1.0f, 2.0f, juce::Colours::white.withAlpha(0.10f), false },
                                                                                         { 1.5f, 2.0f, 3.5f, juce::Colours::black.withAlpha(0.55f), false } };
                return makeRoundPicture(half, radius, scale, [fill, ring](float x, float y)
                {
                    return std::hypot(x, y) < radius - ringWidth ? fill : ring;
                }, glow);
            });
            drawRound(g, picture, centre, scale);
            return;
        }
        const auto ring = ringColour.value_or(on ? colour : p.offInk);
        if (on)
        {
            g.setColour(colour);
            g.fillEllipse(disc(centre, radius));
        }
        g.setColour(ring);
        g.drawEllipse(disc(centre, radius - ringWidth * 0.5f), ringWidth);
    }

    void drawScreen(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float opacity)
    {
        // WP36 (the layout draft's screen): border 1 px, 6 round, a 135 degree gradient on the glass and another on its
        // edge (CSS's padding-box and border-box). Fresh's own, darker at its top left than Ice's, on its dark card. A
        // switched-off card's at 0.4 (WP29, 0.10.1).
        noteDrawn("screen", area);
        // 0.13.0 (D560): the designer's screens are the light look's in both looks
        const bool light = skin.colours.light || skin.colours.labelTabs;
        const auto gradient = [&](juce::Rectangle<float> box, std::initializer_list<std::pair<float, juce::Colour>> stops)
        {
            // CSS's 135deg: the line through the middle toward the bottom right, as long as the box's corners need
            const float len = (box.getWidth() + box.getHeight()) * 0.70710678f;
            const juce::Point<float> step { len * 0.5f * 0.70710678f, len * 0.5f * 0.70710678f };
            const auto first = *stops.begin();
            juce::ColourGradient cg(first.second.withMultipliedAlpha(opacity), box.getCentre() - step, (stops.end() - 1)->second.withMultipliedAlpha(opacity),
                                    box.getCentre() + step, false);
            for (const auto& s : stops)
                if (s.first > 0.0f && s.first < 1.0f)
                    cg.addColour(s.first, s.second.withMultipliedAlpha(opacity));
            return cg;
        };
        // 0.25.0 (D604): the light look the newest page's screen (Consolidate.dc.html line 847): a 1 px border #05080a,
        // inside it a 1 px ring of a radial glint from the top left (ellipse 90 % by 30 % of its box at 0 0: #93979a,
        // #767f84 28 %, #434e56 55 %, #171e23 80 %, #05080a), the glass inside that; the dark look keeps the first
        // version's, whose edge is the light pages' old one. Each ring round the next, not under it, as below.
        if (skin.colours.light)
        {
            const auto padding = area.reduced(1.0f), inner = area.reduced(2.0f);
            juce::Path border;
            border.addRoundedRectangle(area, screenCorner);
            border.addRoundedRectangle(padding, screenCorner - 1.0f);
            border.setUsingNonZeroWinding(false);
            g.setColour(juce::Colour(0xff05080a).withMultipliedAlpha(opacity));
            g.fillPath(border);
            juce::Path glint;
            glint.addRoundedRectangle(padding, screenCorner - 1.0f);
            glint.addRoundedRectangle(inner, screenCorner - 2.0f);
            glint.setUsingNonZeroWinding(false);
            {
                // a circle of radius 1 at 0 0, stretched to the ellipse and moved to the padding box's top left
                const auto toEllipse = juce::AffineTransform::scale(juce::jmax(1.0f, padding.getWidth() * 0.9f), juce::jmax(1.0f, padding.getHeight() * 0.3f))
                                           .translated(padding.getX(), padding.getY());
                juce::ColourGradient cg(juce::Colour(0xff93979a).withMultipliedAlpha(opacity), 0.0f, 0.0f,
                                        juce::Colour(0xff05080a).withMultipliedAlpha(opacity), 1.0f, 0.0f, true);
                cg.addColour(0.28, juce::Colour(0xff767f84).withMultipliedAlpha(opacity));
                cg.addColour(0.55, juce::Colour(0xff434e56).withMultipliedAlpha(opacity));
                cg.addColour(0.80, juce::Colour(0xff171e23).withMultipliedAlpha(opacity));
                juce::Graphics::ScopedSaveState s(g);
                g.addTransform(toEllipse);
                g.setGradientFill(cg);
                g.fillPath(glint, toEllipse.inverted());
            }
            g.setGradientFill(gradient(inner, { { 0.0f, juce::Colour(0xff46586a) }, { 0.4f, juce::Colour(0xff1c262e) }, { 1.0f, juce::Colour(0xff05080a) } }));
            g.fillRoundedRectangle(inner, screenCorner - 2.0f);
            return;
        }
        // the edge a 1 px ring round the glass, not under it, so an off screen's 0.4 shows the card, never the edge
        // through the glass
        const auto glass = area.reduced(1.0f);
        juce::Path edge;
        edge.addRoundedRectangle(area, screenCorner);
        edge.addRoundedRectangle(glass, screenCorner - 1.0f);
        edge.setUsingNonZeroWinding(false);
        g.setGradientFill(light ? gradient(area, { { 0.0f, juce::Colour(0xffc3d0d9) }, { 0.45f, juce::Colour(0xff50606c) }, { 1.0f, juce::Colour(0xff0c1115) } })
                                : gradient(area, { { 0.0f, juce::Colour(0xff5a626e) }, { 0.45f, juce::Colour(0xff272c34) }, { 1.0f, juce::Colour(0xff050607) } }));
        g.fillPath(edge);
        g.setGradientFill(light ? gradient(glass, { { 0.0f, juce::Colour(0xff46586a) }, { 0.4f, juce::Colour(0xff1c262e) }, { 1.0f, juce::Colour(0xff05080a) } })
                                : gradient(glass, { { 0.0f, juce::Colour(0xff2a313a) }, { 0.4f, juce::Colour(0xff12161b) }, { 1.0f, juce::Colour(0xff050608) } }));
        g.fillRoundedRectangle(glass, screenCorner - 1.0f);
    }

    void drawKnobStill(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k)
    {
        // WP36's knob (the layout draft's .nk): the cap's shadow and the cap from kept pictures (Ice the draft's pale cap
        // and its layered shadows, Fresh the first version's dark .nk-disc). 0.29.0 (the designer's note of 20 December,
        // the knob rings): the dark track is no longer here, under the whole ring: drawKnobMoving draws it only where the
        // value arc is not, so its edge no longer shows as a faint dark line along the arc
        const auto& p = skin.colours;
        const auto geo = knobGeometry(k);
        noteDrawn("dial", disc(c, geo.outer));
        const float scale = scaleOf(g);
        float half = 0.0f;
        drawRound(g, capShadowPicture(p.light, geo.cap, scale, half, k.raised), c, scale);
        drawRound(g, capPicture(p.light, geo.cap, scale, half, k.raised), c, scale);
    }

    void drawKnobMoving(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k, const KnobMarks& marks)
    {
        const auto& p = skin.colours;
        const auto geo = knobGeometry(k);
        const float value = juce::jlimit(0.0f, 1.0f, k.value);
        const float lo = juce::jmin(value, k.bandFrom), hi = juce::jmax(value, k.bandFrom);
        const bool arc = skin.valueMarks && hi - lo > 0.004f;
        const auto band = [&](float a, float b, float radius, float width)
        {
            if (b - a < 1.0e-4f)
                return;
            g.strokePath(arcOf(c, radius, a, b), juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        };
        // 0.29.0 (the designer's note of 20 December, the knob rings): the dark track (270 degrees, flat ends; the switch
        // in Prefs shows or hides it) only where the value arc is not, running 0.4 under an end of the arc that meets it
        // (his page.js), so no faint dark line shows along the arc
        if (skin.valueMarks)
        {
            g.setColour(p.track);
            if (arc)
            {
                const float under = 0.4f / (geo.middle * juce::MathConstants<float>::pi * 1.5f);
                if (lo > 0.0f)
                    band(0.0f, juce::jmin(hi, lo + under), geo.middle, geo.width);
                if (hi < 1.0f)
                    band(juce::jmax(lo, hi - under), 1.0f, geo.middle, geo.width);
            }
            else
                band(0.0f, 1.0f, geo.middle, geo.width);
            noteDrawn("track", disc(c, geo.outer), arc ? juce::String(lo, 3) + " " + juce::String(hi, 3) : juce::String("whole"));
        }
        // "Can take what you hold" (WP36, its repair): the whole ring cut into segments, the same gaps through the value
        // arc as through the empty track (cut below, after the arc); Fresh's empty track in #8a9aa6 between them, Ice's
        // keeps its own colour
        const bool cut = marks.dashed && skin.valueMarks;
        if (cut && ! p.light)
        {
            g.setColour(juce::Colour(0xff8a9aa6));
            if (arc)
            {
                band(0.0f, lo, geo.middle, geo.width);
                band(hi, 1.0f, geo.middle, geo.width);
            }
            else
                band(0.0f, 1.0f, geo.middle, geo.width);
        }
        // the value arc in the section's colour, from the cap's edge to the ring's (from the middle on a knob with one)
        if (arc)
        {
            g.setColour(k.band);
            band(lo, hi, geo.middle, geo.width);
            noteDrawn("arc", disc(c, geo.middle));
            // the cap's shadow falls on it as on the track (the draft's): its kept picture again, held to the arc
            if (shadowOverArc)
            {
                juce::Graphics::ScopedSaveState s(g);
                juce::Path held;
                juce::PathStrokeType(geo.width, juce::PathStrokeType::curved, juce::PathStrokeType::butt).createStrokedPath(held, arcOf(c, geo.middle, lo, hi));
                g.reduceClipRegion(held);
                const float scale = scaleOf(g);
                float half = 0.0f;
                drawRound(g, capShadowPicture(p.light, geo.cap, scale, half, k.raised), c, scale);
            }
        }
        // the cut: gaps 2.6 long after every 3 along the middle line (the old dashed rings', scaled with the ring), from
        // the cap's edge past the ring's, in the plate's colour, through the value arc and the empty track alike; a span
        // shown stays whole (an armed source's existing span uncut). Each gap a filled ring piece, all in one path filled
        // once (the last round's stroked arcs cost 1.07 ms on 23 knobs, the stroker's).
        if (cut)
        {
            const float unit = geo.outer / 19.36f, dash = 3.0f * unit, gap = 2.6f * unit;
            const float length = geo.middle * juce::MathConstants<float>::pi * 1.5f; // 270 degrees along the middle line
            const float inner = geo.cap, outer = geo.outer + 0.6f;
            juce::Path gaps;
            int throughArc = 0;
            for (float s = dash; s < length; s += dash + gap)
            {
                std::vector<std::pair<float, float>> pieces { { s / length, juce::jmin(1.0f, (s + gap) / length) } };
                for (const auto& span : marks.spans)
                {
                    const float sa = juce::jlimit(0.0f, 1.0f, juce::jmin(span.from, span.to)), sb = juce::jlimit(0.0f, 1.0f, juce::jmax(span.from, span.to));
                    std::vector<std::pair<float, float>> left;
                    for (const auto& [x, y] : pieces)
                    {
                        if (sb <= x || sa >= y)
                        {
                            left.emplace_back(x, y);
                            continue;
                        }
                        if (sa > x)
                            left.emplace_back(x, sa);
                        if (sb < y)
                            left.emplace_back(sb, y);
                    }
                    pieces = std::move(left);
                }
                for (const auto& [x, y] : pieces)
                    if (y - x > 1.0e-4f)
                    {
                        // the outer edge forward, the inner edge back, closed
                        gaps.addCentredArc(c.x, c.y, outer, outer, 0.0f, angleOf(x), angleOf(y), true);
                        gaps.addCentredArc(c.x, c.y, inner, inner, 0.0f, angleOf(y), angleOf(x), false);
                        gaps.closeSubPath();
                        throughArc += (arc && y > lo && x < hi) ? 1 : 0;
                    }
            }
            g.setColour(marks.ground);
            g.fillPath(gaps);
            noteDrawn("dashed track", disc(c, geo.outer), juce::String(throughArc)); // the gaps through the value arc
        }
        // ranges on demand (WP36): each span in its colour where the track is empty, inset (its repair): the track's
        // width less 1 on each side, the track under it, so 1 px of track frames it and the ring stays whole; a 1.8 line
        // in the track's colour along the middle where it lies over the value arc
        const float spanWidth = juce::jmax(geo.width * 0.4f, geo.width - 2.0f);
        for (const auto& span : marks.spans)
        {
            const float a = juce::jlimit(0.0f, 1.0f, juce::jmin(span.from, span.to)), b = juce::jlimit(0.0f, 1.0f, juce::jmax(span.from, span.to));
            if (b - a < 1.0e-4f)
                continue;
            const auto onTrack = [&](float x, float y)
            {
                if (y - x < 1.0e-4f)
                    return;
                if (skin.valueMarks)
                {
                    g.setColour(p.track);
                    band(x, y, geo.middle, geo.width);
                }
                g.setColour(span.colour);
                band(x, y, geo.middle, spanWidth);
            };
            if (arc)
            {
                onTrack(a, juce::jmin(b, lo));
                onTrack(juce::jmax(a, hi), b);
                g.setColour(p.track);
                band(juce::jmax(a, lo), juce::jmin(b, hi), geo.middle, 1.8f);
            }
            else
                onTrack(a, b);
            noteDrawn("span", disc(c, geo.middle), juce::String(a, 3) + " to " + juce::String(b, 3));
        }
        // the rest dot: modulated, in the gap under the ring at 6 o'clock on its middle line
        if (marks.restDot.has_value())
        {
            const auto at = disc({ c.x, c.y + geo.middle }, geo.dot);
            g.setColour(*marks.restDot);
            g.fillEllipse(at);
            if (marks.restRim)
            {
                g.setColour(juce::Colour(0xff1f2a31));
                g.drawEllipse(at.reduced(0.5f), 1.0f);
            }
            noteDrawn("rest dot", at);
        }
        // the pointer: the draft's dark one on Ice's pale cap, Fresh's light one on its dark cap
        {
            // a pinned knob's (WP36 repair): its tip at the cap's edge less 2, so it shows past the number's circle (on the
            // 38.7 knob 4.1 beside the circle, against 3.6)
            const float to = marks.pin > 0 ? juce::jmax(geo.pointerTo, geo.cap - 2.0f - geo.pointerWidth * 0.5f) : geo.pointerTo;
            juce::Path pointer;
            pointer.startNewSubPath(pointOf(c, geo.pointerFrom, value));
            pointer.lineTo(pointOf(c, to, value));
            g.setColour(p.pointer);
            g.strokePath(pointer, juce::PathStrokeType(geo.pointerWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (drawnList != nullptr) // its tip's radius, written out only for the tests
                noteDrawn("pointer", disc(pointOf(c, to, value), geo.pointerWidth * 0.5f), juce::String(to + geo.pointerWidth * 0.5f, 2));
        }
        // the live dot: the value in use, white with an ink rim on the ring's middle line
        if (marks.live.has_value())
        {
            const auto at = disc(pointOf(c, geo.middle, juce::jlimit(0.0f, 1.0f, *marks.live)), geo.liveDot);
            g.setColour(juce::Colours::white);
            g.fillEllipse(at);
            g.setColour(juce::Colour(0xff1f2a31));
            g.drawEllipse(at.reduced(0.5f), 1.0f);
            noteDrawn("live dot", at);
        }
        // the pin number on the cap, over the pointer (its tip shows past it toward the value); 0.29.0 (the designer's
        // note of 20 December, item 3): lit (the pointer on it or on its place), it no longer inverts: dark, light digit
        if (marks.pin > 0)
        {
            // 0.13.0 (D560): the designer's number badges, the chosen tab's colours (light: dark with a white digit;
            // dark: light with a dark digit), the digit in JetBrains Mono Medium; 0.25.0: the digit his badgeInk (light white)
            const auto at = disc(c, geo.pin);
            const auto ink = p.tabOn, digit = p.badgeInk;
            g.setColour(ink);
            g.fillEllipse(at);
            wordInk(g, digit);
            g.setFont(cssFont(Face::monoBold, geo.outer * 0.5f));
            shapedText(g, juce::String(marks.pin), at, juce::Justification::centred, false);
            noteDrawn(marks.pinLit ? "pin lit" : "pin", at, juce::String(marks.pin));
        }
    }

    void drawKnobMark(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k, float at)
    {
        const auto geo = knobGeometry(k);
        juce::Path mark;
        mark.startNewSubPath(pointOf(c, geo.outer + 1.5f, at));
        mark.lineTo(pointOf(c, geo.outer + 4.0f, at));
        g.setColour(skin.colours.ink);
        g.strokePath(mark, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Rectangle<float> faderThumb(juce::Rectangle<float> track, float value)
    {
        // 0.22.0 (D597): the designer's first-version block, 20 wide and 10 high on the vertical fader, centred on the
        // track, its middle where the round handle's was (0.13.0 drew the browser's default round thumb from his
        // exported pictures, which his pages never styled)
        const float v = juce::jlimit(0.0f, 1.0f, value);
        return { track.getCentreX() - 10.0f, track.getY() + track.getHeight() * (1.0f - v) - 5.0f, 20.0f, 10.0f };
    }

    void drawFaderStill(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> track, float mark)
    {
        // 0.13.0 (D560): the designer's fader has no track (faderTrack transparent), its meter beside it shows the
        // column; Volume's 0 dB mark div(cx - 9, ty + th * .2 - .5, 5, 1.5) in ink
        const auto& p = skin.colours;
        if (mark >= 0.0f)
        {
            const auto at = juce::Rectangle<float>(track.getCentreX() - 9.0f, track.getY() + track.getHeight() * (1.0f - mark) - 0.75f, 5.0f, 1.5f);
            noteDrawn("mark", at);
            g.setColour(p.ink);
            g.fillRect(at);
        }
    }

    void drawFaderMoving(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> track, float value)
    {
        // 0.13.0 (D560): no fill (faderTrackFill transparent), no shadow. 0.22.0 (D597): the handle is the designer's
        // first-version block, 3 round, in the look's thumb colour; a 1 px edge inside it (Fresh's since 0.25.0)
        const auto& p = skin.colours;
        const auto thumb = faderThumb(track, value);
        noteDrawn("thumb", thumb);
        g.setColour(p.thumb);
        g.fillRoundedRectangle(thumb, 3.0f);
        if (! p.thumbEdge.isTransparent())
        {
            g.setColour(p.thumbEdge);
            g.drawRoundedRectangle(thumb.reduced(0.5f), 2.5f, 1.0f);
        }
    }

    void drawBar(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float value, std::optional<Ring> ring,
                 std::optional<juce::Colour> fill)
    {
        // .bar: 3 round, a 1 px border in --track (the same as --line), the crisp glass edge inside it; the fill and
        // the ring (3 high along the bottom) lie over that edge, as the mock-up's children over its box-shadow
        // WP29: a dark well, 3 round, flat; the fill and the ring (3 high along the bottom) inside 1 of its edge
        const auto& p = skin.colours;
        constexpr float corner = 3.0f;
        const auto inside = area.reduced(1.0f);
        noteDrawn("bar", area);
        g.setColour(p.barGround);
        g.fillRoundedRectangle(area, corner);
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(rounded(inside, corner - 1.0f));
        const float v = juce::jlimit(0.0f, 1.0f, value);
        if (v > 0.0f)
        {
            g.setColour(fill.value_or(p.barFill));
            g.fillRect(inside.withWidth(inside.getWidth() * v));
        }
        if (ring.has_value())
        {
            const float from = juce::jlimit(0.0f, 1.0f, std::min(ring->from, ring->to)), to = juce::jlimit(0.0f, 1.0f, std::max(ring->from, ring->to));
            g.setColour(ring->colour);
            g.fillRect(inside.getX() + inside.getWidth() * from, inside.getBottom() - 3.0f, inside.getWidth() * (to - from), 3.0f);
        }
    }

    void drawChip(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, juce::Colour colour, bool inUse)
    {
        // WP29's modulator chip: a well, 8 round, flat; in use a 1 px edge in its colour (the chosen one's fill and 2 px
        // edge are its section's own drawing)
        const auto& p = skin.colours;
        constexpr float corner = 8.0f;
        noteDrawn("chip", area);
        g.setColour(p.well);
        g.fillRoundedRectangle(area, corner);
        if (inUse)
        {
            g.setColour(colour.withAlpha(0.55f));
            g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        }
    }

    void drawChipCopy(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, juce::Colour colour)
    {
        // .chip.ghost (questions-2.html?q=1 way A): the chip, its edge in the source's colour, with the shadow of what
        // floats (--f) in place of the plate's
        const auto& p = skin.colours;
        constexpr float corner = 8.0f;
        noteDrawn("chip", area);
        drawFloatShadow(g, skin, area, corner);
        g.setColour(p.well);
        g.fillRoundedRectangle(area, corner);
        g.setColour(colour);
        g.drawRoundedRectangle(area.reduced(1.0f), corner - 1.0f, 2.0f);
    }

    void drawCap(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool hot, bool small)
    {
        // 0.13.2 (D566): the designer's small button (smallFill, smallShadow none) for a button on a card or a box, where
        // his button's colour is the ground's own
        if (small && ! hot)
        {
            noteDrawn("cap", area);
            g.setColour(skin.colours.smallFill);
            g.fillRoundedRectangle(area, 6.0f);
            return;
        }
        // WP29's button (the drawing's btn and tabRow): flat, 6 round, in the button's colour; on Ice a 1 px edge
        // (3.69 to 1 on the face); `hot`, the chosen tab, filled in ink, no edge
        // 0.13.0 (D560): the designer's button, no edge; 1 down in the shadow's ink (0 1px 2px) and, on the light look,
        // a light line inside its top (inset 0 1px 0 #f3f7f9); the chosen tab flat. 0.25.0: the shadow blurred by 2 as
        // CSS draws it (no longer a solid band), the dark look's at .5 with its own light line (white at .07, plateLine)
        const auto& p = skin.colours;
        constexpr float corner = 6.0f;
        noteDrawn("cap", area);
        if (! hot && p.buttonNear > 0.0f)
            softBelow(g, area, corner, 1.0f, p.shadowInk.withAlpha(p.buttonNear));
        g.setColour(hot ? p.tabOn : p.capTop);
        g.fillRoundedRectangle(area, corner);
        if (! hot && ! p.plateLine.isTransparent())
            insetTop(g, area, corner, 1.0f, p.plateLine);
        if (! hot && ! p.buttonEdge.isTransparent())
        {
            g.setColour(p.buttonEdge);
            g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        }
    }

    void drawTopCap(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // the top bar's button: on the dark band in both looks, no edge
        noteDrawn("cap", area);
        g.setColour(skin.colours.topButton);
        g.fillRoundedRectangle(area, 6.0f);
    }

    void drawWell(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float corner, std::optional<juce::Colour> ground)
    {
        // WP29: a dark well, 4 round, flat (the tab row's wells, the top bar's tempo and name); 6 in the screens around
        // the panel (WP41, the designer's top bar wells); 0.25.0: `ground` where it is not the well's (nameWell)
        const auto& p = skin.colours;
        noteDrawn("well", area);
        g.setColour(ground.value_or(p.screen));
        g.fillRoundedRectangle(area, corner);
    }

    void drawPin(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool on)
    {
        // .pin (coolsynth-etched-effects-row.html): a 13 by 13 drawing scaled to `area`; held, filled and drawn in --gen;
        // free, only drawn, in --text at 45 %
        const auto toArea = juce::AffineTransform::scale(area.getWidth() / 13.0f, area.getHeight() / 13.0f).translated(area.getX(), area.getY());
        juce::Path head;
        head.startNewSubPath(4.2f, 1.5f);
        head.lineTo(8.8f, 1.5f);
        head.lineTo(8.2f, 5.0f);
        head.lineTo(10.3f, 7.2f);
        head.lineTo(2.7f, 7.2f);
        head.lineTo(4.8f, 5.0f);
        head.closeSubPath();
        juce::Path stem;
        stem.startNewSubPath(6.5f, 7.2f);
        stem.lineTo(6.5f, 12.0f);
        juce::Path headOutline, stemOutline;
        juce::PathStrokeType(1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt).createStrokedPath(headOutline, head, toArea);
        juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath(stemOutline, stem, toArea);
        // the page's opacity is the whole drawing's: the head's and the stem's outlines filled as one path, so where they
        // meet a free pin is not darker
        headOutline.addPath(stemOutline);
        g.setColour(on ? skin.colours.source : skin.colours.ink.withMultipliedAlpha(0.45f));
        if (on) // held: opaque, so its fill may lie under the outline
            g.fillPath(head, toArea);
        g.fillPath(headOutline);
    }

    void drawLens(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on, std::optional<juce::Colour> ring)
    {
        // WP29: a lens is a power dot (filled when on, hollow when off)
        drawPowerDot(g, skin, centre, on, skin.colours.lensOn, ring);
    }
}
