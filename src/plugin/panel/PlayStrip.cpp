#include "plugin/panel/PlayStrip.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Trace.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/Part.h"
#include "synth/v3/SoundUnit.h"
#include "presets/FactoryPresets.h"

/*
    Layout, in design pixels, read off coolsynth-etched-window.html, state "Lid closed", width 1280, through the page's
    own DOM (getBoundingClientRect at a device pixel ratio of 1). Everything is where the drawing has it. The drawing's
    frame is 614.34 high and the board 614 (ViewState rounds it): the knobs' section ends at 324 for the drawing's
    324.34 (its bottom padding 0.34 shorter), so the sections under it sit 0.34 higher than the drawing's.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String editedWords(" (edited)"); // after an edited sound's name (D421)

        // The top bar (.tb): y 1 to 47, its rule at 46. Every cap and well on whole pixels, 10 to 36 (the drawing's 10.5 to
        // 36.5, which smeared each 1 px edge over two rows), and every text's capitals on their middle, 23 (D406).
        constexpr float barTop = 10.0f, barHeight = 26.0f, barMiddle = barTop + barHeight * 0.5f, inBar = barMiddle - barTop;
        const juce::Rectangle<float> previousArea { 151.0f, barTop, 22.0f, barHeight };
        const juce::Rectangle<float> nameArea { 181.0f, barTop, 230.0f, barHeight };
        const juce::Rectangle<float> nextArea { 419.0f, barTop, 22.0f, barHeight };
        // Save (0.9.5, K12): the bar's cap 8 after "›", always shown; Revert and the room line after it (roomX)
        float saveRight();
        float roomStart();
        // the drawing's Arp cap, 60 wide, 8 before the tempo (WP10 chunk 7): it switches the arp the Arp and Chord box edits
        constexpr float arpWidth = 60.0f, tempoWidth = 85.0f;
        const juce::Rectangle<float> prefsArea { 1204.0f, barTop, 59.0f, barHeight };
        constexpr float barGap = 8.0f; // the top bar's gap between its parts (.tb), between every two of them

        // Panic (D404): the kit's cap as Prefs is, the bar's gap before Prefs. As the drawing's flex row would place it,
        // the parts before it (the load, the tempo, the Arp cap) move left, and the room line has as
        // much less room. The load's room is as wide as "CPU 100%", its widest, and its reading stands at the room's
        // right, so the gap before Panic stays 8 at every reading (D406). Measured at first use, when the fonts are there.
        float panicWidth()
        {
            static const float w = std::round(prefsArea.getWidth() - widthOf(type::cap(), "PREFS") + widthOf(type::cap(), "PANIC"));
            return w;
        }
        juce::Rectangle<float> panicArea() { return { prefsArea.getX() - barGap - panicWidth(), barTop, panicWidth(), barHeight }; }
        // Undo and Redo (WP15, TODO 53): square caps as "‹" and "›", 22 wide, the bar's gap between them and before Panic;
        // the parts before them move left by their room, as for Panic (D406)
        juce::Rectangle<float> redoArea() { return { panicArea().getX() - barGap - previousArea.getWidth(), barTop, previousArea.getWidth(), barHeight }; }
        juce::Rectangle<float> undoArea() { return redoArea().translated(-(previousArea.getWidth() + barGap), 0.0f); }
        juce::Rectangle<float> loadArea()
        {
            static const float w = std::max(44.0f, std::ceil(widthOf(type::silk(), "CPU 100%")));
            return { undoArea().getX() - barGap - w, barTop, w, barHeight };
        }
        // the voices sounding of the most allowed (D404, D406): its room as wide as "88/88 voices"; it stands 8 before the
        // CPU reading, the room it does not need between it and the tempo
        float voicesWidth()
        {
            static const float w = std::ceil(widthOf(type::silk(), "88/88 VOICES"));
            return w;
        }
        juce::Rectangle<float> tempoArea() { return { loadArea().getX() - barGap - voicesWidth() - barGap - tempoWidth, barTop, tempoWidth, barHeight }; }
        // TAP (0.9.5, D474 A, WP19 Part 2): 45 wide, the bar's gap before the tempo, in the app only; the Arp cap and the
        // room line then stand its room and gap further left
        constexpr float tapWidth = 45.0f;
        juce::Rectangle<float> tapArea() { return { tempoArea().getX() - barGap - tapWidth, barTop, tapWidth, barHeight }; }
        float beforeArp(bool tap) { return (tap ? tapArea() : tempoArea()).getX(); }
        juce::Rectangle<float> roomArea(bool tap) { return { roomStart(), barTop, beforeArp(tap) - barGap - arpWidth - barGap - roomStart(), barHeight }; }
        juce::Rectangle<float> arpArea(bool tap) { return { beforeArp(tap) - barGap - arpWidth, barTop, arpWidth, barHeight }; }
        // Revert (WP10 chunk 6, D430): the bar's cap 8 after "›", .cap2's 1 px edges and 11 inside them; the room line
        // after it then, the bar's gap on
        // Save (K12, 0.9.5) as Revert is, 8 after "›" and always there, so it does not move when Revert comes
        juce::Rectangle<float> saveArea()
        {
            static const float w = std::ceil(2.0f + 22.0f + widthOf(type::cap(), "SAVE"));
            return { nextArea.getRight() + barGap, barTop, w, barHeight };
        }
        float saveRight() { return saveArea().getRight(); }
        float roomStart() { return saveRight() + barGap; }
        juce::Rectangle<float> revertArea()
        {
            static const float w = std::ceil(2.0f + 22.0f + widthOf(type::cap(), "REVERT"));
            return { saveRight() + barGap, barTop, w, barHeight };
        }
        // The glass (.gx) in its section (y 47 to 180, its rule at 179): 1246 wide, ending on the panel's right line 1263
        // with Prefs, the lid's button and the rows (D406)
        const juce::Rectangle<float> glassArea { 17.0f, 57.0f, 1246.0f, 112.0f };
        // The knobs' section (y 180 to 324, its rule at 323), as coolsynth-etched-additions.html section 2 "Aligned" lays
        // it out (D406): Macros and Always on the same lines, one label line, one plate top and bottom (on whole pixels,
        // the page's 209.5 to 313.34), the knobs standing on one line so their names and values share theirs; Always
        // with seven knobs, its plate 13 inside each side as the Macros plate is; the lid's button centred on the plates.
        constexpr float wordMiddle = 194.0f, plateTop = 209.0f, plateHeight = 104.0f;
        const juce::Rectangle<float> macroStripArea { 17.0f, plateTop, 644.0f, plateHeight };
        const juce::Rectangle<float> alwaysStripArea { 673.0f, plateTop, 398.0f, plateHeight };
        constexpr float macroX = 37.0f, macroStep = 78.0f, macroY = plateTop + 11.0f, macroSize = 58.0f;
        constexpr float alwaysX = 688.0f, alwaysStep = 54.0f, alwaysSize = 44.0f, alwaysY = macroY + macroSize - alwaysSize;
        constexpr int alwaysCount = 7;
        // The lid's button, right-aligned on 1263 (.cap2.big), its middle on the plates': "Open the lid ▾" with the lid
        // closed, "Close the lid ▴" open; whole widths of the page's 147.55 and 154.09
        constexpr float lidHeight = 40.0f, lidTop = plateTop + (plateHeight - lidHeight) * 0.5f;
        const juce::Rectangle<float> lidClosedArea { 1263.0f - 148.0f, lidTop, 148.0f, lidHeight };
        const juce::Rectangle<float> lidOpenArea { 1263.0f - 155.0f, lidTop, 155.0f, lidHeight };

        // The glass's drawing (glass() of coolsynth-etched-live-picture.html, its BASE ways), in the glass's own
        // coordinates: a trace gh high under its tag and name, the rows of layers A and B, the master effects' line
        // between them; the meter where the contents span the glass (WP10 chunk 2)
        using GM = PlayStrip::Measures;
        constexpr float gh = GM::traceHeight, ya = GM::rowA, yb = GM::rowB, fy = GM::effectsRow, mid = GM::middle, glassH = GM::height;
        constexpr float mx = GM::meterX;
        // with no master effect (the drawing always has one): the meter as far after the joint's arrow as after the last
        // effect's, 18 after its tip
        constexpr float jointToMeter = 18.0f + 18.0f;
        // a trace in the drawing's 96 by 70 (pathOf): x from 2 to 94, its middle at 35, a swing of 1 is 27 (D427 way A:
        // every trace's own peak at 0.85)
        constexpr float traceUnitsWide = 96.0f, traceUnitsHigh = 70.0f, traceSwing = 27.0f, ownPeak = 0.85f;
        constexpr int glassBlocks = 2 * coolsynth::synth::v3::liveLayerTraces + 6; // 13 a layer, 6 master effects

        /* A trace's line as it is drawn (.gx-gl and .gx-tr: 7 and 1.7 wide, round joins, butt ends): the region a disc
           of half the width covers as it runs along the line, cut square at the line's two ends. Found column by column,
           a quarter of a pixel across: the line's highest and lowest point in each column, widened by the disc. It is the
           picture of JUCE's stroke with curved joins to a quarter of a pixel, without that stroke's outline: a busy trace
           squeezed into a narrow block (noise at the fullest case, 128 points in 28 pixels) ran back and forth hundreds
           of times across each row of it, and JUCE's fill sorts each row's crossings, its cost growing with their square
           (the first frame times of WP10 chunk 3: 198 ms a live pass with every slot filled, 6.0 on Supersaw). This
           outline crosses a row a few times. */
        constexpr float traceColumn = 0.25f;

        struct TraceColumns
        {
            float x0 = 0.0f, x1 = 0.0f;
            std::vector<float> lo, hi; // each column's highest point (the smallest y) and its lowest
            std::vector<float> tops, feet; // the outline's, at each column's edge (kept, not made again each frame)
        };

        /** The line through the points, column by column: where it runs in each, its corners and its ends included. */
        void columnsOf(TraceColumns& c, const float* xs, const float* ys, int n)
        {
            c.x0 = xs[0];
            c.x1 = xs[n - 1];
            const int count = std::max(1, static_cast<int>(std::ceil((c.x1 - c.x0) / traceColumn)));
            c.lo.assign(static_cast<std::size_t>(count), std::numeric_limits<float>::max());
            c.hi.assign(static_cast<std::size_t>(count), std::numeric_limits<float>::lowest());
            const auto take = [&c, count](int k, float y)
            {
                const auto at = static_cast<std::size_t>(juce::jlimit(0, count - 1, k));
                c.lo[at] = std::min(c.lo[at], y);
                c.hi[at] = std::max(c.hi[at], y);
            };
            take(0, ys[0]);
            for (int i = 0; i + 1 < n; ++i)
            {
                const float a = xs[i], b = xs[i + 1], ay = ys[i], by = ys[i + 1];
                const auto yAt = [&](float x) { return b > a ? ay + (by - ay) * (x - a) / (b - a) : by; };
                const int k0 = static_cast<int>(std::floor((a - c.x0) / traceColumn)), k1 = static_cast<int>(std::floor((b - c.x0) / traceColumn));
                for (int k = k0; k <= k1; ++k)
                {
                    const float from = std::max(a, c.x0 + traceColumn * static_cast<float>(k)), to = std::min(b, c.x0 + traceColumn * static_cast<float>(k + 1));
                    if (to < from)
                        continue;
                    take(k, yAt(from));
                    take(k, yAt(to));
                }
            }
        }

        /** The columns widened by a disc of `radius`, as one closed outline: along the tops left to right, back along the
            feet; a run of equal heights (a flat line) one edge. */
        void outlineOf(juce::Path& out, TraceColumns& c, float radius)
        {
            out.clear();
            const int count = static_cast<int>(c.lo.size());
            const int reach = static_cast<int>(std::ceil(radius / traceColumn)) + 1;
            const auto xAt = [&c](int k) { return std::min(c.x0 + traceColumn * static_cast<float>(k), c.x1); };
            c.tops.resize(static_cast<std::size_t>(count + 1));
            c.feet.resize(static_cast<std::size_t>(count + 1));
            for (int k = 0; k <= count; ++k)
            {
                const float x = xAt(k);
                float top = std::numeric_limits<float>::max(), foot = std::numeric_limits<float>::lowest();
                for (int j = std::max(0, k - reach); j < std::min(count, k + reach); ++j)
                {
                    const float from = c.x0 + traceColumn * static_cast<float>(j), to = std::min(c.x0 + traceColumn * static_cast<float>(j + 1), c.x1);
                    const float d = x < from ? from - x : x > to ? x - to : 0.0f;
                    if (d >= radius)
                        continue;
                    const float h = std::sqrt(radius * radius - d * d);
                    top = std::min(top, c.lo[static_cast<std::size_t>(j)] - h);
                    foot = std::max(foot, c.hi[static_cast<std::size_t>(j)] + h);
                }
                c.tops[static_cast<std::size_t>(k)] = top;
                c.feet[static_cast<std::size_t>(k)] = foot;
            }
            const auto& t = c.tops;
            const auto& f = c.feet;
            const auto at = [](int k) { return static_cast<std::size_t>(k); };
            out.startNewSubPath(xAt(0), t[0]);
            for (int k = 1; k <= count; ++k)
                if (k == count || t[at(k)] != t[at(k - 1)] || t[at(k)] != t[at(k + 1)])
                    out.lineTo(xAt(k), t[at(k)]);
            for (int k = count; k >= 0; --k)
                if (k == count || k == 0 || f[at(k)] != f[at(k - 1)] || f[at(k)] != f[at(k + 1)])
                    out.lineTo(xAt(k), f[at(k)]);
            out.closeSubPath();
        }

        /** A filter's Mode (D442 view 2): the SVF's and the Ladder's list setting, found in the slot's descriptor by its
            id; null for every other type. `prefix` is the slot's, "pA.p1". */
        juce::RangedAudioParameter* modeSettingOf(juce::AudioProcessorValueTreeState& state, const juce::String& prefix, const juce::String& type)
        {
            if (type != "SVF" && type != "Ladder") // the drawing's FILTER_MODES (coolsynth-etched-questions-10.html, q2)
                return nullptr;
            for (int n = 1; n <= pv::genericParameterCount; ++n)
                if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(prefix + ".p" + juce::String(n))))
                {
                    const auto& d = p->currentDescriptor();
                    const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                    if (n <= d.usedParams && one.options != nullptr && std::strcmp(one.id, "mode") == 0)
                        return p;
                }
            return nullptr;
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** A block's family colour on the glass (the drawing's COL: gen, shp, fx, amp). */
        juce::Colour familyColour(const kit::Palette& p, int family)
        {
            return family == 0 ? p.glassSource : family == 1 ? p.glassFilter : family == 2 ? p.glassEffect : p.glassAmp;
        }

        // The "Out" meter (WP08, D387): it rises at once and falls at a steady rate, with no held peak mark.
        // The rate: 20 dB in 1.7 s, the return time of the IEC 60268-10 Type I peak meter (20 dB in 1.7 +/- 0.3 s;
        // Wikipedia, "Peak programme meter")
        constexpr float meterFallDbPerSecond = 20.0f / 1.7f;
        // The scale (D397): the ten lower cells lit from these levels, finer near the top; the two red ones only while the
        // clip works.
        // Volume's turn (D406): the master volume's travel, then the boost's above it, as InterfaceModel's fader 4
        constexpr float boostShare = coolsynth::ui::InterfaceModel::masterBoostTravel, volumeTurn = 1.0f + boostShare, maxBoost = 12.0f;
        constexpr std::array<float, 10> meterCellDb { -60.0f, -48.0f, -36.0f, -24.0f, -18.0f, -12.0f, -9.0f, -6.0f, -3.0f, -1.0f };
        // A clip's red cells held this long, so one short clip is seen (0.9.7, WP23; a peak-hold of 1.5 s, as the hold
        // time of common clip lamps)
        constexpr double clipHoldSeconds = 1.5;
        // A trace this quiet is not heard: drawn flat, not raised to the glass's swing (0.9.7, WP23)
        constexpr float inaudiblePeak = 0.001f; // -60 dBFS
    }

    /** The meter's lit cells (the drawing's: 0 to 7 green, 8 and 9 amber, 10 and 11 red), over the glass's unlit ones;
        it paints only when a column's lit cells or the clip's change. */
    class PlayStrip::Meter final : public juce::Component
    {
    public:
        explicit Meter(PlayStrip& s) : strip(s)
        {
            // the mouse finds it, for its line on the hint line (WP11), which follows the meter (D429)
            setMouseClickGrabsKeyboardFocus(false);
            showHint();
        }

        std::array<float, 2> shownDb { -100.0f, -100.0f };
        std::array<int, 2> lit {};
        bool clipLit = false;

        void show(float left, float right, bool clipped, double now)
        {
            const float seconds = lastAt < 0.0 ? 0.0f : static_cast<float>(std::max(0.0, now - lastAt));
            lastAt = now;
            const std::array<float, 2> peaks { left, right };
            std::array<int, 2> cells {};
            for (std::size_t c = 0; c < 2; ++c)
            {
                // at once up, down at the steady rate
                const float db = juce::Decibels::gainToDecibels(std::abs(peaks[c]), -100.0f);
                shownDb[c] = std::max(db, std::max(-100.0f, shownDb[c] - meterFallDbPerSecond * seconds));
                for (int i = 0; i < 10; ++i)
                    if (shownDb[c] >= meterCellDb[static_cast<std::size_t>(i)])
                        cells[c] = i + 1;
            }
            showHint();
            if (clipped)
                clipUntil = now + clipHoldSeconds;
            const bool red = now < clipUntil;
            if (cells == lit && red == clipLit)
                return;
            lit = cells;
            clipLit = red;
            strip.repaints().ask(*this);
        }

        double clipUntil = -1.0e9;

        void paint(juce::Graphics& g) override
        {
            const auto o = juce::Point<float>(glassArea.getX() + mx, glassArea.getY() + glassH - 14.0f) - getPosition().toFloat();
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 12; ++i)
                {
                    const bool on = i < 10 ? i < lit[static_cast<std::size_t>(c)] : clipLit;
                    if (! on)
                        continue;
                    g.setColour(juce::Colour(i > 9 ? 0xffff5a45u : i > 7 ? 0xffffb35cu : 0xff58e06au));
                    g.fillRoundedRectangle(o.x + 20.0f * static_cast<float>(c), o.y - 7.0f * static_cast<float>(i), 15.0f, 5.0f, 1.0f);
                }
        }

        /** To a screen reader (WP12): a progress bar named "Out", its words read when asked, raising nothing. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            struct Level final : juce::AccessibilityTextValueInterface
            {
                explicit Level(Meter& m) : meter(m) {}
                bool isReadOnly() const override { return true; }
                juce::String getCurrentValueAsString() const override
                {
                    return meter.peakWords() + (meter.clipLit ? ", clipped" : "");
                }
                void setValueAsString(const juce::String&) override {}
                Meter& meter;
            };
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::progressBar, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<Level>(*this) });
        }

    private:
        /** The louder side as the meter shows it, "-6.0 dB peak"; silence at the meter's floor "-inf dB", the DAW term
            (0.9.6, WP21). */
        [[nodiscard]] juce::String peakWords() const
        {
            const float db = std::max(shownDb[0], shownDb[1]);
            return db <= -99.95f ? juce::String("-inf dB") : juce::String(db, 1) + " dB peak";
        }

        /** WP11's words: "Out: -6.0 dB peak", "Out: -inf dB" in silence. */
        void showHint()
        {
            const auto words = "Out: " + peakWords();
            if (words != getHelpText())
                setHelpText(words);
        }

        PlayStrip& strip;
        double lastAt = -1.0;
    };

    /** A block on the glass (WP10 chunks 2 and 3): its live trace, over the glass's kept image (its patch, its middle
        line and what is printed are there), its click and its hint. Its box holds the block's head, trace and scale. */
    class PlayStrip::BlockView final : public juce::Component, public Clickable
    {
    public:
        explicit BlockView(PlayStrip& s) : strip(s)
        {
            setWantsKeyboardFocus(true); // WP12: Return and Space open its card
            setMouseClickGrabsKeyboardFocus(false); // the board gives the keys to the editor (Board::mouseDown)
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

        Laid laid;

        /** Takes its block's place; its trace is flat until the next record. */
        void place(const Laid& b)
        {
            laid = b;
            const auto at = whole({ glassArea.getX() + b.x - 6.0f, glassArea.getY() + b.y - 1.0f, b.w + 12.0f, 51.0f });
            setBounds(at);
            box = { glassArea.getX() + b.x - static_cast<float>(at.getX()), glassArea.getY() + b.y + GM::traceTop - static_cast<float>(at.getY()), b.w, gh };
            drawn.clear();
            showTrace({});
        }

        /** The block's waveform from the record, its own peak at 0.85 (D427 way A), mapped as the drawing's pathOf maps
            its 96 by 70 onto the trace; repainted only when a point moved by half a pixel or more. All zero (an empty or
            silent slot): the flat line on the middle. True when it moved: the strip repaints the moved blocks as one
            rectangle (showLive). */
        bool showTrace(const coolsynth::synth::v3::LiveTrace& t, bool heard = true)
        {
            int largest = 0;
            if (heard && t.peak >= inaudiblePeak) // else flat: not raised to the glass's swing (0.9.7, WP23)
                for (const auto point : t.points)
                    largest = std::max(largest, std::abs(static_cast<int>(point)));
            constexpr int n = coolsynth::synth::v3::liveTracePoints;
            const float unit = box.getHeight() / traceUnitsHigh;
            std::array<float, n> ys {};
            for (std::size_t i = 0; i < ys.size(); ++i)
            {
                const float v = largest > 0 ? ownPeak * static_cast<float>(t.points[i]) / static_cast<float>(largest) : 0.0f;
                ys[i] = box.getY() + (traceUnitsHigh * 0.5f - traceSwing * juce::jlimit(-1.2f, 1.2f, v)) * unit;
            }
            if (drawn.size() == ys.size())
            {
                float moved = 0.0f;
                for (std::size_t i = 0; i < ys.size(); ++i)
                    moved = std::max(moved, std::abs(ys[i] - drawn[i]));
                if (moved < 0.5f)
                    return false;
            }
            drawn.assign(ys.begin(), ys.end());
            std::array<float, n> xs {};
            for (std::size_t i = 0; i < xs.size(); ++i)
                xs[i] = box.getX() + (2.0f + 92.0f * static_cast<float>(i) / static_cast<float>(n - 1)) * box.getWidth() / traceUnitsWide;
            // .gx-gl and .gx-tr: 7 and 1.7 wide on the screen whatever the block's width (non-scaling), round joins,
            // each as the outline of the region it covers (columnsOf, outlineOf)
            columnsOf(columns, xs.data(), ys.data(), n);
            outlineOf(glow, columns, 3.5f);
            outlineOf(stroke, columns, 0.85f);
            ++strip.traceRepaintCount;
            return true;
        }

        /** Its largest swing from the middle line as last drawn, over the swing of 1. */
        [[nodiscard]] float peakDrawn() const
        {
            const float unit = box.getHeight() / traceUnitsHigh, middle = box.getY() + traceUnitsHigh * 0.5f * unit;
            float largest = 0.0f;
            for (const auto y : drawn)
                largest = std::max(largest, std::abs(y - middle));
            return largest / (traceSwing * unit);
        }

        void paint(juce::Graphics& g) override
        {
            const auto colour = familyColour(strip.skin().colours, laid.block.colour);
            g.setColour(colour.withAlpha(0.17f));
            g.fillPath(glow);
            g.setColour(colour);
            g.fillPath(stroke);
        }

        /** As the mouse clicks it: the lid opens on its card (D415). */
        void click() override { strip.openCardOf(laid); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        /** For its name's value in read_screen. */
        [[nodiscard]] juce::String says() const
        {
            const auto what = laid.block.code.isEmpty() ? juce::String("Amp") : laid.block.code + " " + laid.block.name;
            auto shown = laid.form == 0 ? (laid.withMode ? "its name and mode " + laid.shown + " shown" : juce::String("its name shown"))
                       : laid.form == 1 ? "its short name " + laid.shown + " shown"
                       : laid.block.code.isEmpty() ? juce::String("no name shown") : juce::String("its tag alone");
            if (laid.block.mode.isNotEmpty() && ! laid.withMode)
                shown << ", its mode " << laid.block.mode << " left out";
            if (laid.block.missing.isNotEmpty()) // K15: MISSING in the red in its name's place
                shown = laid.shown.isNotEmpty() ? "MISSING shown in the red, " + laid.block.missing + " (file missing)"
                                                : "its tag alone, " + laid.block.missing + " (file missing)";
            return "block, " + what + ", " + shown + " (a click opens the lid on its card)";
        }

    private:
        PlayStrip& strip;
        juce::Rectangle<float> box;   // the trace's box in this component
        std::vector<float> drawn;     // the points' heights as last drawn
        juce::Path glow, stroke;      // outlined once per change, filled in paint
        TraceColumns columns;         // the line column by column, kept for the next change
    };

    /** A layer's letter on the glass: its words on the hint line (WP11), nothing drawn (the letter is printed). */
    /** A macro's name and its grip (WP09): a press that moves 5 drags the macro onto a knob, as a chip is dragged. It
        paints nothing: the name and the grip are in the strip's kept image. */
    class PlayStrip::MacroName final : public juce::Component
    {
    public:
        MacroName()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            setAccessible(false); // the mouse's grip (WP12): the macro's knob carries its name
        }
        PressDrag press;
        /** A right click: the macro's knob menu, Rename… in it (WP15 E16), as Surge XT's macro name has its menu. */
        std::function<void()> onMenu;
        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu())
                press.down();
        }
        void mouseDrag(const juce::MouseEvent& e) override { (void) press.drag(e); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                if (onMenu && getLocalBounds().contains(e.getPosition()))
                    onMenu();
                return;
            }
            (void) press.up(e);
        }
    };

    class PlayStrip::LetterSpot final : public juce::Component
    {
    public:
        LetterSpot()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setAccessible(false); // its words are the hint line's (WP12)
        }
    };

    PlayStrip::PlayStrip(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          previous(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9")), false),
          next(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), false),
          prefs(skin(), repaints(), "Prefs", false),
          panic(skin(), repaints(), "Panic", false),
          lid(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Open the lid \xe2\x96\xbe")), true, true),
          arp(skin(), repaints(), "Arp", true),
          tap(skin(), repaints(), "Tap", false),
          revert(skin(), repaints(), "Revert", false),
          saveCap(skin(), repaints(), "Save", false),
          undoCap(skin(), repaints(), "Undo", false),
          redoCap(skin(), repaints(), "Redo", false),
          name(repaints(), [this] { return nameShown(); },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // .well.name: the name, then a small arrow (.well i, 6 after it). An edited sound's name ends in
                   // "(edited)" in the name's own lettering (D421, way B of coolsynth-etched-questions-4.html?q=1): the
                   // name is cut to its 200 as before, and the words stay whole after it.
                   const auto font = type::wellName();
                   const bool edited = text.endsWith(editedWords);
                   const auto plain = edited ? text.dropLastCharacters(editedWords.length()) : text;
                   const float room = 200.0f - (edited ? widthOf(font, editedWords) : 0.0f);
                   letterCaps(g, font, skin().colours.wellName, plain, 11.0f, inBar, room);
                   float w = std::min(room, widthOf(font, plain));
                   if (edited && widthOf(font, plain) > room)
                   {
                       juce::GlyphArrangement cut; // as JUCE cuts the name to its room: the words follow its last letter
                       cut.addCurtailedLineOfText(font, plain, 0.0f, 0.0f, room, false);
                       w = cut.getNumGlyphs() > 0 ? cut.getBoundingBox(0, -1, true).getRight() : 0.0f;
                   }
                   if (edited)
                   {
                       letterCaps(g, font, skin().colours.wellName, editedWords, 11.0f + w, inBar);
                       w += widthOf(font, editedWords);
                   }
                   triangle(g, skin().colours.wellUnit, { 11.0f + w + 6.0f + 4.67f, inBar }, 10.0f, true);
               }),
          room(repaints(), [this] { return roomNow(); },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   letterCaps(g, type::silk(), skin().colours.dim, roomFitted(text.toUpperCase(), static_cast<float>(room.getWidth())), 0.0f, inBar);
               }),
          tempo(skin(), repaints(),
                TempoWell::Source { [this] { return appOwnsTempo && appOwnsTempo() ? synth.appTempo() : static_cast<double>(synth.tempoBpm()); },
                                    [this] { return appOwnsTempo && appOwnsTempo(); },
                                    [this](double bpm) { synth.chooseAppTempo(bpm); } },
                [this](juce::Graphics& g, const juce::String& text)
                {
                    // .well: the number, then its unit 6 after it on the number's baseline (D406)
                    const auto font = type::wellNumber();
                    letterCaps(g, font, skin().colours.wellInk, text, 11.0f, inBar);
                    letterOnBaseline(g, type::wellUnit(), skin().colours.wellUnit, "BPM", 11.0f + widthOf(font, text) + 6.0f, inBar + capHeightOf(font) * 0.5f);
                }),
          voices(repaints(), [this] { return juce::String(synth.voicesPlaying()) + "/" + juce::String(synth.voiceLimit()) + " voices"; },
                 [this](juce::Graphics& g, const juce::String& text)
                 {
                     letterCaps(g, type::silk(), skin().colours.dim, text.toUpperCase(), 0.0f, inBar, static_cast<float>(voices.getWidth()), juce::Justification::centredRight);
                 }),
          load(repaints(), [this]
               {
                   // U2: the app with no sound output says so here, where the eye goes for the engine's health
                   if (synth.soundOutputProblem && synth.soundOutputProblem().isNotEmpty())
                       return juce::String("No audio");
                   return "CPU " + juce::String(juce::roundToInt(synth.cpuLoad().percent[0])) + "%";
               },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // at its room's right, so the gap before Undo is the bar's 8 (D406); in the lettering's ink, yellow from
                   // 60 % and red from 90 %, the page's darker pair on silver (D406); "NO AUDIO" in the red
                   const int percent = text.retainCharacters("0123456789").getIntValue();
                   // "NO AUDIO" in a red that reads at 4.5 to 1 on each bar (measured: 5.3 on graphite, 4.7 on silver)
                   const auto& c = skin().colours;
                   const auto ink = text.startsWith("CPU") ? cpuColour(c, percent) : c.alarm;
                   letterCaps(g, type::silk(), ink,text.toUpperCase(), 0.0f, inBar, static_cast<float>(load.getWidth()), juce::Justification::centredRight);
               })
    {
        previous.square = next.square = true;
        // The buttons step to the sound before or after the playing sound in its room (D377), loaded as a click on its
        // row would
        previous.onClick = [this] { model.stepSound(-1); if (actions.changed) actions.changed(); };
        next.onClick = [this] { model.stepSound(1); if (actions.changed) actions.changed(); };
        prefs.onClick = [this] { if (actions.showPrefs) actions.showPrefs(); };
        panic.onClick = [this] { synth.requestPanic(); }; // every sound ends at once, its tails too (D404)
        lid.lit = [this] { return synth.getViewState().lidOpen; };
        lid.onClick = [this]
        {
            trace("the lid's button clicked");
            if (actions.toggleLid)
                actions.toggleLid();
        };
        previous.setHelpText("Previous sound" + dot + "click");
        next.setHelpText("Next sound" + dot + "click");
        prefs.setHelpText("Preferences" + dot + "click");
        panic.setHelpText("Panic: all sound off" + dot + "click");
        name.setHint([this] { return "Sound: " + nameShown() + dot + "click: browser"; }); // WP11's packages 9 and 10
        // a click on the sound's name opens the sound browser (D427, WP10 chunk 8)
        name.setOnClick([this] { if (actions.openBrowser) actions.openBrowser(); });
        room.setHint([this]
        {
            // its whole words when the line is cut (0.9.5)
            const auto caps = room.text().toUpperCase();
            if (roomFitted(caps, static_cast<float>(room.getWidth())) != caps)
                return room.text();
            return "Room" + dot + "kind" + dot + "layers";
        });
        voices.setHint([this] { return "Voices: " + juce::String(synth.voicesPlaying()) + "/" + juce::String(synth.voiceLimit()); });
        load.setHint([this]
        {
            if (const auto problem = synth.soundOutputProblem ? synth.soundOutputProblem() : juce::String(); problem.isNotEmpty())
                return problem + dot + "click: Preferences"; // U2: why, and where it is put right
            return "CPU load: " + juce::String(juce::roundToInt(synth.cpuLoad().percent[0])) + " %" + dot + "click: Preferences";
        });
        // a click on the load opens Preferences, as the old screen's did (D191, D399)
        load.setOnClick([this] { if (actions.showPrefs) actions.showPrefs(); });
        // the Arp cap (WP10 chunk 7, D415): lit while the arp the Arp and Chord box edits plays (the sound's, or the
        // layer's own while the box reads "Arp · layer A"); a click switches that arp, one undo step
        arp.lit = [this] { return arpIsOn(synth, arpInView(synth)); };
        arp.onClick = [this]
        {
            toggleArpInView(synth);
            if (actions.changed)
                actions.changed();
        };
        arp.setHelpText(arpSwitchWords(synth));
        // to a screen reader (WP12): the glyphs named, the lid a fold, the Arp a switch
        previous.speakAs("Previous sound");
        next.speakAs("Next sound");
        lid.speakAs("Lid");
        lid.kind = CapButton::Kind::fold;
        arp.kind = CapButton::Kind::toggle;

        for (auto* b : { &previous, &next, &prefs, &panic, &lid, &arp })
            addAndMakeVisible(*b);
        // TAP (0.9.5): two taps set the app's tempo, then the average of the last four; a 2 s pause starts again
        tap.onClick = [this]
        {
            const double now = tapClockForTesting ? tapClockForTesting() : juce::Time::getMillisecondCounterHiRes();
            if (const auto bpm = taps.tap(now); bpm.has_value() && appOwnsTempo && appOwnsTempo())
                synth.chooseAppTempo(*bpm);
            tempo.refresh();
        };
        tap.setHelpText("Tap: tap along, two taps or more set the tempo" + dot + "click");
        tap.setBounds(whole(tapArea()));
        addChildComponent(tap);
        addChildComponent(openingLine);
        addAndMakeVisible(tempo);
        for (auto* r : { &name, &room, &voices, &load })
            addAndMakeVisible(*r);
        previous.setBounds(whole(previousArea));
        next.setBounds(whole(nextArea));
        prefs.setBounds(whole(prefsArea));
        showLid(synth.getViewState().lidOpen);
        name.setBounds(whole(nameArea));
        room.setBounds(whole(roomArea(tapShown)));
        tempo.setBounds(whole(tempoArea()));
        load.setBounds(whole(loadArea()));
        placeVoices();
        panic.setBounds(whole(panicArea()));
        arp.setBounds(whole(arpArea(tapShown)));
        // Revert (WP10 chunk 6, D430, questions-8.html?q=2 way B): 8 after the "›" cap, shown only while the sound reads
        // "(edited)"; a click loads it again as it was loaded and asks nothing; the list's Undo takes it back
        revert.onClick = [this]
        {
            model.revertSound();
            if (actions.changed)
                actions.changed();
        };
        revert.setBounds(whole(revertArea()));
        addChildComponent(revert);
        // Save (K12, 0.9.5): opens Save sound, as Prefs' row and Ctrl+S in the app do
        saveCap.onClick = [this] { if (onSave) onSave(); };
        saveCap.setHelpText("Save sound" + dot + "click");
        saveCap.setBounds(whole(saveArea()));
        addAndMakeVisible(saveCap);
        // Undo and Redo (WP15, TODO 53): a click takes the step back or does it again and names it on the hint line, as
        // Ctrl+Z and Ctrl+Y do; dim with none
        for (auto* b : { &undoCap, &redoCap })
        {
            const bool isRedo = b == &redoCap;
            b->square = true;
            b->arrow = isRedo ? 2 : 1;
            b->speakAs(isRedo ? "Redo" : "Undo");
            b->onClick = [this, isRedo]
            {
                if (actions.undoStep)
                    actions.undoStep(isRedo);
                followSteps();
            };
            addAndMakeVisible(*b);
        }
        undoCap.setBounds(whole(undoArea()));
        redoCap.setBounds(whole(redoArea()));
        followSteps();

        for (int i = 0; i < 8; ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), macroSize, true);
            knob->showsIdle = true; // D404
            knob->band = skin().colours.macro[static_cast<std::size_t>(i)];
            knob->setBounds(whole(Knob::boxOf({ macroX + macroStep * static_cast<float>(i), macroY }, macroSize)));
            // the knob menu (WP11): its one learn row learns the macro itself (D448), its head the place, "Macro 3 · Warmth"
            knob->onMenu = [this, i]
            {
                auto& k = *macros[static_cast<std::size_t>(i)];
                const auto place = "Macro " + juce::String(i + 1);
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), k.name == place ? place : place + dot + k.name, k);
            };
            addAndMakeVisible(*knob);
            macros[static_cast<std::size_t>(i)] = std::move(knob);
            auto spot = std::make_unique<MacroName>();
            const int source = static_cast<int>(coolsynth::synth::v3::macroSource(i));
            auto* at = spot.get();
            spot->getProperties().set(modSourceKey(), source); // what it moves outlined while it is hovered (WP15 E14)
            spot->press.begin = [this, source, at] { if (actions.startDrag) actions.startDrag(source, *at); };
            spot->press.move = [this](const juce::MouseEvent& e) { if (actions.moveDrag) actions.moveDrag(e); };
            spot->press.drop = [this](const juce::MouseEvent& e) { if (actions.dropDrag) actions.dropDrag(e); };
            spot->onMenu = [this, i] { if (auto& k = *macros[static_cast<std::size_t>(i)]; k.onMenu) k.onMenu(); };
            addAndMakeVisible(*spot);
            macroNames[static_cast<std::size_t>(i)] = std::move(spot);
        }
        // Always (D404, D406): Glide, Brightness, Space, then the three volumes a controller's faders 1 to 3 move and
        // Volume, the Master fader with its boost above 0 dB
        static const char* const alwaysNames[] { "Glide", "Brightness", "Space", "Layer A", "Layer B", "Effects", "Volume" };
        // the old panel's places their MIDI learn takes: knobs 6 to 8, the faders 1 to 3 (10 to 12), the Master fader (9)
        static constexpr int learnPlaces[] { 6, 7, 8, 10, 11, 12, 9 };
        for (int j = 0; j < alwaysCount; ++j)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), alwaysSize, false);
            knob->showsIdle = true; // D404: Glide on an empty layer
            knob->name = alwaysNames[j];
            knob->bandFrom = j == 1 || j == 2 ? 0.5f : 0.0f; // Brightness and Space have a middle (the drawing's bi)
            knob->setBounds(whole(Knob::boxOf({ alwaysX + alwaysStep * static_cast<float>(j), alwaysY }, alwaysSize)));
            // the knob menu (WP11): Glide, Brightness and Space learn their setting, now that knobs 6 to 8 follow the card
            // (D448); Layer A, Layer B, Effects and Volume their fader, as the faders stay
            knob->onMenu = [this, j]
            {
                auto& k = *always[static_cast<std::size_t>(j)];
                if (j < 3)
                {
                    if (actions.learnSettingMenu && k.parameter() != nullptr)
                        actions.learnSettingMenu(k.parameter()->getParameterID(), k.name, k);
                }
                else if (actions.learnMenu)
                    actions.learnMenu(learnPlaces[j], k);
            };
            addAndMakeVisible(*knob);
            always[static_cast<std::size_t>(j)] = std::move(knob);
        }
        always[6]->travel = volumeTravel();
        bindKnobs();

        map.add("playStrip", *this);
        map.add("sound.previous", previous, [] { return juce::String("button, the sound before"); });
        map.add("sound.name", name, [this]
        {
            // with "(edited)" and Revert when shown (D443, WP10 chunk 6)
            return "display, " + name.text() + (revertShown ? juce::String(", Revert shown after it (play.revert)") : juce::String())
                   + ", a click opens the browser";
        });
        map.add("play.revert", revert, [this]
        {
            return "button, the sound back to " + synth.loadedName() + " as loaded, both layers, the faders as they are (Ctrl+Z "
                   "takes it back)" + (revertShown ? juce::String() : juce::String(", shown only while the sound reads (edited)"));
        });
        map.add("sound.next", next, [] { return juce::String("button, the sound after"); });
        map.add("play.save", saveCap, [this]
        {
            return "button, opens Save sound (saveSound.*)" + juce::String(tapShown ? ", as Ctrl+S does" : "");
        });
        map.add("sound.room", room, [this] { return "display, " + room.text(); });
        map.add("tempo", tempo, [this] { return (tempo.settableNow() ? "value, " : "display, ") + tempo.textNow() + " BPM"; });
        map.add("play.tap", tap, [this]
        {
            return "button, sets the app's tempo from taps: two set it, then the last four" + juce::String(tapShown ? "" : ", shown only in the app");
        });
        map.add("play.opening", openingLine, [this]
        {
            return openingLineShown ? "text, " + openingLine.getTitle() : juce::String("text, none (the app's first start shows it until the first note)");
        });
        map.add("voices", voices, [this] { return "display, " + voices.text(); });
        map.add("load", load, [this] { return "display, " + load.text(); });
        map.add("prefs", prefs, [] { return juce::String("button, opens Preferences"); });
        map.add("play.panic", panic, [] { return juce::String("button, ends every sound at once, tails too"); });
        // D443: the MCP clicks them, read_screen names their step
        for (auto* b : { &undoCap, &redoCap })
        {
            const bool isRedo = b == &redoCap;
            map.add(isRedo ? "redo" : "undo", *b, [this, b, isRedo]
            {
                const auto words = actions.stepWords ? actions.stepWords(isRedo) : juce::String();
                return "button, " + juce::String(isRedo ? "Redo" : "Undo") + (b->isEnabled() ? ", lit: " + words.fromFirstOccurrenceOf(": ", false, false)
                                                                                                : ", dim: " + words);
            });
        }
        map.add("play.arp", arp, [this]
        {
            const int shown = arpInView(synth);
            return "button, " + arpHeadOf(shown) + (arp.isLit() ? " on, lit (a click switches it off)" : " off, unlit (a click switches it on)")
                   + (shown == coolsynth::parameters::ids::soundArp ? ", the sound's arp" : ", the layer's own arp");
        });
        for (int i = 0; i < 8; ++i)
        {
            auto& k = *macros[static_cast<std::size_t>(i)];
            // idle with its reason (WP15 E16: a Free one turns, "not assigned"); Rename… in its menu
            map.add("macro." + juce::String(i + 1), k, [&k]
            {
                return "knob, " + k.name + (k.hasSetting() ? " = " + k.valueText() : juce::String(" (no setting)"))
                       + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String()) // WP15 bundle 6
                       + (k.idle() ? ", idle: " + k.idleWords() : juce::String());
            });
            // its name and grip, dragged onto a knob (WP09, D443): the MCP's drag takes it; its right click the knob's menu
            map.add("macro." + juce::String(i + 1) + ".name", *macroNames[static_cast<std::size_t>(i)],
                    [&k] { return "macro name, " + k.name + " with its grip (drag it onto a knob: the drag tool; .menu: the knob's menu, with Rename)"; });
        }
        static const char* const alwaysIds[] { "glide", "brightness", "space", "volumeA", "volumeB", "volumeFx", "volume" };
        for (int j = 0; j < alwaysCount; ++j)
        {
            auto& k = *always[static_cast<std::size_t>(j)];
            map.add(alwaysIds[j], k, [&k]
            {
                return "knob, " + k.name + " = " + k.valueText() + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String())
                       + (k.idle() ? ", idle: " + k.idleWords() : juce::String()); // the faders' reasons too (WP26 N7)
            });
        }
        map.add("lid", lid, [this]
        {
            return juce::String("button, ") + (lid.isLit() ? "the lid open, lit (a click closes it)" : "the lid closed, unlit (a click opens it)");
        });

        name.titleOf = [](const juce::String& shown) // WP12, before the first poll: "Sound: Supersaw", "Sound: Supersaw, edited"
        { return "Sound: " + (shown.endsWith(" (edited)") ? shown.dropLastCharacters(9) + ", edited" : shown); };
        poll();

        // the "Out" meter's lit cells over the glass's unlit ones (WP08); its box from its patch's left to its scale's
        // end, from "Out" to its patch's foot, so the mouse finds it over its word and its cells (WP11)
        meter = std::make_unique<Meter>(*this);
        addAndMakeVisible(*meter);
        meter->setBounds(whole({ glassArea.getX() + mx - 5.0f, glassArea.getY() + ya - 1.0f, 47.0f, glassH - 6.0f - (ya - 1.0f) }));
        map.add("meter.out", *meter, [this] { return meterSays(); });
        meter->setTitle("Out");

        // the glass's blocks (WP10 chunk 2): a view for each block it can show, hidden until a picture shows it
        for (int i = 0; i < glassBlocks; ++i)
        {
            blockViews.push_back(std::make_unique<BlockView>(*this));
            addChildComponent(*blockViews.back());
        }
        for (std::size_t r = 0; r < letters.size(); ++r)
        {
            letters[r] = std::make_unique<LetterSpot>();
            addAndMakeVisible(*letters[r]);
            letters[r]->setBounds(whole({ glassArea.getX() + GM::letterX - 4.0f, glassArea.getY() + (r == 0 ? ya : yb) + mid - 8.0f, 16.0f, 16.0f }));
            // picture.A, picture.B (U6, D443): the layer's sound and whether it is muted or solo; the blocks are glass.*
            auto& spot = *letters[r];
            map.add(r == 0 ? "picture.A" : "picture.B", spot, [&spot] { return "display, " + spot.getHelpText(); });
        }
        // the slots' switches (WP10, D390): a slot switched off is left out of the glass (D417)
        const auto addSwitch = [this](pv::SlotPath path) { switches.push_back(synth.getValueTreeState().getRawParameterValue(pv::onParameterId(path))); };
        for (const auto part : { pv::Part::a, pv::Part::b })
        {
            for (int i = 1; i <= pv::partGeneratorSlots; ++i)
                addSwitch({ part, pv::SlotKind::generator, i });
            for (int i = 1; i <= pv::partProcessorSlots; ++i)
                addSwitch({ part, pv::SlotKind::processor, i });
            for (int i = 1; i <= pv::partInsertSlots; ++i)
                addSwitch({ part, pv::SlotKind::insert, i });
        }
        for (int i = 1; i <= pv::masterEffectSlots; ++i)
            addSwitch({ pv::Part::a, pv::SlotKind::master, i });
        shownSwitches = switchesNow();
        showPicture(pictureNow());
    }

    PlayStrip::~PlayStrip()
    {
        if (meter != nullptr)
            map.remove(*meter);
        for (auto& v : blockViews)
            map.remove(*v);
        for (auto& l : letters)
            if (l != nullptr)
                map.remove(*l);
    }

    juce::Rectangle<float> PlayStrip::glassBounds() { return glassArea; }

    void PlayStrip::showLive(const coolsynth::synth::v3::LiveFrame& frame, double secondsNow)
    {
        meter->show(frame.outputPeakLeft, frame.outputPeakRight, frame.outputClipped != 0, secondsNow);
        // each block's trace (WP10 chunk 3): a layer's from its layer's traces, a master effect's from the master's; the
        // blocks that moved repainted as one rectangle around them (Repaints::askArea)
        juce::Rectangle<int> moved;
        for (std::size_t i = 0; i < laid.blocks.size() && i < blockViews.size(); ++i)
        {
            const auto& b = laid.blocks[i];
            if (b.block.wave < 0)
                continue;
            const auto wave = static_cast<std::size_t>(b.block.wave);
            bool now = false;
            if (b.row < 2 && wave < frame.layers[static_cast<std::size_t>(b.row)].traces.size())
            {
                // a layer at the bottom of its Level is off (SoundUnit::silentLevelDb): its blocks flat (0.9.7, WP23)
                const auto& layer = frame.layers[static_cast<std::size_t>(b.row)];
                now = blockViews[i]->showTrace(layer.traces[wave], layer.ampLevelDb > coolsynth::synth::v3::SoundUnit::silentLevelDb);
            }
            else if (b.row == 2 && wave < frame.masterTraces.size())
                now = blockViews[i]->showTrace(frame.masterTraces[wave]);
            if (now)
                moved = moved.isEmpty() ? blockViews[i]->getBounds() : moved.getUnion(blockViews[i]->getBounds());
        }
        if (! moved.isEmpty())
            repaints().askArea(*this, moved);
    }

    void PlayStrip::rest(double secondsNow)
    {
        meter->show(0.0f, 0.0f, false, secondsNow);
        juce::Rectangle<int> moved;
        for (auto& v : blockViews)
            if (v->showTrace({}))
                moved = moved.isEmpty() ? v->getBounds() : moved.getUnion(v->getBounds());
        if (! moved.isEmpty())
            repaints().askArea(*this, moved);
    }

    std::vector<float> PlayStrip::tracePeaks() const
    {
        std::vector<float> peaks;
        for (std::size_t i = 0; i < laid.blocks.size() && i < blockViews.size(); ++i)
            peaks.push_back(blockViews[i]->peakDrawn());
        return peaks;
    }

    std::array<int, 2> PlayStrip::meterCells() const { return meter->lit; }
    bool PlayStrip::meterClipLit() const { return meter->clipLit; }

    juce::String PlayStrip::meterSays() const
    {
        const auto db = [](float d) { return d <= -99.95f ? juce::String("-inf dB") : juce::String(d, 1) + " dB"; }; // as its hint (0.9.6)
        return "meter, Out: left " + db(meter->shownDb[0]) + " (" + juce::String(meter->lit[0]) + " cells), right " + db(meter->shownDb[1]) + " ("
               + juce::String(meter->lit[1]) + " cells), the clip's cells " + (meter->clipLit ? "lit" : "dark");
    }

    juce::Rectangle<float> PlayStrip::lidArea() const { return lidShownOpen ? lidOpenArea : lidClosedArea; }

    void PlayStrip::showLid(bool open)
    {
        lidShownOpen = open;
        lid.setText(juce::String(juce::CharPointer_UTF8(open ? "Close the lid \xe2\x96\xb4" : "Open the lid \xe2\x96\xbe")));
        lid.setHelpText((open ? juce::String("Close lid: back to the sound list") : juce::String("Open lid: edit layers and modulation"))
                        + dot + "click");
        lid.setBounds(whole(lidArea()));
        lid.refresh();
    }

    std::vector<Knob*> PlayStrip::knobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : macros)
            all.push_back(k.get());
        for (const auto& k : always)
            all.push_back(k.get());
        return all;
    }

    bool PlayStrip::followController()
    {
        // K11 (D467 B): the controller's numbers on the knobs that hold its controls now, F1 to F4 on the faders' four;
        // nothing with no controller. K10 (D467 A): a free macro's value line says where its knob went.
        const auto all = knobs();
        juce::StringArray ids;
        for (auto* k : all)
            ids.add(k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String());
        const auto badges = model.controllerBadgesOf(ids);
        bool changed = false;
        for (std::size_t i = 0; i < all.size() && i < marksShown.size(); ++i)
        {
            changed = changed || badges[i] != marksShown[i];
            marksShown[i] = badges[i];
            all[i]->setControllerMarks(badges[i]); // WP12: its description says them
        }
        const bool connected = model.controllerSetUp();
        for (int m = 0; m < 8; ++m)
        {
            const auto to = connected ? model.macroHandedTo(m) : juce::String();
            const auto words = to.isEmpty() ? juce::String() : juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 ")) + to;
            auto& k = *macros[static_cast<std::size_t>(m)];
            if (words != k.valueWordsShown())
            {
                k.setValueWords(words);
                changed = true;
            }
        }
        return changed;
    }

    juce::Point<float> PlayStrip::marksOrigin(int knob)
    {
        if (knob < 8)
            return { macroX + macroStep * static_cast<float>(knob) - 7.0f, macroY };
        return { alwaysX + alwaysStep * static_cast<float>(knob - 8) - 2.0f, macroY };
    }

    juce::String PlayStrip::controllerMarksSay() const
    {
        juce::StringArray said;
        const auto all = knobs();
        for (std::size_t i = 0; i < all.size() && i < marksShown.size(); ++i)
            if (! marksShown[i].isEmpty())
                said.add((i < 8 ? "Macro " + juce::String(static_cast<int>(i) + 1) + " " + all[i]->name : all[i]->name) + " "
                         + marksShown[i].joinIntoString(" "));
        for (int m = 0; m < 8; ++m)
            if (const auto& words = macros[static_cast<std::size_t>(m)]->valueWordsShown(); words.isNotEmpty())
                said.add("Macro " + juce::String(m + 1) + " " + words);
        return said.isEmpty() ? juce::String("none") : said.joinIntoString(", ");
    }

    void PlayStrip::paintHandedWords(juce::Graphics& g, const Knob& k) const
    {
        const auto& p = skin().colours;
        const auto words = k.valueWordsShown().fromFirstOccurrenceOf(" ", false, false).toUpperCase();
        const auto area = k.numberArea() + k.getPosition().toFloat();
        // on the value's baseline: the number's font box centred in its line (kit::shapedText), its baseline at its ascent
        const auto nf = Knob::numberFont();
        const float baseline = area.getCentreY() - (nf.getAscent() + nf.getDescent()) * 0.5f + nf.getAscent();
        const auto font = Knob::nameFont();
        // the arrow drawn (the faces lack U+2192): 7 long, its head 2.5 each way, 1.2 thick, on the capitals' middle,
        // a space before the word, as "→ " is set in the drawing
        constexpr float arrowLength = 7.0f, head = 2.5f, stroke = 1.2f;
        const float space = widthOf(font, " ");
        const float total = arrowLength + space + widthOf(font, words);
        const float x = area.getCentreX() - total * 0.5f;
        const float y = baseline - capHeightOf(font) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath(x, y);
        arrow.lineTo(x + arrowLength, y);
        arrow.startNewSubPath(x + arrowLength - head, y - head);
        arrow.lineTo(x + arrowLength, y);
        arrow.lineTo(x + arrowLength - head, y + head);
        g.setColour(p.dim);
        g.strokePath(arrow, juce::PathStrokeType(stroke, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        kit::noteDrawn("mark", arrow.getBounds().expanded(stroke * 0.5f), "arrow");
        letterOnBaseline(g, font, p.dim, words, x + arrowLength + space, baseline);
    }

    void PlayStrip::bindKnobs()
    {
        auto& state = synth.getValueTreeState();
        // The sound's 8 macros (D375, D380), named as Home's two Macros pages name them: the sound's own names, else
        // the roles on 1 to 4. A macro with no name that no routing of either layer reads is the drawing's "Free" knob,
        // faint, with no number. A macro a routing reads but the sound does not name has its plain name, "Macro 5"
        // (D401).
        const std::array<coolsynth::ui::Page, 2> pages { model.livePageAt(coolsynth::ui::InterfaceModel::macrosPage),
                                                         model.livePageAt(coolsynth::ui::InterfaceModel::moreMacrosPage) };
        for (int i = 0; i < 8; ++i)
        {
            auto& k = *macros[static_cast<std::size_t>(i)];
            k.band = skin().colours.macro[static_cast<std::size_t>(i)];
            const auto& page = pages[static_cast<std::size_t>(i / 4)];
            const bool named = synth.macroNames()[static_cast<std::size_t>(i)].isNotEmpty();
            const bool free = ! named && ! synth.layerReadsMacro(0, i) && ! synth.layerReadsMacro(1, i);
            // WP15 E16: a Free knob turns like any other, its macro's value kept with the sound for when a routing reads
            // it; it stays pale, idle with "not assigned" (InterfaceModel::idleReason)
            auto* p = state.getParameter(page.ids[static_cast<std::size_t>(i % 4)]);
            const auto& label = page.labels[static_cast<std::size_t>(i % 4)];
            k.name = free ? juce::String("Free") : (label.isNotEmpty() ? label : "Macro " + juce::String(i + 1));
            freeShown[static_cast<std::size_t>(i)] = free;
            if (free && p != nullptr) // D444: the Free knob's line starts with its printed word, "Free · Macro 6: 50 %"
                k.describe = [i, p] { return "Free" + dot + "Macro " + juce::String(i + 1) + ": " + p->getCurrentValueAsText(); };
            else if (p != nullptr) // U8 (0.9.5): its name and value, then what it moves, "moves A · P2 Ladder Cutoff +40 %"
                k.describe = [this, i, p, &k] { return k.name + ": " + p->getCurrentValueAsText() + macroMoves(i); };
            else
                k.describe = nullptr;
            k.bind(p);
            // pointing at it or turning it lights what it moves, as its name does (U8, WP15 E14)
            k.getProperties().set(modSourceKey(), static_cast<int>(coolsynth::synth::v3::macroSource(i)));
        }
        placeMacroNames();
        const auto part = model.part() == 1 ? pv::Part::b : pv::Part::a;
        always[0]->bind(state.getParameter(pv::voiceParameterId(part, "glide")));
        {
            // GLIDE names its layer while both layers play (WP27 repair): "GLIDE A" on the knob, "A · Glide" on the hint
            // line and in read_screen; it follows the layer tab (E10)
            auto& glide = *always[0];
            const bool both = ! model.layerEmpty(0) && ! model.layerEmpty(1) && model.soloLayer() < 0;
            const juce::String letter = model.part() == 1 ? "B" : "A";
            glide.name = both ? "Glide " + letter : juce::String("Glide");
            if (both)
                glide.describe = [&glide, letter] { return letter + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 Glide: ")) + glide.valueText(); };
            else
                glide.describe = nullptr;
        }
        always[1]->bind(state.getParameter(coolsynth::parameters::ids::brightness));
        always[2]->bind(state.getParameter(coolsynth::parameters::ids::space));
        always[3]->bind(state.getParameter(coolsynth::parameters::ids::volumeA));
        always[4]->bind(state.getParameter(coolsynth::parameters::ids::volumeB));
        always[5]->bind(state.getParameter(coolsynth::parameters::ids::volumeFx));
        always[6]->bind(state.getParameter(coolsynth::parameters::ids::volumeMaster));
        for (int j = 0; j < alwaysCount; ++j)
            always[static_cast<std::size_t>(j)]->band = skin().colours.valueBand;
        for (auto* k : knobs())
        {
            k->setTitle(k->name);
            k->setHelpText(k->hint());
        }
    }

    juce::Rectangle<float> PlayStrip::gripArea(int macro) const
    {
        const auto& k = *macros[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        const auto label = k.nameArea() + k.getPosition().toFloat();
        const float w = kit::shapedWidth(Knob::nameFont(), k.name.toUpperCase());
        const float left = label.getCentreX() - w * 0.5f;
        return { left - 4.0f - 5.0f, macroNameMiddle(macro) - 3.5f, 5.0f, 7.0f };
    }

    float PlayStrip::macroNameMiddle(int macro) const
    {
        // the name's capitals' middle: shapedText centres the line's ascent and descent in the name's box
        const auto& k = *macros[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        const auto label = k.nameArea() + k.getPosition().toFloat();
        const auto& shaped = kit::detail::shapedOf(Knob::nameFont(), k.name.toUpperCase());
        const float baseline = label.getCentreY() - shaped.box.getHeight() * 0.5f - shaped.box.getY();
        return baseline - capHeightOf(Knob::nameFont()) * 0.5f;
    }

    juce::Rectangle<float> PlayStrip::macroNameArea(int macro) const
    {
        const auto& k = *macros[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        const auto label = k.nameArea() + k.getPosition().toFloat();
        const float w = kit::shapedWidth(Knob::nameFont(), k.name.toUpperCase());
        const auto grip = gripArea(macro);
        return { grip.getX(), label.getY(), label.getCentreX() + w * 0.5f - grip.getX(), label.getHeight() };
    }

    void PlayStrip::placeMacroNames()
    {
        for (int i = 0; i < 8; ++i)
        {
            auto& spot = *macroNames[static_cast<std::size_t>(i)];
            const auto& k = *macros[static_cast<std::size_t>(i)];
            spot.setBounds(whole(macroNameArea(i)));
            // WP11 (D429): "Warmth · drag onto a knob: modulate", a Free one "Free · drag onto a knob: modulate"
            spot.setHelpText(k.name + dot + "drag onto a knob: modulate");
        }
    }

    Knob::Travel PlayStrip::volumeTravel()
    {
        auto& state = synth.getValueTreeState();
        auto* master = state.getParameter(coolsynth::parameters::ids::volumeMaster);
        auto* boost = state.getParameter(coolsynth::parameters::ids::masterBoost);
        Knob::Travel t;
        if (master == nullptr || boost == nullptr)
            return t;
        const auto boostDb = [boost] { return boost->convertFrom0to1(boost->getValue()); };
        t.position = [master, boostDb] { return (master->getValue() + boostShare * boostDb() / maxBoost) / volumeTurn; };
        t.text = [master, boostDb]
        {
            const float db = boostDb();
            return db > 0.0f ? "+" + juce::String(db, 1) + " dB" : master->getCurrentValueAsText();
        };
        t.moveTo = [this, master, boost](float at)
        {
            // below the top no boost; above it the master at its top (D225: what the knob shows is what plays)
            const float travel = at * volumeTurn;
            model.dragTo(*master, std::min(1.0f, travel));
            model.dragTo(*boost, boost->convertTo0to1(travel > 1.0f ? maxBoost * (travel - 1.0f) / boostShare : 0.0f));
        };
        t.fromText = [master](const juce::String& typed) -> std::optional<float>
        {
            const auto number = typed.retainCharacters("+-.0123456789");
            if (number.isEmpty())
                return std::nullopt;
            const float db = number.getFloatValue();
            if (db > 0.0f)
                return (1.0f + boostShare * std::min(maxBoost, db) / maxBoost) / volumeTurn;
            return master->getValueForText(typed) / volumeTurn;
        };
        t.gesture = { master, boost };
        t.resetTo = 1.0f / volumeTurn; // the top, 0 dB
        t.mark = 1.0f / volumeTurn;    // 0 dB at four fifths of the turn, marked on the ring
        return t;
    }

    juce::String PlayStrip::nameShown() const
    {
        // an edited sound: "Supersaw (edited)", the words of the sound list's Undo row (D421); a ▶ audition in the
        // browser leaves it on the sound loaded (WP14)
        return synth.nameInWork() + (synth.dirtyInWork() ? editedWords : juce::String());
    }

    juce::String PlayStrip::roomNow() const
    {
        // A sampled instrument being read in: "Loading Glockenspiel…" until it is in (WP14), under the name it is for
        if (const auto instrument = model.loadingInstrumentName(); instrument.isNotEmpty())
            return "Loading " + instrument + juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        // The line ends with the layer mode (D406, the additions page's "Main Stage · Lead · Stack", "Velocity split
        // 64"). A sound of one layer has no mode to show: its line ends after its kind, "Workshop · Lead" (D414). An
        // edited sound says so after its name, not here (D421).
        // Each layer reads its own room (WP14): one sound, or a sound of both layers, "Main Stage · Lead"; two sounds,
        // each room after its layer's letter, "A Main Stage · B Conservatory", with no kind.
        const auto roomOf = [this](int layer) -> juce::String
        {
            const auto& sound = synth.soundInWork(layer);
            if (sound.mySound != juce::File())
                return "My Sounds";
            return SynthAudioProcessor::roomOf(sound.program);
        };
        const auto& a = synth.soundInWork(0);
        const auto& b = synth.soundInWork(1);
        const bool aPlays = ! model.layerEmpty(0), bPlays = ! model.layerEmpty(1);
        const bool two = aPlays && bPlays && ! a.combinedWith(b) && (roomOf(0).isNotEmpty() || roomOf(1).isNotEmpty());
        juce::StringArray parts;
        if (two)
        {
            for (int layer = 0; layer < 2; ++layer)
                if (const auto named = roomOf(layer); named.isNotEmpty())
                    parts.add(juce::String(layer == 1 ? "B " : "A ") + named);
        }
        else
        {
            const int layer = ! aPlays && bPlays ? 1 : 0; // a sound in layer B alone names its own room
            const auto& sound = layer == 1 ? b : a;
            if (sound.program >= 0 && sound.program < coolsynth::presets::getFactoryPresetCount())
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(sound.program);
                parts.add(preset.category);
                if (preset.kind.isNotEmpty())
                    parts.add(preset.kind);
            }
            else if (sound.mySound != juce::File())
                parts.add("My Sounds");
        }
        const int layers = (aPlays ? 1 : 0) + (bPlays ? 1 : 0);
        // a layer heard alone says so with the lid closed too (U6): "Solo B", as a mixer's lit solo, in the place of the
        // layer mode, which says nothing while one layer is heard (and so the line keeps its length)
        if (const int solo = synth.soloLayer(); solo >= 0 && layers == 2)
            parts.add(solo == 0 ? "Solo A" : "Solo B");
        else if (layers == 2)
        {
            auto mode = model.layerModeText(); // "STACK", "SPLIT", "VELOCITY 64"
            if (mode.startsWith("VELOCITY"))
                mode = "Velocity split" + mode.fromFirstOccurrenceOf("VELOCITY", false, false);
            else
                mode = mode.substring(0, 1) + mode.substring(1).toLowerCase();
            parts.add(mode);
        }
        else if (layers == 0)
            parts.add("0 layers");
        return parts.joinIntoString(dot);
    }

    PlayStrip::Picture PlayStrip::pictureNow() const
    {
        // Every block that sounds, in order (D412): a layer's sources, its filters and shapers, the Amp, its own effects
        // I1 to I6; then the master effects F1 to F6. A filled slot switched off is left out (D417); the others keep
        // their codes. Each block's trace is its slot's in the record (LiveTap.h).
        namespace sv3 = coolsynth::synth::v3;
        Picture now;
        const auto plays = [this](const auto& slot)
        {
            const auto* on = synth.getValueTreeState().getRawParameterValue(slot.typeId.upToLastOccurrenceOf(".", false, false) + ".on");
            return on == nullptr || on->load() >= 0.5f;
        };
        for (int layer = 0; layer < 2; ++layer)
        {
            if (model.layerEmpty(layer))
                continue;
            const juce::String letter = layer == 0 ? "A" : "B";
            auto& row = now.layers[static_cast<std::size_t>(layer)];
            for (int section = 0; section < 2; ++section)
            {
                const auto slots = model.slotsOf(section, layer);
                for (std::size_t i = 0; i < slots.size(); ++i)
                {
                    const auto& slot = slots[i];
                    if (slot.empty)
                        continue;
                    if (! plays(slot))
                        now.off.add(letter + " " + slot.code + " " + slot.typeName);
                    else
                    {
                        row.push_back({ slot.code, slot.typeName, section, section * 3 + static_cast<int>(i) });
                        // a filter's mode after its name (D442 view 2): its Mode as the card prints it
                        if (auto* mode = modeSettingOf(synth.getValueTreeState(), slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName))
                            row.back().mode = mode->getCurrentValueAsText();
                        if (section == 0 && slot.code.startsWith("G"))
                            row.back().missing = synth.missingUserFile(layer, slot.code.substring(1).getIntValue()); // K15
                    }
                }
            }
            row.push_back({ {}, "Amp", 3, sv3::liveTraceAmp });
            const auto inserts = model.slotsOf(3, layer);
            for (std::size_t i = 0; i < inserts.size() && i < static_cast<std::size_t>(pv::partInsertSlots); ++i) // I1 to I6
            {
                const auto& slot = inserts[i];
                if (slot.empty)
                    continue;
                if (! plays(slot))
                    now.off.add(letter + " " + slot.code + " " + slot.typeName);
                else
                    row.push_back({ slot.code, slot.typeName, 2, sv3::liveTraceInsert(static_cast<int>(i)) });
            }
        }
        const auto effects = model.slotsOf(3, 0);
        for (std::size_t i = static_cast<std::size_t>(pv::partInsertSlots); i < effects.size(); ++i) // F1 to F6, the chain at the end
        {
            const auto& slot = effects[i];
            if (slot.empty)
                continue;
            if (! plays(slot))
                now.off.add("Master " + slot.code + " " + slot.typeName);
            else
                now.effects.push_back({ slot.code, slot.typeName, 2, static_cast<int>(i) - pv::partInsertSlots });
        }
        // a layer soloed while the other plays (U6): the other's row is dimmed, so the closed lid shows why it is silent
        if (const int solo = synth.soloLayer(); solo >= 0 && ! model.layerEmpty(0) && ! model.layerEmpty(1))
            now.muted = 1 - solo;
        return now;
    }

    std::uint64_t PlayStrip::switchesNow() const
    {
        std::uint64_t on = 0;
        for (std::size_t i = 0; i < switches.size() && i < 64; ++i)
            if (switches[i] == nullptr || switches[i]->load() >= 0.5f)
                on |= std::uint64_t { 1 } << i;
        return on;
    }

    PlayStrip::Glass PlayStrip::layOut(const Picture& drawn)
    {
        // glass() of coolsynth-etched-live-picture.html with its BASE ways (D412, D413): the contents span the glass,
        // the layer letters 16 in from the left and the meter's scale ending 16 from the right; one block width w shared
        // out over the longer layer's blocks and the master's, every gap 28 (an arrow's or a +'s); the joint 26 after
        // the longer line, the master effects 46 after the joint on their own line between the rows, the meter 42 after
        // the last effect.
        using M = Measures;
        Glass out;
        const auto gaps = [](std::size_t n) { return n > 1 ? M::gap * static_cast<float>(n - 1) : 0.0f; };
        const auto& effects = drawn.effects;
        const float nf = static_cast<float>(effects.size());
        const float fixed = M::firstX + M::toJoint + (effects.empty() ? jointToMeter : M::toEffects + M::toMeter);
        float w = -1.0f;
        for (const auto& line : drawn.layers)
            if (! line.empty())
            {
                const float shared = (M::meterX - fixed - gaps(line.size()) - gaps(effects.size())) / (static_cast<float>(line.size()) + nf);
                w = w < 0.0f ? shared : std::min(w, shared);
            }
        if (w < 0.0f && ! effects.empty()) // no layer sounds: the master effects share the room alone (WP21: as built)
            w = (M::meterX - fixed - gaps(effects.size())) / nf;
        w = std::max(0.0f, w);
        out.w = w;

        float longest = 0.0f;
        for (std::size_t r = 0; r < 2; ++r)
        {
            const auto& line = drawn.layers[r];
            if (line.empty())
                continue;
            const float length = static_cast<float>(line.size()) * w + gaps(line.size());
            out.ends[r] = M::firstX + length;
            longest = std::max(longest, length);
        }
        out.jointX = M::firstX + longest + M::toJoint;
        const auto place = [&](const std::vector<Block>& line, int row, float x, float y)
        {
            for (std::size_t i = 0; i < line.size(); ++i)
            {
                Laid b;
                b.block = line[i];
                b.row = row;
                b.x = x;
                b.y = y;
                b.w = w;
                // sources side by side with a + between them, no arrow (D413); every other gap an arrow
                if (i + 1 < line.size())
                    b.after = line[i].colour == 0 && line[i + 1].colour == 0 ? Laid::After::plus : Laid::After::arrow;
                out.blocks.push_back(b);
                x += w + M::gap;
            }
        };
        place(drawn.layers[0], 0, M::firstX, M::rowA);
        place(drawn.layers[1], 1, M::firstX, M::rowB);
        place(effects, 2, out.jointX + M::toEffects, M::effectsRow);
        // where the rule puts it whenever a block sounds: the last effect's end and 42, or the joint's arrow and 18
        out.meterX = M::meterX;

        // each block's head: its tag, then its full name with a filter's mode after it if that fits ("SVF · HP", D442
        // view 2), else its full name, else its short name, else the tag alone (D412, D413); the Amp has no tag, its
        // name at its left
        const auto font = type::glassName();
        for (auto& b : out.blocks)
        {
            b.tagWidth = b.block.code.isEmpty() ? 0.0f : static_cast<float>(b.block.code.length()) * 6.0f + 7.0f;
            b.nameX = b.block.code.isEmpty() ? b.x : b.x + b.tagWidth + 6.0f;
            const float room = b.x + b.w - b.nameX;
            // K15: a source whose file is not there reads "MISSING" in its name's place, as its card does
            const auto full = b.block.missing.isNotEmpty() ? juce::String("MISSING") : b.block.name.toUpperCase();
            const auto brief = b.block.missing.isNotEmpty() ? full : shortNameOf(b.block.name).toUpperCase();
            const auto withMode = b.block.mode.isEmpty() ? juce::String() : (b.block.name + dot + b.block.mode).toUpperCase();
            b.withMode = false;
            if (withMode.isNotEmpty() && widthOf(font, withMode) <= room)
            {
                b.form = 0;
                b.withMode = true;
                b.shown = withMode;
            }
            else if (widthOf(font, full) <= room)
            {
                b.form = 0;
                b.shown = full;
            }
            else if (widthOf(font, brief) <= room)
            {
                b.form = 1;
                b.shown = brief;
            }
            else
            {
                b.form = 2;
                b.shown = {};
            }
        }

        // the shared ground of a layer's two or more sources (D413, ?q=5 way C): from the first source 9 before to the
        // last 9 after; row A's from 2 above its tags, row B's from 1.5 above, both to the scale's foot
        for (int r = 0; r < 2; ++r)
        {
            const Laid* first = nullptr;
            const Laid* last = nullptr;
            int count = 0;
            for (const auto& b : out.blocks)
                if (b.row == r && b.block.colour == 0)
                {
                    if (first == nullptr)
                        first = &b;
                    last = &b;
                    ++count;
                }
            if (count < 2)
                continue;
            const float y0 = first->y - (r == 0 ? 2.0f : 1.5f), y1 = first->y + (r == 0 ? 49.5f : 50.0f);
            out.grounds.push_back({ first->x - 9.0f, y0, last->x + last->w - first->x + 18.0f, y1 - y0 });
        }
        return out;
    }

    juce::String PlayStrip::shortNameOf(const juce::String& type)
    {
        // The approved list (WP10 chunk 2, D412, D413; coolsynth-etched-live-picture.html's SHORT, ?q=6), in this one
        // place: every type not in it stays whole
        static const std::pair<const char*, const char*> list[] {
            { "Wavetable", "WT" }, { "String", "Str" }, { "Sample", "Smp" }, { "TB-303", "303" },
            { "808 Drums", "808" }, { "808 Metal", "808" }, { "808 Snare & Clap", "808" },
            { "Ladder", "Ldr" }, { "Formant", "Form" }, { "Crusher", "Crush" }, { "Folder", "Fold" },
            { "Phaser", "Pha" }, { "Flanger", "Flng" }, { "Chorus", "Cho" }, { "Delay", "Dly" }, { "Reverb", "Rev" },
            { "Compressor", "Comp" }, { "Stutter", "Stut" }
        };
        for (const auto& [name, brief] : list)
            if (type == name)
                return brief;
        return type;
    }

    void PlayStrip::showPicture(Picture now)
    {
        picture = std::move(now);
        laid = layOut(picture);
        for (std::size_t i = 0; i < blockViews.size(); ++i)
        {
            auto& v = *blockViews[i];
            map.remove(v);
            if (i >= laid.blocks.size())
            {
                v.setVisible(false);
                continue;
            }
            const auto& b = laid.blocks[i];
            v.place(b);
            // WP11: "A · G1 Sample · click: edit", the whole name also where the block prints its short name or its
            // tag alone; "A · Amp · click: edit"; "Master · F2 Reverb · click: edit"
            const auto what = b.block.code.isEmpty() ? juce::String("Amp") : b.block.code + " " + b.block.name;
            const juce::String owner = b.row == 0 ? "A" : b.row == 1 ? "B" : "Master";
            v.setTitle(owner + dot + what + (b.row == picture.muted ? dot + "muted" : juce::String())); // "A · G1 VA" (WP12), "· muted" (U6)
            v.setHelpText(owner + dot + what + (b.block.missing.isNotEmpty() ? dot + b.block.missing + " (file missing)" : juce::String()) + dot + "click: edit");
            v.setAlpha(b.row == picture.muted ? 0.35f : 1.0f); // a muted layer's live traces dimmed with its row (U6)
            v.setVisible(true);
            // glass.A.G1, glass.A.amp, glass.A.I1, glass.master.F1 (WP10)
            const auto mapName = "glass." + (b.row == 2 ? juce::String("master") : owner) + "." + (b.block.code.isEmpty() ? juce::String("amp") : b.block.code);
            map.add(mapName, v, [&v] { return v.says(); });
        }
        showLetterHints();
        watchModes();
        remake();
    }

    void PlayStrip::watchModes()
    {
        modesShown.clear();
        auto& state = synth.getValueTreeState();
        for (std::size_t r = 0; r < picture.layers.size(); ++r)
            for (const auto& b : picture.layers[r])
                if (b.mode.isNotEmpty())
                    if (auto* p = modeSettingOf(state, (r == 0 ? "pA." : "pB.") + b.code.toLowerCase(), b.name))
                        modesShown.emplace_back(p, p->getValue());
    }

    void PlayStrip::showLetterHints()
    {
        // WP11: "Layer A: Reese", the layer's sound; "Layer B: empty"
        for (int layer = 0; layer < 2; ++layer)
        {
            auto& spot = *letters[static_cast<std::size_t>(layer)];
            auto words = "Layer " + juce::String(layer == 0 ? "A" : "B") + ": " + (model.layerEmpty(layer) ? juce::String("empty") : model.layerSoundName(layer));
            // U6: "Layer A: Reese · muted, layer B solo", "Layer B: Pad · solo"
            if (picture.muted == layer)
                words << dot << "muted, layer " << (layer == 0 ? "B" : "A") << " solo";
            else if (picture.muted == 1 - layer)
                words << dot << "solo";
            if (words != spot.getHelpText())
                spot.setHelpText(words);
        }
    }

    void PlayStrip::openCardOf(const Laid& b)
    {
        // as coolsynth-etched-two-faces.html: the lid open on the block's layer, its card unfolded; a master effect's on
        // layer A, as the mock-up's
        const juce::String owner = b.row == 0 ? "A" : b.row == 1 ? "B" : "M";
        const auto card = owner + "." + (b.block.code.isEmpty() ? juce::String("AMP") : b.block.code);
        trace("the glass's block " + card + " clicked");
        if (actions.openCard)
            actions.openCard(b.row == 1 ? 1 : 0, card);
    }

    juce::Colour PlayStrip::cpuColour(const kit::Palette& c, int percent)
    {
        // 4.5 to 1 or better on the bar (0.9.6, TODO 62): the red NO AUDIO's (5.3 graphite, 4.7 silver), the yellow
        // darker on silver (4.7; graphite's 7.7 as it was)
        return percent >= 90 ? c.alarm
             : percent >= 60 ? (c.light ? juce::Colour(0xff6e4800u) : c.filter) : c.ink;
    }

    void PlayStrip::placeVoices()
    {
        // 8 before the CPU reading's first letter, whatever its width (D406: the bar's gaps stay 8)
        const float right = static_cast<float>(load.getRight()) - std::ceil(widthOf(type::silk(), load.text().toUpperCase())) - barGap;
        voices.setBounds(whole({ right - voicesWidth(), barTop, voicesWidth(), barHeight }));
    }

    juce::String PlayStrip::says() const
    {
        // the CPU reading's band (WP27 repair): its ink under 60 %, yellow from 60, red from 90 (cpuColour)
        const auto loadText = load.text();
        juce::String band;
        if (loadText.startsWith("CPU"))
        {
            const int percent = loadText.retainCharacters("0123456789").getIntValue();
            band = percent >= 90 ? " (red, 90 % or more)" : percent >= 60 ? " (yellow, 60 % or more)" : " (plain, under 60 %)";
        }
        return name.text() + dot + room.text() + dot + tempo.text() + " BPM" + dot + voices.text() + dot + loadText + band;
    }

    juce::String PlayStrip::pictureSays() const
    {
        // "A: G1 VA + G2 Noise → P1 SVF → Amp → I1 Chorus; B: empty; the master: F1 Delay → Out", each block with what
        // it shows where that is not its whole name; then the slots switched off and left out
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        const auto line = [&](int row)
        {
            juce::String s;
            for (const auto& b : laid.blocks)
            {
                if (b.row != row)
                    continue;
                s << (b.block.code.isNotEmpty() ? b.block.code + " " : juce::String()) << b.block.name;
                if (b.withMode)
                    s << dot << b.block.mode; // "P1 SVF · HP", as printed (D442 view 2)
                else if (b.block.mode.isNotEmpty())
                    s << " (its mode " << b.block.mode << " left out)";
                if (b.block.missing.isNotEmpty())
                    s << " (shown MISSING, " << b.block.missing << " (file missing))"; // K15
                else if (b.form == 1)
                    s << " (shown " << b.shown << ")";
                else if (b.form == 2)
                    s << (b.block.code.isEmpty() ? " (no name shown)" : " (its tag alone)");
                s << (b.after == Laid::After::plus ? juce::String(" + ") : b.after == Laid::After::arrow ? arrow : juce::String());
            }
            return s;
        };
        juce::StringArray lines;
        for (int row = 0; row < 2; ++row)
        {
            const auto blocks = line(row);
            lines.add(juce::String(row == 0 ? "A: " : "B: ") + (blocks.isEmpty() ? juce::String("empty") : blocks)
                      + (picture.muted == row ? juce::String(" (muted, layer ") + (row == 0 ? "B" : "A") + " solo)" : juce::String()));
        }
        const auto effects = line(2);
        lines.add("the master: " + (effects.isEmpty() ? juce::String("no effects") : effects) + arrow + "Out");
        lines.add("off, left out: " + (picture.off.isEmpty() ? juce::String("none") : picture.off.joinIntoString(", ")));
        lines.add("block width " + juce::String(laid.w, 1));
        return lines.joinIntoString("; ");
    }

    void PlayStrip::lookAgain()
    {
        // "Look again" (WP03's structure epoch): rebinds the knobs (another layer, another sound's macro names) and
        // makes the kept image again only when what is printed changed
        bindKnobs();
        auto now = pictureNow();
        std::array<juce::String, 8> names;
        for (int i = 0; i < 8; ++i)
            names[static_cast<std::size_t>(i)] = macros[static_cast<std::size_t>(i)]->name + (macros[static_cast<std::size_t>(i)]->hasSetting() ? "" : "\x01");
        showLetterHints(); // another sound in a layer
        const bool glideRenamed = always[0]->name != shownGlideName; // "GLIDE A" while both layers play (WP27)
        shownGlideName = always[0]->name;
        if (now != picture)
        {
            shownNames = names;
            showPicture(std::move(now));
        }
        else if (names != shownNames || glideRenamed)
        {
            shownNames = names;
            remake();
        }
        readValues();
        poll();
    }

    void PlayStrip::readValues()
    {
        // a slot switched on or off (WP10, D417): the glass leaves it out or shows it again
        // and a filter's mode changed (D442 view 2): its words after the name follow it
        const bool modeMoved = std::any_of(modesShown.begin(), modesShown.end(), [](const auto& m) { return m.first->getValue() != m.second; });
        if (const auto on = switchesNow(); on != shownSwitches || modeMoved)
        {
            shownSwitches = on;
            if (auto now = pictureNow(); now != picture)
                showPicture(std::move(now));
            else
                watchModes();
        }
        bool idleMoved = false;
        for (auto* k : knobs())
        {
            if (k->refresh())
                k->setHelpText(k->hint());
            idleMoved = k->takeIdleChange() || idleMoved;
        }
        if (idleMoved)
            remake(); // an idle knob's still part is pale (D404)
    }

    juce::String PlayStrip::openingRest() const
    {
        const auto homeLetters = homeRow ? homeRow() : juce::String("A S D F G H J K L");
        return homeLetters + " on your computer keys, or a MIDI keyboard" + dot + "More sounds: " + juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9 \xe2\x80\xba"))
               + " or the list below";
    }

    juce::String PlayStrip::roomFitted(const juce::String& caps, float room)
    {
        if (caps.isEmpty() || widthOf(type::silk(), caps) <= room)
            return caps;
        return HintLine::fitted(caps, type::silk(), room);
    }

    juce::String PlayStrip::macroMoves(int macro) const
    {
        // U8 (WP15): each target from the routings, the largest first, "A · P2 Ladder Cutoff +40 %": its layer, then the
        // slot, its type and the setting as the Matrix draws the target, then the amount; the hint line cuts the list as
        // it cuts "mod:" (HintLine::fitted)
        std::vector<coolsynth::ui::RoutingRow> rows;
        for (const auto& row : synth.getModRoutings().rows())
            if (row.source == static_cast<int>(coolsynth::synth::v3::macroSource(macro)) && ! row.stale && ! row.bypassed
                && std::abs(row.amount) > 1.0e-6f && row.targetName.isNotEmpty())
                rows.push_back(row);
        if (rows.empty())
            return {};
        std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return std::abs(a.amount) > std::abs(b.amount); });
        juce::StringArray targets;
        for (const auto& row : rows)
        {
            const auto owner = row.targetName.upToFirstOccurrenceOf(dot, false, false);
            auto what = (row.targetTag + " " + row.targetType + " " + row.targetSetting).trim();
            while (what.contains("  "))
                what = what.replace("  ", " ");
            if (what.isEmpty())
                what = row.targetName.fromFirstOccurrenceOf(dot, false, false).replace(dot, " ");
            targets.add(owner + dot + what + " " + coolsynth::parameters::v3::routingAmountText(row.amount));
        }
        return dot + "moves " + targets.joinIntoString(", ");
    }

    void PlayStrip::showTap(bool shown)
    {
        if (shown == tapShown)
            return;
        tapShown = shown;
        tap.setVisible(shown);
        saveCap.setHelpText("Save sound" + dot + (shown ? "click or Ctrl+S" : "click")); // Ctrl+S is the app's (a host saves its project)
        arp.setBounds(whole(arpArea(tapShown)));
        auto line = roomArea(tapShown);
        if (revertShown)
            line.setLeft(revertArea().getRight() + barGap);
        room.setBounds(whole(line));
        remake();
    }

    void PlayStrip::showRevert(bool shown)
    {
        if (shown == revertShown)
            return;
        revertShown = shown;
        revert.setVisible(shown);
        // the bar's flexible space gives Revert and its gap; nothing else moves (questions-8.html?q=2 way B)
        auto line = roomArea(tapShown);
        if (shown)
            line.setLeft(revertArea().getRight() + barGap);
        room.setBounds(whole(line));
        remake();
    }

    void PlayStrip::followSteps()
    {
        bool moved = false;
        for (auto* b : { &undoCap, &redoCap })
        {
            const bool isRedo = b == &redoCap;
            const bool can = isRedo ? synth.canRedo() : synth.canUndo();
            if (can != b->isEnabled())
            {
                b->setEnabled(can); // dim, not hidden: its arrow at 40 % in the kept image
                moved = true;
            }
            // its step named on hover, as the click names it on the hint line (WP15 E9)
            const auto words = (actions.stepWords ? actions.stepWords(isRedo) : juce::String()) + (can ? dot + (isRedo ? "Ctrl+Y" : "Ctrl+Z") : juce::String());
            if (words != b->getHelpText())
                b->setHelpText(words);
        }
        if (moved)
            remake();
    }

    void PlayStrip::poll()
    {
        followSteps();
        // solo switched (U6): the muted row dimmed or lit again; solo is no setting, so no structure change tells it
        {
            const int solo = synth.soloLayer();
            const int muted = solo >= 0 && ! model.layerEmpty(0) && ! model.layerEmpty(1) ? 1 - solo : -1;
            if (muted != picture.muted)
                showPicture(pictureNow());
        }
        name.refresh();
        room.refresh();
        showTap(appOwnsTempo && appOwnsTempo());
        tempo.refresh();
        // the opening's line (0.9.5): on the glass's layer B row while the app waits for its first note and B is empty
        if (const bool opening = synth.openingShows() && model.layerEmpty(1); opening != openingLineShown)
        {
            openingLineShown = opening;
            openingLine.say(opening ? openingLead() + " " + openingRest() : juce::String());
            if (opening)
                openingLine.setBounds(whole({ glassArea.getX() + GM::firstX, glassArea.getY() + yb + mid - 8.0f, 573.0f, 16.0f }));
            remake();
        }
        if (load.refresh())
            placeVoices();
        voices.refresh();
        if (synth.getViewState().lidOpen != lidShownOpen)
        {
            showLid(synth.getViewState().lidOpen); // its words and width are in the kept image
            remake();
        }
        if (followController()) // K10, K11: the marks and FREE's words are in the kept image
            remake();
        lid.refresh();
        // Revert while the sound reads "(edited)" (WP10 chunk 6, D430), its words naming what it brings back, each
        // layer as last loaded (WP14), which a Copy or Swap since may have made another name than the top bar's
        showRevert(synth.dirtyInWork());
        if (revertShown)
            if (const auto words = "Revert: back to " + synth.loadedName() + " as loaded" + dot + "click"; words != revert.getHelpText())
                revert.setHelpText(words);
        // the Arp cap's lens and words follow the arp in view (WP11)
        arp.refresh();
        if (const auto words = arpSwitchWords(synth); words != arp.getHelpText())
            arp.setHelpText(words);
    }

    void PlayStrip::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        // the top bar: the logo, the buttons, the displays' glass
        {
            const auto font = type::logo();
            letterCaps(g, font, p.ink, "COOL", 17.0f, barMiddle);
            letterCaps(g, font, p.source, "SYNTH", 17.0f + widthOf(font, "COOL"), barMiddle);
        }
        previous.paintStill(g, previousArea);
        next.paintStill(g, nextArea);
        prefs.paintStill(g, prefsArea);
        panic.paintStill(g, panicArea());
        undoCap.paintStill(g, undoArea());
        redoCap.paintStill(g, redoArea());
        arp.paintStill(g, arpArea(tapShown));
        saveCap.paintStill(g, saveArea());
        if (tapShown)
            tap.paintStill(g, tapArea());
        if (revertShown)
            revert.paintStill(g, revertArea());
        kit::drawWell(g, skin(), nameArea);
        kit::drawWell(g, skin(), tempoArea());
        paintRule(g, 46.0f);

        paintGlass(g, glassArea);
        paintRule(g, 179.0f);

        // the knobs: the strips, each knob's still part and name, the lid's button
        letter(g, type::silk(), p.dim, "MACROS", 17.0f, wordMiddle);
        letter(g, type::silk(), p.dim, "ALWAYS", 673.0f, wordMiddle);
        kit::drawPlate(g, skin(), macroStripArea, false, true);
        kit::drawPlate(g, skin(), alwaysStripArea, false, true);
        for (auto* k : knobs())
        {
            const auto at = k->getBounds().toFloat();
            int macro = -1;
            for (int m = 0; m < 8; ++m)
                if (macros[static_cast<std::size_t>(m)].get() == k)
                    macro = m;
            // K10 (WP17 A): FREE in the dim lettering at full strength, the knob still at 40 %, so it reads 4.5 to 1
            const bool freeName = macro >= 0 && freeShown[static_cast<std::size_t>(macro)];
            // an idle knob's name likewise, in the dim lettering at full strength over its knob at 40 % (D483)
            const bool dimName = freeName || (k->hasSetting() && k->idle());
            const auto nameBox = (k->nameArea() + at.getPosition()).expanded(20.0f, 0.0f);
            const auto stillPart = [&]
            {
                kit::drawKnobStill(g, skin(), at.getPosition() + k->centre(), k->look());
                if (k->travel.has_value() && k->travel->mark >= 0.0f) // Volume's 0 dB (D406)
                    kit::drawKnobMark(g, skin(), at.getPosition() + k->centre(), k->look(), k->travel->mark);
                g.setFont(Knob::nameFont());
                // centred under the knob, past its box when longer (CSS lets .kn run over: "Brightness")
                if (! dimName)
                {
                    kit::wordInk(g, p.ink);
                    kit::shapedText(g, k->name.toUpperCase(), nameBox, juce::Justification::centred, false);
                }
                // a macro's grip (D420, questions-2.html?q=2 way B): six dots of 0.8 at x 1 and 4, y 1, 3.5 and 6, in the
                // dim lettering, on every macro, a Free one's at 40 % with its knob
                if (macro >= 0)
                {
                    noteText(Knob::nameFont(), k->name.toUpperCase(), nameBox.getX(), nameBox.getWidth(), macroNameMiddle(macro), juce::Justification::centred);
                    const auto grip = gripArea(macro);
                    kit::noteDrawn("grip", grip);
                    g.setColour(p.dim);
                    for (const float gx : { 1.0f, 4.0f })
                        for (const float gy : { 1.0f, 3.5f, 6.0f })
                            g.fillEllipse(grip.getX() + gx - 0.8f, grip.getY() + gy - 0.8f, 1.6f, 1.6f);
                }
            };
            if (k->hasSetting() && k->idle())
            {
                // an idle knob (D404): its still part pale, as the free knob's; it draws its moving part pale itself
                g.beginTransparencyLayer(Knob::idleOpacity);
                stillPart();
                g.endTransparencyLayer();
            }
            else if (k->hasSetting())
                stillPart();
            else
            {
                // the drawing's free knob: the whole of it at 40 %, its pointer too (it never moves: all of it is kept)
                g.beginTransparencyLayer(0.4f);
                stillPart();
                kit::drawKnobMoving(g, skin(), at.getPosition() + k->centre(), { k->look().size, 0.0f, k->band, true, 0.0f }, {}, {});
                g.endTransparencyLayer();
            }
            if (dimName)
            {
                kit::wordInk(g, p.dim);
                g.setFont(Knob::nameFont());
                kit::shapedText(g, k->name.toUpperCase(), nameBox, juce::Justification::centred, false);
            }
            if (macro >= 0 && k->valueWordsShown().isNotEmpty())
                paintHandedWords(g, *k);
        }
        // K11 (D467 B): the controller's marks, the open card's badge, over each knob that holds one of its controls
        for (int i = 0; i < static_cast<int>(marksShown.size()); ++i)
            if (const auto& marks = marksShown[static_cast<std::size_t>(i)]; ! marks.isEmpty())
            {
                const auto o = marksOrigin(i);
                paintControllerBadges(g, skin(), o.x, o.y, marks);
            }
        lid.paintStill(g, lidArea());
        paintRule(g, 323.0f);
    }

    void PlayStrip::paintGlass(juce::Graphics& g, juce::Rectangle<float> glass) const
    {
        // The live picture as picked ("reading A" of coolsynth-etched-glass.html, in the whole window): a dark glass,
        // a patch of screen under each trace and the meter, everything printed on it with its shadow, a sheen. The
        // crisp shadows give it the light line under it; its inset edge lies under the glass's own drawing.
        const auto& p = skin().colours;
        kit::noteDrawn("glass", glass);
        g.setColour(juce::Colours::white.withAlpha(p.glassLine));
        g.fillRoundedRectangle(glass.translated(0.0f, 1.0f), 5.0f);
        g.setColour(p.glassGround);
        g.fillRoundedRectangle(glass, 5.0f);

        juce::Graphics::ScopedSaveState clip(g);
        juce::Path round;
        round.addRoundedRectangle(glass, 5.0f);
        g.reduceClipRegion(round);
        const auto o = glass.getPosition();
        // under the glass (the drawing's screen layer): the sources' shared ground (D413), a patch of screen under each
        // block's trace and under the meter, the meter's unlit cells (white at 6 %), each trace's dashed middle line in
        // its family's colour at 22 %; the traces themselves move, over this image (BlockView), as the lit cells do
        g.setColour(p.glassSource.withAlpha(0.14f));
        for (const auto& r : laid.grounds)
            g.fillRoundedRectangle(r.translated(o.x, o.y), 4.0f);
        g.setColour(p.glassScreen);
        for (const auto& b : laid.blocks)
            g.fillRoundedRectangle(o.x + b.x - 6.0f, o.y + b.y + 12.0f, b.w + 12.0f, gh + 11.0f, 3.0f);
        g.fillRoundedRectangle(o.x + laid.meterX - 5.0f, o.y + 20.0f, 45.0f, glassH - 26.0f, 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 12; ++i)
                g.fillRoundedRectangle(o.x + laid.meterX + 20.0f * static_cast<float>(c), o.y + glassH - 14.0f - 7.0f * static_cast<float>(i), 15.0f, 5.0f, 1.0f);
        const float dashes[] { 2.0f, 3.0f };
        for (const auto& b : laid.blocks)
        {
            g.setColour(familyColour(p, b.block.colour).withAlpha(0.22f));
            g.drawDashedLine(juce::Line<float>(o.x + b.x, o.y + b.y + mid, o.x + b.x + b.w, o.y + b.y + mid), dashes, 2, 1.0f);
        }

        // printed: its shadow (black, 0.9 right and 1.5 down, at 75 %), then itself
        g.beginTransparencyLayer(0.75f);
        paintPrint(g, o.translated(0.9f, 1.5f), true);
        g.endTransparencyLayer();
        paintPrint(g, o, false);

        // a muted layer (U6): its row under the glass's own dark at 60 %, its live traces at 35 % (showPicture), and
        // MUTED under its letter in the tags' lettering, the glass's ink on the glass
        if (picture.muted == 0 || picture.muted == 1)
        {
            const float top = picture.muted == 0 ? ya : yb;
            const float end = laid.ends[static_cast<std::size_t>(picture.muted)];
            if (end >= 0.0f)
            {
                g.setColour(p.glassGround.withAlpha(0.6f));
                g.fillRect(o.x + GM::firstX - 7.0f, o.y + top - 1.0f, end + 8.0f - (GM::firstX - 7.0f), 50.0f);
            }
            const auto font = type::glassTag();
            const float letterMiddle = GM::letterX + widthOf(type::glassLetter(), picture.muted == 0 ? "A" : "B") * 0.5f;
            const float w = widthOf(font, "MUTED");
            letterOnBaseline(g, font, p.glassInk, "MUTED", o.x + juce::jmax(4.0f, letterMiddle - w * 0.5f), o.y + top + mid + 15.0f);
        }

        // the sheen:the drawing's diagonal gradient over the glass's own box (objectBoundingBox, so its lines run
        // parallel to the glass's other diagonal)
        {
            const float W = glass.getWidth(), H = glass.getHeight(), k = W * H / (W * W + H * H);
            juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.0f), o.x, o.y, juce::Colours::white.withAlpha(0.0f), o.x + k * H, o.y + k * W, false);
            sheen.addColour(0.3, juce::Colours::white.withAlpha(0.0f));
            sheen.addColour(0.42, juce::Colours::white.withAlpha(0.075f));
            sheen.addColour(0.5, juce::Colours::white.withAlpha(0.02f));
            sheen.addColour(0.6, juce::Colours::white.withAlpha(0.05f));
            sheen.addColour(0.7, juce::Colours::white.withAlpha(0.0f));
            g.setGradientFill(sheen);
            g.fillRect(glass);
        }
        g.setColour(juce::Colours::white.withAlpha(0.1f));
        g.fillRect(o.x + 5.0f, o.y + 0.3f, glass.getWidth() - 10.0f, 1.0f);
    }

    void PlayStrip::paintPrint(juce::Graphics& g, juce::Point<float> o, bool shadow) const
    {
        // What glass() prints, from the layout (laid): the layer letters (both always, D417 way B), "Out" over the meter;
        // each block's tag and name over its trace and its scale under it; the amber arrows, the +'s between sources,
        // the joint; the meter's scale. The tags are not noted as the kit's "tag": they lie where the layout puts them,
        // between whole pixels.
        const auto& p = skin().colours;
        const auto ink = shadow ? juce::Colours::black : p.glassInk;
        const auto amber = shadow ? juce::Colours::black : p.glassAmber;
        letterOnBaseline(g, type::glassLetter(), ink, "A", o.x + GM::letterX, o.y + ya + mid + 4.0f);
        letterOnBaseline(g, type::glassLetter(), ink, "B", o.x + GM::letterX, o.y + yb + mid + 4.0f);
        letterOnBaseline(g, type::glassName(), ink, "OUT", o.x + laid.meterX, o.y + ya + 8.5f);
        // the opening (0.9.5, WP19 Part 3 B): on the empty layer B row's trace middle, from the blocks' 44, in the
        // glass's print, its lead in the amber and 6 after it the rest in the ink; the drawing's baseline 3.2 under it
        if (openingLineShown)
        {
            const auto font = type::glassName();
            const auto lead = openingLead().toUpperCase();
            const float y = o.y + yb + mid + 3.2f;
            letterOnBaseline(g, font, amber, lead, o.x + GM::firstX, y);
            letterOnBaseline(g, font, ink, openingRest().toUpperCase(), o.x + GM::firstX + widthOf(font, lead) + 6.0f, y);
        }

        juce::Path lines; // the scale under each block and its two ends, 0.8 wide at 55 %
        for (const auto& b : laid.blocks)
        {
            const float top = b.y + GM::traceTop, foot = top + gh + 2.0f;
            const int n = std::max(1, juce::roundToInt(b.w / 12.0f));
            for (int k = 0; k <= n; ++k)
            {
                const float x = b.x + static_cast<float>(k) * b.w / static_cast<float>(n);
                lines.startNewSubPath(o.x + x, o.y + foot);
                lines.lineTo(o.x + x, o.y + foot + (k % 3 != 0 ? 2.5f : 5.0f));
            }
            lines.startNewSubPath(o.x + b.x, o.y + top);
            lines.lineTo(o.x + b.x, o.y + top + gh);
            lines.startNewSubPath(o.x + b.x + b.w, o.y + top);
            lines.lineTo(o.x + b.x + b.w, o.y + top + gh);
            if (b.block.code.isNotEmpty())
            {
                g.setColour(shadow ? juce::Colours::black : familyColour(p, b.block.colour));
                g.fillRoundedRectangle(o.x + b.x, o.y + b.y, b.tagWidth, 11.0f, 2.0f);
                letterOnBaseline(g, type::glassTag(), shadow ? juce::Colours::black : p.glassTagInk, b.block.code, o.x + b.x + 3.5f, o.y + b.y + 8.5f);
            }
            if (b.shown.isNotEmpty())
                letterOnBaseline(g, type::glassName(), b.block.missing.isNotEmpty() && ! shadow ? p.alarmOnDark : ink, b.shown, o.x + b.nameX, o.y + b.y + 8.5f);
        }
        g.setColour(ink.withAlpha(0.55f));
        g.strokePath(lines, juce::PathStrokeType(0.8f));

        // the amber lines: an arrow from block to block, a + between sources, both layers to the joint, the joint to the
        // master effects, the last effect on to "Out"
        juce::Path arrows;
        const auto arrow = [&](float x, float y) // M x y h18 m-5 -4 l5 4 l-5 4
        {
            arrows.startNewSubPath(o.x + x, o.y + y);
            arrows.lineTo(o.x + x + 18.0f, o.y + y);
            arrows.startNewSubPath(o.x + x + 13.0f, o.y + y - 4.0f);
            arrows.lineTo(o.x + x + 18.0f, o.y + y);
            arrows.lineTo(o.x + x + 13.0f, o.y + y + 4.0f);
        };
        const auto plus = [&](float x, float y) // M x-4 y h8 M x y-4 v8
        {
            arrows.startNewSubPath(o.x + x - 4.0f, o.y + y);
            arrows.lineTo(o.x + x + 4.0f, o.y + y);
            arrows.startNewSubPath(o.x + x, o.y + y - 4.0f);
            arrows.lineTo(o.x + x, o.y + y + 4.0f);
        };
        const Laid* lastEffect = nullptr;
        for (const auto& b : laid.blocks)
        {
            if (b.after == Laid::After::arrow)
                arrow(b.x + b.w + 6.0f, b.y + mid);
            else if (b.after == Laid::After::plus)
                plus(b.x + b.w + 15.0f, b.y + mid);
            if (b.row == 2)
                lastEffect = &b;
        }
        const float jx = laid.jointX, lineA = ya + mid, lineB = yb + mid, lineF = fy + mid;
        const bool hasA = laid.ends[0] >= 0.0f, hasB = laid.ends[1] >= 0.0f;
        if (hasA && hasB)
        {
            arrows.startNewSubPath(o.x + laid.ends[0] + 7.0f, o.y + lineA);
            arrows.lineTo(o.x + jx, o.y + lineA);
            arrows.lineTo(o.x + jx, o.y + lineB);
            arrows.lineTo(o.x + laid.ends[1] + 7.0f, o.y + lineB);
        }
        else if (hasA) // a lone layer A joins down to the effects' line (questions-3.html, D417 way B)
        {
            arrows.startNewSubPath(o.x + laid.ends[0] + 7.0f, o.y + lineA);
            arrows.lineTo(o.x + jx, o.y + lineA);
            arrows.lineTo(o.x + jx, o.y + lineF);
        }
        else if (hasB) // a lone layer B, as a lone A, up to the effects' line (D417, way B's symmetry)
        {
            arrows.startNewSubPath(o.x + laid.ends[1] + 7.0f, o.y + lineB);
            arrows.lineTo(o.x + jx, o.y + lineB);
            arrows.lineTo(o.x + jx, o.y + lineF);
        }
        if (hasA || hasB)
            arrow(jx, lineF);
        if (lastEffect != nullptr)
            arrow(lastEffect->x + lastEffect->w + 6.0f, lineF);
        g.setColour(amber);
        g.strokePath(arrows, juce::PathStrokeType(1.2f));

        // the meter's scale
        juce::Path scale;
        for (int i = 0; i < 12; i += 3)
        {
            scale.startNewSubPath(o.x + laid.meterX + 38.0f, o.y + glassH - 11.5f - 7.0f * static_cast<float>(i));
            scale.lineTo(o.x + laid.meterX + 42.0f, o.y + glassH - 11.5f - 7.0f * static_cast<float>(i));
        }
        g.setColour(ink.withAlpha(0.7f));
        g.strokePath(scale, juce::PathStrokeType(0.8f));
    }
}
