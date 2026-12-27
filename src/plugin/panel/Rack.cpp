#include "plugin/panel/Rack.h"

#include <cmath>
#include <map>
#include <optional>
#include <tuple>

#include "interface/CombineModes.h"
#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/FloatShadow.h"
#include "plugin/panel/LevelBar.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/SampleScreen.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/TopLayout.h"
#include "synth/Compressor.h"
#include "synth/SynthParameters.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Samples.h"
#include "synth/v3/FileNoteNames.h"
#include "synth/v3/FolderPlay.h"
#include "synth/v3/UserLibrary.h"
#include "synth/v3/Voice.h"
#include "ui/kit/BarDraw.h"

/*
    Layout, in design pixels, read off coolsynth-etched-window.html at width 1280 with one CSS pixel on one device
    pixel (build/wp06-measure/), states "Lid open", "A card unfolded, a knob's box" and "Compact and folded". The editor
    starts at the drawing's 324.34, here 324 (see PlayStrip.cpp); a row's top is rounded to a whole pixel (the compact
    rows sit a quarter pixel off), and inside a row everything is where the drawing has it.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using coolsynth::controls::Knob;
        using coolsynth::ui::RoutingRow;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String foldWords(juce::CharPointer_UTF8("\xe2\x80\xb9 Fold")); // WP40: the designer's "‹ Fold"

        // WP29 (coolsynth-redesign-r1.html, M.lane and M.card): a lane 122 high with 4 of padding, from x 16; its label 16
        // wide at 20, 4 before the cards at 40. WP34 (q4 C): Sources and Filters a left lane 906 wide (878 for cards, to
        // 918), the Amp EG and EG cards in a 334 column at 930 (their cards at 954, 306 with the side tab, to 1260).
        // Effects (WP38, Q7 B): the layer's in a left lane as the Sources and Filters, the master's in a lane of their
        // own at the right column's place (922 to 1264, their cards from 946).
        // WP40 (D566, the designer's board in the app's 16 to 1264): a lane 109 high with 6 of padding, from x 16; its
        // strip 22 wide joined at its left, the cards 6 after it at 44. Sources, Filters and the layer's effects a left
        // lane 882 wide (to 898, the cards' room to 892); Amp EG, EG and the master's effects a right lane 358 wide at 906
        // (to 1264), their cards from 934, the room to 1258.
        // 0.25.0 (D604): the designer's content from 20 to 1260 (TopLayout.h), his grid 1fr and 358, 8 apart: the left lane
        // 874 wide from 20 (to 894, the cards from 48, their room to 888), the right lane 358 at 902 (to 1260), its cards
        // from 930, the room to 1254
        constexpr float laneLeft = topLayout::left, lanePad = 6.0f, laneLabelX = laneLeft + 4.0f, cardsX = laneLeft + 28.0f;
        // WP37 (the layout draft): a lane's name strip joined to its lane, at its left edge, 22 wide, its left corners
        // the lane's 8; the Master effects lane's too (WP38). 0.16.1: the designer's 10
        constexpr float stripWidth = 22.0f, laneCorner = 10.0f;
        constexpr float rightLaneWidth = 358.0f, lanesGap = 8.0f, rightLaneX = topLayout::right - rightLaneWidth; // 902
        constexpr float leftLaneWidth = rightLaneX - lanesGap - laneLeft, leftCardsRoom = leftLaneWidth - 28.0f - lanePad, rightCardX = rightLaneX + 28.0f;
        constexpr float rowLeft = laneLeft, rowRight = topLayout::right, effectsRight = rowRight - lanePad, gap = 6.0f; // WP40: the cards 6 apart

        /** The effects row's two lanes (0.31.0, D641, the designer's point 3 of 21 December): Fx and Master fx at the
            Sources' and Amp env's widths (874 and 358) while Master fx holds four effects or fewer; from five on, each
            half the row (616, 8 apart: Fx 20 to 636, Master fx 644 to 1260), so six folded cards of 68 fit in each. */
        struct EffectsLanes
        {
            float leftWidth, rightX, rightWidth, leftRoom, rightCardX;
        };
        constexpr int mostMastersBeforeHalves = 4;
        constexpr EffectsLanes effectsLanes(bool halves)
        {
            if (! halves)
                return { leftLaneWidth, rightLaneX, rightLaneWidth, leftCardsRoom, rightCardX };
            constexpr float half = (rowRight - rowLeft - lanesGap) * 0.5f;
            return { half, rowLeft + half + lanesGap, half, half - 28.0f - lanePad, rowLeft + half + lanesGap + 28.0f };
        }
        static_assert(effectsLanes(true).leftWidth == 616.0f && effectsLanes(true).rightX == 644.0f, "the halves the designer drew");
        static_assert(6.0f * 68.0f + 5.0f * gap <= effectsLanes(true).leftRoom, "six folded cards fit in a half");
        // WP40: the tile between two sources 60 wide, 6 from each card
        constexpr float combineWidth = 60.0f, combineBefore = 6.0f, combineAfter = 6.0f;
        // WP40: a card 97 high; Amp EG and EG 316 wide (4 knobs). A "+" 22 wide; an empty group of effects' wide "+" 176.
        // 0.34.0 (D666, the tightened panel): a card 94 high (the Fold button's foot at 88 and 6), 4 of the lane over and
        // under it (laneTopPad; the lanes' sides keep lanePad's 6); the Layer lane's cards 91 (no Fold, their values' foot
        // at 85.3), its lane 99 (D665)
        constexpr float cardWidth = 316.0f, cardHeight = 94.0f, compactHeight = 54.0f, plusWidth = 22.0f, wideAddWidth = 176.0f;
        constexpr float laneTopPad = static_cast<float>(coolsynth::ui::designHeights::laneTopPad), layerCardHeight = 91.0f;
        // Inside a card (WP40): the head's middle at 13, the picture 52 by 44 at 8, 26 (his 25.5), Fold 52 by 14 under it at 74; the
        // knobs' middles at 104.75 + 54k and 36.3 down (their boxes' top left 22 before and above); Amp EG's and EG's 10
        // further left (94.75)
        constexpr float headerMiddle = 13.0f, arrowX = 9.0f, arrowWidth = 8.36f;
        const juce::Rectangle<float> screenArea { 8.0f, 26.0f, 52.0f, 44.0f }; // his 25.5 on whole pixels
        const juce::Rectangle<float> foldArea { 8.0f, 74.0f, 52.0f, 14.0f };
        constexpr float knobX = 82.75f, knobStep = 54.0f, knobY = 14.3f, knobSize = 44.0f, fixedKnobShift = -10.0f; // WP36: 54 apart
        // The opened card (WP34, q7 C): every setting in rows of at most mostAcross (WP36's 14; 13 since 0.25.0), the rows balanced; a row's knobs 76 under the
        // one before, the second 8 lower again, a hair line at the card's foot between
        constexpr float sepY = cardHeight - 1.0f, moreRowStep = 76.0f, secondRowExtra = 8.0f;
        // 0.25.0 (D604): as many as the left lane's card room holds at the 54 pitch, the card's 80 and its side column's 21
        // with them: (840 - 80 - 21) / 54, 13 (80 + 54 x 13 + 21 = 803, from 48 to 851); WP36's 14 (857) passed the room
        // once his margin made it 840
        constexpr int mostAcross = static_cast<int>((leftCardsRoom - effectsRow::base - effectsRow::tabWidth) / effectsRow::pitch);
        static_assert(mostAcross >= 1 && effectsRow::base + effectsRow::pitch * mostAcross + effectsRow::tabWidth <= leftCardsRoom,
                      "the opened card inside the left lane's card room");
        // WP40: the side column 21 wide (a hair line and 20) by the card's height at its right; the modulation dot's
        // middle at 84
        constexpr float sideTabWidth = 21.0f, tabSignY = 36.3f, tabDotY = 84.0f;
        // 0.25.0 (D604, the designer's newest page): one arrow on the side column, "›" on a card and "‹" on the opened
        // card, on the column's middle, 3.4 by 7.4, 1.6 wide in the ink, dimmed to 0.28 where it does nothing; the whole
        // column its click spot (WP39's two arrows, "›" over "‹", went)
        constexpr float dimmedArrow = 0.28f;

        /** The opened card's shape (WP34): its rows and knobs across for `places`, at least `shown` across. */
        struct OpenedShape
        {
            int rows = 1, across = 1;
            [[nodiscard]] float plateWidth() const { return effectsRow::base + effectsRow::pitch * static_cast<float>(across); }
            [[nodiscard]] float width() const { return plateWidth() + sideTabWidth; }
            [[nodiscard]] float height() const
            {
                return cardHeight + moreRowStep * static_cast<float>(rows - 1) + (rows > 1 ? secondRowExtra : 0.0f);
            }
            /** A knob's box's top left for place `i` (0 on). */
            [[nodiscard]] juce::Point<float> knobAt(int i) const
            {
                const int r = i / across, c = i % across;
                return { knobX + knobStep * static_cast<float>(c), knobY + moreRowStep * static_cast<float>(r) + (r > 0 ? secondRowExtra : 0.0f) };
            }
        };

        OpenedShape openedShapeOf(int places, int shown)
        {
            OpenedShape s;
            places = juce::jmax(1, places);
            s.rows = (places + mostAcross - 1) / mostAcross;
            s.across = juce::jmax(juce::jmax(1, shown), (places + s.rows - 1) / s.rows);
            return s;
        }
        // Compact's bars (gone in WP39): never shown; their grid kept for the bar parts' places
        constexpr float barsX = 101.0f, barsY = 6.0f, barHeight = 19.0f, barGap = 4.0f;
        // Folded (WP39; 0.29.0, the designer's note of 20 December, item 10): 68 by the card's 97, the head, the picture
        // and the button under it as on a normal card; no knobs, no side column (D545's 58 wide strip with its name
        // turned went). A folded card's one dot (his 6 across) in the power dot's middle while a setting is driven
        constexpr float smallKnobSize = 18.0f, foldedDot = 6.0f;
        const juce::String openWords(juce::CharPointer_UTF8("Open \xe2\x80\xba")); // his "Open ›"

        juce::Font typeFont() { return kit::cssFont(kit::Face::labelBold, 12.0f, 0.0f); }   // .ty
        juce::Font moreFont() { return kit::cssFont(kit::Face::labelBold, 10.5f, 0.0f); }   // .more
        juce::Font barFont() { return kit::cssFont(kit::Face::labelBold, 10.5f, 0.0f); }    // .bar span
        juce::Font laneFont() { return kit::cssFont(kit::Face::labelBold, 10.0f, 0.0f); }   // a lane's label
        juce::Font addFont() { return kit::cssFont(kit::Face::label, 11.0f, 0.0f); }        // a wide "+" tile's words (0.25.0, D604: his Inter 500 11)
        juce::Font plusFont() { return kit::cssFont(kit::Face::label, 16.0f, 0.0f); }       // a "+" (0.25.0: his Inter 500 16)
        constexpr float offScreenOpacity = 0.4f; // a switched-off card's screen glass (the drawing's screen() with dim)

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** A knob's name lettered short where it is wider than its 52 at the 54 pitch (WP36; 50 at 52) (WP29, the drawing's SHORT); the
            name itself everywhere else (its box, the hint line, the MCP). */
        juce::String shortKnobName(const juce::String& name)
        {
            static const std::pair<const char*, const char*> shorts[] {
                { "Pulse Width", "P Width" }, { "Phase Rand", "Phase Rnd" }, { "G3 To Cutoff", "Src 3 > Cut" }, { "Pick Position", "Pick Pos" },
                { "Op 2 Level", "Op 2 Lvl" }, { "Combine Amount", "Amount" }, { "Modulation", "Mod" }, { "Retrigger", "Retrig" },
                { "Atk curve", "Atk crv" }, { "Dec curve", "Dec crv" }, { "Rel curve", "Rel crv" },
                { "Env Amount", "Amount" } }; // 0.34.0 (D664): Filter Env's, where its 52 cannot hold it
            for (const auto& [full, cut] : shorts)
                if (name.equalsIgnoreCase(full))
                    return cut;
            return {};
        }

        juce::Font knobNumberFont() { return kit::cssFont(kit::Face::labelBold, 8.0f); } // .kno

        /** A controller's marks on a knob's box (D406; 1 to 8 since WP11 bundle 4; a learned control's own, K11): 11
            high, from the box's top left, in the lettering's ink with the panel's colour on it. `box` in the coordinates
            painted in. */
        void paintKnobMarks(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> box, const juce::StringArray& marks)
        {
            paintControllerBadges(g, skin, box.getCentreX() - 24.0f, box.getY(), marks);
        }

        /** Each knob's setting pinned on a strip knob (WP31; WP36: its number on the knob's cap). */
        template <typename Knobs>
        std::vector<bool> pinsOf(coolsynth::ui::InterfaceModel& model, const Knobs& knobs, int count)
        {
            std::vector<bool> pinned(static_cast<std::size_t>(count), false);
            for (int i = 0; i < count; ++i)
                if (auto* p = knobs[static_cast<std::size_t>(i)]->parameter())
                    pinned[static_cast<std::size_t>(i)] = model.pinnedKnobOf(p->getParameterID()) > 0;
            return pinned;
        }

        /** The controller's knob number on the card in hand (WP29's badge(), WP27 finding 2; WP36: a square, the pin's
            number being the round one): 13 across, 3 round, filled in the card's colour, a 1.5 edge in ink, the number in
            IBM Plex Mono semibold 9 in ink, at the knob's top right: 12 right of its middle and 28 over it (WP36: 3 further
            out each way than the circle was, so its rounded corner keeps 1 px off the larger ring, 19.4 round). */
        void paintKnobBadge(juce::Graphics& g, const kit::Skin& skin, juce::Point<float> knobCentre, const juce::String& number)
        {
            const juce::Rectangle<float> badge { knobCentre.x + 12.0f, knobCentre.y - 28.0f, 13.0f, 13.0f };
            kit::noteDrawn("badge", badge, number);
            g.setColour(skin.colours.plate);
            g.fillRoundedRectangle(badge, 3.0f);
            g.setColour(skin.colours.ink);
            g.drawRoundedRectangle(badge.reduced(0.75f), 2.25f, 1.5f);
            kit::wordInk(g, skin.colours.ink);
            g.setFont(kit::cssFont(kit::Face::monoBold, 9.0f));
            kit::shapedText(g, number, badge, juce::Justification::centred, false);
        }

        /** A card knob's marks: the controller's knob number it holds on the page (0 for none), then a control learned on
            its setting (K11; the faders' marks are the Always knobs'). */
        juce::StringArray marksOf(int number, const juce::StringArray& badges)
        {
            juce::StringArray marks;
            if (number > 0)
                marks.add(juce::String(number));
            for (const auto& m : badges)
                if (! m.containsOnly("0123456789") && ! m.startsWith("F") && ! marks.contains(m))
                    marks.add(m);
            return marks;
        }

        /** Each knob's setting, "" for none, to ask the model for their badges at once. */
        template <typename Knobs>
        juce::StringArray idsOf(const Knobs& knobs, int count)
        {
            juce::StringArray ids;
            for (int i = 0; i < count; ++i)
            {
                auto* p = knobs[static_cast<std::size_t>(i)]->parameter();
                ids.add(p != nullptr ? p->getParameterID() : juce::String());
            }
            return ids;
        }

        /** A card's knob: the drawing's .kb (48 wide) about the same middle, 56 wide so that a number as long as
            "12.00 kHz" is not cut off (the drawing's lets it run over, as CSS does); 2 over each neighbour. */
        juce::Rectangle<float> cardKnobBox(juce::Point<float> knobTopLeft)
        {
            const auto box = coolsynth::controls::Knob::boxOf(knobTopLeft, 44.0f);
            return box.withSizeKeepingCentre(58.0f, box.getHeight()); // WP36: 58 at the 54 pitch, 2 over each neighbour
        }

        /** 0.19.0 (D582): the EG card's Target is an upright switch of its three stops in the designer's place (his pill
            5 right of the knob's middle); every other setting a knob. After the knob is placed and bound. */
        void shapeCardKnob(coolsynth::controls::Knob& k, const juce::String& id)
        {
            k.pill = false;
            k.placement.reset();
            k.pillOptions.clear();
            // the short words ("Hi shelf"; Target's "C + P", the Layers card's Mode's "Vel"): MainKnobs.h shortWords
            k.shortValues.addArray(mainKnobs::shortWords(mainKnobs::ShortWords::card, id));
            // 0.31.0: Target, three stops, an upright switch; 0.34.0 (D665, the drawing): the Layers card's Mode, an
            // upright switch of three, "Layer | Split | Vel"
            if (id.endsWith(".voice.env2Target") || id == pv::partModeParameterId)
                k.makeUpright(5.0f);
        }

        /** The small arrow the drawing sets before a label ("▾ Sources"): its advance, as the browser's fallback glyph. */
        float arrowAdvance(float em) { return 0.66f * em; }

        /** The Notes card's knobs that are the sound's, not the layer's (WP15 E10): with Own arp off its arp and chord
            settings play both layers; their hint says so and their names are lettered dim. Empty for any other. */
        juce::String soundWideWords(const juce::String& id)
        {
            if (id.startsWith("pA.") || id.startsWith("pB."))
                return {};
            if (id.startsWith("arp"))
                return "Sound's arp, both layers";
            if (id.startsWith("chord."))
                return "Sound's chord, both layers";
            return {};
        }

        /** A setting's value at a place (0 to 1 of its travel) as a number in its own units: a slot's value in its type's
            units, any other as JUCE has it. */
        float unitsAt(const juce::RangedAudioParameter& p, float place)
        {
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
            {
                const int n = p.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& d = generic->currentDescriptor();
                if (n >= 1 && n <= d.usedParams)
                    return sv3::descriptorToUnits(d.params[static_cast<std::size_t>(n - 1)], place);
            }
            return p.convertFrom0to1(place);
        }

        /** A setting's value as a number in its own units. */
        float unitsOf(const juce::RangedAudioParameter& p) { return unitsAt(p, p.getValue()); }

        /** An amount on a card's line, "-35 %", as the Matrix writes it. */
        juce::String percent(float a)
        {
            // as the Matrix writes an amount, the app's way with a space: "-35 %", "0.6 %" (routingAmountText)
            return pv::routingAmountText(a);
        }

        /** The value the engine really uses for a card's setting, 0 to 1 of its knob's travel, from the live record (WP08,
            D382): a source's or a filter's value as its module was given it (after the routings and Brightness), only
            while the layer sounds; an effect's after the effect routes and Space. None for what the record does not
            carry (the Notes card). WP09 (D423, D425, D444): a generator's level, pan, amount and pitch (on its Semitone
            knob: its set semitone moved by what the pitch in use differs from the set octave, semitone and fine, held in
            the knob's range), the Amp's Level and Pan, LFO 1 and 2 Rate (the knob's rate times 2 to the record's
            octaves, held to 8 as the engine holds them; none with Sync on, where the knob's rate is not used). */
        std::optional<float> liveValueOf(const juce::RangedAudioParameter& p, const sv3::LiveFrame& frame, const juce::AudioProcessorValueTreeState& state)
        {
            const auto id = p.getParameterID();
            const auto field = id.fromLastOccurrenceOf(".", false, false);
            if (id.startsWith("pA.") || id.startsWith("pB."))
            {
                const auto& layer = frame.layers[id[1] == 'B' ? 1u : 0u];
                const auto rest = id.substring(3);
                const auto plainOf = [&](const juce::String& other)
                {
                    auto* q = state.getParameter(other);
                    return q != nullptr ? q->convertFrom0to1(q->getValue()) : 0.0f;
                };
                const auto at = [&p](float plain)
                {
                    const auto range = p.getNormalisableRange();
                    return range.convertTo0to1(juce::jlimit(range.start, range.end, plain));
                };
                if (rest == "mix.level" || rest == "mix.pan") // the Amp's (D423)
                    return layer.voices > 0 ? std::optional<float>(at(rest == "mix.level" ? layer.ampLevelDb : layer.ampPan)) : std::nullopt;
                if (rest == "lfo1.rate" || rest == "lfo2.rate")
                {
                    if (layer.voices <= 0 || plainOf(id.upToLastOccurrenceOf(".", true, false) + "sync") >= 0.5f)
                        return std::nullopt;
                    const float octaves = juce::jlimit(-8.0f, 8.0f, layer.lfoRateOctaves[rest == "lfo1.rate" ? 0u : 1u]);
                    return at(p.convertFrom0to1(p.getValue()) * std::exp2(octaves));
                }
                if (rest.startsWith("g") && rest.length() > 3 && rest[2] == '.' && (field == "level" || field == "pan" || field == "amount" || field == "semi"))
                {
                    const int n = rest[1] - '0';
                    if (n < 1 || n > 3 || layer.voices <= 0)
                        return std::nullopt;
                    const auto& live = layer.slots[static_cast<std::size_t>(n - 1)];
                    if (field == "semi") // D444 view 3, way A: the pitch's arc and dot on the Semitone knob
                    {
                        const auto slot = id.upToLastOccurrenceOf(".", true, false);
                        const float set = plainOf(slot + "oct") * 12.0f + plainOf(slot + "semi") + plainOf(slot + "fine") / 100.0f;
                        return at(plainOf(slot + "semi") + live.pitch - set);
                    }
                    return at(field == "level" ? live.level : field == "pan" ? live.pan : live.amount);
                }
            }
            if (! field.startsWith("p") || ! field.substring(1).containsOnly("0123456789") || field.length() < 2)
                return std::nullopt;
            const int k = field.substring(1).getIntValue();
            if (k < 1 || k > 12)
                return std::nullopt;
            if (id.startsWith("f")) // a master effect: "f3.p2"
            {
                const int s = id.substring(1).upToFirstOccurrenceOf(".", false, false).getIntValue();
                if (s < 1 || s > 6)
                    return std::nullopt;
                return frame.master[static_cast<std::size_t>(s - 1)][static_cast<std::size_t>(k - 1)];
            }
            if (! id.startsWith("pA.") && ! id.startsWith("pB."))
                return std::nullopt;
            const auto& layer = frame.layers[id[1] == 'B' ? 1u : 0u];
            const auto slot = id.fromFirstOccurrenceOf(".", false, false).upToFirstOccurrenceOf(".", false, false); // "g1", "p2", "i3"
            const int n = slot.substring(1).getIntValue();
            if (slot.startsWith("i") && n >= 1 && n <= 6)
                return layer.inserts[static_cast<std::size_t>(n - 1)][static_cast<std::size_t>(k - 1)];
            if ((slot.startsWith("g") || slot.startsWith("p")) && n >= 1 && n <= 3 && layer.voices > 0)
                if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
                {
                    const auto& d = generic->currentDescriptor();
                    if (k > d.usedParams)
                        return std::nullopt;
                    const auto& live = layer.slots[static_cast<std::size_t>(slot.startsWith("g") ? n - 1 : 2 + n)];
                    return sv3::unitsToNormalised(d.params[static_cast<std::size_t>(k - 1)], live.value[static_cast<std::size_t>(k - 1)]);
                }
            return std::nullopt;
        }

        /** Repaints a component through the ledger only when it is in view. */
        bool inView(const juce::Component& c)
        {
            for (auto* at = &c; at != nullptr; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return true;
        }

        /** A card's slot switch (WP10): "pA.g1.on" … "pB.i6.on", "f1.on" … "f6.on"; empty for an empty slot and for the Amp
            and Notes cards, which have none. */
        juce::String lampIdOf(const CardView& v)
        {
            if (v.empty || v.code.length() < 2)
                return {};
            pv::SlotPath path;
            switch (v.code[0])
            {
                case 'G': path.kind = pv::SlotKind::generator; break;
                case 'P': path.kind = pv::SlotKind::processor; break;
                case 'I': path.kind = pv::SlotKind::insert; break;
                case 'F': path.kind = pv::SlotKind::master; break;
                default: return {};
            }
            if (! v.code.substring(1).containsOnly("0123456789"))
                return {};
            path.index = v.code.substring(1).getIntValue();
            path.part = v.owner == "B" ? pv::Part::b : pv::Part::a;
            return pv::onParameterId(path);
        }
    }

    juce::String CardView::where() const
    {
        // As the two-faces mock-up words a setting's place: "A · G1 VA", "Master · F1 Delay"; WP34's envelope cards
        // "A · Amp EG" and "A · EG"
        // 0.34.0 (D664): "A · Amp Env", "A · Filter Env"; the Layer lane's cards "A · Output", the Layers card "Layers"
        if (code == "AMP")
            return juce::String(layer == 1 ? "B" : "A") + dot + pv::envelopeName(1);
        if (code == "EG")
            return juce::String(layer == 1 ? "B" : "A") + dot + pv::envelopeName(2);
        if (kind == mainKnobs::Kind::layer)
            return code == "LAYERS" || code == "MORE" ? label : owner + dot + label; // MORE: "Layer A", one layer's whole screen
        // 0.11.0 (WP34 bundle 3): the slot's name, not its code: "A · VA 2", "Master · Reverb 2", "B · Filter 1"
        if (named.isNotEmpty())
            return (owner == "M" ? juce::String("Master") : owner) + dot + named;
        return (owner == "M" ? juce::String("Master") : owner) + dot + code + " " + typeName;
    }

    CardView envelopeCardView(int layer, bool amp)
    {
        // WP34 (q4 C, q6 A): the Amp env lane's Amp EG card (Env 1; its code stays "AMP", its name card.X.AMPEG) and the
        // Filter env lane's EG card (Env 2); the Notes card is gone
        CardView v;
        v.layer = layer;
        v.owner = layer == 1 ? "B" : "A";
        v.empty = false;
        if (amp)
        {
            // 0.34.0 (D664): "Amp Env", the envelope alone (Level, Pan and Pitch went to the Layer lane's Output)
            v.code = "AMP";
            v.typeName = "Env 1"; // dim after its name
            v.label = pv::envelopeName(1);
            v.kind = mainKnobs::Kind::amp;
            v.settings = mainKnobs::ampEgSettings(layer);
        }
        else
        {
            v.code = "EG";
            v.typeName = "Env 2";
            v.label = pv::envelopeName(2); // 0.34.0 (D664): "Filter Env", Env Amount beside Target
            v.kind = mainKnobs::Kind::eg;
            v.settings = mainKnobs::egSettings(layer);
        }
        return v;
    }

    // ---- A card's little screen as data (RackScreen's, shared with the web trial's link) -----------------------------
    namespace cardScreen
    {
        Plan planOf(const CardView& v)
        {
            Plan plan;
            const auto idOf = [&v](const juce::String& name)
            {
                for (const auto& s : v.settings.main)
                    if (s.name == name)
                        return s.id;
                for (const auto& s : v.settings.rest)
                    if (s.name == name)
                        return s.id;
                return juce::String();
            };
            // WP34 bundle 2: G2's and G3's Combine and Amount left the card for the combine block; the screen still
            // draws the combined cycle from them
            const auto withCombine = [&v](std::vector<mainKnobs::Setting> all)
            {
                if (v.kind == mainKnobs::Kind::source && ! v.empty && v.code.startsWith("G") && v.code.substring(1).getIntValue() > 1)
                {
                    const auto prefix = v.typeId.upToLastOccurrenceOf(".", false, false);
                    for (const auto& [field, name] : { std::pair<const char*, const char*> { "combine", "Combine" }, { "amount", "Amount" } })
                        if (std::none_of(all.begin(), all.end(), [&](const mainKnobs::Setting& s) { return s.name == name; }))
                            all.push_back(mainKnobs::Setting { prefix + "." + field, name });
                }
                return all;
            };
            const auto everyOne = [&]
            {
                std::vector<mainKnobs::Setting> all(v.settings.main.begin(), v.settings.main.end());
                all.insert(all.end(), v.settings.rest.begin(), v.settings.rest.end());
                for (const auto& s : withCombine(std::move(all)))
                    if (s.id.isNotEmpty())
                    {
                        plan.ids.push_back(s.id);
                        plan.names.add(s.name);
                    }
            };
            const auto part = v.layer == 1 ? pv::Part::b : pv::Part::a;
            plan.kind = v.kind == mainKnobs::Kind::source ? 0 : v.kind == mainKnobs::Kind::filter ? 1 : 2;
            plan.type = v.typeName;
            if (v.empty)
                ;
            else if (v.kind == mainKnobs::Kind::source && v.typeName == "VA")
            {
                plan.drawing = Drawing::wave;
                plan.ids = { idOf("Shape"), idOf("Pulse Width") }; // alone, Unison and Detune do not change the picture
                plan.names = { "Shape", "Pulse Width" };
                everyOne(); // combined, every one does (0.9.7)
            }
            else if (v.kind == mainKnobs::Kind::filter && (v.typeName == "SVF" || v.typeName == "Ladder"))
            {
                plan.drawing = Drawing::filter;
                plan.ids = { idOf("Cutoff"), idOf("Resonance"), idOf("Mode") };
                plan.names = { "", "", "Mode" };
                if (v.typeName == "SVF")
                {
                    plan.ids.push_back(idOf("Morph"));     // LP>HP's blend
                    plan.ids.push_back(idOf("Character")); // a SID's cutoff and steps (0.9.6, TODO 45)
                    plan.ids.push_back(idOf("Curve"));
                }
                else
                    plan.ids.push_back(idOf("Bass")); // the low end the feedback takes, put back (0.9.7, WP23)
            }
            else if (v.kind == mainKnobs::Kind::filter && v.typeName == "Diode")
            {
                plan.drawing = Drawing::filter; // 0.20.0 (D588): its own response, the cutoff and resonance as set
                plan.ids = { idOf("Cutoff"), idOf("Resonance"), idOf("Mode") }; // 0.23.0: and its Mode
                plan.names = { "", "", "Mode" };
            }
            else if (v.kind == mainKnobs::Kind::effect && v.typeName == "Delay")
            {
                plan.drawing = Drawing::delay;
                plan.ids = { idOf("Feedback"), idOf("Time"), idOf("Sync"), idOf("Division") }; // and the tempo, at the end
            }
            else if (v.kind == mainKnobs::Kind::effect && v.typeName == "Reverb")
            {
                plan.drawing = Drawing::reverb;
                plan.ids = { idOf("Size") };
            }
            else if (v.kind == mainKnobs::Kind::amp || v.kind == mainKnobs::Kind::eg)
            {
                plan.drawing = Drawing::envelope;
                // envelope 1 (Amp EG) or 2 (EG, WP34) by the one rule its chip and its modulator row have (D397): its
                // times, sustain and curves; Loop and One Shot marked as the modulator panel's picture marks them (WP34)
                plan.envelopeIndex = v.kind == mainKnobs::Kind::eg ? 1 : 0;
                for (const char* field : { "delay", "attack", "hold", "decay", "sustain", "release", "attackCurve", "decayCurve", "releaseCurve", "loop", "oneShot" })
                    plan.ids.push_back(pv::envelopeParameterId(part, plan.envelopeIndex + 1, field));
            }
            else if (v.kind == mainKnobs::Kind::notes)
            {
                plan.drawing = Drawing::voices;
                plan.ids = { pv::playParameterId(part, "voices") };
            }
            else if (v.code == "MOD" && sources::find(v.modulator) != nullptr)
            {
                // 0.35.0: a modulator's big screen: its picture as the modulator row draws it, large; every setting read
                plan.drawing = Drawing::modulator;
                for (const auto& s : v.settings.main)
                    if (s.id.isNotEmpty())
                        plan.ids.push_back(s.id);
                for (const auto& s : v.settings.rest)
                    if (s.id.isNotEmpty())
                        plan.ids.push_back(s.id);
            }
            else if (v.kind == mainKnobs::Kind::layer)
            {
                // 0.34.0 (D665, the drawing low-row-2-2026-12-23's pictures): Output a level bar and a pan line with its
                // dot; Range the layer's keys lit on a small keyboard and its velocities on a bar; Voices four staggered
                // lines; Layers both layers' keys, A in the drawing's blue, B in the layer's hue, the split between
                plan.drawing = Drawing::layer;
                plan.layerPicture = v.code == "OUTPUT" || v.code == "MORE" ? 0 : v.code == "RANGE" ? 1 : v.code == "VOICES" ? 2 : 3; // MORE: one layer's level and pan
                const auto mixOf = [](pv::Part at, const char* field) { return pv::mixParameterId(at, field); };
                switch (plan.layerPicture)
                {
                    case 0: plan.ids = { mixOf(part, "level"), mixOf(part, "pan") }; break;
                    case 1: plan.ids = { mixOf(part, "keyLow"), mixOf(part, "keyHigh"), mixOf(part, "velLow"), mixOf(part, "velHigh") }; break;
                    case 2: plan.ids = { pv::playParameterId(part, "voices"), pv::playParameterId(part, "mode"), pv::playParameterId(part, "unison") }; break;
                    default:
                        plan.ids = { mixOf(pv::Part::a, "keyLow"), mixOf(pv::Part::a, "keyHigh"), mixOf(pv::Part::b, "keyLow"), mixOf(pv::Part::b, "keyHigh"),
                                     pv::partModeParameterId, pv::velocitySplitParameterId };
                        break;
                }
            }
            else if (screens::pagePath(plan.kind, plan.type) != nullptr)
            {
                // the other 26 (D381): every setting of the slot, by its name, for its type's picture
                plan.drawing = Drawing::type;
                everyOne();
            }
            return plan;
        }

        bool readsWords(const juce::String& name)
        {
            // the words of the few choices a picture reads (a Sample's or Grain's other texts can ask the library)
            static const juce::StringArray worded { "Mode", "Loop", "Curve", "Grid" };
            return worded.contains(name);
        }

        float unitsOf(const juce::RangedAudioParameter& p) { return unitsAt(p, p.getValue()); }

        screens::Envelope envelopeOf(const std::vector<float>& values)
        {
            const auto u = [&values](std::size_t i) { return 2 * i + 1 < values.size() ? values[2 * i + 1] : 0.0f; };
            screens::Envelope e { u(0) / 1000.0f, u(1) / 1000.0f, u(2) / 1000.0f, u(3) / 1000.0f, u(4), u(5) / 1000.0f, u(6), u(7), u(8) };
            e.loop = u(9) >= 0.5f; // WP34: Loop and One Shot, as the modulator panel's picture reads them
            e.oneShot = u(10) >= 0.5f;
            return e;
        }

        screens::Reading readingOf(const juce::StringArray& names, const std::vector<float>& from, const juce::StringArray& texts)
        {
            // a setting's place (0) or units (1) by its name; 0 when the name or the reading has none
            const auto valueOf = [&names, &from](const juce::String& name, int which)
            {
                const int i = names.indexOf(name);
                if (i < 0)
                    return 0.0f;
                const auto at = 2 * static_cast<std::size_t>(i) + static_cast<std::size_t>(which);
                return at < from.size() ? from[at] : 0.0f;
            };
            screens::Reading reading;
            reading.place = [valueOf](const juce::String& name) { return valueOf(name, 0); };
            reading.units = [valueOf](const juce::String& name) { return valueOf(name, 1); };
            reading.text = [&names, &texts](const juce::String& name)
            {
                const int i = names.indexOf(name);
                return i >= 0 && i < texts.size() ? texts[i] : juce::String();
            };
            return reading;
        }

        screens::Picture lineOf(Drawing drawing, const juce::String& type, const std::vector<float>& from, const juce::StringArray& texts,
                                const std::optional<juce::Path>& joined)
        {
            if (drawing == Drawing::type || drawing == Drawing::none || from.empty())
                return {};
            const auto n = [&from](std::size_t i) { return 2 * i < from.size() ? from[2 * i] : 0.0f; };      // its knob's place
            const auto u = [&from](std::size_t i) { return 2 * i + 1 < from.size() ? from[2 * i + 1] : 0.0f; }; // its units
            screens::Picture p;
            p.drawn = true;
            switch (drawing)
            {
                case Drawing::wave: p.line = joined.has_value() ? *joined : screens::wave(u(0), u(1)); break;
                case Drawing::filter:
                    if (type == "Diode") // 0.20.0 (D588)
                        p.line = screens::diode(n(0), u(1), from.size() > 5 ? juce::roundToInt(u(2)) : 0);
                    else if (type == "Ladder") // its Bass the fourth
                        p.line = screens::filter(texts[2], n(0), u(1), 0.0f, true, 0, 0.5f, u(3));
                    else
                        p.line = screens::filter(texts[2], n(0), u(1), u(3), false, juce::roundToInt(u(4)), from.size() > 11 ? u(5) : 0.5f);
                    p.fill = true;
                    break;
                case Drawing::delay: // synced: its Division at the tempo, as the engine plays it (D381)
                    p.line = screens::taps(u(0), u(2) >= 0.5f ? coolsynth::synth::delayDivisionMs(juce::roundToInt(u(3)), u(4)) : u(1));
                    break;
                case Drawing::reverb: p.line = screens::decay(n(0)); p.fill = true; break;
                case Drawing::envelope:
                    // in the screen's box from 4 to 92, its peak at 8 and its foot at 64, as the drawing's
                    p.line = screens::envelope(envelopeOf(from), envelopeX0, envelopeX1, envelopeTop, envelopeFoot);
                    p.fill = true;
                    break;
                case Drawing::voices: p.line = screens::dashes(juce::roundToInt(u(0))); break;
                case Drawing::type: case Drawing::none: case Drawing::layer: case Drawing::modulator: break; // a Layer card's picture paints itself
            }
            return p;
        }
    }

    // ---- The parts of a card ---------------------------------------------------------------------------------------

    /** A click on any part of a card puts the model on its slot: a listener on each of the card's parts. */
    struct RackPressWatch final : juce::MouseListener
    {
        std::function<void()> pressed;
        void mouseDown(const juce::MouseEvent&) override
        {
            if (pressed)
                pressed();
        }
    };

    /** A small area of a card that a click works: the compact arrow, the type's name, "N more", a knob's or a bar's name.
        Its look is in its section's kept image. */
    class RackSpot final : public juce::Component, public Clickable, public Choosable
    {
    public:
        /** `keys`: a stop of the keys (WP12: the compact arrow, the type, "N more", the pin, a remove); a knob's or a bar's
            name and its count are not (the knob's menu opens its box). */
        explicit RackSpot(bool keys = true)
        {
            setWantsKeyboardFocus(keys);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! getWantsKeyboardFocus() || ! focus::isPressKey(key))
                return false;
            click();
            return true;
        }

        std::function<void()> onClick;
        std::function<void()> onMenu;                                 // a right click: its card's menu (WP11), or nothing
        std::function<void(juce::Graphics&)> look;                    // a live look of its own (WP39: the card's x)

        void paint(juce::Graphics& g) override
        {
            if (look)
                look(g);
        }
        std::function<juce::StringArray()> listChoices;              // a type's name: the types
        std::function<bool(const juce::String&, juce::String&)> pick; // and one chosen by name

        void click() override
        {
            if (onClick)
                onClick();
        }
        [[nodiscard]] juce::StringArray choices() const override { return listChoices ? listChoices() : juce::StringArray(); }
        bool choose(const juce::String& choice, juce::String& said) override
        {
            if (! pick)
            {
                said = "it takes no choice";
                return false;
            }
            return pick(choice, said);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! getLocalBounds().contains(e.getPosition()))
                return;
            if (! e.mods.isPopupMenu())
                click();
            else if (onMenu)
                onMenu();
        }

        /** The wheel over it (the combine block's mode, WP34); without it the wheel goes on to its parent. */
        std::function<void(const juce::MouseWheelDetails&)> onWheel;
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            if (onWheel)
                onWheel(wheel);
            else
                juce::Component::mouseWheelMove(e, wheel);
        }

        /** What it is to a screen reader (WP12): a button; a switch (Own arp, the pin, the lamp), checked while `on`; a
            fold ("N more"), expanded while `on`; a chooser (the type), its value `value`. */
        enum class Kind { button, toggle, fold, chooser };
        Kind kind = Kind::button;
        std::function<bool()> on;
        std::function<juce::String()> value;

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            const auto press = [this] { click(); };
            switch (kind)
            {
                case Kind::toggle: return focus::switchHandler(*this, on, press);
                case Kind::fold:   return focus::foldHandler(*this, on, press);
                case Kind::chooser:
                {
                    struct Text final : juce::AccessibilityTextValueInterface
                    {
                        explicit Text(RackSpot& s) : spot(s) {}
                        bool isReadOnly() const override { return true; }
                        juce::String getCurrentValueAsString() const override { return spot.value ? spot.value() : juce::String(); }
                        void setValueAsString(const juce::String&) override {}
                        RackSpot& spot;
                    };
                    return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::comboBox,
                                                                 juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press)
                                                                                             .addAction(juce::AccessibilityActionType::showMenu, press),
                                                                 [](juce::AccessibleState s) { return s.withExpandable().withCollapsed(); },
                                                                 juce::AccessibilityHandler::Interfaces { std::make_unique<Text>(*this) });
                }
                case Kind::button: break;
            }
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press));
        }
    };

    /** A compact card's bar (.bar): its ground, its fill from the left, a thin line for a routing, its name and its value.
        It paints all of itself (the fill lies over the ground's set-in edge). A drag left or right sets it, the bar's width
        for the whole travel, Shift a quarter as fast, one undo step a drag; a double-click resets it; the wheel nudges. */
    class RackBar final : public juce::Component, public Settable
    {
    public:
        explicit RackBar(Rack& r) : rack(r)
        {
            // the keys as a knob's (WP12); a click hands the keys to the editor, as before
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        Place place;

        void bind(const Place& p)
        {
            place = p;
            parameter = rack.parameter(p.setting.id);
            stops = parameter != nullptr ? rack.stopsOf(*parameter) : 0;
            setTitle(p.setting.name);
            shownValue = -1.0f;
            (void) refresh();
        }

        bool refresh()
        {
            if (parameter == nullptr)
                return false;
            const float v = parameter->getValue();
            const auto text = parameter->getCurrentValueAsText();
            // one strip: the largest modulation by the knob's ring rule (D425, questions-2.html?q=5 way A), not the first
            std::optional<kit::Ring> line;
            if (const auto shown = rack.shownOn(place.setting.id); ! shown.rings.empty())
                line = rack.ringOf(shown.rings.front(), v);
            const bool same = v == shownValue && text == shownText
                              && line.has_value() == ring.has_value()
                              && (! line.has_value() || (line->from == ring->from && line->to == ring->to && line->colour == ring->colour));
            events.changed(*this, v != shownValue || text != shownText);
            if (same)
                return false;
            shownValue = v;
            shownText = text;
            ring = line;
            // a knob's tail (WP11); a file's bar chooses from its list
            setHelpText(rack.describe(place) + dot + (place.setting.chooser ? juce::String("click: choose") : "drag" + dot + "Shift: fine" + dot + "double-click: reset"));
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        [[nodiscard]] float value() const noexcept { return shownValue < 0.0f ? 0.0f : shownValue; }
        [[nodiscard]] const juce::String& valueText() const noexcept { return shownText; }
        [[nodiscard]] juce::RangedAudioParameter* parameterOf() const noexcept { return parameter; }

        /** What a value keeps clear of the fill (D406), and the least room the drawing leaves between a bar's name and its
            value where they do not meet (Pitch, 1.95; wider, DETUNE and SAMPLE no longer fit their compact bars). */
        static constexpr float valueClear = 4.0f, nameGap = 1.95f;

        /** The controller's knob 1 to 4 this bar is on, 0 none (D431, way B of coolsynth-etched-questions-4.html?q=8:
            a compact card with the controller's knobs numbers its bars, as a knob carries its number). */
        int number = 0;
        void setNumber(int n)
        {
            if (n == number)
                return;
            number = n;
            if (inView(*this))
                rack.repaints().ask(*this);
        }
        /** Where the name starts: 6 in, or 19 after the number (the drawing's .bar span at 5, at 18 beside a .kno). */
        [[nodiscard]] float nameLeft() const noexcept { return number > 0 ? 19.0f : 6.0f; }
        /** The number's badge (.kno at 2, 2 in the bar's box): 11 high, as wide as its digit and 2 each side, 11 at least. */
        [[nodiscard]] juce::Rectangle<float> badge() const
        {
            return { 3.0f, 3.0f, std::max(11.0f, std::ceil(widthOf(knobNumberFont(), juce::String(number)) + 4.0f)), 11.0f };
        }

        /** The live dot (D431, way B of coolsynth-etched-questions-4.html?q=7: a dot as on a knob), the value the engine
            really uses, 0 to 1, or none; shown, as a knob's, only where it differs from the bar's own by more than a
            pixel of its travel. True, with a repaint, when it came, went or moved by half a pixel or more. */
        bool showLive(std::optional<float> live)
        {
            const float travel = juce::jmax(1.0f, static_cast<float>(getWidth()) - 2.0f);
            std::optional<float> now;
            if (live.has_value() && parameter != nullptr)
                if (const float v = juce::jlimit(0.0f, 1.0f, *live); std::abs(v - value()) * travel > 1.0f)
                    now = v;
            if (now.has_value() == shownLive.has_value() && (! now.has_value() || std::abs(*now - *shownLive) * travel < 0.5f))
                return false;
            shownLive = now;
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        /** The ellipsis a cut ends in: U+2026 where the face has it, else three dots. */
        static juce::String dotsOf(const juce::Font& font)
        {
            return font.getTypefacePtr() != nullptr && font.getTypefacePtr()->getNominalGlyphForCodepoint(0x2026).has_value()
                       ? juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")) : juce::String("...");
        }

        /** D439, the user's short forms (mainKnobs::shortForm). */
        static juce::String shortForm(const juce::String& value) { return mainKnobs::shortForm(value); }

        /** The value as the bar letters it: whole where it fits the bar on its own, else its short form (D439), else
            cut at its end with an ellipsis, the panel's own cut (D438: "Steinway Gr…"). The hint line, the menu, the
            open card and the host keep the whole text. A numbered bar's room starts after its number (D431, D438). */
        [[nodiscard]] juce::String valueLettered() const
        {
            const auto font = Knob::numberFont();
            const float room = static_cast<float>(getWidth()) - 6.0f - nameLeft();
            if (kit::shapedWidth(font, shownText) <= room)
                return shownText;
            if (const auto shortened = shortForm(shownText); shortened.isNotEmpty() && kit::shapedWidth(font, shortened) <= room)
                return shortened;
            const auto dots = dotsOf(font);
            for (int n = shownText.length() - 1; n > 0; --n)
                if (const auto cut = shownText.substring(0, n).trimEnd() + dots; kit::shapedWidth(font, cut) <= room)
                    return cut;
            return {};
        }

        /** The name as the bar letters it (the user's pick): whole, or, where it would meet the value as lettered, cut on
            a whole character where the value begins, ending in an ellipsis; where not one letter of it fits, it gives
            way and the value has the bar (D438, no ellipsis left standing alone). The hint line has the whole name. */
        [[nodiscard]] juce::String lettered() const
        {
            const auto font = barFont();
            const auto name = place.setting.name;
            const float room = static_cast<float>(getWidth()) - nameLeft() - kit::shapedWidth(Knob::numberFont(), valueLettered()) - nameGap - 6.0f;
            if (widthOf(font, name) <= room)
                return name;
            const auto dots = dotsOf(font);
            for (int n = name.length() - 1; n > 0; --n)
                if (const auto cut = name.substring(0, n).trimEnd() + dots; widthOf(font, cut) <= room)
                    return cut;
            return {};
        }

        bool setFromOutside(float travel, juce::String& said) override
        {
            if (parameter == nullptr || place.setting.chooser)
            {
                said = parameter == nullptr ? "it has no setting" : "a file or a sample is chosen by name, on the card's knob in its place";
                return false;
            }
            setTo(travel);
            said = shownText;
            return true;
        }

        /** To `travel` (0 to 1, on its stop), one undo step: the MCP's click, the screen reader's value, Home and End. */
        void setTo(float travel)
        {
            if (parameter == nullptr || place.setting.chooser)
                return;
            auto& model = rack.model();
            events.byPlayer();
            model.beginDrag(*parameter);
            model.dragTo(*parameter, onStop(juce::jlimit(0.0f, 1.0f, travel)));
            model.endDrag(*parameter);
            (void) refresh();
        }

        /** The keys as a knob's (WP12): the arrows, Page keys, Home, End, Delete; a file's bar opens its list on Return
            and Space. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (parameter == nullptr)
                return false;
            if (place.setting.chooser)
            {
                if (! focus::isPressKey(key))
                    return false;
                rack.showChooser(place, *this);
                return true;
            }
            const auto step = controls::keyStep(key, stops);
            using K = controls::KeyStep::Kind;
            switch (step.kind)
            {
                case K::none: return false;
                case K::by:
                    events.byPlayer();
                    rack.model().nudge(*parameter, onStop(parameter->getValue() + step.by) - parameter->getValue());
                    (void) refresh();
                    return true;
                case K::minimum: setTo(0.0f); return true;
                case K::maximum: setTo(1.0f); return true;
                case K::reset:
                    events.byPlayer();
                    rack.model().resetToDefault(*parameter);
                    (void) refresh();
                    return true;
            }
            return false;
        }

        /** The value events raised (WP12): for tests. */
        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        void paint(juce::Graphics& g) override
        {
            const auto& p = rack.skin().colours;
            const auto area = getLocalBounds().toFloat();
            // The value kept off the fill (D414, as built): the fill stops 4 before the value's first letter at every
            // value, the bar's ground and its ring whole. The fill in the panel's orange at 30 % (D414).
            const auto valueText = valueLettered();
            const float valueLeft = area.getWidth() - 6.0f - kit::shapedWidth(Knob::numberFont(), valueText);
            const auto fillClip = juce::Rectangle<float>(0.0f, 0.0f, std::max(0.0f, valueLeft - valueClear), area.getHeight()).toNearestInt();
            kit::drawBar(g, rack.skin(), area, 0.0f, ring);
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(fillClip);
                kit::drawBar(g, rack.skin(), area, value(), ring, p.barTint);
            }
            if (number > 0)
            {
                // the number as a knob's (paintKnobsMark): filled in the lettering's ink, its digit in the panel's colour.
                // The drawing lays the bar's fill over it (.bar i after .kno): the fill's tint again where it covers it
                const auto words = juce::String(number);
                const auto b = badge();
                kit::noteDrawn("tag", b, words);
                g.setColour(p.ink);
                g.fillRoundedRectangle(b, 2.0f);
                letterCaps(g, knobNumberFont(), p.panel, words, b.getX(), b.getCentreY(), b.getWidth(), juce::Justification::centred);
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(fillClip);
                const auto inside = area.reduced(1.0f);
                g.setColour(p.barTint);
                g.fillRect(inside.withWidth(inside.getWidth() * juce::jlimit(0.0f, 1.0f, value())).getIntersection(b));
            }
            letterCaps(g, barFont(), p.screenInk, lettered(), nameLeft(), area.getCentreY()); // on the bar's dark well (WP29)
            letterCaps(g, Knob::numberFont(), p.screenInk, valueText, 0.0f, area.getCentreY(), area.getWidth() - 6.0f, juce::Justification::centredRight);
            if (shownLive.has_value())
            {
                // the live dot (D431), as a knob's in the live ink: 4.4 across at its place along the inside, its foot on
                // the inside's foot, inside the bar's round corners (the drawing's .ldot at left v of the box, bottom 0)
                const auto inside = area.reduced(1.0f);
                const float cx = inside.getX() + inside.getWidth() * *shownLive;
                juce::Graphics::ScopedSaveState s(g);
                juce::Path round;
                round.addRoundedRectangle(inside, 2.0f);
                g.reduceClipRegion(round);
                g.setColour(p.live);
                g.fillEllipse(cx - 2.2f, inside.getBottom() - 4.4f, 4.4f, 4.4f);
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            lastX = e.position.x;
            dragAt = parameter != nullptr ? parameter->getValue() : 0.0f;
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (parameter == nullptr || e.mods.isPopupMenu() || place.setting.chooser) // a file: from its list only
                return;
            const float dx = e.position.x - lastX;
            lastX = e.position.x;
            if (dx == 0.0f)
                return;
            if (! dragging)
            {
                rack.model().beginDrag(*parameter); // at the first movement: a click alone is no undo step
                dragging = true;
            }
            const float inside = juce::jmax(1.0f, static_cast<float>(getWidth()) - 2.0f);
            dragAt = juce::jlimit(0.0f, 1.0f, dragAt + dx / inside / (e.mods.isShiftDown() ? 4.0f : 1.0f));
            rack.model().dragTo(*parameter, onStop(dragAt));
            events.byPlayer();
            (void) refresh();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (dragging && parameter != nullptr)
                rack.model().endDrag(*parameter);
            else if (place.setting.chooser && ! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                rack.showChooser(place, *this);
            dragging = false;
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            if (parameter == nullptr || e.mods.isPopupMenu() || place.setting.chooser)
                return;
            events.byPlayer();
            rack.model().resetToDefault(*parameter);
            (void) refresh();
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            if (parameter == nullptr || place.setting.chooser)
                return;
            const float step = stops >= 2 ? 1.0f / static_cast<float>(stops - 1) : Knob::wheelStep;
            if (wheel.deltaY != 0.0f)
            {
                events.byPlayer();
                rack.model().nudge(*parameter, wheel.deltaY > 0.0f ? step : -step);
                (void) refresh();
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            // as a knob (WP12): its text and its place, settable; a file's bar is read as it is, chosen from its list
            controls::SettingValue::Source source;
            source.text = [this] { return shownText; };
            source.number = [this] { return static_cast<double>(value()); };
            source.set = [this](double v) { setTo(static_cast<float>(v)); };
            source.readOnly = [this] { return parameter == nullptr || place.setting.chooser; };
            source.step = [this] { return static_cast<double>(controls::arrowStep(stops, false)); };
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
        }

    private:
        float onStop(float v) const
        {
            if (stops < 2)
                return v;
            const float last = static_cast<float>(stops - 1);
            return std::round(v * last) / last;
        }

        Rack& rack;
        juce::RangedAudioParameter* parameter = nullptr;
        int stops = 0;
        float shownValue = -1.0f, lastX = 0.0f, dragAt = 0.0f;
        juce::String shownText;
        std::optional<kit::Ring> ring;
        controls::ValueEvents events;
        std::optional<float> shownLive;
        bool dragging = false;
    };

    /** A card's little screen: its glass is in the section's kept image; this draws on it, for the seven types a
        mock-up draws (VA, SVF, Ladder, Delay, Reverb, the Amp, Notes), the approved drawing's shape moved by the
        settings (Screens.h, the user's pick); the other 26 types the approved page's picture moved by the one or two
        settings it is about (D381, screens::pictureOf), or held still where no true picture can be made. At rest
        nothing moves; with a note the Amp card's envelope has its mark (WP10, Mark below), a source draws the values its
        module is given and a filter row's card a thin second curve from them (0.9.7, WP24 2A and 1A). */
    class RackScreen final : public juce::Component
    {
    public:
        explicit RackScreen(Rack& r) : rack(r), mark(r)
        {
            setInterceptsMouseClicks(false, false);
            addChildComponent(mark);
        }

        using Drawing = cardScreen::Drawing; // modulator: 0.35.0, a modulator's big screen
        const sources::Source* modSource = nullptr; // 0.35.0: the modulator a big screen's picture draws
        int modLayer = 0;

        /** The Amp card's mark (WP10): where envelope 1 is now on the screen's picture, from the live record, as the
            modulator row's picture marks it (D397: a dot 6 across in the glass's ink, a 1 px edge in the glass's colour).
            Its own component, so only it repaints as it moves. */
        class Mark final : public juce::Component
        {
        public:
            explicit Mark(Rack& r) : rack(r) { setInterceptsMouseClicks(false, false); }

            /** Moves to `now` (the screen's pixels), none hides it; true when it moved by half a pixel or more, came or went. */
            bool show(std::optional<juce::Point<float>> now)
            {
                if (now.has_value() == at.has_value() && (! now.has_value() || now->getDistanceFrom(*at) < 0.5f))
                    return false;
                at = now;
                setVisible(at.has_value());
                if (at.has_value())
                {
                    const float across = 2.0f * (radius + ring) + 1.0f;
                    const auto box = whole(juce::Rectangle<float>(across, across).withCentre(*at));
                    if (box != getBounds())
                        setBounds(box); // the old place repaints with it
                    rack.repaints().ask(*this);
                }
                return true;
            }

            /** Its size: the Amp card's mark 6 across with a 1 px edge (D397); the compressor's dot radius 3 with a 1.5
                ring of the well (WP32). */
            void setSize(float dotRadius, float ringWidth) noexcept
            {
                radius = dotRadius;
                ring = ringWidth;
            }

            std::optional<juce::Point<float>> at;

            void paint(juce::Graphics& g) override
            {
                if (! at.has_value())
                    return;
                const auto& p = rack.skin().colours;
                const auto dotArea = juce::Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(*at - getPosition().toFloat());
                g.setColour(p.screenInk);
                g.fillEllipse(dotArea);
                g.setColour(p.screen);
                g.drawEllipse(dotArea, ring);
            }

        private:
            Rack& rack;
            float radius = 3.0f, ring = 1.0f;
        };

        void setUp(const CardView& v)
        {
            (void) mark.show(std::nullopt);
            drawing = Drawing::none;
            ids.clear();
            names.clear();
            outline.clear();
            outlineOf = -1;
            read = nullptr;
            waiting = false;
            // a source after the first combines with the slot before it, when its Combine says so (0.9.7, WP23)
            beforePrefix = beforeType = {};
            beforeSettings.clear();
            combinedLine.reset();
            liveValues.clear();
            liveFrom.clear();
            drawLive();
            if (v.kind == mainKnobs::Kind::source && ! v.empty && v.code.startsWith("G") && v.code.substring(1).getIntValue() > 1)
                beforePrefix = v.typeId.upToLastOccurrenceOf(".g", true, false) + juce::String(v.code.substring(1).getIntValue() - 1);
            // a source's own file (D207) is the processor's, by layer and slot: the read follows it (0.9.6)
            userLayer = v.section == 0 && v.code.startsWith("G") ? v.layer : -1;
            userSlot = v.code.startsWith("G") ? v.code.substring(1).getIntValue() : -1;
            colour = rack.skin().colours.source;
            // which settings the picture reads and how it draws them: the one plan the web trial's link draws by too
            const auto plan = cardScreen::planOf(v);
            const auto& p = rack.skin().colours;
            kind = plan.kind;
            type = plan.type;
            // a compressor's dot (0.10.2, WP32): its input from the record's compressorIn by layer and insert slot, or
            // masterCompressorIn by master slot
            compressor = ! v.empty && v.kind == mainKnobs::Kind::effect && v.typeName == "Compressor";
            meterLayer = v.owner == "M" ? 2 : v.owner == "B" ? 1 : 0;
            meterSlot = v.code.startsWith("I") || v.code.startsWith("F") ? v.code.substring(1).getIntValue() - 1 : -1;
            inputBar.reset();
            mark.setSize(3.0f, compressor ? 1.5f : 1.0f);
            if (v.kind == mainKnobs::Kind::filter)
                colour = p.filter;
            else if (v.kind == mainKnobs::Kind::effect)
                colour = p.effect;
            drawing = plan.drawing;
            ids = plan.ids;
            names = plan.names;
            if (drawing == Drawing::envelope)
                envelopeIndex = plan.envelopeIndex;
            if (drawing == Drawing::envelope || drawing == Drawing::voices || drawing == Drawing::layer)
                colour = p.screenInk;
            if (drawing == Drawing::modulator)
            {
                modSource = sources::find(v.modulator);
                modLayer = v.layer;
            }
            if (drawing == Drawing::layer)
            {
                layerShown = v.layer;
                layerPicture = plan.layerPicture;
            }
            values.clear();
            texts.clear();
            (void) refresh();
            rack.repaints().ask(*this);
        }

        /** Reads its settings; true and a repaint when one changed. */
        bool refresh()
        {
            std::vector<float> now;
            juce::StringArray textsNow;
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                auto* p = rack.parameter(ids[i]);
                now.push_back(p != nullptr ? p->getValue() : 0.0f);
                now.push_back(p != nullptr ? unitsOf(*p) : 0.0f);
                // the words of the few choices a picture reads (a Sample's or Grain's other texts can ask the library)
                textsNow.add(p != nullptr && i < static_cast<std::size_t>(names.size()) && cardScreen::readsWords(names[static_cast<int>(i)]) ? p->getCurrentValueAsText() : juce::String());
            }
            if (drawing == Drawing::delay) // a synced delay's taps follow the tempo the Play strip shows
                now.insert(now.end(), 2, rack.processor().tempoBpm());
            // the outline from this reading: values still holds the last one (empty just after setUp)
            const bool outlineMoved = drawing == Drawing::type && readOutline(now);
            const bool beforeMoved = readBefore();
            if (now == values && textsNow == texts && ! outlineMoved && ! beforeMoved)
                return false;
            values = std::move(now);
            texts = std::move(textsNow);
            const auto reading = readingOf(values);
            if (! beforePrefix.isEmpty())
                combine(reading);
            if (drawing == Drawing::type)
            {
                if (waiting) // a user's file or an instrument being read: nothing drawn until it is (0.9.6)
                {
                    picture = {};
                    picture.drawn = true;
                }
                else
                    picture = screens::pictureOf(kind, type, reading, outline, read != nullptr ? &read->frames : nullptr, read != nullptr ? read->grainSeconds : 0.0);
                if (combinedLine.has_value())
                {
                    picture.line = *combinedLine;
                    picture.still = false;
                }
            }
            // while a note sounds: the settings not modulated as now set, the picture in use again
            if (! liveValues.empty())
            {
                for (std::size_t i = 0; i < liveFrom.size() && 2 * i + 1 < liveValues.size() && 2 * i + 1 < values.size(); ++i)
                    if (! liveFrom[i])
                    {
                        liveValues[2 * i] = values[2 * i];
                        liveValues[2 * i + 1] = values[2 * i + 1];
                    }
                drawLive();
            }
            if (compressor) // its dot rides the curve as Amount and Mix move it
                placeDot();
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        /** The picture as it is now: a type's, or the line of one of the seven drawn screens (also for tests). */
        [[nodiscard]] screens::Picture shown() const
        {
            if (kind == 0 && ! liveValues.empty()) // a source while it sounds: the values in use (0.9.7, WP24 2A)
                return drawing == Drawing::type ? livePicture : lineFrom(liveValues, liveCombined);
            if (drawing == Drawing::type || drawing == Drawing::none || values.empty())
                return drawing == Drawing::type ? picture : screens::Picture {};
            return lineFrom(values, combinedLine);
        }

        /** A filter row's thin second curve, the response in use while a note sounds (0.9.7, WP24 1A); for tests and
            read_screen. */
        [[nodiscard]] std::optional<juce::Path> liveCurve() const { return liveLine; }
        /** Whether a source's picture is drawn from the values in use now (0.9.7, WP24 2A). */
        [[nodiscard]] bool drawsInUse() const { return kind == 0 && ! liveValues.empty(); }

        /** The live pass for the picture (0.9.7, WP24 1A and 2A): while the layer sounds, a source's picture from the
            values its module is given (Rack::liveValueOf: after the routings and Brightness), a filter row's thin second
            curve from them; at rest the settings alone. Worked out again only when a value in use moved. */
        void showValues(const sv3::LiveFrame& frame)
        {
            if (! inView(*this)) // under a closed lid: worked out when it shows again
                return;
            const bool follows = (kind == 0 && (drawing == Drawing::wave || drawing == Drawing::type))
                                 || (kind == 1 && (drawing == Drawing::filter || drawing == Drawing::type));
            std::vector<float> now;
            std::vector<bool> from(ids.size(), false);
            bool any = false;
            if (follows && ! waiting && values.size() >= 2 * ids.size())
                for (std::size_t i = 0; i < ids.size(); ++i)
                {
                    auto* p = rack.parameter(ids[i]);
                    const auto live = p != nullptr ? rack.liveValueOf(*p, frame) : std::nullopt;
                    from[i] = live.has_value();
                    any = any || from[i];
                    now.push_back(live.has_value() ? *live : values[2 * i]);
                    now.push_back(live.has_value() ? unitsAt(*p, *live) : values[2 * i + 1]);
                }
            if (! any)
                now.clear();
            liveFrom = std::move(from);
            if (now == liveValues)
                return;
            liveValues = std::move(now);
            drawLive();
            if (inView(*this))
                rack.repaints().ask(*this);
        }

    private:
        /** The line of one of the seven drawn screens from a reading's values (place, units pairs). */
        [[nodiscard]] screens::Picture lineFrom(const std::vector<float>& from, const std::optional<juce::Path>& joined) const
        {
            return cardScreen::lineOf(drawing, type, from, texts, joined);
        }

        /** A reading of a set of values (place, units pairs, in the order of names) and the choices' words. */
        [[nodiscard]] screens::Reading readingOf(const std::vector<float>& from) const
        {
            return cardScreen::readingOf(names, from, texts);
        }

        /** The live picture or thin curve from liveValues; none at rest. */
        void drawLive()
        {
            liveLine.reset();
            liveCombined.reset();
            livePicture = {};
            if (liveValues.empty())
                return;
            const auto reading = readingOf(liveValues);
            if (kind == 0)
            {
                if (! beforePrefix.isEmpty())
                    liveCombined = combinedOf(reading);
                if (drawing == Drawing::type)
                {
                    livePicture = screens::pictureOf(kind, type, reading, outline, read != nullptr ? &read->frames : nullptr, read != nullptr ? read->grainSeconds : 0.0);
                    if (liveCombined.has_value())
                    {
                        livePicture.line = *liveCombined;
                        livePicture.still = false;
                    }
                }
            }
            else if (drawing == Drawing::filter)
                liveLine = lineFrom(liveValues, std::nullopt).line;
            else if (const auto now = screens::pictureOf(kind, type, reading, outline); ! now.still)
                liveLine = now.line;
        }

    public:

        void paint(juce::Graphics& g) override
        {
            if (drawing == Drawing::none || values.empty())
                return;
            if (drawing == Drawing::layer)
            {
                paintLayer(g);
                return;
            }
            if (drawing == Drawing::modulator && modSource != nullptr)
            {
                sources::paintPicture(g, rack.skin(), *modSource, rack.processor().getValueTreeState(), modLayer, rack.processor().tempoBpm(),
                                      getLocalBounds().toFloat().reduced(12.0f));
                return;
            }
            const auto now = shown();
            const auto& line = now.line;
            const bool fill = now.fill;
            // the drawing's box, 96 by 70, stretched to the glass (.disp: preserveAspectRatio none), its line 2 wide in
            // that box and its fill at 18 % (.fillp)
            juce::Graphics::ScopedSaveState s(g);
            {
                // WP36: held inside the screen's rounded glass (its 1 px edge and 5 round corners)
                juce::Path glass;
                glass.addRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), kit::screenCorner - 1.0f);
                g.reduceClipRegion(glass);
                kit::noteDrawn("screen clip", getLocalBounds().toFloat().reduced(1.0f));
            }
            const auto box = juce::AffineTransform::scale(static_cast<float>(getWidth()) / screens::boxWidth, static_cast<float>(getHeight()) / screens::boxHeight);
            const float alpha = dim ? Knob::idleOpacity : 1.0f; // an off slot's picture pale (WP15 E11)
            // Amp EG's and EG's Loop and One Shot (WP34), as the modulator panel's picture draws them (Sources.cpp
            // drawShape): the line leaves the sustain's fifth to them, the fill keeps the whole envelope
            screens::EnvelopeMarks marks;
            juce::Path under(line);
            if (drawing == Drawing::envelope)
                if (const auto e = envelopeNow(); e.loop || e.oneShot)
                {
                    marks = screens::envelopeMarks(e, envelopeX0, envelopeX1, envelopeTop, envelopeFoot);
                    auto plain = e;
                    plain.loop = plain.oneShot = false;
                    under = screens::envelope(plain, envelopeX0, envelopeX1, envelopeTop, envelopeFoot);
                }
            if (fill)
            {
                g.setColour(colour.withAlpha(0.18f * alpha));
                g.fillPath(screens::filled(under), box);
            }
            if (compressor) // WP32: a faint 1:1 diagonal under the curve, the curve 1.6 wide
            {
                juce::Path unity;
                unity.startNewSubPath(screens::compressorX(-48.0), screens::compressorY(-48.0));
                unity.lineTo(screens::compressorX(0.0), screens::compressorY(0.0));
                g.setColour(colour.withMultipliedAlpha(0.35f * alpha));
                g.strokePath(unity, juce::PathStrokeType(0.8f), box);
            }
            g.setColour(colour.withMultipliedAlpha(alpha));
            g.strokePath(line, juce::PathStrokeType(compressor ? 1.6f : 2.0f), box);
            if (! marks.thin.isEmpty()) // Loop: attack, hold and decay again in the sustain's fifth, 1 px
            {
                juce::Path thin(marks.thin);
                thin.applyTransform(box);
                g.strokePath(thin, juce::PathStrokeType(1.0f));
                coolsynth::kit::noteDrawn("envelope mark", thin.getBounds(), "Loop");
            }
            if (! marks.dashed.isEmpty()) // One Shot: the sustain skipped, dashed 3 and 3
            {
                juce::Path dashedLine(marks.dashed), dashes;
                dashedLine.applyTransform(box);
                const float pattern[] { 3.0f, 3.0f };
                juce::PathStrokeType(2.0f).createDashedStroke(dashes, dashedLine, pattern, 2);
                g.fillPath(dashes);
                coolsynth::kit::noteDrawn("envelope mark", dashedLine.getBounds(), "One Shot");
            }
            // the response in use while a note sounds (0.9.7, WP24 1A): 1 px in the same colour at 75 %, the set one stays
            if (liveLine.has_value())
            {
                g.setColour(colour.withMultipliedAlpha(0.75f * alpha));
                g.strokePath(*liveLine, juce::PathStrokeType(1.0f), box);
            }
        }

        /** The live pass (WP10): the Amp card's mark, where envelope 1 is now (its stage, level and progress), by the
            rule its chip and its modulator row's picture have (screens::envelopeMark); none while idle and on every other
            screen. Moves only the mark. */
        void showLive(const sv3::LiveLayer& live)
        {
            if (compressor) // its mark is the compressor's dot (showMeters)
                return;
            if (drawing != Drawing::envelope || values.empty())
            {
                (void) mark.show(std::nullopt);
                return;
            }
            const auto e = static_cast<std::size_t>(envelopeIndex);
            auto at = screens::envelopeMark(envelopeNow(), live.envelopeStage[e], live.envelopeLevel[e], live.envelopeProgress[e],
                                            envelopeX0, envelopeX1, envelopeTop, envelopeFoot, live.envelopePeak[e]);
            if (at.has_value()) // the drawing's box, stretched to the glass, as the line
                at = at->transformedBy(juce::AffineTransform::scale(static_cast<float>(getWidth()) / screens::boxWidth,
                                                                    static_cast<float>(getHeight()) / screens::boxHeight));
            (void) mark.show(at);
        }

        /** Where the mark is now, in the screen's pixels; for tests. */
        [[nodiscard]] std::optional<juce::Point<float>> markNow() const { return mark.isVisible() ? mark.at : std::nullopt; }

        /** The compressor's dot (0.10.2, WP32 bundle 5): the input peak its detector had since the last record (its
            insert slot's compressorIn, or a master slot's masterCompressorIn), falling as the chips' bars fall
            (LevelBar), at (input, the curve's output there) on the curve; none under -48 dB, so none at rest. Moves only
            the dot, when it moved half a pixel. */
        void showMeters(const sv3::LiveMeters& meters, double now)
        {
            if (! compressor || meterSlot < 0 || meterSlot >= 6)
                return;
            const auto slot = static_cast<std::size_t>(meterSlot);
            const float peak = meterLayer == 2 ? meters.masterCompressorIn[slot] : meters.compressorIn[static_cast<std::size_t>(meterLayer)][slot];
            inputBar.show(peak, levels::busFullScale, false, now);
            placeDot();
        }

        /** Whether this screen is a compressor's, with its dot. */
        [[nodiscard]] bool isCompressor() const noexcept { return compressor; }

        /** The compressor's input as its dot shows it (dB, falling), and the curve's reduction there (dB, Mix between);
            none while there is no dot. */
        struct Input
        {
            float inDb = 0.0f, reductionDb = 0.0f;
        };
        [[nodiscard]] std::optional<Input> compressorInput() const
        {
            if (! compressor || ! mark.isVisible() || inputBar.levelDb() <= levels::barLowDb)
                return std::nullopt;
            const double in = inputBar.levelDb();
            const double atIn = std::min(in, 0.0);
            return Input { static_cast<float>(in), static_cast<float>(atIn - screens::compressorOutDb(atIn, amountNow(), mixNow())) };
        }

        /** The hint line pointing at the compressor (WP32): "Compressor: input peak -4 dB, turned down 3.7 dB (Amount 40 %:
            threshold -9.6 dB, ratio 3:1)."; empty while there is no dot. */
        [[nodiscard]] juce::String compressorWords() const
        {
            const auto input = compressorInput();
            if (! input.has_value())
                return {};
            const float amount = juce::jlimit(0.0f, 1.0f, amountNow());
            using C = coolsynth::synth::Compressor;
            const float threshold = amount * C::minThresholdDb + 0.0f, ratio = 1.0f + amount * (C::maxRatio - 1.0f);
            const int wholeIn = juce::roundToInt(input->inDb);
            const auto ratioText = std::abs(ratio - std::round(ratio)) < 0.05f ? juce::String(juce::roundToInt(ratio)) : juce::String(ratio, 1);
            return "Compressor: input peak " + juce::String(wholeIn > 0 ? "+" : "") + juce::String(wholeIn) + " dB, turned down "
                   + juce::String(std::max(0.0f, input->reductionDb), 1) + " dB (Amount " + juce::String(juce::roundToInt(amount * 100.0f)) + " %: threshold "
                   + juce::String(threshold == 0.0f ? 0.0f : threshold, 1) + " dB, ratio " + ratioText + ":1).";
        }

        /** read_screen's words for the screen of a compressor (WP32): the input peak and the reduction, or no dot. */
        [[nodiscard]] juce::String compressorSays() const
        {
            if (! compressor)
                return {};
            const auto input = compressorInput();
            if (! input.has_value())
                return "; its screen: the curve, no input (no dot)";
            const double atIn = std::min(static_cast<double>(input->inDb), 0.0);
            return "; its screen: input peak " + juce::String(input->inDb, 1) + " dB, turned down " + juce::String(std::max(0.0f, input->reductionDb), 1)
                   + " dB (the dot on the curve at " + juce::String(atIn, 1) + " dB in, " + juce::String(screens::compressorOutDb(atIn, amountNow(), mixNow()), 1) + " dB out)";
        }

        /** Its slot switched off (WP15 E11): the picture drawn pale, as an idle knob (Knob::idleOpacity). */
        void setDim(bool now)
        {
            if (now == dim)
                return;
            dim = now;
            rack.repaints().ask(*this);
        }
        [[nodiscard]] bool dimmed() const noexcept { return dim; }

    private:
        static constexpr float envelopeX0 = cardScreen::envelopeX0, envelopeX1 = cardScreen::envelopeX1, envelopeTop = cardScreen::envelopeTop,
                               envelopeFoot = cardScreen::envelopeFoot;

        /** The compressor's Amount and Mix as last read, in their units (0 to 1). */
        [[nodiscard]] float amountNow() const { return valueOf(values, "Amount", 1); }
        [[nodiscard]] float mixNow() const { return valueOf(values, "Mix", 1); }

        /** The compressor's dot where its input now lies on its curve, in the screen's pixels; none under -48 dB. */
        void placeDot()
        {
            const float in = inputBar.levelDb();
            if (values.empty() || in <= levels::barLowDb)
            {
                (void) mark.show(std::nullopt);
                return;
            }
            const double atIn = std::min(static_cast<double>(in), 0.0); // over 0 dBFS: at the curve's right end
            const juce::Point<float> at { screens::compressorX(atIn), screens::compressorY(screens::compressorOutDb(atIn, amountNow(), mixNow())) };
            (void) mark.show(at.transformedBy(juce::AffineTransform::scale(static_cast<float>(getWidth()) / screens::boxWidth,
                                                                          static_cast<float>(getHeight()) / screens::boxHeight)));
        }

        bool compressor = false;
        int meterLayer = 0, meterSlot = -1; // 0 A, 1 B, 2 the master; the slot from 0
        LevelBar inputBar;                  // the compressor's input, falling as a chip's bar

        /** Envelope 1's settings as last read, in the picture's units (seconds, 0 to 1, the curves). */
        [[nodiscard]] screens::Envelope envelopeNow() const { return cardScreen::envelopeOf(values); }

        /** 0.34.0 (D665): a Layer card's picture: 0 Output, 1 Range, 2 Voices, 3 Layers; the layer it shows. */
        int layerPicture = 0, layerShown = 0;
        /** Layer A's keys on the Layers picture (the drawing's #7fd4ff); B's in the layer hue (the sources' colour). */
        static constexpr juce::uint32 layerAHue = 0xff7fd4ff;

        [[nodiscard]] float unitAt(std::size_t i) const { return 2 * i + 1 < values.size() ? values[2 * i + 1] : 0.0f; }
        [[nodiscard]] float placeAt(std::size_t i) const { return 2 * i < values.size() ? values[2 * i] : 0.0f; }
        [[nodiscard]] juce::Colour layerHue(int layer) const { return layer == 0 ? juce::Colour(layerAHue) : rack.skin().colours.source; }

        /** The keyboard of the drawing's pictures: C-1 to G9, its 75 white keys, a ground at 16 %, each lit span over it, the
            octaves ticked on its lower half; the x of a note's white key (its left edge) back. */
        static float whiteIndex(int note)
        {
            static constexpr bool black[12] { false, true, false, true, false, false, true, false, true, false, true, false };
            int whites = 0;
            for (int n = 0; n < juce::jlimit(0, 128, note); ++n)
                whites += black[n % 12] ? 0 : 1;
            return static_cast<float>(whites);
        }
        void keyboardPicture(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<std::tuple<int, int, juce::Colour, float>>& lit, juce::Colour ink, float alpha) const
        {
            const float kw = area.getWidth() / 75.0f;
            const auto xOf = [&area, kw](int note) { return area.getX() + whiteIndex(note) * kw; };
            g.setColour(ink.withAlpha(0.16f * alpha));
            g.fillRoundedRectangle(area, 1.5f);
            for (const auto& [from, to, hue, opacity] : lit)
            {
                const float x0 = xOf(juce::jmin(from, to)), x1 = xOf(juce::jmax(from, to)) + kw;
                g.setColour(hue.withAlpha(opacity * alpha));
                g.fillRoundedRectangle({ x0, area.getY(), juce::jmax(1.0f, x1 - x0), area.getHeight() }, 1.5f);
            }
            g.setColour(ink.withAlpha(0.5f * alpha));
            for (int octave = 1; octave <= 10; ++octave)
            {
                const float x = xOf(octave * 12);
                g.drawLine(x, area.getY() + area.getHeight() * 0.55f, x, area.getBottom(), 0.8f);
            }
        }
        /** The drawing's velocity bar: a 3 px ground at 22 %, the span 4 high in its hue. */
        static void velocityBar(juce::Graphics& g, float x0, float y, float w, int from, int to, juce::Colour hue, juce::Colour ink, float alpha)
        {
            g.setColour(ink.withAlpha(0.22f * alpha));
            g.fillRoundedRectangle({ x0, y - 1.5f, w, 3.0f }, 1.5f);
            const float a = w * static_cast<float>(juce::jlimit(1, 127, juce::jmin(from, to)) - 1) / 126.0f;
            const float b = w * static_cast<float>(juce::jlimit(1, 127, juce::jmax(from, to)) - 1) / 126.0f;
            g.setColour(hue.withAlpha(alpha));
            g.fillRoundedRectangle({ x0 + a, y - 2.0f, juce::jmax(2.0f, b - a), 4.0f }, 2.0f);
        }

        void paintLayer(juce::Graphics& g) const
        {
            juce::Graphics::ScopedSaveState s(g);
            {
                juce::Path glass; // held inside the screen's rounded glass, as every picture (WP36)
                glass.addRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), kit::screenCorner - 1.0f);
                g.reduceClipRegion(glass);
            }
            const float w = static_cast<float>(getWidth()), h = static_cast<float>(getHeight());
            const float m = 5.0f, alpha = dim ? Knob::idleOpacity : 1.0f;
            const auto ink = colour, hue = layerHue(layerShown);
            const auto note = [this](std::size_t i) { return juce::roundToInt(unitAt(i)); };
            switch (layerPicture)
            {
                case 0:
                {
                    // Output: the level on a bar at the left, the pan as a dot on a line with its centre tick
                    const float barH = h - 2.0f * m, level = juce::jlimit(0.0f, 1.0f, placeAt(0));
                    g.setColour(ink.withAlpha(0.2f * alpha));
                    g.fillRoundedRectangle({ m + 2.0f, m, 5.0f, barH }, 1.5f);
                    g.setColour(hue.withAlpha(alpha));
                    g.fillRoundedRectangle({ m + 2.0f, m + barH * (1.0f - level), 5.0f, barH * level }, 1.5f);
                    const float x0 = m + 14.0f, x1 = w - m, y = h * 0.5f, mid = (x0 + x1) * 0.5f;
                    g.setColour(ink.withAlpha(0.4f * alpha));
                    g.drawLine(x0, y, x1, y, 1.5f);
                    g.setColour(ink.withAlpha(0.6f * alpha));
                    g.drawLine(mid, y - 6.0f, mid, y + 6.0f, 1.0f);
                    const float dotX = x0 + (x1 - x0) * juce::jlimit(0.0f, 1.0f, placeAt(1));
                    g.setColour(hue.withAlpha(alpha));
                    g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre({ dotX, y }));
                    break;
                }
                case 1:
                {
                    // Range: the layer's keys lit (46 % of the height), its velocities on the bar at the foot
                    keyboardPicture(g, { m, m, w - 2.0f * m, h * 0.46f }, { { note(0), note(1), hue, 0.9f } }, ink, alpha);
                    velocityBar(g, m, h - m - 6.0f, w - 2.0f * m, note(2), note(3), hue, ink, alpha);
                    break;
                }
                case 2:
                {
                    // Voices: four staggered lines, the first in the hue; as many lit as voices play (Unison: its count)
                    const bool unison = note(1) == 3;
                    const int playing = juce::jlimit(1, 4, unison ? note(2) : note(0));
                    for (int i = 0; i < 4; ++i)
                    {
                        const float y = m + 4.0f + static_cast<float>(i) * (h - 2.0f * m - 8.0f) / 3.0f;
                        g.setColour(i == 0 ? hue.withAlpha(alpha) : ink.withAlpha((i < playing ? 0.5f : 0.18f) * alpha));
                        juce::Path line;
                        line.startNewSubPath(m + 2.0f + 3.0f * static_cast<float>(i), y);
                        line.lineTo(w - m - 8.0f + 3.0f * static_cast<float>(i), y);
                        g.strokePath(line, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    }
                    break;
                }
                default:
                {
                    // Layers: both layers' keys, A blue, B in the hue, the split line through; by velocity the bar split
                    const int mode = note(4);
                    const juce::Rectangle<float> keys { m, m + 4.0f, w - 2.0f * m, h * 0.5f };
                    const auto bHue = layerHue(1), aHue = layerHue(0);
                    keyboardPicture(g, keys, { { note(0), note(1), aHue, 0.75f }, { note(2), note(3), bHue, 0.9f } }, ink, alpha);
                    const float kw = keys.getWidth() / 75.0f;
                    float splitX = -1.0f;
                    if (mode == 1)
                        splitX = keys.getX() + whiteIndex(juce::jmax(note(0), note(2))) * kw;
                    else if (mode == 2)
                    {
                        const float barY = keys.getBottom() + 6.0f;
                        velocityBar(g, m, barY, w - 2.0f * m, 1, note(5) - 1, aHue, ink, alpha);
                        velocityBar(g, m + (w - 2.0f * m) * static_cast<float>(note(5) - 1) / 126.0f, barY,
                                    (w - 2.0f * m) * (1.0f - static_cast<float>(note(5) - 1) / 126.0f), 1, 127, bHue, ink, alpha);
                        splitX = m + (w - 2.0f * m) * static_cast<float>(note(5) - 1) / 126.0f;
                    }
                    if (splitX >= 0.0f)
                    {
                        g.setColour(ink.withAlpha(alpha));
                        g.drawLine(splitX, 3.0f, splitX, h - 3.0f, 1.2f);
                    }
                    g.setColour(ink.withAlpha(alpha));
                    g.setFont(kit::cssFont(kit::Face::labelBold, 8.0f, 0.0f));
                    g.drawText("A", juce::Rectangle<float>(m + 2.0f, h - 16.0f, 12.0f, 12.0f), juce::Justification::centredLeft, false);
                    g.drawText("B", juce::Rectangle<float>(w - m - 14.0f, h - 16.0f, 12.0f, 12.0f), juce::Justification::centredRight, false);
                    break;
                }
            }
        }

    public:
        /** read_screen's words for a Layer card's picture (0.34.0, D665): what it draws, with the values it draws. */
        [[nodiscard]] juce::String layerSays() const
        {
            if (drawing != Drawing::layer || values.empty())
                return "no picture";
            const auto text = [this](std::size_t i)
            {
                auto* p = i < ids.size() ? rack.parameter(ids[i]) : nullptr;
                return p != nullptr ? p->getCurrentValueAsText() : juce::String();
            };
            switch (layerPicture)
            {
                case 0: return "the level on a bar (" + text(0) + ") and the pan as a dot on a line (" + text(1) + ")";
                case 1: return "a keyboard with the layer's keys lit, " + text(0) + " to " + text(1) + ", and its velocities on a bar, " + text(2) + " to " + text(3);
                case 2: return "four staggered lines, the voices (" + text(1) + ", " + text(0) + " voices" + (juce::roundToInt(unitAt(1)) == 3 ? ", unison " + text(2) : juce::String()) + ")";
                default: break;
            }
            const int mode = juce::roundToInt(unitAt(4));
            return "a keyboard with layer A's keys (" + text(0) + " to " + text(1) + ") in blue and B's (" + text(2) + " to " + text(3) + ") in the layer hue, "
                   + (mode == 1 ? "the split line at " + text(2) : mode == 2 ? "the velocity bar split at " + text(5) : juce::String("no split (Layer)")) + ", letters A and B";
        }

        /** read_screen's words for Amp EG's and EG's screen (WP34): Loop drawn as a 1 px line, One Shot dashed; empty when
            neither is on or for any other screen. */
        [[nodiscard]] juce::String envelopeSays() const
        {
            if (drawing != Drawing::envelope || values.empty())
                return {};
            const auto e = envelopeNow();
            juce::StringArray marks;
            if (e.loop)
                marks.add("loop (a 1 px line)");
            if (e.oneShot)
                marks.add("one shot (the sustain dashed)");
            return marks.isEmpty() ? juce::String() : "; its screen: " + marks.joinIntoString(", ");
        }

    private:

        /** Sample and Grain: the outline of the recording the slot plays (D381); Wavetable: the user's own table's frames.
            The factory's samples (SampleBank) are made when the engine is prepared; until then the page's picture. A
            file of the user's or an instrument of the library is read on the screens' worker (0.9.6: off the threads
            that play), nothing drawn until it is. Worked out off the paint, once per recording, and kept. True when the
            picture's source changed. */
        bool readOutline(const std::vector<float>& reading)
        {
            const bool table = type == "Wavetable";
            if (type != "Sample" && type != "Grain" && ! table)
                return false;
            const int which = names.contains("Sample") ? juce::roundToInt(valueOf(reading, "Sample", 1)) : -1;
            const auto file = userLayer >= 0 ? rack.processor().getUserFile(userLayer, userSlot) : juce::String();
            std::shared_ptr<const screens::Read> now;
            bool fromWorker = false;
            if (file.isNotEmpty())
            {
                now = screens::userFileRead(file);
                fromWorker = true;
            }
            else if (! table && which >= sv3::SampleBank::sampleCount)
            {
                const int style = names.contains("Style") ? juce::roundToInt(valueOf(reading, "Style", 1)) : 0;
                now = screens::instrumentRead(which - sv3::SampleBank::sampleCount, style);
                fromWorker = true;
            }
            if (fromWorker)
            {
                const bool moved = outlineOf != workersRead || now != read || waiting != (now == nullptr);
                outlineOf = workersRead;
                read = now;
                waiting = now == nullptr;
                outline = read != nullptr ? read->outline : screens::Outline();
                return moved;
            }
            const bool left = outlineOf == workersRead; // a read no longer the slot's
            read = nullptr;
            waiting = false;
            if (left)
            {
                outlineOf = -1;
                outline.clear();
            }
            if (table)
                return left;
            const bool ready = which >= 0 && which < sv3::SampleBank::sampleCount && rack.processor().getSampleRate() > 0.0;
            const int index = ready ? which : -1;
            if (index == outlineOf)
                return left;
            outlineOf = index;
            outline = ready ? screens::factoryOutline(which) : screens::Outline();
            return true;
        }

        /** A setting's place (0) or units (1) in a reading by its name; 0 when the name or the reading has none. */
        [[nodiscard]] float valueOf(const std::vector<float>& reading, const juce::String& name, int which) const
        {
            const int i = names.indexOf(name);
            if (i < 0)
                return 0.0f;
            const auto at = 2 * static_cast<std::size_t>(i) + static_cast<std::size_t>(which);
            return at < reading.size() ? reading[at] : 0.0f;
        }

        static constexpr int workersRead = -2; // outlineOf: the outline is the screens' worker's
        Rack& rack;
        Mark mark;
        Drawing drawing = Drawing::none;
        int envelopeIndex = 0; // the envelope drawn, 0 Env 1 (Amp EG), 1 Env 2 (EG)
        int kind = 0, outlineOf = -1;
        int userLayer = -1, userSlot = -1;      // a source card's layer and slot for its own file
        std::shared_ptr<void> keepReads = screens::keepReads(); // the screens' worker lives while a card does
        std::shared_ptr<const screens::Read> read; // the worker's read, while the slot plays one
        bool waiting = false;                      // asked, not read yet
        juce::String type;
        std::vector<juce::String> ids;
        juce::StringArray names;
        std::vector<float> values;
        juce::StringArray texts;
        screens::Outline outline;
        screens::Picture picture;
        juce::Colour colour;
        bool dim = false;
        // Combine (0.9.7, WP23): the slot before's parameters ("pA.g1"), its type and settings as last read, and the
        // combined cycle while this one combines with it
        juce::String beforePrefix, beforeType;
        std::vector<std::pair<juce::String, float>> beforeSettings;
        std::optional<juce::Path> combinedLine;
        // While a note sounds (0.9.7, WP24 1A and 2A): the values in use as place, units pairs (empty at rest), which
        // came from the live record, and what they draw: a source's picture, a filter row's thin curve
        std::vector<float> liveValues;
        std::vector<bool> liveFrom;
        screens::Picture livePicture;
        std::optional<juce::Path> liveLine, liveCombined;

        /** Reads the slot before; true when its type or a setting moved. */
        bool readBefore()
        {
            if (beforePrefix.isEmpty())
                return false;
            juce::String typeNow;
            if (auto* t = rack.parameter(beforePrefix + ".type"))
                typeNow = t->getCurrentValueAsText();
            std::vector<std::pair<juce::String, float>> now;
            for (int i = 1; i <= sv3::maxSlotParameters; ++i)
                if (auto* p = rack.parameter(beforePrefix + ".p" + juce::String(i)))
                    if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(p))
                        if (i <= generic->currentDescriptor().usedParams)
                            now.emplace_back(juce::String(juce::CharPointer_UTF8(generic->currentDescriptor().params[static_cast<std::size_t>(i - 1)].name)), unitsOf(*p));
            for (const auto& [name, suffix] : { std::pair<const char*, const char*> { "Octave", "oct" }, { "Semitone", "semi" }, { "Fine", "fine" } })
                if (auto* p = rack.parameter(beforePrefix + "." + suffix))
                    now.emplace_back(name, p->convertFrom0to1(p->getValue()));
            if (typeNow == beforeType && now == beforeSettings)
                return false;
            beforeType = typeNow;
            beforeSettings = std::move(now);
            return true;
        }

        /** The combined cycle from this slot's reading and the slot before's (none while it does not combine). */
        void combine(const screens::Reading& self) { combinedLine = combinedOf(self); }

        [[nodiscard]] std::optional<juce::Path> combinedOf(const screens::Reading& self) const
        {
            if (beforePrefix.isEmpty() || (read != nullptr && ! read->frames.empty())) // a user's own table: not played here
                return std::nullopt;
            screens::Reading before;
            before.units = [this](const juce::String& name)
            {
                for (const auto& [n, v] : beforeSettings)
                    if (n == name)
                        return v;
                return 0.0f;
            };
            before.place = before.units;
            return screens::combined(type, self, beforeType, before);
        }
    };

    /** A file or sample a slot reads in, in its knob's place (Setting::chooser). No drawing has one; settled as built
        (WP21), the plainest that works: its name under it as a knob's, its choice's name where the knob would be, and
        a click opens the list of its choices (the instruments, or the samples), one undo step. The user's own files
        (D207) are not in the list. Its name in the kept image is the section's. */
    class RackChooser final : public juce::Component, public Choosable
    {
    public:
        explicit RackChooser(Rack& r) : rack(r)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        Place place;

        void bind(const Place& p)
        {
            place = p;
            setTitle(p.setting.name);
            shown = "\x01";
            (void) refresh();
        }

        bool refresh()
        {
            auto* p = rack.parameter(place.setting.id);
            auto now = p != nullptr ? p->getCurrentValueAsText() : juce::String();
            missingPath.clear();
            // a Sample or Grain card's Sample playing the player's file: the file's name, not the setting's (TODO 51)
            if (place.setting.name == "Sample" && place.setting.id.startsWith("p") && place.setting.id.substring(2, 4) == ".g")
            {
                const coolsynth::samples::SlotRef slot { place.setting.id[1] == 'B' ? 1 : 0, place.setting.id.substring(4, 5).getIntValue() };
                if (rack.processor().getUserFile(slot.layer, slot.slot).isNotEmpty())
                {
                    if (const auto file = coolsynth::samples::playing(rack.processor(), slot); file.has_value() && file->isUserFile())
                        now = file->title();
                    // K15 (0.9.6): a file not there reads "Missing" in the red, its path on the hint line (Live's Offline mark)
                    missingPath = rack.processor().missingUserFile(slot.layer, slot.slot);
                    if (missingPath.isNotEmpty())
                        now = "Missing";
                }
            }
            // the file's gain (WP15 bundle 7) comes after its name, when it is measured: the words read again apart
            // a file not there: its path first, then the card's words as ever (its gain kept, 0.9.6)
            if (const auto help = (missingPath.isNotEmpty() ? missingPath + " (file missing)" + dot : juce::String()) + rack.describe(place) + dot + "click: choose";
                help != getHelpText())
                setHelpText(help);
            if (now == shown)
                return false;
            shown = now;
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        [[nodiscard]] const juce::String& valueText() const noexcept { return shown; }
        [[nodiscard]] juce::StringArray choices() const override { return rack.chooserChoices(place); }
        bool choose(const juce::String& choice, juce::String& said) override { return rack.chooseSetting(place, choice, said); }
        /** What read_screen says of it. */
        [[nodiscard]] juce::String says() const
        {
            const bool browser = coolsynth::samples::slotOfSampleSetting(rack.processor(), place.setting.id).has_value();
            const auto gain = rack.gainWords(place);
            return "a file's list, " + place.setting.name + " = " + shown + (missingPath.isNotEmpty() ? ", " + missingPath + " (file missing)" : juce::String())
                   + (gain.isNotEmpty() ? ", " + gain : juce::String()) + " (a choice by name"
                   + (browser ? juce::String("; a click opens the browser on Samples for the card)") : juce::String(")"));
        }

        bool clickWithoutChoice() override
        {
            // a Sample or Grain card's sample opens the browser (D442); any other list is listed by name
            if (! coolsynth::samples::slotOfSampleSetting(rack.processor(), place.setting.id).has_value())
                return false;
            rack.showChooser(place, *this);
            return true;
        }

        void paint(juce::Graphics& g) override
        {
            // the choice's name in the knob's round place, two lines at most; "Missing" in No audio's red (K15)
            const auto& c = rack.skin().colours;
            g.setColour(missingPath.isNotEmpty() ? c.alarm : c.numberOnKnob); // on the card's plate in both looks (no knob under it)
            g.setFont(Knob::numberFont());
            g.drawFittedText(shown, juce::Rectangle<int>(0, 8, getWidth(), 28), juce::Justification::centred, 2, 0.8f);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                rack.showChooser(place, *this);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press,
                                                                                                       [this] { rack.showChooser(place, *this); }));
        }

        /** K15: the path of the slot's file when it is not there, else empty. */
        [[nodiscard]] const juce::String& missing() const noexcept { return missingPath; }

    private:
        Rack& rack;
        juce::String shown, missingPath;
    };

    // ---- A card ----------------------------------------------------------------------------------------------------

    namespace
    {
        const juce::String crossGlyph(juce::CharPointer_UTF8("\xc3\x97"));

        /** The Amp EG and EG cards (WP34, q6 A): no slot, no switch, no x, no slot menu. */
        bool envelopeCard(const CardView& v) { return v.kind == mainKnobs::Kind::amp || v.kind == mainKnobs::Kind::eg; }
        bool fixedCard(const CardView& v) { return envelopeCard(v) || v.kind == mainKnobs::Kind::notes; }
        /** 0.34.0 (D665): a Layer lane card: no slot, no switch, no x, no slot menu, never folded, as Amp Env; but sized
            in its lane as a slot's card (its "›" widens it, then opens its big screen). */
        bool layerCard(const CardView& v) { return v.kind == mainKnobs::Kind::layer; }
        /** 0.35.0 (D667): a Sample source card: a click on its picture opens its own big screen (SampleScreen.h). */
        bool sampleCard(const CardView& v) { return ! v.empty && v.kind == mainKnobs::Kind::source && v.typeName == "Sample"; }
        /** 0.35.0 (the drawing edit-eq-step-2026-12-23): an EQ card, a layer's or the master's, its bands on its picture. */
        bool eqCard(const CardView& v) { return ! v.empty && v.kind == mainKnobs::Kind::effect && v.typeName == "EQ"; }
        /** A card with no slot of its own: Amp Env, Filter Env, Notes, the Layer lane's. */
        bool slotless(const CardView& v) { return fixedCard(v) || layerCard(v); }

        /** A card's arcs (0.13.2, D566, the designer's look files): a switched-off card's in his offArc, Amp EG's and EG's
            in his envelope arc, any other in its section's colour. */
        juce::Colour arcColourOf(const Rack& rack, const CardView& v, bool off)
        {
            const auto& p = rack.skin().colours;
            return off ? p.offArc : envelopeCard(v) ? p.envelopeArc : rack.sectionColour(v.kind);
        }

        /** A card's head as WP29 draws it (coolsynth-redesign-r1.html's drawCard), in the plate's own coordinates (the
            side column after it): the power dot at 9 (none on Amp EG and EG: no switch), the name 6 after it (at 9 with
            no dot) cut to its room, x 9 in from the plate's right. WP39: compact's small arrow before the name goes, the
            name takes its place; the x (Q2 A, drawn only while the pointer is on the card or it has the focus) on a card
            of one or two knobs too where its name leaves room; none on Amp EG, EG or Notes. 0.25.0 (D604): Amp EG's and
            EG's "Env 1" and "Env 2" after the name went, as the designer's heads have none. */
        struct Head
        {
            juce::String name, detail;                // detail: words dim after the name, given by the caller; none since 0.25.0
            float nameWidth = 0.0f;
            std::optional<juce::Point<float>> power;   // the power dot's middle
            std::optional<juce::Rectangle<float>> cross;
            bool hidden = false;                       // settings hidden: the side column's "›" opens them
            float nameX = 8.0f;                        // WP39: 6 after the dot where the card has one
        };

        constexpr float headHeight = 26.0f;
        // WP36 (the layout draft's head: the dot first, gap 6): the on/off dot 12 across from the screen's left edge (9),
        // its middle on the head's; WP39: the name 6 after it at 27 (compact's arrow there went)
        constexpr float dotHeadX = 8.0f, dotHeadSize = 12.0f, dotHeadGap = 6.0f;

        /** `w`: the plate's width; `knobs` the knobs it shows; `detail` the opened card's words after the name. */
        Head headOf(const CardView& v, float w, int knobs, const juce::String& detail = {})
        {
            Head h;
            const bool fixed = slotless(v);
            h.hidden = Rack::placesOf(v) - knobs > 0;
            h.name = v.label.isNotEmpty() ? v.label : v.typeName;
            h.detail = detail; // 0.25.0 (D604): no "Env 1" or "Env 2" after Amp EG's and EG's names
            if (! fixed)
            {
                h.power = juce::Point<float>(dotHeadX + dotHeadSize * 0.5f, headerMiddle);
                h.nameX = dotHeadX + dotHeadSize + dotHeadGap;
            }
            float rx = w - 9.0f;
            // the x: on a card of three knobs or more always; of one or two where the whole name still fits before it
            const bool small = knobs <= 2;
            if (! fixed && (! small || widthOf(typeFont(), h.name) <= rx - 18.0f - h.nameX - 4.0f))
            {
                h.cross = juce::Rectangle<float>(rx - 11.0f, 6.0f, 11.0f, 14.0f);
                rx -= 18.0f;
            }
            const float detailWidth = h.detail.isNotEmpty() ? widthOf(moreFont(), h.detail) + 6.0f : 0.0f;
            const float room = rx - h.nameX - (fixed ? detailWidth : 4.0f);
            h.nameWidth = juce::jmax(0.0f, juce::jmin(widthOf(typeFont(), h.name), room));
            return h;
        }

        /** The x's glyph as the type font letters it, its baseline at 0, and its advance. */
        const std::pair<juce::Path, float>& crossShape()
        {
            static const auto shape = []
            {
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText(typeFont(), crossGlyph, 0.0f, 0.0f);
                juce::Path ink;
                glyphs.createPath(ink);
                return std::pair<juce::Path, float> { ink, kit::shapedWidth(typeFont(), crossGlyph) };
            }();
            return shape;
        }

        /** The x's ink in the plate (`plateW` wide, its top left at 0, 0): 0.29.0 (the designer's note of 20 December,
            item 4) half as far from the plate's right and top edges as WP39 lettered it (centred in its 11 at 9 from the
            right, the font's box on the head's middle). */
        juce::Rectangle<float> crossInk(float plateW)
        {
            const auto& [ink, advance] = crossShape();
            const auto font = typeFont();
            const float left = plateW - 20.0f + (11.0f - advance) * 0.5f;
            const float baseline = headerMiddle - font.getHeight() * 0.5f + font.getAscent();
            const auto before = ink.getBounds().translated(left, baseline);
            const float right = plateW - (plateW - before.getRight()) * 0.5f, top = before.getY() * 0.5f;
            return before.withPosition(right - before.getWidth(), top);
        }

        /** The x drawn with its ink at `inkArea`. */
        void paintCross(juce::Graphics& g, juce::Colour colour, juce::Rectangle<float> inkArea)
        {
            const auto& ink = crossShape().first;
            const auto from = ink.getBounds();
            g.setColour(colour);
            g.fillPath(ink, juce::AffineTransform::translation(inkArea.getX() - from.getX(), inkArea.getY() - from.getY()));
            kit::noteDrawn("cross", inkArea);
        }

        /** The side column's modulation dot (WP34): 5 across, its middle on the column's middle at 101. `tab`: the column. */
        juce::Rectangle<float> tabDotArea(juce::Rectangle<float> tab)
        {
            return juce::Rectangle<float>(5.0f, 5.0f).withCentre({ tab.getCentreX(), tab.getY() + tabDotY });
        }

        /** 0.25.0 (D604): the side column's click spot, the whole column (the designer's 20 wide strip with its line). */
        juce::Rectangle<float> stripSpotArea(juce::Rectangle<float> tab) { return tab; }

        /** The side column's arrow: 3.4 by 7.4, 1.6 wide in the ink, "›" (`right`) or "‹", its middle at `c`. */
        void paintArrow(juce::Graphics& g, const kit::Skin& skin, juce::Point<float> c, bool right, bool dimmed)
        {
            juce::Path sign;
            const float l = c.x - 1.7f, r = c.x + 1.7f, t = c.y - 3.7f, b = c.y + 3.7f;
            sign.startNewSubPath(right ? l : r, t);
            sign.lineTo(right ? r : l, c.y);
            sign.lineTo(right ? l : r, b);
            g.setColour(skin.colours.ink.withMultipliedAlpha(dimmed ? dimmedArrow : 1.0f));
            g.strokePath(sign, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        /** A card's side column (WP39, D545, D546, q3b B; 0.25.0, D604: the designer's strip): no band, no border, no
            digit; one arrow on its middle, "›" on a card (it opens all settings; dimmed where nothing is hidden) or "‹"
            on the opened card (it goes back to the normal card); the modulation dot at 84 when a hidden setting is
            modulated. `tab`: the column, 21 wide at the card's right (his line and 20), its height. */
        void paintSideColumn(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> tab, bool opened, bool dimmed,
                             std::optional<juce::Colour> dotColour)
        {
            kit::noteDrawn("side column", tab, juce::String(opened ? "smaller" : "bigger") + (dimmed ? " dimmed" : ""));
            // WP40: the designer's line at the column's left (his #b4c0c8, Fresh #3c4953: the hair), the card's height;
            // the arrow in the 20 after it
            g.setColour(skin.colours.hair);
            g.fillRect(juce::Rectangle<float>(tab.getX(), tab.getY(), 1.0f, tab.getHeight()));
            const float middle = tab.getX() + 1.0f + (tab.getWidth() - 1.0f) * 0.5f;
            paintArrow(g, skin, { middle, tab.getCentreY() }, ! opened, dimmed);
            kit::noteDrawn(opened ? "smaller arrow" : "bigger arrow", stripSpotArea(tab), dimmed ? "dimmed" : "");
            if (dotColour.has_value())
            {
                const auto d = tabDotArea(tab);
                g.setColour(*dotColour);
                g.fillEllipse(d);
                kit::noteDrawn("dot", d);
            }
        }

        /** A lane's label (WP29's lane()): its words upright, read from the bottom up, centred in `box`; on Ice on a tab
            filled in `tab`, its words in the label ink; on Fresh no tab, its words in `words`. Lit under the pointer or the
            keys (WP15 E15): the words in the lettering's ink, on Ice the tab ringed in it. */
        void laneLabel(juce::Graphics& g, const kit::Skin& skin, const juce::String& text, juce::Rectangle<float> box, juce::Colour tab, juce::Colour words,
                       bool lit, bool joined = false, bool idle = false)
        {
            const auto& p = skin.colours;
            // WP37 (the layout draft): grey while nothing in the lane is on; on Ice a grey strip letters its words white
            if (idle)
                tab = words = p.laneIdle;
            if (p.labelTabs)
            {
                // WP37: a joined strip is the lane's left edge, 22 wide: its left corners the lane's 8, its right edge
                // square on the lane, no ground between; a strip inside a lane (Master effects) a tab 4 round
                const auto shape = [&](juce::Rectangle<float> r, float corner)
                {
                    juce::Path path;
                    if (joined)
                        path.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, true, false, true, false);
                    else
                        path.addRoundedRectangle(r, corner);
                    return path;
                };
                kit::drawTagShadow(g, skin, shape(box, joined ? laneCorner : 4.0f)); // 0.13.0: the designer's tag shadow
                g.setColour(tab);
                g.fillPath(shape(box, joined ? laneCorner : 4.0f));
                if (lit)
                {
                    g.setColour(idle ? p.laneIdleInk : p.ink);
                    g.strokePath(shape(box.reduced(0.5f), (joined ? laneCorner : 4.0f) - 0.5f), juce::PathStrokeType(1.0f));
                }
            }
            kit::noteDrawn("label", box, text);
            if (idle)
                kit::noteDrawn("label idle", box, text); // for the tests: the grey strip
            const auto ink = p.labelTabs ? (idle ? p.laneIdleInk : p.labelInk) : lit ? p.ink : words;
            juce::Graphics::ScopedSaveState s(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, box.getCentreX(), box.getCentreY()));
            letter(g, laneFont(), ink, text, box.getCentreX() - 1000.0f, box.getCentreY(), 2000.0f, juce::Justification::centred);
        }

        /** 0.34.0 (the owner's correction): the Layer lane's strip "Layer A" / "Layer B" in the picked layer's pale blue,
            the strip's row plate's own colour (Ice #aedcf2, Fresh #2c4554), lettered in that plate's ink (Ice #0d1114,
            12.9:1; Fresh #dfe7eb, 8.0:1); joined to the lane, ringed in the ink while lit. */
        void layerTag(juce::Graphics& g, const kit::Skin& skin, const juce::String& text, juce::Rectangle<float> box, bool lit)
        {
            const auto& p = skin.colours;
            const auto ink = kit::bar::colour::pickedInk(p);
            juce::Path path;
            path.addRoundedRectangle(box.getX(), box.getY(), box.getWidth(), box.getHeight(), laneCorner, laneCorner, true, false, true, false);
            kit::drawTagShadow(g, skin, path);
            g.setColour(p.picked);
            g.fillPath(path);
            if (lit)
            {
                juce::Path ring;
                const auto r = box.reduced(0.5f);
                ring.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), laneCorner - 0.5f, laneCorner - 0.5f, true, false, true, false);
                g.setColour(ink);
                g.strokePath(ring, juce::PathStrokeType(1.0f));
            }
            kit::noteDrawn("label", box, text);
            juce::Graphics::ScopedSaveState s(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, box.getCentreX(), box.getCentreY()));
            letter(g, laneFont(), ink, text, box.getCentreX() - 1000.0f, box.getCentreY(), 2000.0f, juce::Justification::centred);
        }

        /** A dashed edge in a colour (WP29's "+" tile): 1 px, dashes of 3, 6 round; 0.25.0 (D604): filled in `fill`
            first, the designer's "+" place. */
        void dashedTile(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, std::optional<juce::Colour> fill = {})
        {
            if (fill.has_value())
            {
                g.setColour(*fill);
                g.fillRoundedRectangle(area, 6.0f);
            }
            juce::Path edge, dashed;
            edge.addRoundedRectangle(area.reduced(0.5f), 5.5f);
            const float dashes[] { 3.0f, 3.0f };
            juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
            g.setColour(colour);
            g.fillPath(dashed);
        }

        /** The card's name's ink (WP29): the section's colour on Fresh, the lettering's ink on Ice, the off ink while the
            slot is off. */
        juce::Colour nameInk(Rack& rack, const CardView& v, bool off)
        {
            const auto& p = rack.skin().colours;
            return off ? p.offInk : p.labelTabs ? p.ink : rack.sectionColour(v.kind);
        }

        /** A press on a card's head (WP29): a click as the card's, a drag of 5 or more swaps it with the card it is let go
            on (WP28's clip::swap). Under the head's words and marks, which take their own clicks. */
        class GripSpot final : public juce::Component, public Clickable
        {
        public:
            GripSpot()
            {
                setMouseClickGrabsKeyboardFocus(false);
                setWantsKeyboardFocus(false);
                setMouseCursor(juce::MouseCursor::DraggingHandCursor);
                setAccessible(false); // the card says it (WP12); its slot menu has Swap with ›
            }
            std::function<void()> onClick, onMenu;
            PressDrag press;
            void click() override
            {
                if (onClick)
                    onClick();
            }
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
                    if (onMenu)
                        onMenu();
                    return;
                }
                if (! press.up(e) && getLocalBounds().contains(e.getPosition()))
                    click();
            }
        };
    }

    /** A card of a lane (WP29): its plate, its head, its little screen and as many knobs as the lane gives it; compact,
        a grid of 4 bars; an effect's very narrow. Its plate, lettering, screen's glass and knob bodies are in its row's
        kept image; its knobs, bars and screen paint what moves. An empty slot's card is not drawn (only its names stay,
        for the MCP's choice of a type). */
    class RackRow::Card final : public juce::Component, public Clickable, public Choosable
    {
    public:
        Card(RackRow& r, int p) : row(r), rack(r.rack), place(p)
        {
            setMouseClickGrabsKeyboardFocus(false);
            watch.pressed = [this] { pressed(); };
            for (std::size_t k = 0; k < 4; ++k)
            {
                smallKnobs[k] = std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), smallKnobSize, false);
                smallKnobs[k]->showsIdle = true; // D404
                smallKnobs[k]->wearRings();
                bars[k] = std::make_unique<RackBar>(rack);
                barNames[k] = std::make_unique<RackSpot>(false);
                for (auto* c : std::initializer_list<juce::Component*> { smallKnobs[k].get(), bars[k].get(), barNames[k].get() })
                {
                    addChildComponent(*c);
                    c->addMouseListener(&watch, false);
                }
                barNames[k]->onClick = [this, k] { rack.openBox(placeOf(k), *bars[k]); };
                barNames[k]->setAccessible(false); // the bar says its words (WP12)
            }
            screen = std::make_unique<RackScreen>(rack);
            addChildComponent(*screen);
            screen->setAccessible(false); // the little screen only pictures (WP12)
            setFocusContainerType(FocusContainerType::focusContainer); // a region of its own, titled by its place (WP12)
            // the head's grip under its words and marks (WP29): a drag by the head swaps the card with another
            grip = std::make_unique<GripSpot>();
            addChildComponent(*grip);
            grip->addMouseListener(&watch, false);
            grip->onClick = [this] { click(); };
            grip->onMenu = [this] { rack.showSlotMenu(view, *this); };
            grip->press.begin = [this] { (void) rack.startCardDrag(*this); };
            grip->press.move = [this](const juce::MouseEvent& e) { rack.moveDrag(e); };
            grip->press.drop = [this](const juce::MouseEvent& e) { (void) rack.dropDrag(e); };
            ensureKnobs(4);
            for (auto* s : { &type, &more, &own, &lamp, &clear, &keep, &fold })
            {
                *s = std::make_unique<RackSpot>();
                addChildComponent(**s);
                (*s)->addMouseListener(&watch, false);
            }
            // Fold (WP40, D566): the designer's small button under the picture; it folds a normal card, 68 wide (0.29.0; 0.25.0,
            // D604: the side column's smaller arrow went, Fold is the way to fold); drawn live, the small buttons' fill, "‹ Fold" in Inter 9 semibold
            fold->onClick = [this]
            {
                // 0.29.0 (item 10): on a folded card the button reads "Open ›" and opens it to its normal size
                if (size == effectsRow::Size::slim)
                {
                    rack.touchCard(view);
                    rack.openWhole(view);
                }
                else if (canShrink())
                    rack.stepDown(view);
            };
            fold->setTitle("Fold");
            fold->look = [this](juce::Graphics& g)
            {
                const auto& skin = rack.skin();
                const auto box = fold->getLocalBounds().toFloat();
                kit::drawCap(g, skin, box, false, true);
                letter(g, kit::cssFont(kit::Face::labelBold, 9.0f, 0.0f), skin.colours.buttonInk, size == effectsRow::Size::slim ? openWords : foldWords, 0.0f,
                       box.getCentreY(), box.getWidth(), juce::Justification::centred);
            };
            // Keep this size (WP29): the head's menu's row; its spot only names it for the MCP, the head under it
            keep->setInterceptsMouseClicks(false, false);
            keep->setWantsKeyboardFocus(false);
            keep->setAccessible(false);
            dotPart = std::make_unique<juce::Component>();
            dotPart->setInterceptsMouseClicks(false, false); // the side column's spot over it takes the mouse
            dotPart->setAccessible(false);                   // the side column's spot says it (WP12)
            addChildComponent(*dotPart);
            lamp->onClick = [this] { rack.toggleLamp(view); };
            clear->onClick = [this] { rack.clearSlot(view); };
            // the x (WP39, Q2 A): drawn live, only while the pointer is on the card or it has the focus; its room stays
            // 0.29.0 (item 4): its ink half as far from the plate's top right corner as before
            clear->look = [this](juce::Graphics& g)
            {
                if (crossShown)
                    paintCross(g, rack.skin().colours.dim, crossAt);
            };
            keep->onClick = [this] { rack.toggleKeep(view, fitShown); };
            // the side column (WP39, D545; 0.25.0, D604: the designer's strip, one "›"): the whole column unfolds a folded
            // card, or opens a normal one hiding settings with all its settings (dimmed on a normal card that hides
            // nothing); Fold under the picture folds
            type->onClick = [this] { rack.showTypeList(view, *type); };
            type->listChoices = [this] { return rack.typeChoices(view); };
            type->pick = [this](const juce::String& c, juce::String& said) { return rack.chooseType(view, c, said); };
            more->onClick = [this]
            {
                if (size == effectsRow::Size::slim)
                {
                    rack.touchCard(view);
                    rack.openWhole(view);
                }
                else if (canGrow())
                {
                    rack.touchCard(view);
                    rack.widen(*this); // 0.32.0 (D647): wide in the row, else its full view
                }
            };
            // to a screen reader (WP12): a button, the type's chooser
            type->setTitle("Type");
            type->kind = RackSpot::Kind::chooser;
            type->value = [this] { return coolsynth::ui::names::shownType(view.section, view.typeName); };
            more->setTitle("Unfold");
            own->setTitle("Arp");
            own->kind = RackSpot::Kind::toggle;
            own->on = [this] { return view.layerArp > 0; };
            lamp->setTitle("On");
            lamp->kind = RackSpot::Kind::toggle;
            lamp->on = [this] { return ! shownOff; };
            clear->setTitle("Clear");
            // a right click on the head's words and marks: the slot menu, as on the plate (WP11)
            for (auto* s : { &type, &more, &own, &lamp, &clear, &fold })
                (*s)->onMenu = [this] { rack.showSlotMenu(view, *this); };
        }

        ~Card() override { forget(); }

        CardView view;
        juce::Rectangle<float> area; // in its row
        effectsRow::Size size = effectsRow::Size::whole; // an effect's card: whole or very narrow
        effectsRow::Fit fitShown;    // its knobs, or very narrow, as the lane's rule gave it (WP29)
        int knobsShown = 4;          // the knobs it shows (0 very narrow or empty)
        bool shownKept = false;      // Keep this size (WP29)
        // A controller's knobs on this card (D406): its frame, and the controller's knob 1 to 8 (0 none) each of its
        // knobs has (WP11 bundle 4: pages of 8)
        bool shownOnKnobs = false;
        std::vector<int> shownNumbers;
        std::vector<juce::StringArray> shownMarks; // each knob's marks as painted: its number, a learned control (K11)
        std::vector<bool> shownPins;               // each knob pinned as painted: its marks beside the square (WP33)
        // The slot's switch (WP10), its power dot's: none for an empty slot, the Amp and Notes cards; off: the dot
        // hollow, the name and knobs pale, "Off" in the head
        juce::RangedAudioParameter* lampParameter = nullptr;
        bool shownOff = false;
        // What "N more" hides (WP15 E15): the dot's colour while a hidden setting is modulated (the largest amount's
        // source's), its words, and the hidden settings modulated and moved from their start, for the hint
        std::optional<juce::Colour> shownDot;
        juce::String dotWords;
        juce::StringArray hiddenModulated, hiddenChanged;
        juce::StringArray hiddenPinned; // the hidden settings pinned, "Fine on knob 3" (0.11.0, WP34 bundle 4): words only
        bool shownTabbed = false; // a normal card hiding settings (WP34; WP39: its bigger arrow opens them)
        bool crossShown = false;  // the x drawn (WP39, Q2 A): the pointer on the card or the focus in it
        juce::Rectangle<float> crossAt; // its ink in its click spot (0.29.0, item 4)

        /** The side column's area in the row (WP39): 14 wide at the card's right, its height; on every filled card. */
        [[nodiscard]] juce::Rectangle<float> tabArea() const { return { area.getRight() - sideTabWidth, area.getY(), sideTabWidth, area.getHeight() }; }
        /** The head's and the knobs' room in the row: the card less its side column (the plate is drawn under both). */
        [[nodiscard]] juce::Rectangle<float> plateArea() const { return size == effectsRow::Size::slim ? area : area.withTrimmedRight(sideTabWidth); }

        /** The card's size in words (WP39): "folded", "folded by the lane", "normal" or "all settings". */
        [[nodiscard]] juce::String sizeWords() const
        {
            if (rack.unfolded().source() == this)
                return "all settings";
            if (size == effectsRow::Size::slim)
                return rack.foldedByPlayer(view) ? "folded" : "folded by the lane";
            return "normal";
        }
        /** The bigger arrow works (WP39): on a folded card, and on a normal one hiding settings. */
        [[nodiscard]] bool canGrow() const
        {
            if (view.empty || rack.unfolded().source() == this)
                return false;
            // 0.34.0 (D665): a Layer lane card's "›" always works: wider in its lane, else its big screen
            return size == effectsRow::Size::slim || shownTabbed || layerCard(view);
        }
        /** It folds (WP39; 0.25.0, D604: by Fold under the picture): a normal card, not Amp EG or EG (they never fold),
            nor Notes, nor a Layer lane card. */
        [[nodiscard]] bool canShrink() const { return ! view.empty && ! slotless(view) && size != effectsRow::Size::slim; }

        /** Why its side column's spot `spot` does nothing now (WP39), empty when it works or `spot` is not it. */
        [[nodiscard]] juce::String dimmedWhy(const juce::Component* spot) const
        {
            if (spot == more.get() && ! canGrow())
                return rack.unfolded().source() == this ? juce::String("all settings shown") : juce::String("nothing hidden");
            return {};
        }

        /** The x drawn or not (WP39): repaints its spot when it changes. */
        void setCrossShown(bool shown)
        {
            if (shown == crossShown)
                return;
            crossShown = shown;
            rack.repaints().ask(*clear);
        }

        [[nodiscard]] int rowIndex() const noexcept { return row.which; }

        /** Its setting at place `k`: the main four, then the rest; none past them. */
        [[nodiscard]] const mainKnobs::Setting& settingAt(std::size_t k) const
        {
            static const mainKnobs::Setting none {};
            if (k < 4)
                return view.settings.main[k];
            return k - 4 < view.settings.rest.size() ? view.settings.rest[k - 4] : none;
        }

        /** Reads what "N more" hides: its dot and its hint; true when the dot came, went or changed colour (it is in the
            row's kept image). The engine's fixed connections and bypassed rows do not count. */
        bool readHidden()
        {
            std::optional<juce::Colour> colour;
            juce::String words;
            juce::StringArray modulated, changed;
            float largest = 0.0f;
            const int places = Rack::placesOf(view);
            if (! view.empty)
                for (int k = knobsShown; k < places; ++k)
                {
                    const auto& s = settingAt(static_cast<std::size_t>(k));
                    if (s.id.isEmpty())
                        continue;
                    for (const auto& r : rack.routings().movers(s.id))
                        if (r.kind != RoutingRow::Kind::builtIn && ! r.bypassed && std::abs(r.amount) > 1.0e-6f)
                        {
                            modulated.addIfNotAlreadyThere(s.name);
                            if (std::abs(r.amount) > largest)
                            {
                                largest = std::abs(r.amount);
                                colour = rack.sourceColour(r.source);
                                words = s.name + " by " + rack.routings().sourceName(r.layer, r.source) + " " + Rack::amountWords(r.amount);
                            }
                        }
                    if (auto* p = rack.parameter(s.id))
                    {
                        auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p);
                        if ((generic == nullptr || generic->isUsedByCurrentType()) && std::abs(p->getValue() - p->getDefaultValue()) > 1.0e-4f)
                            changed.add(s.name);
                    }
                }
            // the hidden settings pinned (0.11.0, WP34 bundle 4, q2b A): the square wears the lowest knob number
            std::vector<std::pair<int, juce::String>> pinned;
            if (! view.empty)
                for (int k = knobsShown; k < places; ++k)
                    if (const auto& s = settingAt(static_cast<std::size_t>(k)); s.id.isNotEmpty())
                        if (const int n = rack.model().pinnedKnobOf(s.id); n > 0)
                            pinned.emplace_back(n, s.name);
            std::sort(pinned.begin(), pinned.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            juce::StringArray pinnedWords;
            for (const auto& [n, name] : pinned)
                pinnedWords.add(name + " on knob " + juce::String(n));
            hiddenModulated = modulated;
            hiddenChanged = changed;
            hiddenPinned = pinnedWords;
            dotWords = words;
            arrowHints();
            const bool moved = colour != shownDot;
            shownDot = colour;
            dotPart->setVisible(dotShown());
            return moved;
        }

        /** The side column's hint (WP39; 0.25.0, D604: one "›"): "Unfold" on a folded card, "All settings · N more" on a
            normal one, then the hidden settings modulated, changed and pinned in words (no digit at the edge: D546).
            "A · VA 2 · All settings · 11 more · mod: Pan · changed: Detune · pinned: Fine on knob 3" */
        void arrowHints()
        {
            const int hiddenCount = juce::jmax(0, Rack::placesOf(view) - knobsShown);
            const bool slim = size == effectsRow::Size::slim;
            auto grow = view.where() + dot + (slim ? juce::String("Unfold") : "All settings" + dot + (hiddenCount > 0 ? juce::String(hiddenCount) + " more" : juce::String("nothing hidden")))
                        + (hiddenModulated.isEmpty() ? juce::String() : dot + "mod: " + hiddenModulated.joinIntoString(", "))
                        + (hiddenChanged.isEmpty() ? juce::String() : dot + "changed: " + hiddenChanged.joinIntoString(", "))
                        + (hiddenPinned.isEmpty() ? juce::String() : dot + "pinned: " + hiddenPinned.joinIntoString(", "));
            if (more->getHelpText() != grow)
                more->setHelpText(grow);
            more->setTitle(slim ? "Unfold" : "All settings");
        }

        /** q2b A (WP34; WP39: the bigger arrow): the side column's spot when the card holds `id` hidden (folded: every
            setting hidden); null when it shows it or does not hold it. */
        [[nodiscard]] juce::Component* hiding(const juce::String& id) const
        {
            if (! isVisible() || view.empty || id.isEmpty())
                return nullptr;
            const int places = Rack::placesOf(view);
            for (int k = knobsShown; k < places; ++k)
                if (settingAt(static_cast<std::size_t>(k)).id == id)
                {
                    // 0.29.0: a folded card (the designer's, no side column) leads the way by its Open
                    if (size == effectsRow::Size::slim)
                        return fold->isVisible() ? fold.get() : nullptr;
                    return more->isVisible() ? more.get() : nullptr;
                }
            return nullptr;
        }

        /** Whether a slot switch reads off. */
        [[nodiscard]] static bool switchedOff(const juce::RangedAudioParameter* p) { return p != nullptr && p->getValue() < 0.5f; }

        /** The power dot's words (WP11): "A · VA: on · click: off", "A · VA: off · click: on". */
        [[nodiscard]] static juce::String lampWords(const CardView& v, bool off)
        {
            return v.where() + (off ? ": off" + dot + "click: on" : ": on" + dot + "click: off");
        }

        /** Reads the slot's switch; true when it changed (its dot, name and "Off" are in the row's kept image). */
        bool readLamp()
        {
            const bool off = switchedOff(lampParameter);
            if (off == shownOff)
                return false;
            shownOff = off;
            lamp->setHelpText(lampWords(view, shownOff));
            screen->setDim(shownOff); // its picture pale with it (WP15 E11)
            // 0.13.2 (D566): its arcs in the designer's offArc while off, its own colour again when on
            const auto band = arcColourOf(rack, view, shownOff);
            for (int k = 0; k < boundKnobs; ++k)
            {
                knobs[static_cast<std::size_t>(k)]->band = band;
                rack.repaints().ask(*knobs[static_cast<std::size_t>(k)]);
            }
            if (row.which == 2)
                for (auto& k : smallKnobs)
                {
                    k->band = band;
                    rack.repaints().ask(*k);
                }
            if (! area.isEmpty())
                (void) layOut(area, fitShown); // "Off" in the head
            return true;
        }

        [[nodiscard]] bool screenDimmed() const noexcept { return screen->dimmed(); }

        /** Reads whether a controller's knobs are on it and which; true when that changed. */
        bool readKnobs()
        {
            auto& model = rack.model();
            const auto at = model.controllerCard();
            // 0.34.0: a Layer lane card is never the controller's card (it has no place in the model's cards)
            bool on = model.controllerSetUp() && ! view.empty && ! layerCard(view) && ! at.none() && at.layer == view.layer;
            if (on)
                on = view.kind == mainKnobs::Kind::amp ? at.amp
                   : view.kind == mainKnobs::Kind::notes ? at.notes
                   : view.kind == mainKnobs::Kind::eg ? at.notes // WP34: the model's second card of a layer's column is EG (it was Notes)
                   : at.section == view.section && at.slot == view.slot;
            // a hidden knob too: a compact card's bars carry its knobs' numbers (D431); the page's, 1 to 8 (WP11 bundle 4)
            const int count = juce::jmax(4, knobsShown);
            ensureKnobs(count);
            std::vector<int> numbers(static_cast<std::size_t>(count), 0);
            if (on)
            {
                const auto page = model.controllerPage();
                for (std::size_t k = 0; k < numbers.size(); ++k)
                    if (auto* p = knobs[k]->parameter(); p != nullptr)
                        for (std::size_t n = 0; n < page.ids.size(); ++n)
                            if (page.ids[n] == p->getParameterID() && model.controllerHasKnob(static_cast<int>(n) + 1))
                                numbers[k] = static_cast<int>(n) + 1;
            }
            std::vector<juce::StringArray> marks(numbers.size());
            const auto badges = model.controllerBadgesOf(idsOf(knobs, count));
            for (std::size_t k = 0; k < numbers.size(); ++k)
            {
                if (k < 4)
                    bars[k]->setNumber(numbers[k]);
                marks[k] = marksOf(numbers[k], badges[k]);
                knobs[k]->setControllerMarks(marks[k]); // WP12: its description says it
            }
            auto pins = pinsOf(model, knobs, count);
            if (on == shownOnKnobs && numbers == shownNumbers && marks == shownMarks && pins == shownPins)
                return false;
            shownOnKnobs = on;
            shownNumbers = std::move(numbers);
            shownMarks = std::move(marks);
            shownPins = std::move(pins);
            return true;
        }

        /** The card in hand (D406, WP29): the only ink frame on the panel, 2 wide, 3 outside its plate, 8 round; its
            knobs' numbers 1 to 8 at their boxes' top left. D431: a compact card's bars carry their numbers themselves
            (RackBar); a very narrow card is framed only. */
        void paintKnobsMark(juce::Graphics& g) const
        {
            // D605: a source card whose combine block before it is in hand (a link of the chain) leaves the frame to it
            if (shownOnKnobs && ! (view.section == 0 && rack.holdsCombine(view.layer, view.slot)))
            {
                // WP36 (the layout draft's): 2 wide inside the plate, over the side tab's edge, 6 round as the card
                const auto& p = rack.skin().colours;
                g.setColour(p.ink);
                g.drawRoundedRectangle(area.reduced(1.0f), 5.0f, 2.0f);
                kit::noteDrawn("outline", area);
            }
            // a learned control's mark shows on any card (K11), the numbers only on the framed one: the controller's knob
            // as WP29's badge at the knob's top right, a learned control's mark at its top left as before
            if (size == effectsRow::Size::slim)
                return;
            const auto o = getPosition().toFloat();
            for (std::size_t k = 0; k < shownMarks.size() && k < knobs.size(); ++k)
                if (! shownMarks[k].isEmpty() && knobs[k]->isVisible())
                {
                    auto marks = shownMarks[k];
                    const auto centre = knobs[k]->centre() + knobs[k]->getPosition().toFloat() + o;
                    bool circle = false;
                    if (marks[0].containsOnly("0123456789"))
                    {
                        paintKnobBadge(g, rack.skin(), centre, marks[0]);
                        marks.remove(0);
                        circle = true;
                    }
                    // WP36: a pinned knob's number is on its cap, so its learned marks keep their own place
                    juce::ignoreUnused(circle);
                    if (marks.isEmpty())
                        continue;
                    paintKnobMarks(g, rack.skin(), knobs[k]->box().toFloat() + o, marks);
                }
        }

        [[nodiscard]] bool effect() const noexcept { return row.which == 2 && ! view.empty; }

        /** Shows a slot; true when what is printed changed. */
        bool show(const CardView& v)
        {
            // the same slot under another look (0.11.0 repair: Juno Pad's cards kept Fresh's bands and screen after Ice
            // was chosen) binds again; only a skin change does, never a frame
            if (v == view && named && skinShown == rack.skin().revision)
                return false;
            const bool newNames = ! named || v.nameBase() != view.nameBase() || v.empty != view.empty || v.settings != view.settings;
            skinShown = rack.skin().revision;
            view = v;
            lampParameter = rack.lampOf(view);
            shownOff = switchedOff(lampParameter); // before the knobs bind: an off card's arcs in the off colour (0.13.2)
            boundKnobs = 0;
            bindUpTo(static_cast<int>(knobs.size()));
            for (std::size_t k = 0; k < 4; ++k)
            {
                const auto& s = view.settings.main[k];
                if (row.which == 2)
                    rack.bindKnob(*smallKnobs[k], placeOf(k), arcColourOf(rack, view, shownOff)); // its largest ring alone (D422, D444)
                bars[k]->bind(placeOf(k));
                barNames[k]->setHelpText(view.where() + dot + s.name + dot + "click: modulation");
            }
            screen->setUp(view);
            arrowHints();
            type->setHelpText(view.where() + dot + "click: change type");
            own->setHelpText(view.where() + dot + (view.layerArp == 1 ? "Arp: on" + dot + "click: off" : "Arp: off (the keys play as played)" + dot + "click: on"));
            clear->setHelpText(view.where() + dot + "click: clear (the slot emptied, one undo step)");
            grip->setHelpText(view.where() + dot + "drag along the lane: move it" + dot + "Escape: put it back");
            lamp->setHelpText(lampWords(view, shownOff));
            screen->setDim(shownOff);
            // 0.11.0 (WP34 bundle 3): an empty slot by its words, "Source 2: empty", "Master · Effect 2, empty"
            setHelpText(view.empty ? view.named + ": empty" : view.where());
            setTitle(view.empty ? view.where() + ", empty" : view.where());
            if (newNames && view.code != "MORE" && view.code != "MOD") // 0.34.0; 0.35.0: a modulator's big screen too: one layer's whole screen is named only open (layer.more.opened.*)
                registerNames();
            return true;
        }

        [[nodiscard]] Place placeOf(std::size_t k) const { return { settingAt(k), view.where() }; }
        [[nodiscard]] Knob& knob(int k)
        {
            ensureKnobs(k + 1);
            return *knobs[static_cast<std::size_t>(k)];
        }
        [[nodiscard]] Knob& smallKnob(int k) { return *smallKnobs[static_cast<std::size_t>(k)]; }
        [[nodiscard]] juce::Component& countSpot(int k)
        {
            ensureKnobs(k + 1);
            return *countSpots[static_cast<std::size_t>(k)];
        }

        /** Where each knob's count is lettered (WP09), and its click spot; true when that changed. */
        bool placeCounts()
        {
            bool changed = false;
            float left = 4.0f; // where a name moved for its count may start: after the knob before it and its count
            for (std::size_t k = 0; k < knobs.size(); ++k)
            {
                std::optional<juce::Rectangle<float>> at;
                if (knobs[k]->isVisible())
                {
                    std::optional<juce::Rectangle<float>> next;
                    if (k + 1 < knobs.size() && knobs[k + 1]->isVisible())
                        next = Rack::nameTextArea(*knobs[k + 1]).translated(-knobs[k + 1]->nameShift, 0.0f); // where it stands unmoved
                    at = Rack::countArea(*knobs[k], next, static_cast<float>(getWidth()) - 4.0f, left);
                    left = (at.has_value() ? at->getRight() : Rack::nameTextArea(*knobs[k]).getRight()) + 3.0f;
                }
                else
                    knobs[k]->nameShift = 0.0f;
                // the name's click spot goes where the name is lettered, moved for its count or not (0.10.4)
                knobNames[k]->setBounds(whole(knobs[k]->nameArea().translated(knobs[k]->nameShift, 0.0f) + knobs[k]->getPosition().toFloat()));
                changed = changed || at != countAt[k] || knobs[k]->count != countShown[k];
                countAt[k] = at;
                countShown[k] = knobs[k]->count;
                countSpots[k]->setVisible(at.has_value());
                if (at.has_value())
                {
                    countSpots[k]->setBounds(whole(at->expanded(2.0f, 0.0f)));
                    countSpots[k]->setHelpText(rack.countWords(placeOf(k)));
                }
            }
            return changed;
        }
        [[nodiscard]] RackBar& bar(int k) { return *bars[static_cast<std::size_t>(k)]; }

        /** Lays its parts out for its place in the lane (WP29): `fit` its knobs, or very narrow (an effect's); true when
            what is printed moved. Its knobs at x 105 + 54k and y 58 of the card, its screen kept on every size. */
        bool layOut(juce::Rectangle<float> where, effectsRow::Fit fit)
        {
            using effectsRow::Size;
            const bool keptNow = effect() && rack.kept(view);
            // WP39: any card of the Sources, Filters and both effects lanes folds (68 wide since 0.29.0); Amp EG, EG and Notes never
            const bool slimNow = fit.slim && ! slotless(view);
            const int n = view.empty || slimNow ? 0 : juce::jlimit(1, juce::jmax(1, Rack::placesOf(view)), fit.knobs);
            const bool changed = where != area || fit != fitShown || keptNow != shownKept || n != knobsShown;
            const bool renamed = slimNow != (size == Size::slim) || n != knobsShown;
            area = where;
            fitShown = fit;
            size = slimNow ? Size::slim : Size::whole;
            knobsShown = n;
            shownKept = keptNow;
            ensureKnobs(n);
            bindUpTo(n);
            setBounds(whole(area));
            const auto o = area.getPosition() - getPosition().toFloat();
            const bool slim = slimNow, open = ! view.empty && ! slim;
            const float w = area.getWidth();
            for (std::size_t k = 0; k < knobs.size(); ++k)
            {
                const auto& s = settingAt(k);
                const bool has = static_cast<int>(k) < n && s.id.isNotEmpty();
                const bool picked = s.chooser;
                knobs[k]->pill = false;
                knobs[k]->placement.reset();
                knobs[k]->place(whole(cardKnobBox({ knobX + (fixedCard(view) ? fixedKnobShift : 0.0f) + knobStep * static_cast<float>(k), knobY }) + o));
                shapeCardKnob(*knobs[k], has ? s.id : juce::String());
                knobs[k]->setVisible(open && has && ! picked);
                choosers[k]->setBounds(knobs[k]->box().withHeight(juce::roundToInt(knobSize)));
                choosers[k]->setVisible(open && has && picked);
                knobNames[k]->setBounds(whole(knobs[k]->nameArea().translated(knobs[k]->nameShift, 0.0f) + knobs[k]->getPosition().toFloat()));
                knobNames[k]->setVisible(open && has);
            }
            for (std::size_t k = 0; k < 4; ++k)
            {
                // compact's bars and the very narrow card's small knobs are gone (WP39): never shown
                bars[k]->setVisible(false);
                barNames[k]->setVisible(false);
                smallKnobs[k]->setVisible(false);
            }
            placeCounts();
            // 0.29.0 (item 10): the picture full size on a folded card too; where a crowded lane gives a folded card less
            // than its 68 (five or six master effects), the picture and the button under it narrow with it, 8 each side
            const float sideRoom = slim ? juce::jmin(screenArea.getWidth(), w - 2.0f * screenArea.getX()) : screenArea.getWidth();
            screen->setBounds(whole(screenArea.withWidth(sideRoom) + o));
            screen->setVisible(open || slim);
            placeFilterHandle(open && ! slim);
            // the side column (WP39): on every filled card, 14 wide at its right; the head and knobs in the plate before it
            shownTabbed = open && n < Rack::placesOf(view);
            const float plateW = open ? w - sideTabWidth : w;
            const auto h = headOf(view, plateW, n);
            const auto column = tabArea().translated(-area.getX(), -area.getY()) + o;
            grip->setVisible(! view.empty);
            if (open)
            {
                grip->setBounds(whole(juce::Rectangle<float>(0.0f, 0.0f, plateW, headHeight) + o));
                type->setBounds(whole(juce::Rectangle<float>(h.nameX - 2.0f, 4.0f, h.nameWidth + 4.0f, 19.0f) + o));
                if (h.cross.has_value())
                {
                    // 0.29.0 (item 4): its click spot round the ink, at least 13 by 15, inside the plate
                    const auto ink = crossInk(plateW);
                    const auto spot = ink.withSizeKeepingCentre(juce::jmax(13.0f, ink.getWidth() + 6.0f), juce::jmax(15.0f, ink.getHeight() + 6.0f));
                    clear->setBounds(whole(spot.withY(juce::jmax(0.0f, spot.getY())).withRight(juce::jmin(plateW, spot.getRight())) + o));
                    crossAt = ink + o - clear->getPosition().toFloat();
                }
            }
            else if (slim)
                grip->setBounds(whole(juce::Rectangle<float>(0.0f, 0.0f, w, headHeight) + o));
            more->setBounds(whole(stripSpotArea(column))); // 0.25.0 (D604): the whole strip
            keep->setBounds(whole(juce::Rectangle<float>(0.0f, 0.0f, w, headHeight) + o));
            keep->setVisible(effect());
            // Fold (WP40): under the picture on a normal card that can fold; none on Amp EG and EG. 0.29.0 (item 10): on a
            // folded card it reads "Open ›"
            fold->setBounds(whole(foldArea.withWidth(sideRoom) + o));
            fold->setVisible((open || slim) && ! slotless(view)); // 0.34.0: none on a Layer lane card (D665: "nofold")
            fold->setTitle(slim ? "Open" : "Fold");
            fold->setHelpText(view.where() + dot + (slim ? "Open: its knobs again" : "Fold: the picture stays") + dot + "click");
            // the power dot's click spot (WP10): its lens and 3 more each side, the head's 19 high; on a folded card 13
            // across at its top left
            std::optional<juce::Point<float>> lampAt;
            if (open)
                lampAt = h.power;
            else if (slim)
                lampAt = slimDotCentre();
            if (lampAt.has_value())
                lamp->setBounds(whole(juce::Rectangle<float>(18.0f, 19.0f).withCentre(*lampAt) + o)); // WP36: the 12 dot and 3 each side
            lamp->setVisible(lampParameter != nullptr && lampAt.has_value());
            // the strip on every filled card (D545), dimmed and doing nothing where nothing is hidden; 0.29.0 (item 10):
            // none on a folded card (its button opens it)
            more->setVisible(! view.empty && ! slim);
            type->setVisible(open && view.typeId.isNotEmpty());
            clear->setVisible(open && h.cross.has_value());
            if (! clear->isVisible())
                crossShown = false;
            dotPart->setBounds(whole(slim ? juce::Rectangle<float>(foldedDot, foldedDot).withCentre(slimDotCentre()) + o : tabDotArea(column)));
            dotPart->setVisible(dotShown());
            own->setVisible(false); // WP34 (q5 A); 0.29.0: the layer's Arp switch is on the Play view's Voices card
            arrowHints();
            if (effect())
                keep->setHelpText(view.where() + dot + (keptNow ? "Keep this size: on" : "Keep this size: off"));
            setHelpText(slim ? view.where() + dot + "folded" + dot + "click: open" : view.where());
            if (renamed && named && ! view.empty && rack.unfolded().source() != this)
                registerKnobNames(); // a folded card has no knobs (WP39)
            return changed;
        }

        /** A folded card's power dot: where a normal card's is (0.29.0, item 10). */
        [[nodiscard]] static juce::Point<float> slimDotCentre() { return { dotHeadX + dotHeadSize * 0.5f, headerMiddle }; }

        /** The driven dot shows (0.29.0, item 10): a folded card's in its power dot while any of its settings is moved
            by a macro or a modulator; a normal card's on its side column while a hidden one is. */
        [[nodiscard]] bool dotShown() const
        {
            return shownDot.has_value() && (size == effectsRow::Size::slim ? ! view.empty : more->isVisible());
        }

        /** The Notes card's switch (D380): its state in words, for read_screen. */
        [[nodiscard]] static juce::String layerArpWords(const CardView& v) { return v.layerArp == 1 ? "Arp: on" : "Arp: off"; }

        /** Its still parts, into its row's image (in the row's coordinates), and the mark of a controller's knobs. */
        void paintStill(juce::Graphics& g) const
        {
            paintCard(g);
            paintKnobsMark(g);
        }

        void paintCard(juce::Graphics& g) const
        {
            if (view.empty)
                return; // not drawn (WP29: loaded modules only)
            const auto& skin = rack.skin();
            if (size == effectsRow::Size::slim)
            {
                paintSlim(g);
                return;
            }
            juce::Graphics::ScopedSaveState s(g);
            kit::drawPlate(g, skin, area, true); // under the side column too: no band, no border (WP39)
            paintSideColumn(g, skin, tabArea(), false, ! canGrow(), shownDot);
            g.reduceClipRegion(whole(plateArea().withHeight(area.getHeight() + 6.0f)));
            paintHeader(g, rack, view, plateArea(), knobsShown, shownOff, {}, false); // the x live (WP39, Q2 A)
            kit::drawScreen(g, skin, screenArea + area.getPosition(), shownOff ? offScreenOpacity : 1.0f);
            const auto o = getPosition().toFloat();
            for (std::size_t k = 0; k < knobs.size(); ++k)
                if (knobs[k]->isVisible())
                {
                    paintKnobStill(g, rack, *knobs[k], o);
                    if (countAt[k].has_value())
                        paintCount(g, rack, *knobs[k], *countAt[k] + o);
                }
                else if (choosers[k]->isVisible())
                    paintKnobName(g, rack, *knobs[k], o); // a file's list in the knob's place: only its name is still
        }

        /** A knob's count (WP09, questions-2.html?q=4 way A): "+2" in the name's lettering, in the dim lettering (--dim). */
        static void paintCount(juce::Graphics& g, Rack& rack, const Knob& k, juce::Rectangle<float> area)
        {
            kit::wordInk(g, rack.skin().colours.dim);
            g.setFont(Knob::nameFont());
            kit::noteDrawn("text", area, Rack::countText(k.count));
            kit::shapedText(g, Rack::countText(k.count), area.expanded(4.0f, 0.0f).withX(area.getX()), juce::Justification::centredLeft, false);
        }

        /** A knob's name alone, where the knob is (a setting chosen from a list). */
        static void paintKnobName(juce::Graphics& g, Rack& rack, const Knob& k, juce::Point<float> o)
        {
            const auto at = k.getBounds().toFloat() + o;
            kit::wordInk(g, rack.skin().colours.ink);
            g.setFont(Rack::knobNameFont(letteredOf(k))); // 0.25.0 (D604)
            noteKnobName(k, at);
            kit::shapedText(g, letteredOf(k), (k.nameArea() + at.getPosition()).translated(k.nameShift, 0.0f).expanded(20.0f, 0.0f), juce::Justification::centred, false);
        }

        /** The name a card letters under a knob: its short name where it has one (D383, WP29's SHORT). */
        static juce::String letteredOf(const Knob& k) { return k.lettered.isNotEmpty() ? k.lettered : k.name; }

        /** A folded card (0.29.0, the designer's note of 20 December, item 10): its plate, its head as a normal card's
            (the power dot, the name read across, cut at the plate's right edge, no x), the picture full size and "Open ›"
            under it; no knobs, no side column. One dot 6 across in the on/off button's middle, in that button's outline
            colour, while one or more of its settings is driven by a macro or a modulator; none else. */
        void paintSlim(juce::Graphics& g) const
        {
            const auto& skin = rack.skin();
            const auto& p = skin.colours;
            juce::Graphics::ScopedSaveState s(g);
            kit::drawPlate(g, skin, area, true);
            const auto dotAt = slimDotCentre() + area.getPosition();
            kit::drawPowerDot(g, skin, dotAt, ! shownOff, rack.sectionColour(view.kind));
            // 0.31.0 (the designer's point 5): his short name where it has one ("Rev", "V Cho 2"); opened, the full name
            const auto name = PlayStrip::designerShort(view.label.isNotEmpty() ? view.label : view.typeName);
            const float nameX = area.getX() + dotHeadX + dotHeadSize + dotHeadGap;
            {
                juce::Graphics::ScopedSaveState clip(g);
                g.reduceClipRegion(whole({ nameX, area.getY(), juce::jmax(0.0f, area.getRight() - nameX), headHeight }));
                letter(g, typeFont(), nameInk(rack, view, shownOff), name, nameX, area.getY() + headerMiddle);
            }
            kit::noteDrawn("folded name", { nameX, area.getY(), juce::jmax(0.0f, area.getRight() - nameX), headHeight }, name);
            const float sideRoom = juce::jmin(screenArea.getWidth(), area.getWidth() - 2.0f * screenArea.getX());
            kit::drawScreen(g, skin, screenArea.withWidth(sideRoom) + area.getPosition(), shownOff ? offScreenOpacity : 1.0f);
            if (shownDot.has_value())
            {
                const auto d = juce::Rectangle<float>(foldedDot, foldedDot).withCentre(dotAt);
                g.setColour(p.dotRing);
                g.fillEllipse(d);
                kit::noteDrawn("folded dot", d);
            }
        }

        /** A card's head (WP29, headOf; WP39 without compact's arrow): the name in its section's colour (Fresh) or ink (Ice), the
            power dot, x; `detail` dim after its name (0.25.0, D604: Amp EG's "Env 1" went). `area`: the plate. */
        static void paintHeader(juce::Graphics& g, Rack& rack, const CardView& view, juce::Rectangle<float> area, int knobs, bool off,
                                const juce::String& detail = {}, bool withCross = true)
        {
            const auto& skin = rack.skin();
            const auto& p = skin.colours;
            const float x = area.getX(), y = area.getY();
            const auto h = headOf(view, area.getWidth(), knobs, detail);
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(whole({ x + h.nameX, y, h.nameWidth + 1.0f, headHeight }));
                letter(g, typeFont(), nameInk(rack, view, off), h.name, x + h.nameX, y + headerMiddle);
            }
            if (h.detail.isNotEmpty())
                letter(g, moreFont(), p.dim, h.detail, x + h.nameX + h.nameWidth + 6.0f, y + headerMiddle);
            if (h.power.has_value())
                kit::drawPowerDot(g, skin, *h.power + area.getPosition(), ! off, rack.sectionColour(view.kind));
            // the x: always on the opened card; a card's own is drawn live, under the pointer or with the focus (WP39)
            if (withCross && h.cross.has_value())
                paintCross(g, p.dim, crossInk(area.getWidth()) + area.getPosition()); // 0.29.0 (item 4)
        }

        /** A knob's body, ticks and name, where the knob component is (`o`: its parent's place in the image). */
        static void paintKnobStill(juce::Graphics& g, Rack& rack, const Knob& k, juce::Point<float> o)
        {
            const auto at = k.getBounds().toFloat() + o;
            if (k.idle()) // D404: pale, as the unused macro knob; the knob draws its moving part pale too
                g.beginTransparencyLayer(Knob::idleOpacity);
            if (! k.pill) // 0.19.0: the EG card's Target is an upright switch, no dial under it
                kit::drawKnobStill(g, rack.skin(), at.getPosition() + k.centre(), k.look());
            if (k.idle())
                g.endTransparencyLayer();
            // the name: an idle knob's as pale as the knob (0.31.0, the designer's point 4; the dim ink before, D483), the
            // sound's arp and chord on a layer's Notes card in the dim ink (WP15 E10)
            const bool dim = k.parameter() != nullptr && soundWideWords(k.parameter()->getParameterID()).isNotEmpty();
            kit::wordInk(g, k.idle() ? Knob::paleInk(rack.skin().colours.ink) : dim ? rack.skin().colours.dim : rack.skin().colours.ink);
            g.setFont(Rack::knobNameFont(letteredOf(k))); // 0.25.0 (D604): Inter 10, a name past the pitch as before
            noteKnobName(k, at);
            kit::shapedText(g, letteredOf(k), (k.nameArea() + at.getPosition()).translated(k.nameShift, 0.0f).expanded(20.0f, 0.0f), juce::Justification::centred, false);
        }

        /** For the tests (0.11.0 repair): a knob's name as lettered, in the kit's list of drawn parts ("knob name"). */
        static void noteKnobName(const Knob& k, juce::Rectangle<float> at)
        {
            if (kit::listingDrawnParts())
                kit::noteDrawn("knob name", (k.nameArea() + at.getPosition()).translated(k.nameShift, 0.0f), letteredOf(k));
        }

        void readValues()
        {
            // the slot's switch (WP10): its dot and its name, in the row's kept image (also under the unfolded card, for
            // when it folds again)
            const bool lampMoved = readLamp();
            if (rack.unfolded().source() == this)
            {
                // the unfolded card over it shows the same settings; its knobs only keep their values and their idle
                // reasons (D404) for when it folds again
                bool idleMoved = lampMoved;
                for (auto& k : knobs)
                {
                    (void) k->refresh();
                    idleMoved = k->takeIdleChange() || idleMoved;
                }
                if (idleMoved)
                    row.remake();
                return;
            }
            for (std::size_t k = 0; k < knobs.size(); ++k)
            {
                if (knobs[k]->isVisible())
                {
                    const bool moved = knobs[k]->refresh();
                    if (rack.ringKnob(*knobs[k]) && ! moved)
                        rack.repaints().ask(*knobs[k]);
                }
                if (choosers[k]->isVisible())
                    (void) choosers[k]->refresh();
            }
            for (std::size_t k = 0; k < 4; ++k)
            {
                if (smallKnobs[k]->isVisible())
                {
                    const bool moved = smallKnobs[k]->refresh();
                    if (rack.ringKnob(*smallKnobs[k]) && ! moved)
                        rack.repaints().ask(*smallKnobs[k]);
                }
                if (bars[k]->isVisible())
                    (void) bars[k]->refresh();
            }
            if (screen->isVisible())
                (void) screen->refresh();
            if (filterEdit != nullptr) // 0.33.0: the handle on the curve follows Cutoff and Resonance
                (void) filterEdit->readValues();
            // a knob that went idle or came back (D404): its still part, pale or not, is in the row's kept image; so is
            // a knob's count (WP09) and "N more"'s dot (WP15 E15)
            const bool hiddenMoved = readHidden();
            bool idleMoved = placeCounts() || lampMoved || hiddenMoved;
            for (auto& k : knobs)
                idleMoved = k->takeIdleChange() || idleMoved;
            for (auto& k : smallKnobs)
                idleMoved = k->takeIdleChange() || idleMoved;
            if (idleMoved)
                row.remake();
        }

        /** The live pass: each knob's dot, and a compact bar's and a very narrow card's small knob's as on a knob (D431). */
        void showLive(const sv3::LiveFrame& frame)
        {
            if (rack.unfolded().source() == this)
                return;
            if (screen->isVisible()) // the Amp card's mark (WP10); the values in use (0.9.7, WP24 1A and 2A)
            {
                screen->showLive(frame.layers[static_cast<std::size_t>(juce::jlimit(0, 1, view.layer))]);
                screen->showValues(frame);
                showCompressor(frame.meters);
            }
            for (auto& knob : knobs)
                if (knob->isVisible() && knob->parameter() != nullptr)
                    (void) knob->setLive(rack.liveValueOf(*knob->parameter(), frame));
            for (std::size_t k = 0; k < 4; ++k)
            {
                if (auto& small = *smallKnobs[k]; small.isVisible() && small.parameter() != nullptr)
                    (void) small.setLive(rack.liveValueOf(*small.parameter(), frame));
                if (auto& compactBar = *bars[k]; compactBar.isVisible() && compactBar.parameterOf() != nullptr)
                    (void) compactBar.showLive(rack.liveValueOf(*compactBar.parameterOf(), frame));
            }
        }

        /** A compressor's dot from the record's meters (0.10.2, WP32), and the hint line's words over its card while the
            dot shows; also when no record comes (Rack::restLive, the meters empty). */
        void showCompressor(const sv3::LiveMeters& meters)
        {
            if (! screen->isCompressor() || ! screen->isVisible())
                return;
            screen->showMeters(meters, rack.liveSeconds());
            const auto words = screen->compressorWords();
            const auto help = words.isNotEmpty() ? words : view.where();
            if (help != getHelpText())
                setHelpText(help);
        }

        /** A click on the card, as the mouse's: the model on its slot; an empty slot opens the list of types. */
        void click() override
        {
            if (view.empty)
                rack.showTypeList(view, *this);
            else if (size == effectsRow::Size::slim)
            {
                rack.touchCard(view);
                rack.selectSlot(view);
                rack.openWhole(view); // a click on a very narrow card opens it whole (WP06 effects row)
            }
            else
                rack.selectSlot(view);
        }

        [[nodiscard]] juce::StringArray choices() const override { return rack.typeChoices(view); }
        bool choose(const juce::String& choice, juce::String& said) override { return rack.chooseType(view, choice, said); }

        void mouseDown(const juce::MouseEvent&) override { pressed(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! getLocalBounds().contains(e.getPosition()))
                return;
            if (e.mods.isPopupMenu())
            {
                rack.showSlotMenu(view, *this); // the slot menu (WP11 bundle 2); none on the Amp and Notes cards
                return;
            }
            if (view.empty)
                rack.showTypeList(view, *this);
            else if (size == effectsRow::Size::slim && e.eventComponent == this)
            {
                // outside its knobs (theirs are their own) and its power dot: whole again (WP06 effects row)
                if (e.position.getDistanceFrom(slimDotCentre()) > 5.5f)
                {
                    rack.touchCard(view);
                    rack.openWhole(view);
                }
            }
            else if (e.eventComponent == this && (envelopeCard(view) || layerCard(view) || sampleCard(view) || eqCard(view)) && screen->isVisible()
                     && screen->getBounds().toFloat().contains(e.position)) // 0.35.0: the EQ's too
            {
                // 0.33.0 (D661): a click on Amp Env's or Filter Env's picture opens its big screen; 0.34.0 a Layer card's
                rack.touchCard(view);
                rack.unfold(*this);
            }
            else if (e.eventComponent == this && canShrink() && screen->isVisible() && screen->getBounds().toFloat().contains(e.position))
                rack.stepDown(view); // 0.31.0 (the designer's point 6): a click on an open card's picture folds it, as its Fold
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        /** The card in words, for its name's value and read_screen. */
        [[nodiscard]] juce::String says() const
        {
            if (view.empty)
                return view.named + " empty"; // 0.11.0 (WP34 bundle 3): "Source 2 empty"
            const bool slim = size == effectsRow::Size::slim;
            juce::StringArray values;
            // a folded card shows no knob (WP39): its first four settings' values in words, read from the settings
            const std::size_t count = slim ? 4 : static_cast<std::size_t>(knobsShown);
            for (std::size_t k = 0; k < count && (slim || k < knobs.size()); ++k)
                if (const auto& s = settingAt(k); s.id.isNotEmpty())
                {
                    if (slim)
                    {
                        if (auto* p = rack.parameter(s.id))
                            values.add(s.name + " " + p->getCurrentValueAsText());
                    }
                    else
                        values.add(s.name + " " + (s.chooser ? choosers[k]->valueText() : knobs[k]->valueText()));
                }
            const int hidden = Rack::placesOf(view) - knobsShown;
            const bool open = ! slim;
            // "Amp EG Env 1", "EG Env 2" (WP34); a slot by its card's name, "VA 2", "Saturator" (0.11.0, WP34 bundle 3);
            // WP39: its size first, "folded", "folded by the lane", "normal" or "all settings"
            const auto name = envelopeCard(view) ? view.label + " " + view.typeName : view.label;
            return name + " (" + sizeWords()
                   + (open ? ", " + juce::String(knobsShown) + (knobsShown == 1 ? " knob" : " knobs") : juce::String())
                   + (open && hidden > 0 ? ", " + juce::String(hidden) + " hidden" : juce::String())
                   + (shownKept ? ", size kept" : "")
                   + (view.layerArp < 0 ? juce::String() : ", " + layerArpWords(view)) + (shownOff ? ", off" : "") + "): " + values.joinIntoString(", ")
                   + (screen->liveCurve().has_value() ? "; its screen: the set curve and a thin one in use"
                      : screen->drawsInUse() ? "; its screen: the values in use" : "")
                   + (open ? screen->compressorSays() + screen->envelopeSays() : juce::String()); // WP34: Loop, One Shot
        }

        /** Its names in the map, in the pattern card.<layer>.<slot>[.part]. */
        void registerNames()
        {
            forget();
            named = true;
            // its region's name (WP12): its place, "A · P2 Ladder", "A · G2, empty"; a screen reader hears a new type
            if (const auto title = view.empty ? view.where() + ", empty" : view.where(); title != getTitle())
            {
                setTitle(title);
                if (auto* h = getAccessibilityHandler())
                    h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
            }
            auto& map = rack.map();
            const auto base = view.nameBase();
            map.add(base, *this, [this] { return (view.empty ? juce::String("empty slot, ") : juce::String("card, ")) + says(); });
            if (view.empty)
            {
                map.add(base + ".type", *this, [this] { return "empty slot " + view.named + " (not drawn; a choice by name: " + rack.typeChoices(view).joinIntoString(", ") + ")"; });
                return;
            }
            // 0.25.0 (D604): the side column's smaller arrow went; ".shrink" answers as ".fold" (below), none on Amp EG
            // and EG; ".compact" went with compact (0.12.0)
            if (view.typeId.isNotEmpty())
                map.add(base + ".type", *type, [this] { return "button, the type " + coolsynth::ui::names::shownType(view.section, view.typeName) + " (a click opens the list; or a choice by name)"; });
            if (auto* editor = filterEdit.get()) // 0.33.0: the filter's handle on its picture
                map.add(base + ".picture", *editor, [editor] { return editor->says(); });
            else if (envelopeCard(view)) // 0.33.0 (D661): Amp EG's and EG's picture opens the big screen
                map.add(base + ".picture", *screen, [] { return juce::String("picture, the envelope's curve (a click opens its big screen, where its points and bends edit)"); });
            else if (layerCard(view)) // 0.34.0 (D665): the Layer lane's pictures, their values live
                map.add(base + ".picture", *screen, [this] { return "picture, " + screen->layerSays() + " (a click opens its big screen)"; });
            else if (eqCard(view)) // 0.35.0: the EQ's picture opens its big screen
                map.add(base + ".picture", *screen, [] { return juce::String("picture, the EQ's curve with its four bands' points (a click opens its big screen, where the points edit)"); });
            else if (sampleCard(view)) // 0.35.0 (D667): the Sample's picture opens its big screen
                map.add(base + ".picture", *screen, [] { return juce::String("picture, the recording with its marks (a click opens its big screen, where its flags edit)"); });
            // the side column's "›" (WP39, D545, D546; 0.25.0, D604: the designer's strip, the whole column): what it
            // hides, the settings modulated, with the dot, and those moved from the type's start; ".arrow" and ".more"
            // answer as it (the side tab's names)
            map.add(base + ".grow", *more, [this]
            {
                const int hidden = Rack::placesOf(view) - knobsShown;
                const auto words = juce::String("button, the bigger arrow") // the strip's "›" (its words kept for the tests and the MCP)
                                   + (size == effectsRow::Size::slim ? ": " + sizeWords() + " (a click unfolds the card)"
                                      : ! canGrow() ? ", dimmed: " + sizeWords() + (rack.unfolded().source() == this ? juce::String(" (opened)") : juce::String(" (every setting on the card)"))
                                                    : ": normal, " + juce::String(hidden) + " hidden (a click opens all settings)");
                return words + (hiddenPinned.isEmpty() ? juce::String() : ", pinned: " + hiddenPinned.joinIntoString(", ")) // WP34 bundle 4
                       + (hiddenModulated.isEmpty() ? juce::String() : ", modulated: " + hiddenModulated.joinIntoString(", ") + " (" + dotWords + ")")
                       + (hiddenChanged.isEmpty() ? juce::String() : ", changed from the start: " + hiddenChanged.joinIntoString(", "));
            });
            map.addAlias(base + ".arrow", base + ".grow");
            map.addAlias(base + ".more", base + ".grow");
            map.add(base + ".grow.dot", *dotPart, [this]
            {
                if (size == effectsRow::Size::slim) // 0.29.0 (item 10)
                    return shownDot.has_value() ? "dot, 6 across in the on/off button's middle, in its outline colour: a setting driven by a macro or a modulator ("
                                                      + dotWords + "; read only)"
                                                : juce::String("no dot (nothing drives the folded card's settings)");
                return shownDot.has_value() ? "dot, in the ring colour of " + dotWords + " (a hidden setting modulated; read only)"
                                            : juce::String("no dot (no hidden setting modulated)");
            });
            map.addAlias(base + ".dot", base + ".grow.dot");
            if (view.kind == mainKnobs::Kind::amp) // the Amp card's name answers as Amp EG's for one release (WP34)
                map.addAlias("card." + view.owner + ".AMP", base);
            if (effect())
                map.add(base + ".keep", *keep, [this]
                {
                    return juce::String("Keep this size (the head's menu), ") + (rack.kept(view) ? "on: the card keeps its size (a click lets it go)" : "off (a click keeps the card at its size)");
                });
            if (! slotless(view))
            {
                // Fold under the picture (WP40, D566); 0.25.0 (D604): ".shrink", the smaller arrow's name, answers as it
                // 0.29.0 (item 10): on a folded card the same button reads "Open ›"; ".open" answers as it
                map.add(base + ".fold", *fold, [this]
                {
                    if (size == effectsRow::Size::slim)
                        return "button, Open: " + sizeWords() + " (a click opens the card to its normal size)";
                    return juce::String("button, Fold: ") + sizeWords() + (canShrink() ? juce::String(" (a click folds the card to its head, picture and Open, 68 wide; a click on its picture too, 0.31.0)") : juce::String(" (folded already)"));
                });
                map.addAlias(base + ".shrink", base + ".fold");
                map.addAlias(base + ".open", base + ".fold");
                // the x (WP39, Q2 A): drawn while the pointer is on the card or the card has the focus; its room kept
                map.add(base + ".clear", *clear, [this]
                {
                    return juce::String("button, x: Clear (the slot emptied, one undo step; drawn while the pointer is on the card)")
                           + (! clear->isVisible() ? juce::String(" (no room on this card: Clear in the head's menu, or Delete with the card in hand)")
                              : crossShown ? juce::String(", drawn now") : juce::String(", not drawn now"));
                });
                map.add(base + ".drag", *grip, [this]
                {
                    // 0.35.0: a drag along the lane moves the card to the gap the insertion line marks
                    const auto lane = view.nameBase().upToLastOccurrenceOf(".", true, false);
                    return "the card's head: dragged along its lane, it moves to the gap the insertion line marks, the cards after moving along, one undo step"
                           " (the drag tool, onto " + lane + "<slot> to take its place, or " + lane + "<slot>.before / .after for the gap on that side)";
                });
            }
            if (lampParameter != nullptr)
                map.add(base + ".lamp", *lamp, [this]
                {
                    return juce::String("lamp, ") + (shownOff ? "off: the slot is switched off (a click switches it on)" : "on: the slot plays (a click switches it off)");
                });
            registerKnobNames();
        }

        /** Its knobs' and bars' names (again after the card folds: the unfolded card had them; and when the lane gives it
            another count of knobs). */
        void registerKnobNames()
        {
            auto& map = rack.map();
            forgetKnobNames();
            const auto base = view.nameBase();
            // a folded card has no knobs (WP39); compact's bars are gone
            const std::size_t count = size == effectsRow::Size::slim ? 0 : static_cast<std::size_t>(knobsShown);
            for (std::size_t k = 0; k < count && k < knobs.size(); ++k)
            {
                const auto& s = settingAt(k);
                if (s.id.isEmpty())
                    continue;
                const auto n = base + ".knob." + juce::String(static_cast<int>(k) + 1);
                auto& kn = *knobs[k];
                if (s.chooser)
                {
                    auto& ch = *choosers[k];
                    map.add(n, ch, [&ch] { return ch.says(); });
                }
                else
                    rack.nameMarks(n, kn, placeOf(k), countSpots[k].get());
                map.add(n + ".name", *knobNames[k], [&kn] { return "the name of " + kn.name + " (a click opens its box)"; });
            }
        }

        void forgetKnobNames()
        {
            auto& map = rack.map();
            for (std::size_t k = 0; k < knobs.size(); ++k)
            {
                for (auto* c : std::initializer_list<juce::Component*> { knobs[k].get(), choosers[k].get(), knobNames[k].get(), countSpots[k].get() })
                    map.remove(*c);
                for (auto& part : knobs[k]->parts)
                    map.remove(*part);
            }
            for (std::size_t k = 0; k < 4; ++k)
            {
                for (auto* c : std::initializer_list<juce::Component*> { smallKnobs[k].get(), bars[k].get(), barNames[k].get() })
                    map.remove(*c);
                for (auto& part : smallKnobs[k]->parts)
                    map.remove(*part);
            }
        }

        void forget()
        {
            auto& map = rack.map();
            map.remove(*this);
            forgetKnobNames();
            for (auto* s : { type.get(), more.get(), own.get(), lamp.get(), clear.get(), keep.get(), fold.get() })
                map.remove(*s);
            map.remove(*grip);
            map.remove(*dotPart);
            map.remove(*screen);
            if (filterEdit != nullptr)
                map.remove(*filterEdit);
        }

        [[nodiscard]] RackSpot& typeSpot() { return *type; }

        [[nodiscard]] screens::Picture screenNow()
        {
            (void) screen->refresh();
            return screen->shown();
        }

        /** Its little screen's thin curve in use (0.9.7, WP24 1A), in the screen's box; for tests. */
        [[nodiscard]] std::optional<juce::Path> screenLiveCurve() const { return screen->liveCurve(); }

        /** Where its little screen's mark is now, in the card's pixels (the Amp card's, WP10); for tests. */
        /** Its little screen's place in the card's pixels; for tests. */
        [[nodiscard]] juce::Rectangle<int> screenBoundsNow() const { return screen->getBounds(); }

        [[nodiscard]] std::optional<juce::Point<float>> screenMarkNow() const
        {
            if (const auto at = screen->markNow())
                return *at + screen->getPosition().toFloat();
            return std::nullopt;
        }

    private:
        void pressed()
        {
            if (view.empty)
                return;
            if (effect())
                rack.touchCard(view); // a mouse press anywhere on it touches it (D384)
            rack.selectSlot(view);
        }

        /** Knobs, their names, counts and lists for `count` places. */
        void ensureKnobs(int count)
        {
            while (static_cast<int>(knobs.size()) < count)
            {
                const auto k = knobs.size();
                knobs.push_back(std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), knobSize, false));
                knobs.back()->showsIdle = true; // D404
                knobs.back()->wearRings();      // WP09: room for the second and the lit ring
                choosers.push_back(std::make_unique<RackChooser>(rack));
                knobNames.push_back(std::make_unique<RackSpot>(false));
                countSpots.push_back(std::make_unique<RackSpot>(false));
                countAt.emplace_back();
                countShown.push_back(0);
                for (auto* c : std::initializer_list<juce::Component*> { knobs.back().get(), choosers.back().get(), knobNames.back().get(), countSpots.back().get() })
                {
                    addChildComponent(*c);
                    c->addMouseListener(&watch, false);
                }
                knobNames.back()->onClick = [this, k] { rack.openBox(placeOf(k), *knobs[k]); };
                countSpots.back()->onClick = [this, k] { rack.openBox(placeOf(k), *knobs[k]); }; // as the name (D429)
                // the knob says their words to a screen reader (WP12); its menu opens the box
                knobNames.back()->setAccessible(false);
                countSpots.back()->setAccessible(false);
            }
        }

        /** Its knobs bound to their settings up to `count` (more as the lane gives it more). */
        void bindUpTo(int count)
        {
            for (int k = boundKnobs; k < count && k < static_cast<int>(knobs.size()); ++k)
            {
                const auto i = static_cast<std::size_t>(k);
                const auto& s = settingAt(i);
                rack.bindKnob(*knobs[i], placeOf(i), arcColourOf(rack, view, shownOff));
                choosers[i]->bind(placeOf(i));
                knobNames[i]->setHelpText(view.where() + dot + s.name + dot + "click: modulation");
            }
            boundKnobs = juce::jmax(boundKnobs, juce::jmin(count, static_cast<int>(knobs.size())));
        }

        RackRow& row;
        Rack& rack;
        const int place;
        RackPressWatch watch;
        std::vector<std::unique_ptr<Knob>> knobs;
        std::array<std::unique_ptr<Knob>, 4> smallKnobs; // a very narrow effect card's
        std::array<std::unique_ptr<RackBar>, 4> bars;
        std::array<std::unique_ptr<RackSpot>, 4> barNames;
        std::vector<std::unique_ptr<RackSpot>> knobNames, countSpots;
        std::vector<std::optional<juce::Rectangle<float>>> countAt; // each knob's count, in the row's image (none: not shown)
        std::vector<int> countShown;
        std::vector<std::unique_ptr<RackChooser>> choosers;
        int boundKnobs = 0;
        std::unique_ptr<RackScreen> screen;
        std::unique_ptr<GripSpot> grip;
        std::unique_ptr<RackSpot> type, more, own, lamp, clear, keep; // more: the side column's strip (0.25.0, D604)
        std::unique_ptr<RackSpot> fold; // WP40 (D566): the designer's Fold under the picture; it folds the card
        std::unique_ptr<juce::Component> dotPart; // "N more"'s dot, for the map (WP15 E15): drawn in the kept image, no mouse
        bool named = false;
        int skinShown = -1; // the skin's revision its knobs were bound and its screen set up under
        // 0.33.0 (D661): a filter's handle on its picture's curve, and its knobs outlined while it is dragged
        std::unique_ptr<pictureEdit::FilterEditor> filterEdit;
        std::unique_ptr<pictureEdit::FollowRings> rings;
        juce::String filterIds;

    public:
        [[nodiscard]] pictureEdit::FilterEditor* filterHandle() const noexcept { return filterEdit.get(); }
        [[nodiscard]] const pictureEdit::FollowRings* filterRings() const noexcept { return rings.get(); }

    private:
        /** The filter's handle over its picture while the card is open and its type has a cutoff (Ladder, SVF, Diode). */
        void placeFilterHandle(bool open)
        {
            juce::String cutoff, resonance;
            if (open && ! view.empty && view.kind == mainKnobs::Kind::filter && (view.typeName == "Ladder" || view.typeName == "SVF" || view.typeName == "Diode"))
                for (int i = 0; i < Rack::placesOf(view); ++i)
                {
                    const auto s = settingAt(static_cast<std::size_t>(i));
                    if (s.name == "Cutoff")
                        cutoff = s.id;
                    else if (s.name == "Resonance" || s.name == "Res")
                        resonance = s.id;
                }
            if (cutoff.isEmpty() || resonance.isEmpty())
            {
                if (filterEdit != nullptr)
                {
                    rack.map().remove(*filterEdit);
                    filterEdit.reset();
                }
                filterIds.clear();
                if (rings != nullptr)
                    rings->show({}, {});
                return;
            }
            if (rings == nullptr)
            {
                rings = std::make_unique<pictureEdit::FollowRings>();
                addChildComponent(*rings);
            }
            if (filterEdit == nullptr || filterIds != cutoff + "|" + resonance)
            {
                if (filterEdit != nullptr)
                    rack.map().remove(*filterEdit);
                pictureEdit::Context c;
                c.parameter = [this](const juce::String& id) { return rack.parameter(id); };
                c.skin = [this]() -> const kit::Skin& { return rack.skin(); };
                c.follow = [this](const juce::StringArray& ids)
                {
                    const auto dialOf = [](const juce::Component& k)
                    {
                        const auto& knob = static_cast<const Knob&>(k);
                        const auto geo = kit::knobGeometry(knob.look());
                        return juce::Rectangle<float>(2.0f * geo.outer, 2.0f * geo.outer).withCentre(knob.centre());
                    };
                    std::vector<Knob*> shownKnobs;
                    for (auto& k : knobs)
                        shownKnobs.push_back(k.get());
                    rings->show(pictureEdit::dialsOf(shownKnobs, ids, *this, dialOf), rack.skin().colours.filter);
                };
                c.where = view.where();
                filterEdit = std::make_unique<pictureEdit::FilterEditor>(std::move(c), false, cutoff, resonance, [this] { return screen->shown().line; });
                filterEdit->addMouseListener(&watch, false);
                addAndMakeVisible(*filterEdit);
                filterIds = cutoff + "|" + resonance;
            }
            filterEdit->setPicture(screen->getBounds());
            filterEdit->setVisible(true);
            filterEdit->toFront(false);
            rings->toFront(false);
            if (named)
            {
                auto* editor = filterEdit.get();
                rack.map().add(view.nameBase() + ".picture", *editor, [editor] { return editor->says(); });
            }
        }
    };

    /** A lane's name strip (WP29's lane()): a click folds every card of its lane, or unfolds them all when all are
        folded (WP39; before it compacted the row, or folded the effects row to a line). `master`: the Master effects
        lane's strip (WP38) in the effects row. */
    class RackRow::Label final : public juce::Component, public Clickable
    {
    public:
        explicit Label(RackRow& r, bool m = false) : master(m), row(r)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus(true); // WP12: Return and Space as a click
            setTitle("Fold all");
        }

        const bool master;

        void click() override { row.rack.foldLane(row.which, master); }

        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** Lit while the pointer or the keys' focus is on it (WP15 E15): its words in the lettering's ink (on Ice its tab
            ringed in it), as a button lights under the pointer; the board says where the pointer is (Rack::pointAt). */
        void setLit(bool now)
        {
            if (now == lit)
                return;
            lit = now;
            row.rack.repaints().ask(*this);
        }
        [[nodiscard]] bool isLit() const noexcept { return lit; }

        void paint(juce::Graphics& g) override
        {
            if (! lit)
                return;
            const auto& skin = row.rack.skin();
            if (master)
            {
                // 0.29.0 (the designer's note of 20 December, item 9): "Master fx"
                laneLabel(g, skin, "Master fx", getLocalBounds().toFloat(), row.rack.sectionColour(mainKnobs::Kind::effect), skin.colours.ink, true, true,
                          ! row.anyOn(6, 12));
                return;
            }
            if (row.which == 3)
            {
                layerTag(g, skin, row.shownLabel, getLocalBounds().toFloat(), true); // 0.34.0: the picked layer's pale blue
                return;
            }
            laneLabel(g, skin, row.shownLabel, getLocalBounds().toFloat(), row.rack.sectionColour(row.which == 0 ? mainKnobs::Kind::source : row.which == 1 ? mainKnobs::Kind::filter
                                                                                                  : row.which == 3 ? mainKnobs::Kind::layer : mainKnobs::Kind::effect),
                      skin.colours.ink, true, true, row.stripIdle()); // WP37: the joined strip, grey or not, ringed
        }

        /** To a screen reader (WP12): the sources' and filters' "Compact all" a switch, the effects row's a fold. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            const auto press = [this] { click(); };
            // WP39: a switch, on while every card of its lane is folded
            return focus::switchHandler(*this, [this] { return row.rack.laneFolded(row.which, master); }, press);
        }

    private:
        RackRow& row;
        bool lit = false;
    };

    /** A "+" tile (WP29): 40 wide and dashed in its section's colour at the end of a row's cards, or one wide tile with
        its words in an empty row ("+ Add a filter or shaper"), an empty layer ("+ Add a source to start Layer B"), an
        empty group of effects. A click opens today's type menu at the "+" (fork 2 A); a choice by name fills the
        group's first empty slot, one undo step. Drawn in its row's kept image. */
    class RackRow::Add final : public juce::Component, public Clickable, public Choosable
    {
    public:
        Add(RackRow& r, bool m) : master(m), row(r)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus(true); // WP12: Return and Space as a click
        }

        const bool master;          // the master's effects' "+"
        juce::Rectangle<float> area; // in its row
        juce::String words;          // a wide tile's words; empty: "+"
        juce::String name;           // its name in the map

        void click() override { row.rack.showAddMenu(row.which, master, *this, name + ".menu"); }
        [[nodiscard]] juce::StringArray choices() const override { return row.rack.addChoices(row.which, master); }
        bool choose(const juce::String& choice, juce::String& said) override { return row.rack.addType(row.which, master, choice, said); }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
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

        /** What it adds, in words: "Add a source to Layer A", "Add a master effect". */
        [[nodiscard]] juce::String purpose() const
        {
            const juce::String layerWords = "Layer " + juce::String(row.rack.layer() == 1 ? "B" : "A");
            return row.which == 0 ? "Add a source to " + layerWords : row.which == 1 ? "Add a filter or shaper to " + layerWords
                 : master ? juce::String("Add a master effect") : "Add an effect to " + layerWords;
        }

    private:
        RackRow& row;
    };

    /** The combine block (WP34 "The combine block", D520; 0.25.0, D604: the designer's newest block): 60 by 97, pink
        with a mode on, grey at Off, between two source cards, the link of G2 or G3 with the slot right before it. The
        on/off dot at its top left; Amount, a 39 knob, its value under it, no name; the dark foot with the mode and "→"
        ("FM →"; a click steps through the modes the type uses, never Off; the wheel too; a right click its menu). The
        plate, the dot, the foot, the word and Amount's dial are in the row's kept image; the knob paints its moving
        parts and its value. To a screen reader a group, "Combine, VA 2 with VA 1". */
    class RackRow::Combine final : public juce::Component
    {
    public:
        Combine(RackRow& r, int slotIndex) : row(r), rack(r.rack), slot(slotIndex)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setInterceptsMouseClicks(false, true); // only its dot, its word and its knob take the mouse
            setFocusContainerType(FocusContainerType::focusContainer);
            power = std::make_unique<RackSpot>();
            mode = std::make_unique<RackSpot>();
            addAndMakeVisible(*power);
            addAndMakeVisible(*mode);
            power->setTitle("On");
            power->kind = RackSpot::Kind::toggle;
            power->on = [this] { return shownMode != "Off"; };
            power->onClick = [this] { toggle(); };
            mode->setTitle("Mode");
            mode->kind = RackSpot::Kind::chooser;
            mode->value = [this] { return shownMode; };
            mode->onClick = [this] { setMode(stepped(modeNow(), true)); };
            mode->onMenu = [this] { showMenu(); };
            mode->onWheel = [this](const juce::MouseWheelDetails& wheel) { turn(wheel); };
            mode->listChoices = [this] { return choicesNow(); };
            mode->pick = [this](const juce::String& choice, juce::String& said)
            {
                const auto allowed = choicesNow();
                const int i = allowed.indexOf(choice.trim(), true);
                if (i < 0)
                {
                    said = "choose one of: " + allowed.joinIntoString(", ");
                    return false;
                }
                setMode(allowed[i]);
                said = "Combine " + allowed[i];
                return true;
            };
            amount = std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), amountSize, false); // 0.25.0: his 39
            amount->showsIdle = true; // D404: pale at Off, Sync, Live and a mode the type does not use
            amount->wearRings();
            addChildComponent(*amount);
            // its cap's shadow reaches past the block's 22 either side (0.11.0 bundle 3 for the rings then; WP36: one
            // ring of 19.4, the shadow wider at the lower right): the block and Amount paint unclipped, so it shows whole in the gaps
            // beside it, while the block keeps its 44 for the map and the mouse (a press past the block's edge never
            // reaches Amount); Repaints asks the row to repaint Amount's whole area (Repaints.h)
            setPaintingIsUnclipped(true);
            amount->setPaintingIsUnclipped(true);
            loadsSeen = rack.processor().loadsMade();
        }

        ~Combine() override { forget(); }

        juce::Rectangle<float> area; // in its row
        CardView view;               // the card after it: G2 or G3
        juce::String before;         // the card before it, as its head names it: "VA 1"
        int skinShown = -1;          // the skin's revision Amount was bound under

        /** Its cards: `v` the one after it, `beforeLabel` the one before; true when that changed. */
        bool show(const CardView& v, const juce::String& beforeLabel)
        {
            // another look binds Amount again, its band in the new Sources colour (0.11.0 repair)
            if (v == view && beforeLabel == before && named && skinShown == rack.skin().revision)
                return false;
            const bool rename = ! named || v.nameBase() != view.nameBase();
            skinShown = rack.skin().revision;
            view = v;
            before = beforeLabel;
            const auto prefix = view.typeId.upToLastOccurrenceOf(".", false, false); // "pA.g2"
            combineParameter = dynamic_cast<juce::AudioParameterChoice*>(rack.parameter(prefix + ".combine"));
            rack.bindKnob(*amount, amountPlace(), rack.sectionColour(mainKnobs::Kind::source));
            const auto title = "Combine, " + labelOf(view) + " with " + before;
            if (title != getTitle())
            {
                setTitle(title);
                if (auto* h = getAccessibilityHandler())
                    h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
            }
            if (rename)
                registerNames();
            (void) readWords();
            return true;
        }

        /** Its place in the row. True when it moved. 0.22.0: its compact form (the head alone, Amount hidden), unused
            since WP39, went. */
        bool layOut(juce::Rectangle<float> where)
        {
            const bool changed = where != area || ! isVisible();
            area = where;
            setBounds(whole(area));
            const auto o = area.getPosition() - getPosition().toFloat();
            power->setBounds(whole(juce::Rectangle<float>(18.0f, 18.0f).withCentre(dotCentre) + o));
            mode->setBounds(whole(footArea + o)); // 0.25.0 (D604): the dark foot cycles the mode
            // 0.25.0 (D604, the designer's block): the dial 39 across, its top at 23 on the block's middle; its value on
            // the line 62 to 74 under it, no name; what takes the mouse the dial and the value
            amount->placement.reset();
            amount->place(whole(Knob::boxOf({ (combineWidth - amountSize) * 0.5f, amountTop }, amountSize) + o)); // WP36: its rest dot's .mod placed by the knob
            {
                const auto c = amount->centre(); // the dial's middle in the knob's own pixels
                Knob::Placement at;
                at.centre = c;
                at.number = { c.x - combineWidth * 0.5f, c.y + (valueTop - amountTop - amountSize * 0.5f), combineWidth, valueHeight };
                at.hit = juce::Rectangle<float>(amountSize, amountSize).withCentre(c).getUnion(at.number.withSizeKeepingCentre(amountSize, valueHeight));
                amount->placement = at;
            }
            amount->setVisible(true);
            if (named && rack.map().find(nameBase() + ".amount") != amount.get())
                nameAmount();
            setVisible(true);
            return changed;
        }

        /** Hidden: no block before this card now; its names go. */
        void hide()
        {
            if (! isVisible() && ! named)
                return;
            setVisible(false);
            forget();
        }

        /** Reads the mode and Amount; true when its still part changed (the row is made again). */
        void readValues()
        {
            if (! isVisible())
                return;
            if (amount->isVisible())
            {
                const bool moved = amount->refresh();
                if (rack.ringKnob(*amount) && ! moved)
                    rack.repaints().ask(*amount);
            }
            bool changed = readWords();
            changed = amount->takeIdleChange() || changed;
            if (changed)
                row.remake();
        }

        void showLive(const sv3::LiveFrame& frame)
        {
            if (isVisible() && amount->isVisible() && amount->parameter() != nullptr)
                (void) amount->setLive(rack.liveValueOf(*amount->parameter(), frame));
        }

        /** Its still parts, into its row's image (in the row's coordinates). */
        void paintStill(juce::Graphics& g) const
        {
            const auto& skin = rack.skin();
            const auto& p = skin.colours;
            // 0.13.2 (D566): the designer's combineFill with a mode on, combineOffFill at Off; 0.25.0 (D604): 8 round,
            // as his block
            kit::drawPlate(g, skin, area, false, false, shownMode != "Off" ? p.combineFill : p.combineOffFill, plateCorner);
            kit::drawPowerDot(g, skin, area.getPosition() + dotCentre, shownMode != "Off", rack.sectionColour(mainKnobs::Kind::source));
            if (amount->isVisible())
            {
                // the dial alone, pale when idle (D404); no name under it (the designer's block letters only the value)
                const auto at = amount->getBounds().toFloat() + getPosition().toFloat();
                if (amount->idle())
                    g.beginTransparencyLayer(Knob::idleOpacity);
                kit::drawKnobStill(g, skin, at.getPosition() + amount->centre(), amount->look());
                if (amount->idle())
                    g.endTransparencyLayer();
            }
            // 0.25.0 (D604): the dark foot, the block's 20 at its bottom inside its round corners (his #141b20, the
            // light look's well; Fresh's well), the mode and "→" in his #f4f8fa (labelFill in both looks), Inter
            // SemiBold 10; Off, or a mode that does nothing here, in wellDim (WP34)
            const auto foot = footArea + area.getPosition();
            kit::noteDrawn("foot", foot, footWords());
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(whole(foot));
                g.setColour(p.well);
                g.fillRoundedRectangle(area, plateCorner);
            }
            letter(g, wordFont(), shownPale ? p.wellDim : p.labelFill, footWords(), foot.getX(), foot.getCentreY(), foot.getWidth(), juce::Justification::centred);
            // D605: in hand (a link of the chain clicked), the card in hand's ink frame, 2 wide inside its plate (as
            // paintKnobsMark draws a card's), its 8 round less 1
            if (handShown)
            {
                g.setColour(p.ink);
                g.drawRoundedRectangle(area.reduced(1.0f), plateCorner - 1.0f, 2.0f);
                kit::noteDrawn("outline", area, "in hand");
            }
        }

        /** D605: whether it is in hand (Rack::holdsCombine) as drawn; true when that changed (the row is made again). */
        bool readHand()
        {
            const bool held = isVisible() && rack.holdsCombine(view.layer, slot);
            if (held == handShown)
                return false;
            handShown = held;
            return true;
        }

        /** Its part of the row's line for read_screen: "[Sync, Amount 50 % idle]", "[Ring 40 %]", "[Off]". */
        [[nodiscard]] juce::String says() const
        {
            if (shownMode == "Off")
                return "[Off]";
            const auto word = shownMode + (shownWhy.isNotEmpty() ? " (" + shownWhy + ")" : juce::String());
            if (amount->idle())
                return "[" + word + ", Amount " + amount->valueText() + " idle]";
            return "[" + word + " " + amount->valueText() + "]";
        }

        [[nodiscard]] juce::String nameBase() const { return view.nameBase() + ".combine"; }
        [[nodiscard]] Knob& amountKnob() { return *amount; }
        /** Combine, when `part` is its mode word (pick mode and the pin drag, WP34 q1); null for any other part. */
        [[nodiscard]] juce::RangedAudioParameter* modeSetting(const juce::Component* part) const { return part == mode.get() ? combineParameter : nullptr; }
        /** q2b A (WP34): whether it shows `id`, its Combine or its Amount. */
        [[nodiscard]] bool holds(const juce::String& id) const
        {
            const auto prefix = view.typeId.upToLastOccurrenceOf(".", false, false); // "pA.g2"
            return prefix.isNotEmpty() && (id == prefix + ".combine" || id == prefix + ".amount");
        }
        /** The slot after it: 1 for G2, 2 for G3. */
        [[nodiscard]] int slotAfter() const noexcept { return slot; }

        /** A group to a screen reader (WP12, WP34): "Combine, VA 2 with VA 1", holding the dot, the mode and Amount. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
        }

    private:
        // 0.25.0 (D604, the designer's block, Consolidate.dc.html line 250 on): the power dot 12 across at 8, 9; the dial
        // 39 across from 23 on the middle; its value on the line 62 to 74; the dark foot the bottom 20, the mode cycled
        // by a click on it; 8 round
        static inline const juce::Point<float> dotCentre { 14.0f, 15.0f };
        static inline const juce::Rectangle<float> footArea { 0.0f, cardHeight - 20.0f, combineWidth, 20.0f };
        static constexpr float amountSize = 39.0f, amountTop = 23.0f, valueTop = 62.0f, valueHeight = 12.0f, plateCorner = 8.0f;
        static juce::Font wordFont() { return kit::cssFont(kit::Face::labelBold, 10.0f, 0.0f); } // his Inter 600 10
        /** The foot's words: "FM →", "Off" (the designer's mode and arrow). */
        [[nodiscard]] juce::String footWords() const { return shownMode == "Off" ? shownMode : shownMode + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92")); }
        enum MenuRow { pinRow = 50, unpinRow = 51, pinFirst = 100 };

        [[nodiscard]] static juce::String labelOf(const CardView& v) { return v.label.isNotEmpty() ? v.label : v.typeName; }
        [[nodiscard]] juce::String head() const { return view.owner + dot + labelOf(view); } // "A · VA 2"
        [[nodiscard]] Place amountPlace() const
        {
            return { mainKnobs::Setting { view.typeId.upToLastOccurrenceOf(".", false, false) + ".amount", "Amount" }, view.where() };
        }
        [[nodiscard]] juce::String modeNow() const { return combineParameter != nullptr ? combineParameter->getCurrentChoiceName() : juce::String("Off"); }
        [[nodiscard]] juce::StringArray modes() const { return coolsynth::ui::combine::modesOf(view.typeName); }
        [[nodiscard]] juce::StringArray choicesNow() const
        {
            juce::StringArray c { "Off" };
            c.addArray(modes());
            return c;
        }
        [[nodiscard]] std::size_t layerIndex() const { return view.layer == 1 ? 1u : 0u; }

        /** A load forgets the modes the dot turned off (WP34: after a load, the type's first mode). */
        void forgetAfterLoad()
        {
            if (const auto loads = rack.processor().loadsMade(); loads != loadsSeen)
            {
                loadsSeen = loads;
                remembered = {};
            }
        }

        /** What the dot turns on to: the mode last set this session for the slot, if the type uses it, else its first. */
        [[nodiscard]] juce::String onMode()
        {
            forgetAfterLoad();
            const auto& kept = remembered[layerIndex()];
            return modes().contains(kept) ? kept : modes()[0];
        }

        /** The mode one step on (`forward`) or back from `from` among the type's; from Off, the dot's. */
        [[nodiscard]] juce::String stepped(const juce::String& from, bool forward)
        {
            if (from == "Off")
                return onMode();
            return forward ? coolsynth::ui::combine::nextOf(view.typeName, from) : coolsynth::ui::combine::previousOf(view.typeName, from);
        }

        /** Sets the mode, one undo step; the mode it leaves for Off, or the one it sets, kept for the dot. */
        void setMode(const juce::String& to)
        {
            const int index = coolsynth::ui::combine::modeNames().indexOf(to);
            const auto from = modeNow();
            if (combineParameter == nullptr || index < 0 || to == from)
                return;
            forgetAfterLoad();
            remembered[layerIndex()] = to != "Off" ? to : from;
            auto* p = combineParameter;
            rack.processor().performUndoableEdit(view.where() + dot + "Combine " + to, [p, index]
            {
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(index)));
            });
            if (readWords())
                row.remake();
        }

        void toggle() { setMode(modeNow() == "Off" ? onMode() : juce::String("Off")); }

        /** The wheel (WP34): a notch down the next mode, up the one before; never Off. Steps close together are one
            undo step, as a knob's (InterfaceModel::nudge). */
        void turn(const juce::MouseWheelDetails& wheel)
        {
            // a notched wheel: a step a turn whatever its size; a smooth one adds up to whole notches
            const int notches = wheel.isSmooth ? Knob::wheelNotches(wheel, wheelSum) : (wheel.deltaY < 0.0f ? -1 : wheel.deltaY > 0.0f ? 1 : 0);
            if (notches == 0 || combineParameter == nullptr)
                return;
            auto to = modeNow();
            for (int i = 0; i < std::abs(notches); ++i)
                to = stepped(to, notches < 0);
            const int index = coolsynth::ui::combine::modeNames().indexOf(to);
            if (index < 0 || to == modeNow())
                return;
            forgetAfterLoad();
            remembered[layerIndex()] = to;
            rack.processor().setAsJoinedStep(*combineParameter, combineParameter->convertTo0to1(static_cast<float>(index)),
                                             coolsynth::ui::InterfaceModel::nudgeJoinMilliseconds);
            if (readWords())
                row.remake();
        }

        /** Its menu (WP34): Off and the type's modes, the one in use ticked; then Pin to knob (a choice can be pinned,
            SynthAudioProcessor::canPin) and Unpin while it is pinned. One undo step each. */
        void showMenu()
        {
            if (combineParameter == nullptr)
                return;
            const auto id = combineParameter->getParameterID();
            Menu::Spec spec;
            spec.head = head() + dot + "Combine";
            spec.mapName = nameBase() + ".mode.menu";
            spec.columns.push_back({});
            auto& items = spec.columns.front().items;
            const auto now = modeNow();
            for (const auto& m : choicesNow())
            {
                Menu::Item i;
                i.text = m;
                i.id = coolsynth::ui::combine::modeNames().indexOf(m) + 1;
                i.lens = true;
                i.ticked = m == now;
                items.push_back(i);
            }
            int pinnedOn = 0;
            if (rack.processor().canPin(id))
            {
                pinnedOn = rack.model().pinnedKnobOf(id);
                Menu::Item rule;
                rule.kind = Menu::Item::Kind::separator;
                items.push_back(rule);
                Menu::Item pin;
                pin.text = "Pin to knob";
                pin.id = pinRow;
                pin.name = "pin";
                pin.lens = true; // a lens as the mode rows have (0.11.0, WP34 bundle 4)
                for (int k = 1; k <= sv3::macroCount; ++k)
                {
                    Menu::Item r;
                    r.text = rack.model().pinRowWords(k, id); // "pinned here ✓" picks nothing
                    r.id = pinFirst + k - 1;
                    r.name = juce::String(k);
                    pin.children.push_back(r);
                }
                items.push_back(pin);
                if (pinnedOn > 0)
                {
                    Menu::Item unpin;
                    unpin.text = "Unpin from knob " + juce::String(pinnedOn);
                    unpin.id = unpinRow;
                    unpin.name = "unpin";
                    items.push_back(unpin);
                }
            }
            Menu::showFor(*mode, std::move(spec), [safe = juce::Component::SafePointer<Combine>(this), id, pinnedOn](int chosen)
            {
                if (safe == nullptr || chosen == 0)
                    return;
                auto& rack = safe->rack;
                if (chosen >= 1 && chosen <= coolsynth::ui::combine::modeNames().size())
                    safe->setMode(coolsynth::ui::combine::modeNames()[chosen - 1]);
                else if (chosen >= pinFirst && chosen < pinFirst + sv3::macroCount)
                {
                    // one undo step that replaces whatever the knob held (WP31, as the knob menu's)
                    const int knob = chosen - pinFirst + 1;
                    if (knob != pinnedOn)
                    {
                        rack.processor().pinToKnob(id, knob - 1);
                        rack.model().say("Combine pinned to knob " + juce::String(knob));
                    }
                }
                else if (chosen == unpinRow && pinnedOn > 0)
                {
                    rack.processor().unpinKnob(pinnedOn - 1);
                    rack.model().say(undoNotice::of("Combine unpinned from knob " + juce::String(pinnedOn)));
                }
            });
        }

        /** Reads the mode, the word's paleness and the hints; true when the kept image's part changed. */
        bool readWords()
        {
            const auto now = modeNow();
            const bool missing = now != "Off" && ! modes().contains(now);
            // the word pale at Off and wherever the mode does nothing with the source before it: a mode the type does
            // not use, the slot before empty or off, Sync with no wrap track before it, FM at Amount 0, a second Grain
            // on Live (IdleRules, through combine::idleWhy, the rule the chain reads: the word pale where it reads "+")
            auto idleWhy = missing ? view.typeName + " has no " + now
                                   : combineParameter != nullptr ? rack.model().idleReason(combineParameter->getParameterID()) : juce::String();
            // a VA's Ring and AM with nothing before it still scale its level by Amount (VaGenerator), so Amount stays live
            if (idleWhy.isNotEmpty() && ! missing && view.typeName == "VA" && (now == "Ring" || now == "AM")
                && rack.model().idleReason(amountPlace().setting.id).isEmpty())
                idleWhy << ", Amount still sets its level";
            const bool pale = now == "Off" || idleWhy.isNotEmpty();
            const bool changed = now != shownMode || pale != shownPale;
            shownMode = now;
            shownPale = pale;
            shownWhy = now == "Off" ? juce::String() : idleWhy;
            const auto next = stepped(now, true);
            const auto with = (now == "Off" ? juce::String("Combine: Off") : "Combine: " + now + " with " + before);
            const auto wordHint = head() + dot + with + (idleWhy.isNotEmpty() ? dot + "idle: " + idleWhy : juce::String())
                                  + dot + "click: " + next + dot + "right-click: menu";
            if (mode->getHelpText() != wordHint)
                mode->setHelpText(wordHint);
            const auto dotHint = head() + dot + (now == "Off" ? "Combine: off" + dot + "click: on (" + onMode() + ")" : "Combine: on" + dot + "click: off");
            if (power->getHelpText() != dotHint)
                power->setHelpText(dotHint);
            if (getHelpText() != head() + dot + with)
                setHelpText(head() + dot + with);
            return changed;
        }

        /** Its names in the map: card.A.G2.combine and its .power, .mode and .amount (with its rings and menu). */
        void registerNames()
        {
            forget();
            named = true;
            auto& map = rack.map();
            const auto base = nameBase();
            map.add(base, *this, [this]
            {
                const auto now = modeNow();
                const auto why = rack.model().idleReason(view.typeId.upToLastOccurrenceOf(".", false, false) + ".amount");
                juce::String line = "combine block, " + now + " with " + before;
                if (shownWhy.isNotEmpty()) // the rule the chain reads: idle here, "+" there (0.11.0 bundle 3)
                    line << ", the mode idle: " << shownWhy;
                line << ", Amount " << amount->valueText() << (amount->idle() ? " idle" + (why.isNotEmpty() ? " (" + why + ")" : juce::String()) : juce::String());
                if (rack.holdsCombine(view.layer, slot)) // D605: a link of the chain clicked
                    line << ", the card in hand (framed in the ink)";
                line << " (a click on .mode steps to " << stepped(now, true) << "; .power turns it " << (now == "Off" ? "on" : "off")
                     << "; .mode takes a choice by name: " << choicesNow().joinIntoString(", ") << ")";
                return line;
            });
            map.add(base + ".power", *power, [this]
            {
                return shownMode == "Off" ? "power dot, off (a click turns it on to " + onMode() + ")" : juce::String("power dot, on (a click turns it off)");
            });
            map.add(base + ".mode", *mode, [this]
            {
                return "the mode on the dark foot, " + footWords() + (shownPale ? juce::String(" (pale)") : juce::String())
                       + " (a click steps to " + stepped(shownMode, true) + "; the wheel steps; a right click opens its menu; or a choice by name: "
                       + choicesNow().joinIntoString(", ") + ")";
            });
            nameAmount();
        }

        void nameAmount() { rack.nameMarks(nameBase() + ".amount", *amount, amountPlace(), nullptr); }

        void forget()
        {
            auto& map = rack.map();
            for (auto* c : std::initializer_list<juce::Component*> { this, power.get(), mode.get(), amount.get() })
                map.remove(*c);
            for (auto& part : amount->parts)
                map.remove(*part);
            named = false;
        }

        RackRow& row;
        Rack& rack;
        const int slot; // 1 for G2, 2 for G3
        std::unique_ptr<RackSpot> power, mode;
        std::unique_ptr<Knob> amount;
        juce::AudioParameterChoice* combineParameter = nullptr;
        juce::String shownMode { "Off" };
        bool shownPale = true, named = false;
        bool handShown = false; // D605: drawn as the card in hand (a link of the chain clicked)
        juce::String shownWhy; // why the mode does nothing with the source before it, as the word's hint says
        float wheelSum = 0.0f;
        // the mode the dot turns on to, per layer, this session; forgotten at a load
        std::array<juce::String, 2> remembered;
        std::uint32_t loadsSeen = 0;
    };

    // ---- A row -----------------------------------------------------------------------------------------------------

    RackRow::RackRow(Context c, Rack& r, int row) : Section(std::move(c)), rack(r), which(row)
    {
        const int count = row == 2 ? 12 : row == 3 ? 6 : 4; // 0.34.0: the Layer lane's fifth, one layer's whole screen (never in the lane); 0.35.0: its sixth, a modulator's big screen
        for (int i = 0; i < count; ++i)
        {
            cards.push_back(std::make_unique<Card>(*this, i));
            addChildComponent(*cards.back());
        }
        label = std::make_unique<Label>(*this);
        addAndMakeVisible(*label);
        if (row == 0)
            for (std::size_t i = 0; i < combines.size(); ++i)
            {
                combines[i] = std::make_unique<Combine>(*this, static_cast<int>(i) + 1); // before G2, before G3
                addChildComponent(*combines[i]);
            }
        for (std::size_t i = 0; i < (row == 2 ? 2u : row == 3 ? 0u : 1u); ++i) // 0.34.0: the Layer lane has no "+"
        {
            adds[i] = std::make_unique<Add>(*this, i == 1);
            addChildComponent(*adds[i]);
        }
        static const char* const rowNames[] { "Sources", "Filters", "Effects", "Layer" };
        nameRegion(rowNames[juce::jlimit(0, 3, row)]); // a region to a screen reader (WP12)
        if (row == 2)
        {
            masterLabel = std::make_unique<Label>(*this, true);
            masterLabel->setHelpText("Master effects: shared by both layers");
            addChildComponent(*masterLabel);
        }
    }

    RackRow::~RackRow()
    {
        rack.map().remove(*label);
        for (auto& a : adds)
            if (a != nullptr)
                rack.map().remove(*a);
        for (auto& c : combines)
            c.reset();
        cards.clear();
    }

    void RackRow::place(float top, float height)
    {
        // WP29: the lane from the row's top, `height` high; its cards (`top`) 4 under it; its label 16 wide at x 20.
        // WP39: compact went; a lane keeps its height whatever its cards' sizes. 0.22.0: the effects row's fold to a
        // line, unreachable since WP39, went
        // 0.33.0 (D656): a row taller than its cards' lane holds them on its middle (whole pixels, the odd one under)
        // 0.34.0 (D666): 4 of the lane over and under its cards; the Layer lane's cards 91 (D665)
        const float cardsHigh = which == 3 ? layerCardHeight : cardHeight;
        laneTopY = top - laneTopPad;
        top += std::floor((height - (cardsHigh + 2.0f * laneTopPad)) * 0.5f);
        rowTop = top;
        rowHeight = height;
        bool changed = false;
        const int layer = rack.layer();
        const juce::String l = layer == 1 ? "B" : "A";
        const auto laneHint = [this](bool master)
        {
            // WP39: the strip folds every card of its lane, or unfolds them all when all are folded
            return juce::String(rack.laneFolded(which, master) ? "click: unfold all" : "click: fold all");
        };
        if (which == 2)
        {
            // WP37: the strip joined to the lane, its whole height, is the label's click spot
            label->setBounds(whole({ laneLeft, laneTopY, stripWidth, height }));
            label->setHelpText("Layer " + l + " effects" + dot + laneHint(false));
            masterLabel->setHelpText("Master effects: shared by both layers" + dot + laneHint(true));
        }
        else if (which == 3)
        {
            label->setBounds(whole({ laneLeft, laneTopY, stripWidth, height }));
            label->setHelpText("Layer " + l + dot + "the layer picked in the strip: its output, range and voices, and both layers' split");
        }
        else
        {
            label->setBounds(whole({ laneLeft, laneTopY, stripWidth, height }));
            label->setHelpText(juce::String(which == 0 ? "Sources" : "Filters") + dot + laneHint(false));
        }
        const auto names = juce::StringArray { "sources", "filters", "effects", "layer" };
        rack.map().remove(*label); // the other layer's name goes
        const auto stripWords = [this](Label& strip)
        {
            // a button (WP15 E15): lit while the pointer or the keys' focus is on it; WP37: the strip's colour, the
            // lane's or grey with nothing in the lane on; WP39: what a click does
            const bool idle = strip.master ? ! anyOn(6, 12) : stripIdle();
            return juce::String("lane strip, a button: ") + (rack.laneFolded(which, strip.master) ? "every card folded (a click unfolds them all)" : "a click folds every card of the lane")
                   + (strip.isLit() ? juce::String(", lit (the pointer on it)") : juce::String())
                   + (idle ? ", its strip grey (nothing in the lane on)" : ", its strip in the lane's colour");
        };
        if (which == 3) // 0.34.0 (D665): the Layer lane, one name for either layer
            rack.map().add("lane.layer", *label, [this]
            {
                juce::StringArray shown;
                for (const auto& c : cards)
                    if (c->isVisible() && ! c->view.empty)
                        shown.add(c->view.label);
                return "lane, " + shownLabel + ": " + shown.joinIntoString(", ") + " (its cards layer.output, layer.range, layer.voices, layer.layers)";
            });
        else
            rack.map().add("rack." + l + "." + names[which], *label, [this, stripWords] { return stripWords(*label); });
        if (which == 2)
        {
            rack.map().remove(*masterLabel);
            rack.map().add("rack.M.effects", *masterLabel, [this, stripWords] { return stripWords(*masterLabel); });
        }

        // the "+" tiles: placed where the row has one, else hidden and their names gone
        std::array<bool, 2> addShown {};
        const auto placeAdd = [&](std::size_t i, juce::Rectangle<float> r, const juce::String& words, const juce::String& name)
        {
            auto& a = *adds[i];
            changed = changed || r != a.area || words != a.words || ! a.isVisible();
            a.area = r;
            a.words = words;
            a.setBounds(whole(r));
            a.setVisible(true);
            a.setTitle(a.purpose());
            a.setHelpText(a.purpose() + dot + "click: the types");
            addShown[i] = true;
            if (name != a.name || rack.map().find(name) != &a)
            {
                rack.map().remove(a);
                a.name = name;
                rack.map().add(name, a, [&a]
                {
                    return "button, " + (a.words.isNotEmpty() ? a.words : juce::String("+")) + " (" + a.purpose()
                           + ": a click opens the types at the \"+\"; or a choice by name: " + a.choices().joinIntoString(", ") + ")";
                });
            }
        };
        const auto hideAdds = [&]
        {
            for (std::size_t i = 0; i < adds.size(); ++i)
                if (adds[i] != nullptr && ! addShown[i])
                {
                    changed = changed || adds[i]->isVisible();
                    adds[i]->setVisible(false);
                    rack.map().remove(*adds[i]);
                    adds[i]->name.clear();
                }
        };

        if (which == 3)
        {
            // 0.34.0 (D665, the drawing low-row-2-2026-12-23): the Layer lane's cards from the cards' left, 6 apart: Output,
            // Range, Voices, Layers (Range and Layers with two layers only); each at its held size, else the drawing's (3,
            // 4, 4, 3 knobs: 263, 317, 317, 263), every card with its side column; over the lane's room the others step
            // down a knob at a time (the card touched last keeps its own), never folded
            std::vector<Card*> filled;
            for (auto& card : cards)
            {
                if (card->view.empty || card->view.code == "MORE" || card->view.code == "MOD") // 0.35.0: and a modulator's big screen; 0.34.0: one layer's whole screen is never in the lane
                    card->setVisible(false);
                else
                    filled.push_back(card.get());
            }
            std::vector<effectsRow::Cell> cells;
            std::vector<effectsRow::Fit> fits;
            for (auto* card : filled)
            {
                effectsRow::Cell cell;
                cell.card = card->view.owner + "." + card->view.code;
                cell.places = Rack::placesOf(card->view);
                const int start = card->view.code == "OUTPUT" || card->view.code == "LAYERS" ? 3 : 4;
                const auto held = rack.heldFit(cell.card);
                const int knobs = juce::jlimit(1, juce::jmax(1, cell.places), held.has_value() && ! held->slim ? held->knobs : start);
                cells.push_back(cell);
                fits.push_back({ knobs, false, true });
            }
            const float room = effectsRight - cardsX;
            const auto order = rack.stepDownOrder(cells, rack.touchedOrder()); // touched longest ago first
            const auto widthNow = [&fits] { return effectsRow::widthOf(fits); };
            while (widthNow() > room)
            {
                bool stepped = false;
                // the others first, touched longest ago first; the card touched last only when nothing else can
                for (std::size_t o = 0; o + 1 < order.size() && ! stepped; ++o)
                    if (const auto i = static_cast<std::size_t>(order[o]); i < fits.size() && fits[i].knobs > 1)
                    {
                        --fits[i].knobs;
                        stepped = true;
                    }
                if (! stepped && ! order.empty())
                    if (const auto last = static_cast<std::size_t>(order.back()); last < fits.size() && fits[last].knobs > 1)
                    {
                        --fits[last].knobs;
                        stepped = true;
                    }
                if (! stepped)
                    break;
            }
            rack.storeFits(cells, fits);
            float x = cardsX;
            for (std::size_t i = 0; i < filled.size(); ++i)
            {
                const float w = effectsRow::widthOf(fits[i]);
                changed = filled[i]->layOut({ x, top, w, layerCardHeight }, fits[i]) || changed;
                filled[i]->setVisible(true);
                x += w + gap;
            }
            hideAdds();
        }
        else if (which < 2)
        {
            // WP29: only the loaded modules, packed left from x 40, 8 apart, each at the lane's knob count (sizeLane);
            // the "+" 8 after the last; the Amp EG or EG card in the right-hand lane at 954 (WP34)
            std::vector<Card*> filled;
            for (int i = 0; i < 3; ++i)
            {
                auto& card = *cards[static_cast<std::size_t>(i)];
                if (card.view.empty)
                    card.setVisible(false);
                else
                    filled.push_back(&card);
            }
            const bool plus = filled.size() < 3;
            std::vector<effectsRow::Cell> cells;
            std::vector<int> order;
            for (auto* card : filled)
            {
                effectsRow::Cell cell;
                cell.card = card->view.owner + "." + card->view.code;
                cell.places = Rack::placesOf(card->view);
                // 0.32.0 (D647): its size as laid out or clicked (folded, or its knobs); none: new to the row
                if (const auto held = rack.heldFit(cell.card))
                {
                    cell.startSlim = held->slim;
                    cell.startKnobs = held->slim ? 0 : held->knobs;
                }
                cells.push_back(cell);
            }
            order = rack.stepDownOrder(cells, rack.touchedOrder());
            // WP34 bundle 2: a combine block before G2 and before G3 where the slot right before it holds a source, 44
            // wide, 5 after the card before and 3 before its own; each takes 44 + 5 + 3 - 8 of the cards' room. None
            // before G3 when G2 is empty (its stored mode stays).
            std::vector<Combine*> blockBefore(filled.size(), nullptr);
            float blocksRoom = 0.0f;
            if (which == 0)
                for (std::size_t i = 1; i < filled.size(); ++i)
                    if (filled[i]->view.slot == filled[i - 1]->view.slot + 1)
                        for (auto& b : combines)
                            if (b != nullptr && b->slotAfter() == filled[i]->view.slot)
                            {
                                blockBefore[i] = b.get();
                                blocksRoom += combineBefore + combineWidth + combineAfter - gap;
                            }
            // 0.25.0 (D604, as the designer drew it): his sources row for two neighbouring sources at five knobs, the pink
            // block and the "+" is 2 x 371 + 72 + 28 = 842 in his 840 column; his CSS lets the "+" run 2 into the lane's
            // margin (ending at 890 of 894). Only the sources lane's "+" may stand there; the cards still end by 862
            constexpr float sourcesPlusOverrun = 2.0f;
            const float plusRoom = plus ? plusWidth + gap - (which == 0 ? sourcesPlusOverrun : 0.0f) : 0.0f;
            const auto fits = effectsRow::fit(cells, order, leftCardsRoom - plusRoom - blocksRoom);
            rack.storeFits(cells, fits);
            float x = cardsX;
            for (std::size_t i = 0; i < filled.size(); ++i)
            {
                auto& card = *filled[i];
                if (auto* b = blockBefore[i])
                {
                    const float bx = x - gap + combineBefore;
                    changed = b->show(card.view, filled[i - 1]->view.label.isNotEmpty() ? filled[i - 1]->view.label : filled[i - 1]->view.typeName) || changed;
                    changed = b->layOut({ bx, top, combineWidth, cardHeight }) || changed;
                    x = bx + combineWidth + combineAfter;
                }
                const auto fit = fits[i];
                const float w = effectsRow::widthOf(fit);
                changed = card.layOut({ x, top, w, cardHeight }, fit) || changed;
                card.setVisible(true);
                x += w + gap;
            }
            for (auto& b : combines)
                if (b != nullptr && std::find(blockBefore.begin(), blockBefore.end(), b.get()) == blockBefore.end())
                {
                    changed = changed || b->isVisible();
                    b->hide();
                }
            const float tileHeight = cardHeight;
            if (filled.empty())
            {
                bool layerEmpty = true;
                for (const int section : { 0, 1, 3 })
                    for (const auto& slot : rack.model().slotsOf(section, layer))
                        layerEmpty = layerEmpty && (slot.empty || slot.code.startsWith("F"));
                const auto words = which == 1 ? juce::String("+ Add a filter or shaper")
                                 : layerEmpty ? "+ Add a source to start Layer " + l : juce::String("+ Add a source");
                placeAdd(0, { cardsX, top, leftCardsRoom, tileHeight }, words, "add." + l + (which == 0 ? ".sources" : ".filters"));
            }
            else if (plus)
                placeAdd(0, { x, top, plusWidth, tileHeight }, {}, "add." + l + (which == 0 ? ".sources" : ".filters"));
            hideAdds();
            // Amp EG or EG in the right-hand lane at 934 (WP34, WP40): four knobs and the side column, 316 wide; never folded
            auto& fixed = *cards[3];
            const effectsRow::Fit fixedFit { 4, false, true };
            changed = fixed.layOut({ rightCardX, top, cardWidth, cardHeight }, fixedFit) || changed;
            fixed.setVisible(true);
        }
        else
        {
            // The effects row (WP38, Q7 B): two lanes. The layer's effects and their "+" in the left lane (40 to 910), as
            // the Sources and Filters; the master's and their "+" in a lane of their own under Filter env (946 to 1260),
            // its strip joined at 922; each lane by the lane's rule in its own width (Rack::effectFits)
            std::vector<CardView> views;
            for (auto& card : cards)
                views.push_back(card->view);
            const auto fits = rack.effectFits(views);
            rack.noteEffectsLaidOut();
            {
                // 0.32.0 (D647): the sizes as laid out are kept; only the player's clicks change them after
                std::vector<effectsRow::Cell> held;
                std::vector<effectsRow::Fit> heldFits;
                for (std::size_t i = 0; i < views.size() && i < fits.size(); ++i)
                    if (! views[i].empty)
                    {
                        effectsRow::Cell c;
                        c.card = views[i].owner + "." + views[i].code;
                        held.push_back(c);
                        heldFits.push_back(fits[i]);
                    }
                rack.storeFits(held, heldFits);
            }
            const auto lanes = effectsLanes(Rack::effectsInHalves(views));
            changed = changed || fits != shownFits || lanes.rightX != shownRightLaneX;
            shownFits = fits;
            shownRightLaneX = lanes.rightX;
            float x = cardsX;
            const auto placeGroup = [&](std::size_t from, std::size_t to)
            {
                // folded cards share what is left where they do not fit at 68, so none is drawn outside its lane (WP38,
                // 0.29.0's item 10); since 0.31.0 the row's halves hold six at 68, so this only narrows a card in a lane
                // crowded by an opened one
                const float laneRight = from == 0 ? cardsX + lanes.leftRoom : effectsRight;
                int count = 0, slims = 0;
                float others = 0.0f;
                for (std::size_t i = from; i < to; ++i)
                    if (! cards[i]->view.empty)
                    {
                        ++count;
                        if (fits[i].slim)
                            ++slims;
                        else
                            others += effectsRow::widthOf(fits[i]);
                    }
                const float room = laneRight - x - (count < 6 ? gap + (count > 0 ? plusWidth : wideAddWidth) : 0.0f) - gap * static_cast<float>(juce::jmax(0, count - 1));
                const float slimNow = slims > 0 ? juce::jmin(effectsRow::slimWidth, std::floor((room - others) / static_cast<float>(slims))) : effectsRow::slimWidth;
                int filled = 0;
                for (std::size_t i = from; i < to; ++i)
                {
                    auto& card = *cards[i];
                    if (card.view.empty)
                    {
                        card.setVisible(false);
                        continue;
                    }
                    const float w = fits[i].slim ? slimNow : effectsRow::widthOf(fits[i]);
                    changed = card.layOut({ x, top, w, cardHeight }, fits[i]) || changed;
                    card.setVisible(true);
                    x += w + gap;
                    ++filled;
                }
                return filled;
            };
            const int inserts = placeGroup(0, 6);
            if (inserts < 6)
                placeAdd(0, { x, top, inserts > 0 ? plusWidth : wideAddWidth, cardHeight }, inserts > 0 ? juce::String() : juce::String("+ Add an effect"),
                         "add." + l + ".effects");
            // the Master effects lane's strip (WP38): joined at its left edge, the lane's height, its hint's spot
            masterLabel->setBounds(whole({ lanes.rightX, laneTopY, stripWidth, height }));
            masterLabel->setVisible(true);
            x = lanes.rightCardX;
            const int masters = placeGroup(6, 12);
            if (masters < 6)
                placeAdd(1, { x, top, masters > 0 ? plusWidth : wideAddWidth, cardHeight }, masters > 0 ? juce::String() : juce::String("+ Add a master effect"), "add.master");
            hideAdds();
        }
        // 0.29.0 (the designer's note of 20 December, item 9): the layer's effects lane "Fx", the layer shown by its tab (the
        // hint and the readers keep "Layer A effects")
        // 0.34.0 (D665): the Layer lane's strip "Layer A" or "Layer B", the layer picked
        const auto words = which == 3 ? "Layer " + l : which == 2 ? juce::String("Fx") : juce::String(which == 0 ? "Sources" : "Filters");
        changed = changed || words != shownLabel;
        shownLabel = words;
        if (which == 3)
            rack.nameLayerAliases(); // the strip's old names on the lane's knobs, laid out anew
        if (! changed)
            return;
        if (which < 2 || which == 3)
        {
            remake();
            return;
        }
        // The effects lane's cards change size by themselves while automation plays (D384): the picture of each of its
        // last layouts is kept, so two or three effects automated in turn draw the row once per layout, not at every
        // change. A card's look (its slot, its type) changing still makes them all anew (lookAgain).
        juce::StringArray layout { juce::String(rowTop, 3), juce::String(rowHeight, 3), shownLabel };
        for (const auto& card : cards)
        {
            juce::StringArray marks;
            for (const auto& m : card->shownMarks)
                marks.add(m.joinIntoString(","));
            juce::StringArray numbers;
            for (const int n : card->shownNumbers)
                numbers.add(juce::String(n));
            layout.add(card->area.toString() + "/" + (card->fitShown.slim ? juce::String("s") : juce::String(card->fitShown.knobs)) + (card->shownKept ? "p" : "")
                       + (card->isVisible() ? "" : "h") + (card->shownOff ? "o" : "") + (card->shownDot.has_value() ? "d" : "")
                       + (card->shownOnKnobs ? "k" + numbers.joinIntoString("") : juce::String()) + "m" + marks.joinIntoString("|"));
        }
        for (const auto& a : adds)
            if (a != nullptr)
                layout.add((a->isVisible() ? a->area.toString() : juce::String("-")) + a->words);
        showLayout(layout.joinIntoString(";"), layoutsKept);
    }

    void RackRow::lookAgain()
    {
        bool changed = false;
        for (int i = 0; i < cardCount(); ++i)
            changed = cards[static_cast<std::size_t>(i)]->show(rack.viewOf(which, i)) || changed;
        for (auto& card : cards)
            changed = card->readKnobs() || changed; // a controller's knobs moved to another card (D406)
        const auto m = rack.measures();
        place(laneTopPad, which == 3 ? m.layerHeight : which == 2 ? m.effectsHeight : which == 0 ? m.sourcesHeight : m.filtersHeight);
        if (changed)
            remake();
        readValues();
    }

    void RackRow::showLive(const sv3::LiveFrame& frame)
    {
        for (auto& card : cards)
            if (card->isVisible() && ! card->view.empty)
                card->showLive(frame);
        for (auto& b : combines)
            if (b != nullptr)
                b->showLive(frame);
    }

    void RackRow::restLive()
    {
        const sv3::LiveMeters none {};
        for (auto& card : cards)
            if (card->isVisible() && ! card->view.empty)
                card->showCompressor(none);
    }

    void Unfolded::showLive(const sv3::LiveFrame& frame)
    {
        if (from == nullptr)
            return;
        for (int i = 0; i < used; ++i)
            if (auto& k = *pool[static_cast<std::size_t>(i)]; k.isVisible() && k.parameter() != nullptr)
                (void) k.setLive(rack.liveValueOf(*k.parameter(), frame));
        // the Amp card's mark (WP10), as the card's
        static_cast<RackScreen&>(*screen).showLive(frame.layers[static_cast<std::size_t>(juce::jlimit(0, 1, shown.layer))]);
        static_cast<RackScreen&>(*screen).showValues(frame);
        if (auto* sample = dynamic_cast<sampleScreen::SampleEditor*>(bigPicture.get())) // 0.35.0 (D667): the play line
            sample->showPlace(frame.samplePlaces[static_cast<std::size_t>(juce::jlimit(0, 1, shown.layer))]
                                                [static_cast<std::size_t>(juce::jlimit(1, 3, shown.code.getTrailingIntValue()) - 1)]);
        showCompressor(frame.meters);
    }

    void Unfolded::showCompressor(const coolsynth::synth::v3::LiveMeters& meters)
    {
        auto& s = static_cast<RackScreen&>(*screen);
        if (from == nullptr || ! s.isCompressor())
            return;
        s.showMeters(meters, rack.liveSeconds());
        const auto words = s.compressorWords();
        const auto help = words.isNotEmpty() ? words : shown.where();
        if (help != getHelpText())
            setHelpText(help);
    }

    void RackRow::poll()
    {
        // D605: the combine block in hand, framed or not as Rack::holdsCombine says now (a card taken by any other way, the
        // lid closed or the tab changed lets it go)
        bool changed = false;
        for (auto& b : combines)
            if (b != nullptr)
                changed = b->readHand() || changed;
        if (changed)
            remake();
        // 0.34.0 (D665): the Layer lane's cards follow their settings' shape: Unison's three come and go with Mode, the
        // Split knob follows the Layer Mode, Range and Layers with layer B filled or emptied
        if (which == 3 && isVisible())
            for (int i = 0; i < cardCount(); ++i)
                if (rack.viewOf(3, i) != cards[static_cast<std::size_t>(i)]->view)
                {
                    lookAgain();
                    break;
                }
    }

    void RackRow::readValues()
    {
        for (auto& card : cards)
            if (card->isVisible())
                card->readValues();
        for (auto& b : combines)
            if (b != nullptr)
                b->readValues();
    }

    bool RackRow::anyOn(std::size_t from, std::size_t to) const
    {
        for (std::size_t i = from; i < to && i < cards.size(); ++i)
            if (! cards[i]->view.empty && ! cards[i]->shownOff)
                return true;
        return false;
    }

    bool RackRow::stripIdle() const
    {
        // the Sources' and Filters' three slots (the fourth card is Amp EG or EG, in its own lane); the layer's six effects
        if (which == 3)
            return false; // 0.34.0: the Layer lane has no switches; its strip keeps its colour
        return which == 2 ? ! anyOn(0, 6) : ! anyOn(0, 3);
    }

    void RackRow::paintStill(juce::Graphics& g)
    {
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        paintPanel(g);
        const float laneTop = laneTopY;
        // 0.34.0 (D665): the Layer lane in the master's colours, as the Play view's Voices lane was
        const auto hue = which == 3 ? p.amp : which == 0 ? p.source : which == 1 ? p.filter : p.effect;
        const auto tint = which == 3 ? p.laneAmp : which == 0 ? p.laneSources : which == 1 ? p.laneFilters : p.laneEffects;
        // WP38: the layer's effects in the left lane as the Sources and Filters, the master's in the right column; 0.31.0:
        // the two halves of the row while Master fx holds more than four; 0.34.0: the Layer lane across the row
        const auto lanes = effectsLanes(which == 2 && shownRightLaneX != rightLaneX);
        const juce::Rectangle<float> lane { laneLeft, laneTop, which == 3 ? rowRight - rowLeft : lanes.leftWidth, rowHeight };
        paintLane(g, lane, laneCorner, tint);
        kit::noteDrawn("lane", lane);
        // WP37: the strip joined to the lane's left edge, the lane's full height; grey while nothing in the lane is on
        if (which == 3)
            layerTag(g, skin, shownLabel, { laneLeft, laneTop, stripWidth, rowHeight }, false); // 0.34.0: the picked layer's pale blue
        else
            laneLabel(g, skin, shownLabel, { laneLeft, laneTop, stripWidth, rowHeight }, hue, hue, false, true, stripIdle());
        if (which == 3)
        {
            // the Layer lane alone in its row (D665)
        }
        else if (which < 2)
        {
            const juce::Rectangle<float> right { rightLaneX, laneTop, rightLaneWidth, rowHeight };
            paintLane(g, right, laneCorner, p.laneAmp);
            kit::noteDrawn("lane", right);
            // WP37: the envelope lanes' strips in the layout draft's purple (Amp EG and EG are always on); 0.16.1: the
            // second one "Envelope", as the designer's board names it (it was "Filter env"); 0.34.0 (D664): "Amp Env" and
            // "Filter Env", the cards' and the host's names
            laneLabel(g, skin, which == 0 ? pv::envelopeName(1) : pv::envelopeName(2), { rightLaneX, laneTop, stripWidth, rowHeight }, p.laneEnvelopeHue,
                      p.laneEnvelopeHue, false, true);
        }
        else
        {
            // WP38 (Q7 B): the Master effects lane under Filter env, at the right column's place, its strip joined as
            // the others (WP37), grey with no master effect on
            const juce::Rectangle<float> master { lanes.rightX, laneTop, lanes.rightWidth, rowHeight };
            paintLane(g, master, laneCorner, tint);
            kit::noteDrawn("lane", master);
            // 0.29.0 (the designer's note of 20 December, item 9): "Master fx"
            laneLabel(g, skin, "Master fx", { lanes.rightX, laneTop, stripWidth, rowHeight }, hue, hue, false, true, ! anyOn(6, 12));
        }
        for (auto& card : cards)
            if (card->isVisible())
                card->paintStill(g);
        for (auto& b : combines)
            if (b != nullptr && b->isVisible())
                b->paintStill(g);
        for (auto& a : adds)
            if (a != nullptr && a->isVisible())
            {
                // 0.32.0 (D647): the "+" after a row's last card a small plain button on the cards' middle, 22 square;
                // an empty row's words on a plain button as wide as they need; no dashed slot, the rest of the row plain
                const bool worded = a->words.isNotEmpty();
                const float w = worded ? juce::jmin(a->area.getWidth(), std::ceil(widthOf(addFont(), a->words)) + 28.0f) : a->area.getWidth();
                const auto button = juce::Rectangle<float>(std::round(a->area.getX()), std::round(a->area.getCentreY() - 11.0f), w, 22.0f); // on whole pixels
                kit::drawCap(g, skin, button, false, true);
                kit::noteDrawn("add", button, worded ? a->words : juce::String("+"));
                if (worded)
                    letter(g, addFont(), skin.colours.buttonInk, a->words, button.getX(), button.getCentreY(), button.getWidth(), juce::Justification::centred);
                else
                    letter(g, plusFont(), skin.colours.buttonInk, "+", button.getX(), button.getCentreY() - 1.0f, button.getWidth(), juce::Justification::centred);
            }
    }

    juce::String RackRow::outlinedCard() const
    {
        for (const auto& card : cards)
            if (card->shownOnKnobs && card->isVisible())
            {
                juce::StringArray numbers;
                for (std::size_t k = 0; k < card->shownNumbers.size() && k < 4; ++k)
                    numbers.add(juce::String(card->shownNumbers[k]));
                return card->view.owner + "." + card->view.code + " " + numbers.joinIntoString(" ");
            }
        return {};
    }

    juce::String RackRow::says() const
    {
        static const char* const rowNames[] { "Sources", "Filters", "Effects", "Layer" };
        juce::StringArray parts;
        for (const auto& card : cards)
        {
            if (which == 3 && card.get() == cards[4].get())
                continue; // 0.34.0: one layer's whole screen, never in the lane
            // a combine block between its cards (WP34): "[Sync, Amount 50 % idle]", "[Ring 40 %]", "[Off]"
            for (const auto& b : combines)
                if (b != nullptr && b->isVisible() && ! card->view.empty && card->view.kind == mainKnobs::Kind::source && b->slotAfter() == card->view.slot)
                    parts.add(b->says());
            parts.add(card->says());
        }
        for (const auto& a : adds)
            if (a != nullptr && a->isVisible())
                parts.add(a->name + " " + (a->words.isNotEmpty() ? a->words : juce::String("+")));
        return juce::String(rowNames[which]) + ": " + parts.joinIntoString("; ");
    }

    // ---- The opened card (WP34, q7 C; the unfolded card before it) -------------------------------------------------------

    namespace
    {
        /** 0.32.0 (D647): the rows under a full view, dimmed (the panel's face over them at .55, the drawing's rows at
            .45); a click on them closes the full view and reaches nothing under it. */
        class DimCover final : public juce::Component, public Clickable
        {
        public:
            explicit DimCover(Rack& r) : rack(r)
            {
                setAccessible(false);
                setWantsKeyboardFocus(false);
                setMouseClickGrabsKeyboardFocus(false);
            }
            void paint(juce::Graphics& g) override
            {
                g.setColour(rack.skin().colours.panel.withAlpha(0.55f));
                g.fillRect(getLocalBounds());
                kit::noteDrawn("dim", getLocalBounds().toFloat(), "full view");
            }
            void mouseUp(const juce::MouseEvent& e) override
            {
                if (getLocalBounds().contains(e.getPosition()))
                    rack.fold();
            }
            void click() override { rack.fold(); }

        private:
            Rack& rack;
        };

        /** 0.33.0 (D661): the cards whose full view is a big screen with editing on its picture: Amp EG, EG and every
            filter with a cutoff. */
        bool cutoffFilter(const CardView& v)
        {
            return v.kind == mainKnobs::Kind::filter && (v.typeName == "Ladder" || v.typeName == "SVF" || v.typeName == "Diode");
        }

        /** 0.35.0: the cards whose big screen edits on its picture, each with its own editor (an envelope's points, a
            filter's handle). HOOK for a card's own big screen (the Sample's, EQ's, the step modulator's): name it here and
            make its editor where Unfolded::setUp makes these; every other card gets the generic big screen, its picture
            large and its knobs under group captions (genericGrid). */
        bool ownBigScreen(const CardView& v)
        {
            return envelopeCard(v) || cutoffFilter(v) || sampleCard(v) // 0.35.0 (D667): the Sample's (SampleScreen.h)
                   || eqCard(v); // 0.35.0: the EQ's bands (PictureEditEqStep.cpp)
        }

        bool bigCard(const CardView& v)
        {
            if (v.empty)
                return false;
            // 0.34.0 (D665): the Layer lane's cards too, their picture big and live, their knobs captioned
            // 0.35.0 (the drawing loose-ends-2026-12-23, part 4): every card, the rest on the generic big screen
            return true;
        }

        /** 0.35.0: the generic big screen's knobs: a source slot's own settings in Tuning (Octave, Semitone, Fine), Output
            (Level, Pan) and Combine (its Amount); the type's settings that share their last word ("Op 2 Ratio", "Op 3
            Ratio") under that word, the others under the type's name, in the card's order. The groups packed left to
            right six across (a group that does not fit the row's rest starts the next row; one wider than six goes on
            over the rows), the type's first. */
        std::vector<Place> genericGrid(const CardView& v, const std::vector<Place>& in, std::vector<juce::Point<float>>& centres, std::vector<Unfolded::Caption>& captions)
        {
            struct Group
            {
                juce::String name;
                std::vector<Place> places;
            };
            std::vector<Group> groups;
            const auto add = [&groups](const juce::String& name, const Place& p)
            {
                auto it = std::find_if(groups.begin(), groups.end(), [&name](const Group& g) { return g.name == name; });
                if (it == groups.end())
                {
                    groups.push_back({ name, {} });
                    it = groups.end() - 1;
                }
                it->places.push_back(p);
            };
            const auto lastWord = [](const juce::String& name) { return name.trim().fromLastOccurrenceOf(" ", false, false); };
            std::map<juce::String, int> shared;
            for (const auto& p : in)
                if (p.setting.name.trim().containsChar(' '))
                    ++shared[lastWord(p.setting.name)];
            const auto own = [&v](const Place& p) -> juce::String
            {
                if (v.kind != mainKnobs::Kind::source)
                    return {};
                const auto suffix = p.setting.id.fromLastOccurrenceOf(".", false, false);
                if (suffix == "oct" || suffix == "semi" || suffix == "fine")
                    return "Tuning";
                if (suffix == "level" || suffix == "pan")
                    return "Output";
                if (suffix == "amount" || suffix == "combine")
                    return "Combine";
                return {};
            };
            const auto typeGroup = v.code == "MOD" ? v.label // a modulator's own name
                                 : v.typeName.isNotEmpty() ? coolsynth::ui::names::shownType(v.section, v.typeName) : juce::String("Settings");
            for (const auto& p : in)
                if (own(p).isEmpty())
                {
                    const auto word = lastWord(p.setting.name);
                    add(p.setting.name.trim().containsChar(' ') && shared[word] > 1 ? word : typeGroup, p);
                }
            for (const auto* name : { "Tuning", "Output", "Combine" })
                for (const auto& p : in)
                    if (own(p) == name)
                        add(name, p);
            std::vector<Place> out;
            centres.clear();
            captions.clear();
            const auto centreOf = [](int r, int c) { return juce::Point<float>(Unfolded::bigKnobX + Unfolded::bigPitch * static_cast<float>(c), Unfolded::bigKnobY + Unfolded::bigRowPitch * static_cast<float>(r)); };
            int row = 0, column = 0;
            for (const auto& group : groups)
            {
                const int n = static_cast<int>(group.places.size());
                if (column > 0 && column + n > 6)
                {
                    ++row;
                    column = 0;
                }
                int first = column, captionRow = row;
                for (int i = 0; i < n; ++i)
                {
                    if (column > 5)
                    {
                        // a group wider than the row: its caption over the part in the row it started
                        if (captionRow >= 0)
                        {
                            const auto a = centreOf(captionRow, first), b = centreOf(captionRow, 5);
                            const float left = a.x - Unfolded::bigPitch * 0.5f + 4.0f;
                            captions.push_back({ group.name, { left, a.y - 22.0f - 14.0f, b.x + Unfolded::bigPitch * 0.5f - left, 12.0f } });
                        }
                        ++row;
                        column = first = 0;
                        captionRow = -1; // the rest of it uncaptioned
                    }
                    out.push_back(group.places[static_cast<std::size_t>(i)]);
                    centres.push_back(centreOf(row, column));
                    ++column;
                }
                if (captionRow >= 0)
                {
                    const auto a = centreOf(captionRow, first), b = centreOf(captionRow, column - 1);
                    const float left = a.x - Unfolded::bigPitch * 0.5f + 4.0f;
                    captions.push_back({ group.name, { left, a.y - 22.0f - 14.0f, b.x + Unfolded::bigPitch * 0.5f - left, 12.0f } });
                }
            }
            return out;
        }

        /** A big screen's knobs on the drawing's grid: each named one in its row and column under its group, the rest after
            them (an envelope's on its second row, a filter's sound on its own), six across; their dials' middles and the
            groups' captions. */
        std::vector<Place> bigGrid(const CardView& v, const std::vector<Place>& in, std::vector<juce::Point<float>>& centres, std::vector<Unfolded::Caption>& captions)
        {
            struct Slot
            {
                const char* name;
                int row, column;
                const char* group;
            };
            // 0.34.0 (D664): Amp Env's Output group (Level, Pan, Pitch) went to the Layer lane; Filter Env's Env Amount
            static const std::vector<Slot> envelope { { "Delay", 0, 0, "Stages" }, { "Attack", 0, 1, nullptr }, { "Hold", 0, 2, nullptr }, { "Decay", 0, 3, nullptr },
                                                      { "Sustain", 0, 4, nullptr }, { "Release", 0, 5, nullptr }, { "Times", 1, 0, "Scaling" }, { "Key Time", 1, 1, nullptr },
                                                      { "Velocity", 1, 2, nullptr }, { pv::envAmountName, 1, 3, "Filter" } };
            static const std::vector<Slot> filter { { "Key Track", 0, 0, "Beside the curve" }, { "Env", 0, 1, nullptr } };
            // 0.35.0 (the drawing edit-eq-step-2026-12-23): each band's Type and Width under its caption, Output after band 4
            static const std::vector<Slot> eq { { "Band 1 Type", 0, 0, "Band 1" }, { "Band 1 Width", 0, 1, nullptr }, { "Band 2 Type", 0, 2, "Band 2" },
                                                { "Band 2 Width", 0, 3, nullptr }, { "Band 3 Type", 0, 4, "Band 3" }, { "Band 3 Width", 0, 5, nullptr },
                                                { "Band 4 Type", 1, 0, "Band 4" }, { "Band 4 Width", 1, 1, nullptr }, { "Output", 1, 2, "Output" } };
            // 0.34.0 (D665): the Layer lane's big screens, their groups captioned; Unison's three on their own row while
            // Mode is Unison (the names in order: the second "Voices" is Unison's)
            static const std::vector<Slot> output { { "Volume", 0, 0, "Output" }, { "Pan", 0, 1, nullptr }, { "Transpose", 0, 2, "Tuning" }, { "Fine", 0, 3, nullptr } };
            static const std::vector<Slot> range { { "Low key", 0, 0, "Keys" }, { "High key", 0, 1, nullptr }, { "Low vel", 0, 2, "Velocity" }, { "High vel", 0, 3, nullptr } };
            // (the choices, Mode, Glide Mode, Priority and Layer Mode, stand in the head line as on every big screen)
            static const std::vector<Slot> voices { { "Voices", 0, 0, "Playing" }, { "Glide", 0, 1, nullptr }, { "Bend", 0, 2, nullptr },
                                                    { "Voices", 1, 0, "Unison" }, { "Detune", 1, 1, nullptr }, { "Spread", 1, 2, nullptr },
                                                    { "Accent", 2, 0, "Accent and slide" }, { "Threshold", 2, 1, nullptr }, { "Slide", 2, 2, nullptr } };
            static const std::vector<Slot> voicesAlone { { "Voices", 0, 0, "Playing" }, { "Glide", 0, 1, nullptr }, { "Bend", 0, 2, nullptr },
                                                         { "Accent", 1, 0, "Accent and slide" }, { "Threshold", 1, 1, nullptr }, { "Slide", 1, 2, nullptr } };
            static const std::vector<Slot> layers { { "Split", 0, 0, "Layers" }, { "Balance", 0, 1, nullptr }, { "Fade", 0, 2, nullptr },
                                                    { "Detune", 1, 0, "Between them" }, { "Spread", 1, 1, nullptr } };
            // 0.34.0 (the owner's correction): one layer's whole big screen from the strip's low row, three rows
            static const std::vector<Slot> more { { "Volume", 0, 0, "Output" }, { "Pan", 0, 1, nullptr }, { "Transpose", 0, 2, nullptr }, { "Fine", 0, 3, nullptr },
                                                  { "Voices", 1, 0, "Voices" }, { "Glide", 1, 1, nullptr }, { "Bend", 1, 2, nullptr },
                                                  { "Accent", 1, 3, nullptr }, { "Threshold", 1, 4, nullptr }, { "Slide", 1, 5, nullptr },
                                                  { "Voices", 2, 0, "Unison" }, { "Detune", 2, 1, nullptr }, { "Spread", 2, 2, nullptr },
                                                  { "Glide Down", 2, 3, "Glide and drift" }, { "Drift", 2, 4, nullptr }, { "Voice Spread", 2, 5, nullptr } };
            // (out of Unison the glide and drift group from the third row's start)
            static const std::vector<Slot> moreAlone { { "Volume", 0, 0, "Output" }, { "Pan", 0, 1, nullptr }, { "Transpose", 0, 2, nullptr }, { "Fine", 0, 3, nullptr },
                                                       { "Voices", 1, 0, "Voices" }, { "Glide", 1, 1, nullptr }, { "Bend", 1, 2, nullptr },
                                                       { "Accent", 1, 3, nullptr }, { "Threshold", 1, 4, nullptr }, { "Slide", 1, 5, nullptr },
                                                       { "Glide Down", 2, 0, "Glide and drift" }, { "Drift", 2, 1, nullptr }, { "Voice Spread", 2, 2, nullptr } };
            if (! ownBigScreen(v) && (! layerCard(v) || v.code == "MOD"))
                return genericGrid(v, in, centres, captions); // 0.35.0
            if (sampleCard(v))
                return sampleScreen::grid(in, centres, captions); // 0.35.0 (D667)
            const bool env = envelopeCard(v);
            const bool unisonShown = std::count_if(in.begin(), in.end(), [](const Place& p) { return p.setting.name == "Voices"; }) > 1;
            const auto& table = env ? envelope
                              : eqCard(v) ? eq
                              : ! layerCard(v) ? filter
                              : v.code == "MORE" ? (unisonShown ? more : moreAlone)
                              : v.code == "OUTPUT" ? output : v.code == "RANGE" ? range : v.code == "LAYERS" ? layers : unisonShown ? voices : voicesAlone;
            struct At
            {
                int row, column;
                Place place;
                juce::String group;
            };
            std::vector<At> placed;
            std::set<std::pair<int, int>> taken;
            std::vector<Place> rest;
            for (const auto& p : in)
            {
                // the first free place of its name (0.34.0: a name twice, the Voices card's two "Voices")
                const auto it = std::find_if(table.begin(), table.end(), [&p, &taken](const Slot& s) { return p.setting.name == s.name && taken.count({ s.row, s.column }) == 0; });
                if (it != table.end() && taken.count({ it->row, it->column }) == 0)
                {
                    placed.push_back({ it->row, it->column, p, it->group != nullptr ? juce::String(it->group) : juce::String() });
                    taken.insert({ it->row, it->column });
                }
                else
                    rest.push_back(p);
            }
            // the rest: an envelope's after its second row's last, a filter's from its second row's start, "The filter's sound"
            int row = 1, column = 0;
            if (env)
                for (const auto& [r, c] : taken)
                    if (r == 1)
                        column = std::max(column, c + 1);
            bool first = true;
            for (const auto& p : rest)
            {
                while (taken.count({ row, column }) != 0 || column > 5)
                {
                    if (++column > 5)
                    {
                        column = 0;
                        ++row;
                    }
                }
                placed.push_back({ row, column, p, first && v.kind == mainKnobs::Kind::filter ? juce::String("The filter's sound") : juce::String() });
                taken.insert({ row, column });
                first = false;
            }
            std::sort(placed.begin(), placed.end(), [](const At& a, const At& b) { return a.row != b.row ? a.row < b.row : a.column < b.column; });
            std::vector<Place> out;
            centres.clear();
            captions.clear();
            const auto centreOf = [](int r, int c) { return juce::Point<float>(Unfolded::bigKnobX + Unfolded::bigPitch * static_cast<float>(c), Unfolded::bigKnobY + Unfolded::bigRowPitch * static_cast<float>(r)); };
            for (std::size_t i = 0; i < placed.size(); ++i)
            {
                out.push_back(placed[i].place);
                centres.push_back(centreOf(placed[i].row, placed[i].column));
                if (placed[i].group.isNotEmpty())
                {
                    // its caption 4 in from its group's left (the first dial's middle less half the pitch), 14 over the dials' top
                    std::size_t last = i;
                    while (last + 1 < placed.size() && placed[last + 1].row == placed[i].row && placed[last + 1].group.isEmpty())
                        ++last;
                    const auto a = centreOf(placed[i].row, placed[i].column), b = centreOf(placed[last].row, placed[last].column);
                    const float left = a.x - Unfolded::bigPitch * 0.5f + 4.0f;
                    captions.push_back({ placed[i].group, { left, a.y - 22.0f - 14.0f, b.x + Unfolded::bigPitch * 0.5f - left, 12.0f } });
                }
            }
            return out;
        }
    }

    juce::Rectangle<int> Unfolded::dimmedArea() const { return dimmer != nullptr && dimmer->isVisible() ? dimmer->getBounds() : juce::Rectangle<int>(); }

    juce::StringArray Unfolded::headWords() const
    {
        juce::StringArray out;
        for (const auto& item : headItems)
            if (item.button != nullptr && item.button->isVisible())
            {
                auto* p = rack.parameter(item.id);
                out.add(item.name + ": " + (p == nullptr ? juce::String() : item.choice ? p->getCurrentValueAsText() : p->getValue() >= 0.5f ? juce::String("on") : juce::String("off")));
            }
        return out;
    }

    void Unfolded::showChoice(HeadItem& item)
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*>(rack.parameter(item.id));
        if (p == nullptr || item.button == nullptr)
            return;
        Menu::Spec spec;
        spec.choice = true;
        spec.mapName = shown.nameBase() + ".opened.head." + item.name.removeCharacters(" ") + ".menu";
        Menu::Column column;
        for (int i = 0; i < p->choices.size(); ++i)
        {
            Menu::Item row;
            row.text = p->choices[i];
            row.id = i + 1;
            row.ticked = i == p->getIndex();
            column.items.push_back(row);
        }
        spec.columns.push_back(column);
        Menu::showFor(*item.button, spec, [this, p](int id)
        {
            if (id <= 0)
                return;
            rack.setOneValue(p, p->convertTo0to1(static_cast<float>(id - 1)));
            if (shown.code == "MORE") // 0.34.0: one layer's whole screen: Unison's three come and go with Mode
            {
                (void) rack.openLayerMore();
                return;
            }
            remake();
        });
    }

    void Unfolded::placeHead(float from, float right)
    {
        // the switches and choices after the name, 6 apart, each 22 high on the head line's middle; what does not fit
        // before the × is left out of the head and stays a knob below (never cut)
        float x = from;
        for (auto& item : headItems)
        {
            auto& b = *item.button;
            auto* p = rack.parameter(item.id);
            const auto words = item.choice && p != nullptr ? item.name + " " + p->getCurrentValueAsText() + juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")) : item.name;
            b.setText(words);
            const float w = item.choice ? CapButton::plainWidth(words) : CapButton::switchWidth(words);
            const bool fits = x + w <= right;
            b.setVisible(fits);
            if (fits)
                b.setBounds(juce::Rectangle<float>(x, headLine * 0.5f - 11.0f, w, 22.0f).getSmallestIntegerContainer());
            x += fits ? w + 6.0f : 0.0f;
        }
        if (auto* sample = dynamic_cast<sampleScreen::SampleEditor*>(bigPicture.get())) // 0.35.0 (D667): Snap to zero, Fit
            (void) sample->placeHeadParts(x, right, headLine);
    }

    Unfolded::Unfolded(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        dimmer = std::make_unique<DimCover>(r);
        dimmer->setVisible(false);
        nameRegion("More settings"); // WP12; WP34 keeps the region's name
        makeSeeThrough();
        shadow = std::make_unique<FloatShadow>(skin(), *this, 12.0f); // q12's soft shadow, behind it on the board
        screen = std::make_unique<RackScreen>(rack);
        addAndMakeVisible(*screen);
        rings = std::make_unique<pictureEdit::FollowRings>(); // 0.33.0: the knobs a picture's drag moves, outlined
        addChildComponent(*rings);
        for (auto& h : header)
        {
            auto spot = std::make_unique<RackSpot>();
            addAndMakeVisible(*spot);
            h = std::move(spot);
        }
        auto& shrinkSpot = static_cast<RackSpot&>(*header[0]);
        auto& typeSpot = static_cast<RackSpot&>(*header[1]);
        auto& growSpot = static_cast<RackSpot&>(*header[2]);
        typeSpot.onClick = [this, &typeSpot] { if (from != nullptr) rack.showTypeList(shown, typeSpot); };
        typeSpot.listChoices = [this] { return rack.typeChoices(shown); };
        typeSpot.pick = [this](const juce::String& c, juce::String& said) { return rack.chooseType(shown, c, said); };
        // its side column (WP39, D545; 0.25.0, D604: the designer's strip, one "‹"): back to the normal card ("Fewer
        // settings"); the bigger arrow's spot is kept hidden, unnamed
        shrinkSpot.onClick = [this] { rack.fold(); };
        shrinkSpot.setTitle("Fewer settings");
        growSpot.setTitle("All settings");
        // × (0.32.0, D647): closes the full view (Clear stays in the card's menu)
        static_cast<RackSpot&>(*header[3]).onClick = [this] { rack.fold(); };
        static_cast<RackSpot&>(*header[3]).setTitle("Close");
        // the power dot (WP10): the slot's switch, as the card's
        static_cast<RackSpot&>(*header[4]).onClick = [this] { if (from != nullptr && lampParameter != nullptr) rack.toggleLamp(shown); };
        for (auto& h : header)
            static_cast<RackSpot&>(*h).onMenu = [this] { if (from != nullptr) rack.showSlotMenu(shown, *this); };
    }

    void Unfolded::mouseUp(const juce::MouseEvent& e)
    {
        // a right click on the unfolded card, off its knobs: the slot menu (WP11)
        if (e.mods.isPopupMenu() && from != nullptr && e.eventComponent == this)
            rack.showSlotMenu(shown, *this);
    }

    bool Unfolded::readLamp()
    {
        const bool off = RackRow::Card::switchedOff(lampParameter);
        if (off == lampOff)
            return false;
        lampOff = off;
        header[4]->setHelpText(RackRow::Card::lampWords(shown, lampOff));
        static_cast<RackScreen&>(*screen).setDim(lampOff); // WP15 E11
        return true;
    }

    Unfolded::~Unfolded()
    {
        for (auto& k : pool)
            rack.map().remove(*k);
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& c : pickers)
            rack.map().remove(*c);
        for (auto& h : header)
            rack.map().remove(*h);
        for (auto& c : counts) // WP09: the counts and the rings' names
            rack.map().remove(*c);
        for (auto& k : pool)
            for (auto& part : k->parts)
                rack.map().remove(*part);
        for (auto& item : headItems)
            if (item.button != nullptr)
                rack.map().remove(*item.button);
        if (dimmer != nullptr)
            rack.map().remove(*dimmer);
        if (bigPicture != nullptr)
            rack.map().remove(*bigPicture);
        if (screen != nullptr)
            rack.map().remove(*screen); // 0.34.0: a Layer card's big picture
        for (auto& c : captionSpots)
            rack.map().remove(*c);
        rack.map().remove(*this);
    }

    void Unfolded::nameCaptions(const juce::String& opened)
    {
        // 0.35.0: a big screen's group captions by name for the MCP, card.A.G1.opened.group.1 and on, left to right, top down
        for (auto& c : captionSpots)
            rack.map().remove(*c);
        captionSpots.clear();
        if (opened.isEmpty())
            return;
        for (std::size_t i = 0; i < captions.size(); ++i)
        {
            auto spot = std::make_unique<juce::Component>();
            spot->setInterceptsMouseClicks(false, false);
            spot->setBounds(whole(captions[i].at));
            addAndMakeVisible(*spot);
            rack.map().add(opened + ".group." + juce::String(static_cast<int>(i) + 1), *spot, [words = captions[i].words]
            {
                return "group caption, " + words + " (the knobs under it, to the next caption)";
            });
            captionSpots.push_back(std::move(spot));
        }
    }

    void Unfolded::follow(const juce::StringArray& ids)
    {
        // 0.33.0: the knobs of what the picture's drag moves, outlined in the card's colour
        const auto dialOf = [](const juce::Component& c)
        {
            const auto& k = static_cast<const Knob&>(c);
            const auto geo = kit::knobGeometry(k.look());
            return juce::Rectangle<float>(2.0f * geo.outer, 2.0f * geo.outer).withCentre(k.centre());
        };
        std::vector<Knob*> shownKnobs;
        for (int i = 0; i < used; ++i)
            shownKnobs.push_back(pool[static_cast<std::size_t>(i)].get());
        rings->show(pictureEdit::dialsOf(shownKnobs, ids, *this, dialOf), envelopeCard(shown) ? skin().colours.envelopeArc
                                                                          : sampleCard(shown) ? skin().colours.source : skin().colours.filter);
    }

    std::vector<Knob*> Unfolded::knobs() const
    {
        std::vector<Knob*> out;
        for (int i = 0; i < used; ++i)
            out.push_back(pool[static_cast<std::size_t>(i)].get());
        return out;
    }

    bool Unfolded::hitTest(int x, int y) { return static_cast<float>(x) < width && static_cast<float>(y) < height; }

    void Unfolded::show(RackRow::Card* card)
    {
        // its names (card.X.Y.opened...) go; the card's knob names, which led to it, come back
        rack.map().remove(*this);
        if (shownBase.isNotEmpty())
            rack.map().removeAlias(shownBase + ".knob");
        shownBase.clear();
        for (auto& k : pool)
            rack.map().remove(*k);
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& c : pickers)
            rack.map().remove(*c);
        for (auto& h : header)
            rack.map().remove(*h);
        for (auto& c : counts) // WP09: the counts and the rings' names
            rack.map().remove(*c);
        for (auto& k : pool)
            for (auto& part : k->parts)
                rack.map().remove(*part);
        if (bigPicture != nullptr)
        {
            rack.map().remove(*bigPicture);
            bigPicture.reset(); // its drag's gestures end with it
        }
        rack.map().remove(*screen); // 0.34.0: a Layer card's big picture
        nameCaptions({}); // 0.35.0
        rings->show({}, {});
        if (from != nullptr && from != card)
        {
            auto* was = from;
            from = nullptr;
            if (was->view.code == "MORE" || was->view.code == "MOD") // 0.35.0: and a modulator's big screen; 0.34.0: one layer's whole screen has no card in view: its names go with it
                was->forget();
            else
            {
                was->registerNames();
                was->readValues();
            }
        }
        from = card;
        if (card == nullptr)
        {
            setVisible(false);
            if (dimmer != nullptr)
            {
                rack.map().remove(*dimmer);
                dimmer->setVisible(false);
            }
            for (auto& item : headItems)
                if (item.button != nullptr)
                    rack.map().remove(*item.button);
            return;
        }
        setUp();
        setVisible(true);
    }

    void Unfolded::setUp()
    {
        // WP34 (q7 C): every setting the card has, in rows of at most 14 (WP36), the rows balanced, on the card's columns; its
        // top on the card's top; a Sources, Filters or effects card grows right from its left edge and moves left to end
        // at its lane's card edge (918, or 1260), Amp EG and EG grow left, ending at 1260. Its side tab at its right.
        shown = from->view;
        skinShown = rack.skin().revision;
        const int count = Rack::placesOf(shown);
        // 0.32.0 (D647): the full view. Its switches and stepped choices (a setting on or off, a list of named choices)
        // go to the head line; below, only knobs, in the card's order, after the picture
        std::vector<Place> places;
        std::vector<Place> heads;
        for (int i = 0; i < count; ++i)
        {
            Place place { from->settingAt(static_cast<std::size_t>(i)), shown.where() };
            auto* p = rack.parameter(place.setting.id);
            const bool headed = p != nullptr && ! place.setting.chooser
                                && (dynamic_cast<juce::AudioParameterBool*>(p) != nullptr || dynamic_cast<juce::AudioParameterChoice*>(p) != nullptr);
            (headed ? heads : places).push_back(place);
        }
        if (sampleCard(shown))
            sampleScreen::splitHeads(heads, places); // 0.35.0 (D667): Count and First Key knobs, Files on the card
        for (auto& item : headItems)
            if (item.button != nullptr)
                rack.map().remove(*item.button);
        headItems.clear();
        for (const auto& place : heads)
        {
            HeadItem item;
            item.id = place.setting.id;
            item.name = place.setting.name;
            item.choice = dynamic_cast<juce::AudioParameterChoice*>(rack.parameter(item.id)) != nullptr;
            item.button = std::make_unique<CapButton>(rack.skin(), rack.repaints(), item.name, false);
            item.button->small = true;
            if (! item.choice)
            {
                item.button->switchDot = true;
                item.button->kind = CapButton::Kind::toggle;
                item.button->lit = [this, id = item.id] { auto* p = rack.parameter(id); return p != nullptr && p->getValue() >= 0.5f; };
            }
            addChildComponent(*item.button);
            headItems.push_back(std::move(item));
        }
        for (auto& item : headItems)
        {
            auto* p = rack.parameter(item.id);
            if (item.choice)
                item.button->onClick = [this, &item] { showChoice(item); };
            else
                item.button->onClick = [this, p] { if (p != nullptr) { rack.setOneValue(p, p->getValue() >= 0.5f ? 0.0f : 1.0f); remake(); } };
            item.button->setHelpText(shown.where() + dot + item.name + rack.headStateWords({ { item.id, item.name }, shown.where() }) + dot
                                     + (item.choice ? "click: its list" : "click: on or off"));
        }
        // 0.33.0 (D661): Amp EG, EG and a filter with a cutoff open as a big screen: the picture edits, its Curve knobs (an
        // envelope's) or Cutoff and Resonance (a filter's) leave, the rest on the drawing's grid
        big = bigCard(shown);
        std::vector<juce::Point<float>> bigCentres;
        juce::String cutoffId, resonanceId;
        if (big)
        {
            std::vector<Place> kept;
            for (const auto& place : places)
            {
                const auto& n = place.setting.name;
                if (envelopeCard(shown) && place.setting.id.endsWith("Curve"))
                    continue;
                if (cutoffFilter(shown) && n == "Cutoff")
                {
                    cutoffId = place.setting.id;
                    continue;
                }
                if (cutoffFilter(shown) && (n == "Resonance" || n == "Res"))
                {
                    resonanceId = place.setting.id;
                    continue;
                }
                if (eqCard(shown) && (n.endsWith(" Freq") || n.endsWith(" Gain"))) // 0.35.0: set by the bands' points
                    continue;
                kept.push_back(place);
            }
            places = bigGrid(shown, kept, bigCentres, captions);
        }
        else
            captions.clear();
        // its knobs in rows of at most 12 (the picture's room taken from the left lane's 840), the rows balanced
        constexpr int fullMost = static_cast<int>((leftCardsRoom - effectsRow::base - knobsShift - 12.0f) / effectsRow::pitch);
        OpenedShape shape;
        {
            const int n = juce::jmax(1, static_cast<int>(places.size()));
            shape.rows = (n + fullMost - 1) / fullMost;
            shape.across = juce::jmax(1, (n + shape.rows - 1) / shape.rows);
        }
        knobsAcross = shape.across;
        rows = shape.rows;
        plateWidth = shape.plateWidth() + knobsShift + 12.0f;
        width = plateWidth;
        height = juce::jmax(shape.height() + knobsDown, pictureY + pictureH + 12.0f);
        pictureArea = { pictureX, pictureY, pictureW, pictureH };
        {
            // as wide as its head line needs: the light and the name, its switches and choices, the ×
            const auto name = shown.label.isNotEmpty() ? shown.label : shown.typeName;
            float need = 40.0f + widthOf(typeFont(), name) + 16.0f + 30.0f;
            for (const auto& item : headItems)
            {
                auto* p = rack.parameter(item.id);
                const auto words = item.choice && p != nullptr ? item.name + " " + p->getCurrentValueAsText() + juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")) : item.name;
                need += (item.choice ? CapButton::plainWidth(words) : CapButton::switchWidth(words)) + 6.0f;
            }
            plateWidth = juce::jmin(effectsRight - cardsX, juce::jmax(plateWidth, std::ceil(need)));
            width = plateWidth;
        }
        if (big)
        {
            // the drawing's big screen: 1040 by 316 (narrower only where the board is), the picture 592 by 250 at 16, 50
            plateWidth = width = juce::jmin(bigWidth, effectsRight - cardsX);
            knobsAcross = 6;
            rows = bigCentres.empty() ? 1 : juce::roundToInt((bigCentres.back().y - bigKnobY) / bigRowPitch) + 1;
            // 0.34.0: a third row of knobs (the Voices card with Unison, one layer's whole screen): taller to hold its dials
            // and names (60 under the last row's middles), so none is cut at the foot
            height = juce::jmax(bigHeight, bigCentres.empty() ? 0.0f : bigCentres.back().y + 60.0f);
            pictureArea = { bigPictureX, bigPictureY, bigPictureW, bigPictureH };
            if (sampleCard(shown))
            {
                // 0.35.0 (D667): the Sample's, 1240 by 452 (narrower only where the board is), the picture across it
                plateWidth = width = juce::jmin(sampleScreen::width, effectsRight - cardsX);
                rows = bigCentres.empty() ? 1 : juce::roundToInt((bigCentres.back().y - sampleScreen::knobY) / sampleScreen::rowPitch) + 1;
                height = juce::jmax(sampleScreen::height, bigCentres.empty() ? 0.0f : bigCentres.back().y + 60.0f);
                pictureArea = sampleScreen::pictureIn(width);
            }
        }
        // over its card, in the board
        auto* row = from->getParentComponent();
        const auto at = from->area.getPosition() + row->getPosition().toFloat();
        float x = at.x;
        if (envelopeCard(shown))
            x = at.x + from->area.getWidth() - width;
        else
        {
            // WP38: a layer's effect ends at the left lane's card edge as the Sources and Filters; a master effect at its
            // own lane's, 1260
            const float edge = shown.owner == "M" ? effectsRight : cardsX + leftCardsRoom;
            if (x + width > edge)
                x = edge - width;
        }
        x = juce::jmax(cardsX, x);
        // 0.32.0: over the rows, its top on its card's, raised where its foot would pass the rows' foot
        float y = at.y;
        if (const auto rowsNow = rack.rowsArea(); ! rowsNow.isEmpty() && y + height > static_cast<float>(rowsNow.getBottom()) - 4.0f)
            y = juce::jmax(static_cast<float>(rowsNow.getY()) + 4.0f, static_cast<float>(rowsNow.getBottom()) - 4.0f - height);
        // 0.34.0 (the owner's fault report): never over the hint line or the keys in any view (the Play view alone holds
        // only the Layer lane under its lanes): raised as far as needed, never above the strip's foot
        if (const float foot = static_cast<float>(rack.editorBottom()) - 4.0f; y + height + 12.0f > foot)
        {
            y = juce::jmax(static_cast<float>(rack.bodyTop()) + 4.0f, foot - height - 12.0f);
            // a body too short for it (the Play view alone, one layer): over the strip too, under the top bar
            if (y + height + 12.0f > foot)
                y = juce::jmax(topLayout::topBarHeight + 4.0f, foot - height - 12.0f);
        }
        setBounds(whole({ x, y, width, height + 12.0f }));
        // the rows under it dimmed, just behind its shadow
        if (auto* board = getParentComponent())
        {
            if (dimmer->getParentComponent() != board)
                board->addChildComponent(*dimmer);
            dimmer->setBounds(rack.rowsArea());
            dimmer->setVisible(true);
            toFront(false); // 0.34.0: over the Play view's lanes too (the Arp and Chord lanes lay over it)
            dimmer->toBehind(this);
            if (shadow != nullptr && shadow->getParentComponent() == board)
                shadow->toBehind(this);
        }
        const auto base = shown.nameBase();
        // the card's own knob names lead to its knobs while it is open (WP34: card.A.G1.knob.N is card.A.G1.opened.knob.N)
        from->forgetKnobNames();
        shownBase = base;
        rack.map().addAlias(base + ".knob", base + ".opened.knob");
        detailWords = {};
        countWords = {};
        if (envelopeCard(shown))
        {
            // "Env 1 · 1 destination" (WP34): what it moves in the layer, as its modulator panel counted it
            const int source = static_cast<int>(shown.kind == mainKnobs::Kind::eg ? sv3::ModSource::env2 : sv3::ModSource::env1);
            juce::StringArray targets;
            for (const auto& r : rack.routings().rows())
                if (r.layer == shown.layer && r.source == source && ! r.stale && r.targetName.isNotEmpty() && r.amount != 0.0f)
                    targets.addIfNotAlreadyThere(r.targetName);
            countWords = targets.isEmpty() ? juce::String("Not used") : juce::String(targets.size()) + (targets.size() == 1 ? " destination" : " destinations");
            detailWords = shown.typeName + dot + countWords;
        }
        used = 0;
        while (pool.size() < places.size())
        {
            pool.push_back(std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), knobSize, false));
            pool.back()->showsIdle = true; // D404
            pool.back()->wearRings(); // WP09
            addChildComponent(*pool.back());
            auto spot = std::make_unique<RackSpot>(false); // a knob's name: not a stop of the keys (WP12)
            addChildComponent(*spot);
            names.push_back(std::move(spot));
            auto picker = std::make_unique<RackChooser>(rack);
            addChildComponent(*picker);
            pickers.push_back(std::move(picker));
            auto countSpot = std::make_unique<RackSpot>(false);
            addChildComponent(*countSpot);
            counts.push_back(std::move(countSpot));
            countAt.emplace_back();
            countShown.push_back(0);
        }
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            auto& spot = static_cast<RackSpot&>(*names[i]);
            auto& picker = static_cast<RackChooser&>(*pickers[i]);
            const bool on = i < places.size() && places[i].setting.id.isNotEmpty();
            const bool picked = on && places[i].setting.chooser;
            k.setVisible(on && ! picked);
            picker.setVisible(picked);
            spot.setVisible(on);
            if (! on)
                continue;
            const auto topLeft = big ? bigCentres[i] - juce::Point<float>(22.0f, 22.0f) // 0.33.0: the big screen's grid
                                     : shape.knobAt(static_cast<int>(i)) + juce::Point<float>(knobsShift, knobsDown); // after the picture, under the head line
            k.pill = false;
            k.placement.reset();
            k.place(whole(cardKnobBox(topLeft)));
            picker.setBounds(k.box().withHeight(juce::roundToInt(knobSize)));
            spot.setBounds(whole(k.nameArea().translated(k.nameShift, 0.0f) + k.getPosition().toFloat())); // where the name is lettered
            rack.bindKnob(k, places[i], arcColourOf(rack, shown, from->shownOff));
            shapeCardKnob(k, places[i].setting.id); // 0.19.0: Target upright
            picker.bind(places[i]);
            const auto place = places[i];
            spot.onClick = [this, &k, place] { rack.openBox(place, k); };
            spot.setHelpText(place.where + dot + place.setting.name + dot + "click: modulation");
            static_cast<RackSpot&>(*counts[i]).onClick = spot.onClick; // the count opens the box as the name does (D429)
            const auto name = base + ".opened.knob." + juce::String(static_cast<int>(i) + 1);
            if (picked)
                rack.map().add(name, picker, [&picker] { return picker.says(); });
            else
                rack.nameMarks(name, k, place, counts[i].get());
            rack.map().add(name + ".name", spot, [&k] { return "the name of " + k.name + " (a click opens its box)"; });
            used = static_cast<int>(i) + 1;
        }
        screen->setBounds(whole(pictureArea)); // 0.32.0: the picture large at the left
        static_cast<RackScreen&>(*screen).setUp(shown);
        // 0.33.0: a big screen's picture is its editor's; the screen still reads the filter's line. 0.34.0 (D665): a Layer
        // lane card's big screen shows its own picture large, live, with no editor
        // 0.35.0: every other card's big screen shows its picture large, as a Layer card's (genericGrid)
        screen->setVisible(! big || ! ownBigScreen(shown));
        if (bigPicture != nullptr)
            rack.map().remove(*bigPicture);
        rack.map().remove(*screen);
        bigPicture.reset();
        if (big && layerCard(shown) && shown.code != "MOD")
            rack.map().add(base + ".opened.picture", *screen, [this] { return "picture, " + static_cast<RackScreen&>(*screen).layerSays(); });
        else if (big && ! ownBigScreen(shown))
            rack.map().add(base + ".opened.picture", *screen, [this]
            {
                return "picture, " + (shown.code == "MOD" ? shown.label : coolsynth::ui::names::shownType(shown.section, shown.typeName)) + ", large (" + juce::String(screen->getWidth()) + " by "
                       + juce::String(screen->getHeight()) + "), as on the card";
            });
        else if (big)
        {
            countWords.clear(); // what it moves stays in the head's words
            pictureEdit::Context c;
            c.parameter = [this](const juce::String& id) { return rack.parameter(id); };
            c.skin = [this]() -> const kit::Skin& { return skin(); };
            c.follow = [this](const juce::StringArray& ids) { follow(ids); };
            c.where = shown.where();
            if (envelopeCard(shown))
                bigPicture = std::make_unique<pictureEdit::EnvelopeEditor>(std::move(c), shown.layer, shown.kind == mainKnobs::Kind::eg ? 2 : 1);
            else if (eqCard(shown)) // 0.35.0: the bands' points on the curve
                bigPicture = std::make_unique<pictureEdit::EqEditor>(std::move(c), shown.typeId.upToLastOccurrenceOf(".type", false, false));
            else if (sampleCard(shown))
            {
                // 0.35.0 (D667): the recording with its flags; Snap to zero and Fit on the head line (placeHead)
                const int layer = juce::jlimit(0, 1, shown.layer), slot = shown.code.getTrailingIntValue();
                auto sample = std::make_unique<sampleScreen::SampleEditor>(std::move(c), juce::String(layer == 1 ? "pB.g" : "pA.g") + juce::String(slot) + ".",
                                                                            [this, layer, slot] { return rack.processor().getUserFile(layer, slot); },
                                                                            rack.repaints(), rack.map(), base + ".opened.picture");
                for (auto* part : sample->headParts())
                    addChildComponent(*part);
                bigPicture = std::move(sample);
            }
            else
                bigPicture = std::make_unique<pictureEdit::FilterEditor>(std::move(c), true, cutoffId, resonanceId,
                                                                         [this] { return static_cast<RackScreen&>(*screen).shown().line; });
            addAndMakeVisible(*bigPicture);
            bigPicture->setPicture(whole(pictureArea));
            auto* editor = bigPicture.get();
            rack.map().add(base + ".opened.picture", *editor, [editor] { return editor->says(); });
            rings->toFront(false);
        }
        // its head as the card's (WP29): the light and the name; then (0.32.0, D647) its switches and choices, × at the
        // right closing it (Clear stays in the card's menu), a hair line under
        lampParameter = rack.lampOf(shown);
        lampOff = RackRow::Card::switchedOff(lampParameter);
        const auto h = headOf(shown, plateWidth, knobsAcross, countWords.isNotEmpty() ? juce::String() : detailWords); // as paintStill letters it
        header[0]->setBounds({});
        header[0]->setVisible(false);
        header[1]->setBounds(whole({ h.nameX - 2.0f, 8.0f, h.nameWidth + 4.0f, 19.0f }));
        header[2]->setBounds({});
        header[2]->setVisible(false);
        header[1]->setVisible(shown.typeId.isNotEmpty());
        hasClear = false;
        header[3]->setBounds(whole({ width - 26.0f, headLine * 0.5f - 11.0f, 22.0f, 22.0f }));
        header[3]->setVisible(true);
        placeHead(h.nameX + h.nameWidth + (h.detail.isNotEmpty() ? widthOf(moreFont(), h.detail) + 6.0f : 0.0f) + 16.0f, width - 32.0f); // 0.33.0: after a big screen's words
        // its head's spots as a card's
        setHelpText(shown.where());
        header[1]->setHelpText(shown.where() + dot + "click: change type");
        header[3]->setHelpText(shown.where() + dot + "Close the full view (Escape or a click on the dimmed rows does the same)");
        const auto opened = base + ".opened";
        rack.map().add(opened, *this, [this]
        {
            const auto b = getBounds();
            auto words = "full view, " + shown.where() + ", " + juce::String(juce::roundToInt(width)) + " by " + juce::String(juce::roundToInt(height)) + " at "
                         + juce::String(b.getX()) + ", " + juce::String(b.getY()) + ", " + juce::String(used) + " knobs, " + juce::String(knobsAcross) + " across, "
                         + juce::String(rows) + (rows == 1 ? " row" : " rows") + (detailWords.isNotEmpty() ? ", " + detailWords : juce::String());
            if (const auto head = headWords(); ! head.isEmpty())
                words << ", its head: " << head.joinIntoString(", ");
            return words + ", the picture " + juce::String(juce::roundToInt(pictureW)) + " by " + juce::String(juce::roundToInt(pictureH))
                   + " at its left, the rows dimmed (x, Escape or a click on the dimmed rows closes it)";
        });
        rack.map().add(opened + ".close", *header[3], [] { return juce::String("button, x: closes the full view"); });
        if (shown.typeId.isNotEmpty())
            rack.map().add(opened + ".type", *header[1], [this] { return "button, the type " + coolsynth::ui::names::shownType(shown.section, shown.typeName) + " (a click opens the list; or a choice by name)"; });
        rack.map().remove(*header[0]);
        rack.map().remove(*header[2]);
        rack.map().addAlias(opened + ".shrink", opened + ".close");
        rack.map().addAlias(opened + ".grow", opened + ".close");
        rack.map().addAlias(opened + ".arrow", opened + ".close");
        rack.map().add(opened + ".dim", *dimmer, [this] { return "the rows dimmed under the full view, " + juce::String(dimmer->getWidth()) + " by " + juce::String(dimmer->getHeight()) + " (a click closes it)"; });
        nameCaptions(opened); // 0.35.0
        for (auto& item : headItems)
            if (item.button->isVisible())
            {
                auto* b = item.button.get();
                rack.map().add(opened + ".head." + item.name.removeCharacters(" "), *b, [this, b, id = item.id, choice = item.choice, name = item.name]
                {
                    auto* p = rack.parameter(id);
                    const auto value = p == nullptr ? juce::String() : choice ? p->getCurrentValueAsText() : p->getValue() >= 0.5f ? juce::String("on") : juce::String("off");
                    const auto state = rack.headStateWords({ { id, name }, shown.where() }).replace(dot, ", ").trimCharactersAtStart(", ");
                    return (choice ? "button, " + name + ": " + value + (state.isNotEmpty() ? ", " + state : juce::String()) + " (a click opens its list)"
                                   : "switch, " + name + ": " + value + (state.isNotEmpty() ? ", " + state : juce::String()) + " (a click switches it)")
                           + juce::String(b->isVisible() ? "" : " (not shown)");
                });
            }
        // the power dot (WP10): the slot's switch, where the card's head has it; the same words and name
        static_cast<RackScreen&>(*screen).setDim(lampOff); // WP15 E11
        if (h.power.has_value())
            header[4]->setBounds(whole(juce::Rectangle<float>(18.0f, 19.0f).withCentre(*h.power + juce::Point<float>(0.0f, headLine * 0.5f - headerMiddle)))); // WP36: the 12 dot and 3 each side; 0.32.0 on the head line's middle
        header[4]->setVisible(lampParameter != nullptr && h.power.has_value());
        header[4]->setHelpText(RackRow::Card::lampWords(shown, lampOff));
        if (lampParameter != nullptr)
            rack.map().add(opened + ".lamp", *header[4], [this]
            {
                return juce::String("lamp, ") + (lampOff ? "off: the slot is switched off (a click switches it on)" : "on: the slot plays (a click switches it off)");
            });
        cardShownAt = from->area + row->getPosition().toFloat();
        remake();
        readValues();
    }

    void Unfolded::lookAgain()
    {
        if (from == nullptr)
            return;
        if (from->view.empty || from->view.nameBase() != shown.nameBase())
        {
            rack.fold();
            return;
        }
        // its card changed or moved (WP34: it opens on its card's place), or another look was chosen (0.11.0 repair: its
        // knobs' bands and its screen in the new colours; only on a skin change)
        if (! (from->view == shown) || from->area + from->getParentComponent()->getPosition().toFloat() != cardShownAt
            || skinShown != rack.skin().revision)
            setUp();
        readValues(); // a knob may have gone idle (D404: a layer soloed or emptied)
    }

    void Unfolded::readValues()
    {
        for (int i = 0; i < used; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            if (pickers[static_cast<std::size_t>(i)]->isVisible())
                (void) static_cast<RackChooser&>(*pickers[static_cast<std::size_t>(i)]).refresh();
            if (! k.isVisible())
                continue;
            const bool moved = k.refresh();
            if (rack.ringKnob(k) && ! moved)
                rack.repaints().ask(k);
        }
        (void) static_cast<RackScreen&>(*screen).refresh();
        if (bigPicture != nullptr) // 0.33.0: the big screen's picture and its handles follow the settings
            (void) bigPicture->readValues();
        bool idleMoved = readLamp(); // WP10: the dot and the name, in the kept image; D404: an idle knob's still part is pale, there too
        idleMoved = readNumbers() || idleMoved; // WP11 bundle 4: the controller's knob numbers, 1 to 8, in the kept image
        for (auto& k : pool)
            idleMoved = k->takeIdleChange() || idleMoved;
        idleMoved = placeCounts() || idleMoved; // WP09: the counts are in the kept image too
        // 0.32.0: the head's switches lit and choices' values, in the kept image
        juce::String headNow;
        for (auto& item : headItems)
        {
            item.button->setHelpText(shown.where() + dot + item.name + rack.headStateWords({ { item.id, item.name }, shown.where() }) + dot
                                     + (item.choice ? "click: its list" : "click: on or off"));
            idleMoved = item.button->refresh() || idleMoved;
            if (auto* p = rack.parameter(item.id))
                headNow << p->getCurrentValueAsText() << "|";
        }
        if (headNow != headShown && from != nullptr)
        {
            headShown = headNow;
            const auto h = headOf(shown, plateWidth, knobsAcross, countWords.isNotEmpty() ? juce::String() : detailWords);
            placeHead(h.nameX + h.nameWidth + (h.detail.isNotEmpty() ? widthOf(moreFont(), h.detail) + 6.0f : 0.0f) + 16.0f, width - 32.0f); // 0.33.0: after a big screen's words
            idleMoved = true;
        }
        if (idleMoved)
            remake();
    }

    bool Unfolded::readNumbers()
    {
        // the card the controller's knobs follow, unfolded: each knob of the page its number (D406, WP11 bundle 4)
        std::vector<int> numbers(static_cast<std::size_t>(used), 0);
        if (from != nullptr && from->shownOnKnobs)
        {
            const auto page = rack.model().controllerPage();
            for (int i = 0; i < used; ++i)
                if (auto* p = pool[static_cast<std::size_t>(i)]->parameter())
                    for (std::size_t n = 0; n < page.ids.size(); ++n)
                        if (page.ids[n] == p->getParameterID() && rack.model().controllerHasKnob(static_cast<int>(n) + 1))
                            numbers[static_cast<std::size_t>(i)] = static_cast<int>(n) + 1;
        }
        std::vector<juce::StringArray> marks(static_cast<std::size_t>(used));
        const auto badges = rack.model().controllerBadgesOf(idsOf(pool, used));
        for (int i = 0; i < used; ++i) // WP12: each knob's description says its marks; K11: a learned control's too
        {
            const auto at = static_cast<std::size_t>(i);
            marks[at] = marksOf(numbers[at], badges[at]);
            pool[at]->setControllerMarks(marks[at]);
        }
        auto pins = pinsOf(rack.model(), pool, used);
        if (numbers == numbersShown && marks == marksShown && pins == pinsShown)
            return false;
        numbersShown = std::move(numbers);
        marksShown = std::move(marks);
        pinsShown = std::move(pins);
        return true;
    }

    bool Unfolded::placeCounts()
    {
        bool changed = false;
        const auto n = static_cast<std::size_t>(knobsAcross);
        float left = 4.0f;
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            std::optional<juce::Rectangle<float>> at;
            if (static_cast<int>(i) < used && pool[i]->isVisible())
            {
                // the next knob in its row (WP34: rows of `knobsAcross`)
                const bool sameLine = (i + 1) % n != 0;
                std::optional<juce::Rectangle<float>> next;
                if (i + 1 < pool.size() && static_cast<int>(i + 1) < used && pool[i + 1]->isVisible() && sameLine)
                    next = Rack::nameTextArea(*pool[i + 1]).translated(-pool[i + 1]->nameShift, 0.0f); // where it stands unmoved
                if (i % n == 0)
                    left = 4.0f; // a new line
                at = Rack::countArea(*pool[i], next, plateWidth - 4.0f, left);
                left = (at.has_value() ? at->getRight() : Rack::nameTextArea(*pool[i]).getRight()) + 3.0f;
            }
            else
                pool[i]->nameShift = 0.0f;
            if (static_cast<int>(i) < used) // the name's click spot where the name is lettered (0.10.4)
                names[i]->setBounds(whole(pool[i]->nameArea().translated(pool[i]->nameShift, 0.0f) + pool[i]->getPosition().toFloat()));
            changed = changed || at != countAt[i] || pool[i]->count != countShown[i];
            countAt[i] = at;
            countShown[i] = pool[i]->count;
            counts[i]->setVisible(at.has_value());
            if (at.has_value())
            {
                counts[i]->setBounds(whole(at->expanded(2.0f, 0.0f)));
                counts[i]->setHelpText(rack.countWords({ from != nullptr ? from->settingAt(i) : mainKnobs::Setting {}, shown.where() }));
            }
        }
        return changed;
    }

    void Unfolded::paintStill(juce::Graphics& g)
    {
        if (from == nullptr)
            return;
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        const juce::Rectangle<float> all { 0.0f, 0.0f, width, height };
        const juce::Rectangle<float> plate { 0.0f, 0.0f, plateWidth, height };
        // raised (WP34, q12 A): the menus' ground, its side column's "‹" at its right (WP39; 0.25.0, D604), a 1 px line inside and one outside round
        // all of it; its soft shadow drawn behind it on the board (the 0.11.0 repair's FloatShadow)
        kit::noteDrawn("plate", all);
        g.setColour(p.floatGround);
        g.fillRoundedRectangle(all, 6.0f);
        // 0.32.0 (D647): the full view: no side column; the head line 34 high (the light and the name on its middle, the
        // switches and choices, × at the right), a hair line under it; the picture large at the left
        g.setColour(p.hair);
        g.fillRect(9.0f, headLine - 1.0f, plateWidth - 18.0f, 1.0f);
        kit::noteDrawn("rule", { 9.0f, headLine - 1.0f, plateWidth - 18.0f, 1.0f }, "head line");
        // 0.18.1 (D575, "watch out for overlapping text"): the head says "Env 1" as the normal card's; what it moves goes
        // under the picture, 8 down
        RackRow::Card::paintHeader(g, rack, shown, plate.withY(headLine * 0.5f - headerMiddle), knobsAcross, lampOff, countWords.isNotEmpty() ? juce::String() : detailWords, false);
        { const auto ink = crossInk(width); paintCross(g, p.dim, ink.withCentre({ ink.getCentreX(), headLine * 0.5f })); } // the x on the head line's middle
        kit::noteDrawn("cross", header[3]->getBounds().toFloat(), "close");
        for (const auto& item : headItems)
            if (item.button->isVisible())
            {
                kit::noteDrawn("button", item.button->getBounds().toFloat(), item.name);
                item.button->paintStill(g, item.button->getBounds().toFloat());
            }
        if (! big) // 0.33.0: a big screen's editor draws its own
            kit::drawScreen(g, skin, pictureArea, lampOff ? offScreenOpacity : 1.0f);
        for (const auto& c : captions) // 0.33.0: the big screen's groups, 10 semibold in the small lettering's ink
        {
            letter(g, kit::cssFont(kit::Face::labelBold, 10.0f), p.dim, c.words, c.at.getX(), c.at.getCentreY());
            kit::noteDrawn("caption", c.at, c.words);
        }
        if (countWords.isNotEmpty())
            letter(g, fittedTo(moreFont(), countWords, pictureArea.getWidth()), p.dim, countWords, pictureArea.getX(), pictureArea.getBottom() + 8.0f);
        if (rows > 1 && ! big)
        {
            g.setColour(p.hair);
            g.fillRect(pictureArea.getRight() + 12.0f, sepY + knobsDown, plateWidth - pictureArea.getRight() - 21.0f, 1.0f); // between the knob rows
        }
        kit::drawRaisedEdge(g, skin, all, 6.0f);
        for (int i = 0; i < used; ++i)
            if (pool[static_cast<std::size_t>(i)]->isVisible())
            {
                RackRow::Card::paintKnobStill(g, rack, *pool[static_cast<std::size_t>(i)], {});
                if (const auto& at = countAt[static_cast<std::size_t>(i)]; at.has_value())
                    RackRow::Card::paintCount(g, rack, *pool[static_cast<std::size_t>(i)], *at);
                const auto at = static_cast<std::size_t>(i);
                pool[at]->ground = Knob::Ground::floating; // WP36: the dashed track's gaps on the menus' ground
                if (at < marksShown.size() && ! marksShown[at].isEmpty()) // WP36: the pin's number is on the cap
                {
                    // WP36 repair: the controller's knob number as on a card, the outlined square at the knob's top
                    // right; a learned control's mark at its own place
                    auto marks = marksShown[at];
                    if (marks[0].containsOnly("0123456789"))
                    {
                        paintKnobBadge(g, skin, pool[at]->centre() + pool[at]->getPosition().toFloat(), marks[0]);
                        marks.remove(0);
                    }
                    if (! marks.isEmpty())
                        paintKnobMarks(g, skin, pool[at]->box().toFloat(), marks);
                }
            }
            else if (pickers[static_cast<std::size_t>(i)]->isVisible())
                RackRow::Card::paintKnobName(g, rack, *pool[static_cast<std::size_t>(i)], {});
    }

    // ---- The knob's box ----------------------------------------------------------------------------------------------

    namespace
    {
        // .box at the drawing's (393, 439): 320 wide, 1 px edge, padding 10 by 12. Its parts in its own coordinates.
        // WP29's knobBox(): the head's words on a line of 16 from 9 (its middle 17), the value on a line of 13 from 27
        constexpr float boxPad = 13.0f, boxHeaderMiddle = 17.0f, boxValueY = 28.0f, boxRowsTop = 46.0f, boxRowHeight = 26.0f;
        // The drawing's box beside the knob of its setting (P2's Cutoff, whose .kb is at 454, 528.42). Opened by a click on
        // a name, every knob's box has the same offset from it, kept inside the editor (D444 view 1, way C)
        constexpr float boxFromKnobX = -85.0f, boxFromKnobY = -89.42f; // from the knob's middle (the .kb is 48 wide) and its top
        // WP29's knobBox(): 10 beside the knob's .kb, 34 from a card knob's middle; its top 30 over the knob's middle;
        // flipped to the knob's left where its right would pass 8 before the window's edge
        constexpr float besideGap = 10.0f, knobColumn = 48.0f, overMiddle = 30.0f, edgeRoom = 8.0f;
        // A row (WP29's knobBox()): a dot of 9 at 13, the source at 30, the amount's bar 150 wide at 110, remove at 270 in
        // the box; their middle 11.5 into the row of 26. In the row, from the box's 13
        constexpr float rowNameX = 17.0f, rowBarX = 97.0f, rowBarWidth = 150.0f, rowRemoveX = 257.0f, rowMiddle = 11.5f;
        // the footer's links at the right (WP15's polish): Remove all, then Reset value, 16 apart
        constexpr const char* boxResetWords = "Reset value";
        constexpr const char* boxRemoveAllWords = "Remove all";
        // 0.17.0 (WP41): the foot's links are the designer's small buttons (Fold, the settings card's Matrix): 14 high, Inter 9
        // SemiBold, 6 each side of the words, the small fill, 6 apart, 5 under the foot's line's middle
        constexpr float boxFooterGap = 6.0f, boxButtonHeight = 14.0f, boxButtonPad = 6.0f, boxButtonDown = 5.0f;
        juce::Font boxButtonFont() { return kit::cssFont(kit::Face::labelBold, 9.0f); }
        float boxButtonWidth(const juce::String& words) { return std::ceil(widthOf(boxButtonFont(), words) + 2.0f * boxButtonPad); }
        int removableCount(const std::vector<coolsynth::ui::RoutingRow>& rows)
        {
            return static_cast<int>(std::count_if(rows.begin(), rows.end(), [](const auto& r) { return r.kind != coolsynth::ui::RoutingRow::Kind::builtIn; }));
        }
    }

    /** A routing's amount in the box (.bar with its fill from the middle in --barfill2, as the drawing has it), dragged
        as the Matrix's amount is: left or right, the bar's width for the whole travel, Shift a quarter as fast, one undo
        step a drag; a double-click sets none; the wheel nudges. Its number is the amount's setting's own text (D378). */
    class BoxAmount final : public juce::Component, public Settable
    {
    public:
        explicit BoxAmount(Rack& r) : rack(r)
        {
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
            setWantsKeyboardFocus(true); // WP12: the amount's keys
            setMouseClickGrabsKeyboardFocus(false);
        }

        RoutingRow row {};

        [[nodiscard]] juce::RangedAudioParameter* parameter() const
        {
            const auto part = row.layer == 1 ? pv::Part::b : pv::Part::a;
            if (row.kind == RoutingRow::Kind::matrix)
                return rack.parameter(pv::matrixParameterId(part, row.index + 1, "amount"));
            if (row.kind == RoutingRow::Kind::effectRoute)
                return rack.parameter(pv::effectRouteParameterId(part, row.index + 1, "amount"));
            return nullptr;
        }

        void show(const RoutingRow& r)
        {
            row = r;
            const auto text = parameter() != nullptr ? parameter()->getCurrentValueAsText() : juce::String();
            // its name to a screen reader (WP12): "LFO 1 amount"
            if (const auto title = rack.routings().sourceName(r.layer, r.source) + " amount"; title != getTitle())
                setTitle(title);
            events.changed(*this, r.amount != shownAmount || text != shownText);
            if (r.amount == shownAmount && text == shownText)
                return;
            shownAmount = r.amount;
            shownText = text;
            // WP11: "Warmth → Cutoff: -35 % · drag · Shift: fine · double-click: 0"
            setHelpText(rack.routings().sourceName(r.layer, r.source) + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 "))
                        + r.targetName.fromLastOccurrenceOf(dot, false, false) + ": " + shownText + dot + "drag" + dot + "Shift: fine" + dot + "double-click: 0");
            if (inView(*this))
                rack.repaints().ask(*this);
        }

        [[nodiscard]] const juce::String& text() const noexcept { return shownText; }

        bool setFromOutside(float travel, juce::String& said) override
        {
            auto* p = parameter();
            if (p == nullptr)
            {
                said = "it has no amount to set (a connection the engine always makes)";
                return false;
            }
            setAmountTo(juce::jlimit(0.0f, 1.0f, travel) * 2.0f - 1.0f);
            said = shownText;
            return true;
        }

        /** To `amount` (-1 to 1), one undo step: the MCP's click, the screen reader's value, Home and End. */
        void setAmountTo(float amount)
        {
            auto* p = parameter();
            if (p == nullptr)
                return;
            events.byPlayer();
            rack.model().beginDrag(*p);
            rack.routings().setAmount(row, juce::jlimit(-1.0f, 1.0f, amount));
            rack.model().endDrag(*p);
            show(row.kind == RoutingRow::Kind::matrix || row.kind == RoutingRow::Kind::effectRoute ? withAmount(p) : row);
        }

        /** The amount's keys (WP12): 1 % an arrow, 0.1 % with Shift, 10 % a Page key, -100 % and +100 % on Home and End,
            Delete 0 % (the double-click's). Steps within 300 ms are one undo step. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            auto* p = parameter();
            if (p == nullptr)
                return false;
            const auto step = controls::keyStep(key, 0, true);
            using K = controls::KeyStep::Kind;
            switch (step.kind)
            {
                case K::none: return false;
                case K::by:
                {
                    events.byPlayer();
                    const float now = p->convertFrom0to1(p->getValue());
                    rack.model().nudge(*p, p->convertTo0to1(juce::jlimit(-1.0f, 1.0f, now + step.by)) - p->getValue());
                    show(withAmount(p));
                    return true;
                }
                case K::minimum: setAmountTo(-1.0f); return true;
                case K::maximum: setAmountTo(1.0f); return true;
                case K::reset:
                    events.byPlayer();
                    rack.routings().setAmount(row, 0.0f); // one undo step, as the double-click
                    show(withAmount(p));
                    return true;
            }
            return false;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            // a slider from -100 % to +100 % by 1 % (WP12), its text the amount's own
            controls::SettingValue::Source source;
            source.text = [this] { return shownText; };
            source.number = [this] { return static_cast<double>(shownAmount < -1.0f ? 0.0f : shownAmount); };
            source.set = [this](double v) { setAmountTo(static_cast<float>(v)); };
            source.readOnly = [this] { return parameter() == nullptr; };
            source.minimum = -1.0;
            source.maximum = 1.0;
            source.interval = 0.01;
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
        }

        /** The value events raised (WP12): for tests. */
        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        void paint(juce::Graphics& g) override
        {
            const auto& p = rack.skin().colours;
            const auto area = getLocalBounds().toFloat();
            // The amount off the fill (D414, as built): right-aligned in its own room past the bar's track, 4 clear of it
            // at every amount (the drawing letters it on the bar, where a large amount's fill runs under it)
            const float room = std::ceil(kit::shapedWidth(Knob::numberFont(), "-100 %"));
            // WP29's knobBox(): the track a dark well, 3 round, its middle a line in wellDim, the fill from the middle in the
            // source's colour
            const auto track = area.withTrimmedRight(room + 4.0f);
            kit::noteDrawn("well", track);
            g.setColour(p.well);
            g.fillRoundedRectangle(track, 3.0f);
            const auto inside = track.reduced(1.0f);
            const float half = inside.getWidth() * 0.5f, middle = inside.getX() + half, a = juce::jlimit(-1.0f, 1.0f, shownAmount);
            if (std::abs(a) > 0.0f)
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(whole(inside));
                g.setColour(rack.sourceColour(row.source));
                g.fillRect(juce::Rectangle<float>(std::min(middle, middle + a * half), inside.getY(), std::abs(a) * half, inside.getHeight()));
            }
            g.setColour(p.wellDim);
            g.fillRect(std::round(middle - 0.5f), inside.getY(), 1.0f, inside.getHeight());
            letterCaps(g, Knob::numberFont(), p.number, shownText, area.getRight() - room, area.getCentreY(), room, juce::Justification::centredRight);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            downX = e.position.x;
            auto* p = parameter();
            start = p != nullptr ? p->convertFrom0to1(p->getValue()) : row.amount;
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            auto* p = parameter();
            if (p == nullptr || e.mods.isPopupMenu())
                return;
            const float dx = e.position.x - downX;
            downX = e.position.x;
            if (dx == 0.0f)
                return;
            if (! dragging)
            {
                rack.model().beginDrag(*p);
                dragging = true;
            }
            start = juce::jlimit(-1.0f, 1.0f, start + dx * 2.0f / juce::jmax(1.0f, static_cast<float>(getWidth()) - 2.0f) / (e.mods.isShiftDown() ? 4.0f : 1.0f));
            rack.routings().setAmount(row, start);
            events.byPlayer();
            show(withAmount(p));
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (dragging)
                if (auto* p = parameter())
                    rack.model().endDrag(*p);
            dragging = false;
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            auto* p = parameter();
            if (p == nullptr || e.mods.isPopupMenu())
                return;
            events.byPlayer();
            rack.routings().setAmount(row, 0.0f); // one undo step
            show(withAmount(p));
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            auto* p = parameter();
            if (p == nullptr || wheel.deltaY == 0.0f)
                return;
            events.byPlayer();
            rack.model().nudge(*p, wheel.deltaY > 0.0f ? Knob::wheelStep : -Knob::wheelStep);
            show(withAmount(p));
        }

    private:
        RoutingRow withAmount(const juce::RangedAudioParameter* p) const
        {
            auto r = row;
            r.amount = p->convertFrom0to1(p->getValue());
            return r;
        }

        Rack& rack;
        float shownAmount = -9.0f, downX = 0.0f, start = 0.0f;
        juce::String shownText;
        bool dragging = false;
        controls::ValueEvents events;
    };

    /** A row of the box: its dot, its source and "fixed" are in the box's kept image; its amount and remove are
        components. Kept in a pool: a removed routing's row is hidden, never deleted inside its own click. */
    class KnobBox::Row final : public juce::Component
    {
    public:
        explicit Row(Rack& r) : amount(r)
        {
            addChildComponent(amount);
            addChildComponent(remove);
            amount.setBounds(whole({ rowBarX, rowMiddle - 9.5f, rowBarWidth, 19.0f }));
            remove.setBounds(whole({ rowRemoveX - 6.0f, rowMiddle - 10.0f, 26.0f, 20.0f }));
            setInterceptsMouseClicks(false, true);
        }

        BoxAmount amount;
        RackSpot remove;
    };

    /** "×", "Show in the matrix ›" and "Reset": lettering in the box's image, a click area over it. */
    class KnobBox::Link final : public juce::Component, public Clickable
    {
    public:
        Link()
        {
            setWantsKeyboardFocus(true); // WP12: Return and Space press it
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        std::function<void()> onClick;
        void click() override
        {
            if (onClick)
                onClick();
        }
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! focus::isPressKey(key))
                return false;
            click();
            return true;
        }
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
    };

    /** The box's tail (WP27 pick 4 A): a point 7 by 14 in the gap toward its knob, filled as the box's plate with its
        edge on the two outer sides; 1 px over the plate's edge so the edge opens where it joins. */
    class KnobBox::Tail final : public juce::Component
    {
    public:
        explicit Tail(KnobBox& o) : owner(o)
        {
            setInterceptsMouseClicks(false, false);
            setVisible(false);
        }
        bool pointsLeft = true;

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const float w = static_cast<float>(getWidth()), h = static_cast<float>(getHeight());
            juce::Path edge;
            if (pointsLeft)
            {
                edge.startNewSubPath(w, 0.0f);
                edge.lineTo(0.5f, h * 0.5f);
                edge.lineTo(w, h);
            }
            else
            {
                edge.startNewSubPath(0.0f, 0.0f);
                edge.lineTo(w - 0.5f, h * 0.5f);
                edge.lineTo(0.0f, h);
            }
            auto fill = edge;
            fill.closeSubPath();
            g.setColour(p.floatGround); // the box's plate (WP29's floatPlate)
            g.fillPath(fill);
            g.setColour(p.boxEdge);
            g.strokePath(edge, juce::PathStrokeType(1.0f));
            kit::noteDrawn("tail", getLocalBounds().toFloat());
        }

    private:
        KnobBox& owner;
    };

    KnobBox::KnobBox(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        makeSeeThrough();
        tail = std::make_unique<Tail>(*this);
        shadow = std::make_unique<FloatShadow>(skin(), *this, 12.0f); // q12's soft shadow, behind it on the board
        closeLink = std::make_unique<Link>();
        matrixLink = std::make_unique<Link>();
        resetLink = std::make_unique<Link>();
        removeAllLink = std::make_unique<Link>();
        closeLink->onClick = [this] { close(); };
        matrixLink->onClick = [this] { showInMatrix(); };
        // RESET VALUE resets the setting, never its modulation (WP15's polish, as Serum 2's Reset Control and Surge XT's
        // double-click reset the value; both take modulation off apart); REMOVE ALL takes every modulation off at once
        resetLink->onClick = [this]
        {
            if (auto* p = rack.parameter(shown.setting.id))
                rack.model().resetToDefault(*p); // one undo step
            refresh(false);
        };
        removeAllLink->onClick = [this]
        {
            (void) rack.removeModulations(movers); // one undo step, its notice; fixed connections stay
            refresh(false);
        };
        closeLink->setHelpText("Close" + dot + "click");
        matrixLink->setHelpText("Show in the Matrix" + dot + "click"); // WP11 (D429): as the drawing prints it
        removeAllLink->setHelpText("Remove all modulation" + dot + "click");
        removeAllLink->setTitle("Remove all modulation");
        for (auto* l : { closeLink.get(), matrixLink.get(), resetLink.get() })
            addAndMakeVisible(*l);
        addChildComponent(*removeAllLink);
        value = std::make_unique<Readout>(repaints(), [this]
        {
            auto* p = rack.parameter(shown.setting.id);
            return p != nullptr ? p->getCurrentValueAsText() : juce::String();
        },
        [this](juce::Graphics& g, const juce::String& text)
        {
            kit::wordInk(g, skin().colours.number);
            g.setFont(Knob::numberFont());
            kit::shapedText(g, text, juce::Rectangle<float>(0.0f, 0.0f, 290.0f, 11.5f), juce::Justification::centredLeft, false);
        });
        addAndMakeVisible(*value);
        value->setBounds(whole({ boxPad, boxValueY, 294.0f, 11.5f }));
        auto& map = rack.map();
        map.add("box", *this, [this] { return isVisible() ? "the box of " + shown.where + dot + shown.setting.name : juce::String("the knob's box, closed"); });
        map.add("box.close", *closeLink, [] { return juce::String("button, closes the box"); });
        map.add("box.matrix", *matrixLink, [] { return juce::String("button, Show in the matrix"); });
        map.add("box.reset", *resetLink, [] { return juce::String("button, Reset value: the setting back to its start, its modulation stays"); });
        map.add("box.removeAll", *removeAllLink, [] { return juce::String("button, Remove all modulation: every routing on the setting, one undo step"); });
        setVisible(false);
    }

    KnobBox::~KnobBox()
    {
        auto& map = rack.map();
        map.remove(*this);
        for (auto* l : { closeLink.get(), matrixLink.get(), resetLink.get(), removeAllLink.get() })
            map.remove(*l);
        for (auto& row : pool)
        {
            map.remove(row->amount);
            map.remove(row->remove);
        }
    }

    bool KnobBox::hitTest(int, int y) { return static_cast<float>(y) < height; }

    void KnobBox::open(const Place& p, juce::Rectangle<float> at)
    {
        shown = p;
        resetLink->setHelpText("Reset value: " + p.setting.name + ", its modulation stays" + dot + "click");
        // to a screen reader (WP12): the box named by the knob's place, its links by their words
        nameRegion(p.where + dot + p.setting.name);
        setFocusContainerType(FocusContainerType::keyboardFocusContainer); // WP12: Tab stays inside while the focus is
        ringOpener(false);
        opener = nullptr;
        closeLink->setTitle("Close");
        matrixLink->setTitle("Show in the Matrix");
        resetLink->setTitle("Reset value of " + p.setting.name);
        value->titleOf = [](const juce::String&) { return juce::String("Value"); };
        anchor = at;
        besideMiddle.reset();
        movers.clear();
        setVisible(true);
        refresh(true);
    }

    void KnobBox::openBeside(const Place& p, juce::Rectangle<float> at, float knobMiddle)
    {
        open(p, at);
        besideMiddle = knobMiddle;
        refresh(true);
    }

    void KnobBox::setOpener(juce::Component* c)
    {
        ringOpener(false);
        opener = c;
        ringOpener(true);
        placeTail();
    }

    void KnobBox::ringOpener(bool on)
    {
        // the knob keeps a ring while its box stands (WP27 pick 4 A)
        if (auto* knob = dynamic_cast<Knob*>(opener.getComponent()))
            knob->setBoxOpen(on && isVisible());
    }

    juce::Rectangle<int> KnobBox::tailArea() const
    {
        return tail != nullptr && tail->isVisible() ? tail->getBounds() : juce::Rectangle<int>();
    }

    void KnobBox::placeTail()
    {
        // beside its knob: a point at the knob's middle (a bar's), on the side toward it, kept along the plate's side
        auto* board = getParentComponent();
        if (tail == nullptr || board == nullptr || ! isVisible() || ! besideMiddle.has_value())
        {
            if (tail != nullptr)
                tail->setVisible(false);
            return;
        }
        if (tail->getParentComponent() != board)
            board->addChildComponent(*tail);
        float pointY = besideMiddle.value_or(anchor.getCentreY());
        if (auto* knob = dynamic_cast<Knob*>(opener.getComponent()); knob != nullptr && knob->getParentComponent() != nullptr)
            pointY = board->getLocalPoint(knob, knob->centre()).y;
        const auto plate = getBounds().toFloat().withHeight(height);
        tailLeft = plate.getX() >= anchor.getRight();
        const float y = juce::jlimit(plate.getY() + 8.0f, juce::jmax(plate.getY() + 8.0f, plate.getBottom() - 8.0f - tailHeight), pointY - tailHeight * 0.5f);
        const float x = tailLeft ? plate.getX() - tailWidth : plate.getRight() - 1.0f;
        tail->pointsLeft = tailLeft;
        tail->setBounds(whole({ x, y, tailWidth + 1.0f, tailHeight }));
        tail->setVisible(true);
        tail->toFront(false);
        tail->repaint();
    }

    void KnobBox::close()
    {
        if (! isVisible())
            return;
        const bool hadFocus = holdsFocus();
        ringOpener(false);
        setVisible(false);
        if (tail != nullptr)
            tail->setVisible(false);
        movers.clear();
        for (auto& row : pool)
            row->setVisible(false);
        // WP12: Escape or Close with the focus inside gives it back to the knob the box was opened from
        if (auto* back = opener.getComponent(); hadFocus && back != nullptr && back->isVisible())
            focus::moveTo(*back, focus::cameByKeys() ? focus::How::keys : focus::How::program);
    }

    bool KnobBox::holdsFocus() const
    {
        auto* f = focus::current();
        return isVisible() && f != nullptr && isParentOf(f);
    }

    void KnobBox::focusOn(int source)
    {
        if (! isVisible())
            return;
        juce::Component *first = nullptr, *match = nullptr;
        for (std::size_t i = 0; i < movers.size() && i < pool.size(); ++i)
            if (movers[i].kind != RoutingRow::Kind::builtIn)
            {
                if (first == nullptr)
                    first = &pool[i]->amount;
                if (match == nullptr && movers[i].source == source)
                    match = &pool[i]->amount;
            }
        auto* to = match != nullptr ? match : first != nullptr ? first : closeLink.get();
        focus::moveTo(*to, focus::cameByKeys() ? focus::How::keys : focus::How::program);
    }

    std::unique_ptr<juce::AccessibilityHandler> KnobBox::createAccessibilityHandler()
    {
        // not modal: a click outside closes it, as built; titled by the knob's place (WP12 "The focus order")
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::dialogWindow);
    }

    void KnobBox::refresh(bool force)
    {
        if (! isVisible())
            return;
        auto now = rack.routings().movers(shown.setting.id);
        const bool movable = rack.routings().canBeMoved(shown.setting.id);
        // what is printed: the sources, which rows are built in, how many
        bool still = force || now.size() != movers.size() || movable != canBeMoved;
        for (std::size_t i = 0; ! still && i < now.size(); ++i)
            still = now[i].source != movers[i].source || now[i].kind != movers[i].kind || now[i].layer != movers[i].layer || now[i].index != movers[i].index;
        movers = std::move(now);
        canBeMoved = movable;
        const int lines = juce::jmax(1, static_cast<int>(movers.size()));
        const float footer = boxRowsTop + boxRowHeight * static_cast<float>(lines) + 8.0f;
        height = footer + 29.5f;
        if (still)
        {
            // beside the knob as the drawing has it, kept inside the editor under its tab row (34 high, WP29)
            float x = juce::jlimit(rowLeft, rowRight - width, anchor.getCentreX() + boxFromKnobX);
            float y = juce::jlimit(static_cast<float>(rack.editorTop()) + 34.0f, juce::jmax(static_cast<float>(rack.editorTop()) + 34.0f, static_cast<float>(rack.editorBottom()) - height - 12.0f),
                                   anchor.getY() + boxFromKnobY);
            if (besideMiddle.has_value())
            {
                // beside its knob (D489, WP29's knobBox()): right of the knob, 10 after its .kb (34 after a card knob's
                // middle), else, where its right would pass 8 before the window's edge, left of it, 10 before; its top 30
                // over the knob's middle; moved in to stay inside the window
                const auto* board = getParentComponent();
                const float right = board != nullptr ? static_cast<float>(board->getWidth()) : rowRight;
                const float bottom = board != nullptr ? static_cast<float>(board->getHeight()) : static_cast<float>(rack.editorBottom());
                x = anchor.getRight() + besideGap;
                if (x + width > right - edgeRoom)
                    x = anchor.getX() - besideGap - width;
                x = juce::jlimit(0.0f, juce::jmax(0.0f, right - width), x);
                y = juce::jlimit(0.0f, juce::jmax(0.0f, bottom - height), *besideMiddle - overMiddle);
            }
            setBounds(whole({ x, y, width, height + 12.0f }));
            placeTail();
            closeLink->setBounds(whole({ width - boxPad - 10.0f, 7.0f, 14.0f, 17.0f }));
            // the foot's links from the left in the drawing's order (WP29's knobBox()), 16 apart, on a line of 16 from 4
            // under the foot's line: Show in the Matrix, Remove all with two or more routings to take off (WP15's
            // polish), Reset value
            const bool withRemoveAll = removableCount(movers) >= 2;
            float lx = boxPad;
            const auto placeLink = [&](Link& link, const juce::String& words)
            {
                const float w = boxButtonWidth(words);
                link.setBounds(whole({ lx, footer + boxButtonDown, w, boxButtonHeight }));
                lx += w + boxFooterGap;
            };
            placeLink(*matrixLink, juce::String(juce::CharPointer_UTF8("Show in the Matrix \xe2\x80\xba")));
            if (withRemoveAll)
                placeLink(*removeAllLink, boxRemoveAllWords);
            placeLink(*resetLink, boxResetWords);
            removeAllLink->setVisible(withRemoveAll);
            while (pool.size() < movers.size())
            {
                pool.push_back(std::make_unique<Row>(rack));
                addChildComponent(*pool.back());
            }
            auto& map = rack.map();
            for (std::size_t i = 0; i < pool.size(); ++i)
            {
                auto& row = *pool[i];
                const bool on = i < movers.size();
                row.setVisible(on);
                map.remove(row.amount);
                map.remove(row.remove);
                if (! on)
                    continue;
                row.setBounds(whole({ boxPad, boxRowsTop + boxRowHeight * static_cast<float>(i), 294.0f, boxRowHeight }));
                const bool builtIn = movers[i].kind == RoutingRow::Kind::builtIn;
                row.amount.setVisible(! builtIn);
                row.remove.setVisible(! builtIn);
                const auto n = "box.row." + juce::String(static_cast<int>(i) + 1);
                if (! builtIn)
                {
                    auto& a = row.amount;
                    map.add(n + ".amount", a, [&a] { return "amount, " + a.text(); });
                    map.add(n + ".remove", row.remove, [] { return juce::String("button, removes the modulation"); });
                    const auto r = movers[i];
                    row.remove.onClick = [this, r]
                    {
                        (void) rack.removeModulations({ r }); // one undo step, its notice (WP15 E13); its row hidden on the refresh
                        refresh(false);
                    };
                    row.remove.setHelpText("Remove modulation" + dot + "click");
                    row.remove.setTitle("Remove " + rack.routings().sourceName(r.layer, r.source)); // WP12: "Remove LFO 1"
                }
            }
            remake();
        }
        for (std::size_t i = 0; i < movers.size() && i < pool.size(); ++i)
            pool[i]->amount.show(movers[i]);
        value->refresh();
    }

    void KnobBox::showInMatrix()
    {
        // The routing it shows: the first one the player made, else the first the engine always makes
        std::optional<RoutingRow> chosen;
        for (const auto& r : movers)
            if (! chosen.has_value() && r.kind != RoutingRow::Kind::builtIn)
                chosen = r;
        if (! chosen.has_value() && ! movers.empty())
            chosen = movers.front();
        close();
        rack.fold();
        rack.showRouting(chosen);
    }

    void KnobBox::lookAgain()
    {
        if (! isVisible())
            return;
        // the setting is still on a card of this layer: kept open; a type changed under it: closed (0.34.0: the Layer lane's too)
        for (int r = 0; r < 4; ++r)
            for (int i = 0; i < rack.row(r).cardCount(); ++i)
            {
                const auto v = rack.viewOf(r, i);
                if (v.where() != shown.where)
                    continue;
                for (const auto& s : v.settings.main)
                    if (s.id == shown.setting.id)
                        return refresh(false);
                for (const auto& s : v.settings.rest)
                    if (s.id == shown.setting.id)
                        return refresh(false);
            }
        close();
    }

    void KnobBox::readValues() { refresh(false); }

    void KnobBox::paintStill(juce::Graphics& g)
    {
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        const juce::Rectangle<float> plate { 0.0f, 0.0f, width, height };
        // WP29's floatPlate: its ground, 6 round; its soft shadow drawn behind it on the board (0.11.0 repair)
        kit::drawFloatingBox(g, skin, plate, std::nullopt, kit::BoxShadow::none);
        const auto silk = type::silk();
        const auto name = shown.setting.name;
        // the head (WP29's knobBox()): the setting's name in F.box (Archivo Semi Condensed 12) in ink, its place 10
        // after it in F.small dim, the close mark in F.name dim at the right, on one middle line
        const auto nameFont = type::capBig();
        letterCaps(g, nameFont, p.ink, name, boxPad, boxHeaderMiddle);
        letterCaps(g, silk, p.dim, shown.where, boxPad + widthOf(nameFont, name) + 10.0f, boxHeaderMiddle);
        const juce::String cross(juce::CharPointer_UTF8("\xc3\x97"));
        letterByInk(g, nameFont, p.dim, cross, width - 24.0f + (12.0f - widthOf(nameFont, cross)) * 0.5f, boxHeaderMiddle);
        for (std::size_t i = 0; i < movers.size(); ++i)
        {
            const float y = boxRowsTop + boxRowHeight * static_cast<float>(i), middle = y + rowMiddle;
            const auto& r = movers[i];
            g.setColour(rack.sourceColour(r.source));
            g.fillEllipse(boxPad, middle - 4.5f, 9.0f, 9.0f);
            letter(g, Knob::nameFont(), p.ink, rack.routings().sourceName(r.layer, r.source), boxPad + rowNameX, middle, 76.0f);
            if (r.kind == RoutingRow::Kind::builtIn)
            {
                const juce::Rectangle<float> bar { boxPad + rowBarX, middle - 9.5f, rowBarWidth, 19.0f };
                g.setColour(p.well); // WP29's dark well, as an amount's
                g.fillRoundedRectangle(bar, 3.0f);
                kit::wordInk(g, p.wellInk);
                g.setFont(Knob::numberFont());
                kit::shapedText(g, "fixed", bar.withTrimmedRight(6.0f), juce::Justification::centredRight, false);
            }
            else
                letter(g, nameFont, p.dim, cross, boxPad + rowRemoveX, middle, 14.0f, juce::Justification::centred);
        }
        if (movers.empty())
        {
            // The box without a routing: WP11's words (D401)
            const auto words = canBeMoved ? juce::String("No modulation. Drag an envelope, LFO or macro here.") : juce::String("Can't be modulated.");
            letter(g, kit::cssFont(kit::Face::labelBold, 9.5f, 0.0f), p.dim, words, boxPad, boxRowsTop + rowMiddle, 294.0f);
        }
        // the foot: a hairline 4 over its line, its links from the left, 16 apart, in F.small in ink
        const float footer = boxRowsTop + boxRowHeight * static_cast<float>(juce::jmax(1, static_cast<int>(movers.size()))) + 8.0f;
        g.setColour(p.hair);
        g.fillRect(boxPad, footer - 4.0f, width - 2.0f * boxPad, 1.0f);
        float lx = boxPad;
        const auto link = [&](const juce::String& words)
        {
            // WP41: the designer's small button
            const juce::Rectangle<float> button { lx, footer + boxButtonDown, boxButtonWidth(words), boxButtonHeight };
            kit::drawCap(g, skin, button, false, true);
            letterCaps(g, boxButtonFont(), p.ink, words, button.getX(), button.getCentreY(), button.getWidth(), juce::Justification::centred);
            lx += button.getWidth() + boxFooterGap;
        };
        link(juce::String(juce::CharPointer_UTF8("Show in the Matrix \xe2\x80\xba")));
        if (removableCount(movers) >= 2)
            link(boxRemoveAllWords);
        link(boxResetWords);
    }

    juce::String KnobBox::says() const
    {
        if (! isVisible())
            return "closed";
        juce::StringArray rows;
        for (std::size_t i = 0; i < movers.size(); ++i)
        {
            const auto& r = movers[i];
            rows.add(rack.routings().sourceName(r.layer, r.source) + " "
                     + (r.kind == RoutingRow::Kind::builtIn ? juce::String("built in") : (i < pool.size() ? pool[i]->amount.text() : juce::String())));
        }
        auto* p = rack.parameter(shown.setting.id);
        // WP27 pick 4 A: where it stands, its tail toward the knob, the knob ringed
        const auto* knob = dynamic_cast<const Knob*>(opener.getComponent());
        const juce::String standing = tailArea().isEmpty() ? juce::String()
            : juce::String(" (beside its knob, to its ") + (tailLeft ? "right" : "left") + ", its tail at the knob's middle"
              + (knob != nullptr && knob->boxOpen() ? ", the knob ringed)" : ")");
        return shown.where + dot + shown.setting.name + standing + ": " + (p != nullptr ? p->getCurrentValueAsText() : juce::String()) + "; "
               + (rows.isEmpty() ? juce::String("nothing moves it") : "moved by " + rows.joinIntoString(", ")) + " (box.close, box.matrix, box.reset"
               + (removableCount(movers) >= 2 ? juce::String(", box.removeAll") : juce::String())
               + (rows.isEmpty() ? juce::String() : ", box.row.N.amount and .remove") + ")";
    }

    // ---- The rack ----------------------------------------------------------------------------------------------------

    Rack::Rack(Section::Context c, SynthAudioProcessor& s, UiMap& n, Actions a)
        : context(std::move(c)), synth(s), interfaceModel(s.getInterfaceModel()), viewState(s.getViewState()), modRoutings(s.getModRoutings()),
          names(n), actions(std::move(a))
    {
        for (int r = 0; r < 4; ++r) // 0.34.0 (D665): 3 the Layer lane
            rows[static_cast<std::size_t>(r)] = std::make_unique<RackRow>(context, *this, r);
        sourceStrip = std::make_unique<SourceStrip>(context, *this);
        modRow = std::make_unique<ModulatorRow>(context, *this);
        floating = std::make_unique<Unfolded>(context, *this);
        floating->setVisible(false);
        lfoEditor = std::make_unique<LfoScreen>(context, *this); // 0.33.0 (D661)
        knobBox = std::make_unique<KnobBox>(context, *this);
        dragging = std::make_unique<DragLayer>(context.skin, context.repaints);
        names.add("drag.copy", dragging->copyPart(), [this] { return dragOn() ? "the dragged source's copy, " + modRoutings.sourceName(dragLayerIndex, dragSource) : juce::String("no drag on"); });
        names.add("drag.line", dragging->linePart(), [this] { return dragOn() ? juce::String("the dotted line from the source to the pointer") : juce::String("no drag on"); });
        names.add("drag.insert", dragging->insertPart(), [this] { return dragSays(); }); // 0.35.0: a card drag's insertion line
        names.add("rack", *rows[0], [this] { return "the rack of layer " + juce::String(layer() == 1 ? "B" : "A"); });
        // the effects' slots whose settings changing from outside touch their cards (D384)
        auto& state = synth.getValueTreeState();
        const auto watch = [&](const juce::String& card, const pv::SlotPath& path)
        {
            Watched w;
            w.card = card;
            w.values[0] = state.getRawParameterValue(pv::typeParameterId(path));
            for (int i = 1; i <= pv::genericCountOf(path.kind); ++i)
                w.values[static_cast<std::size_t>(i)] = state.getRawParameterValue(pv::genericParameterId(path, i));
            for (std::size_t i = 0; i < w.values.size(); ++i)
                w.seen[i] = w.values[i] != nullptr ? w.values[i]->load(std::memory_order_relaxed) : 0.0f;
            watched.push_back(w);
        };
        for (int l = 0; l < 2; ++l)
            for (int i = 1; i <= pv::partInsertSlots; ++i)
                watch(juce::String(l == 1 ? "B" : "A") + ".I" + juce::String(i), { l == 1 ? pv::Part::b : pv::Part::a, pv::SlotKind::insert, i });
        for (int i = 1; i <= pv::masterEffectSlots; ++i)
            watch("M.F" + juce::String(i), { pv::Part::a, pv::SlotKind::master, i });
        seenLoads = synth.soundLoads();
    }

    Rack::~Rack()
    {
        if (auto* amount = std::exchange(heldAmount, nullptr)) // a ring's drag the window closed on: its gesture closed (WP15)
            model().endDrag(*amount);
        names.remove(*rows[0]);
        names.remove(dragging->copyPart());
        names.remove(dragging->linePart());
        names.remove(dragging->insertPart());
        dragging.reset();
        knobBox.reset();
        lfoEditor.reset();
        floating.reset();
        modRow.reset();
        sourceStrip.reset();
        for (auto& r : rows)
            r.reset();
    }

    std::vector<Section*> Rack::sections() const
    {
        return { rows[0].get(), rows[1].get(), rows[2].get(), sourceStrip.get(), modRow.get(), rows[3].get(), floating.get(), lfoEditor.get(), knobBox.get() };
    }

    juce::Rectangle<int> Rack::rowsArea() const
    {
        juce::Rectangle<int> all;
        for (const Section* s : { static_cast<const Section*>(rows[3].get()), static_cast<const Section*>(rows[0].get()), static_cast<const Section*>(rows[1].get()), static_cast<const Section*>(rows[2].get()),
                                  static_cast<const Section*>(sourceStrip.get()), static_cast<const Section*>(modRow.get()) })
            if (s != nullptr && s->isVisible())
                all = all.isEmpty() ? s->getBounds() : all.getUnion(s->getBounds());
        return all;
    }

    int Rack::layer() const { return layerOf(viewState); }
    int Rack::layerOf(const coolsynth::ui::ViewState& v) { return (v.tab == 2 ? v.lastLayerTab : v.tab) == 1 ? 1 : 0; }

    Rack::Measures Rack::measures() const
    {
        namespace h = coolsynth::ui::designHeights;
        Measures m {};
        // WP40 (D566, the designer's board): the lanes 10 under the tab row, at 212 on the board; the Pinned bar shown,
        // 98 lower (its 10 and 88). A lane 109 high, its cards 6 in. Filters 8 under Sources, the modulation lane 9 under
        // Filters, the effects 10 under it (his 7.5, 9.5 and 10, on whole pixels). The tops are the lanes' tops. 0.25.1
        // (his newest page): the modulation lane 10 under Filters.
        constexpr float lane = cardHeight + 2.0f * laneTopPad; // 0.34.0 (D666): 102
        // 0.25.0 (D604): the board's editor top is the foot of the last view over the Editor (the bar, the pinned row or
        // the Play lanes), so the first lane lies 10 under it whatever shows
        // 0.33.0 (D656): each row taller by its share of the navigation row's freed height, its cards centred in it
        // 0.34.0 (D665, D666): the Layer lane first, 8 under what is above, 99 high; Sources 8 under it; the rows' extras gone
        m.layerTop = static_cast<float>(h::tightGap);
        m.layerHeight = static_cast<float>(h::layerLane);
        static_assert(h::layerLane == static_cast<double>(layerCardHeight + 2.0f * laneTopPad), "the Layer lane: its cards and 4 over and under");
        static_assert(h::tightLane == static_cast<double>(lane), "a lane: its cards and 4 over and under");
        // 0.34.0 (the owner's correction): one layer, no Layer lane: Sources 8 under the editor's top
        m.sourcesTop = (viewState.twoLayers ? m.layerTop + m.layerHeight : 0.0f) + static_cast<float>(h::underTabs);
        m.sourcesHeight = lane + static_cast<float>(h::sourcesExtra);
        m.filtersTop = m.sourcesTop + m.sourcesHeight + static_cast<float>(h::sourcesToFilters);
        m.filtersHeight = lane + static_cast<float>(h::filtersExtra);
        // the modulation lane (0.15.0, WP40, the designer's board): its tiles 6 in, 44 high, a second line 50 lower past
        // 11 sources; the settings card 6 under them, 96 high or its line of 24, and 6 under it: 158
        constexpr float modPad = SourceStrip::chipPad;
        m.stripTop = m.filtersTop + m.filtersHeight + static_cast<float>(h::filtersToModulation);
        const float lines = viewState.modulatorLines >= 2 ? 2.0f : 1.0f;
        // 0.33.0 (D656): the lane 3 taller, its tiles and card 1 lower, 2 more under the card
        const float modExtra = static_cast<float>(h::modulationExtra), modDown = std::floor(modExtra * 0.5f);
        m.modulatorTop = m.stripTop + modPad + SourceStrip::chipHeight + (lines - 1.0f) * SourceStrip::lineStep + modPad + modDown;
        // 0.29.0 (the designer's note of 20 December, item 11): the card hidden by the Mods eye, only the tile row: the
        // lane 56 (was the card's line of 24, 86)
        const bool hidden = viewState.modulatorRowFolded;
        m.modulatorHeight = hidden ? 0.0f : ModulatorRow::plateHeight;
        m.laneHeight = m.modulatorTop - m.stripTop + (hidden ? 0.0f : m.modulatorHeight + modPad) + (modExtra - modDown);
        m.effectsTop = m.stripTop + m.laneHeight + static_cast<float>(h::modulationToEffects);
        m.effectsHeight = lane + static_cast<float>(h::effectsExtra); // WP39: the effects row no longer folds to a line (0.16.1: its height taken off went)
        return m;
    }

    void Rack::layOut(int editorTopInBoard, bool shown, bool modulationAlone, bool playShown)
    {
        top = editorTopInBoard;
        const bool was = shownNow, wasOnly = onlyModulation;
        shownNow = shown;
        onlyModulation = modulationAlone && ! shown;
        auto m = measures();
        {
            // 0.34.0 (D665): the Layer lane, the editor's first lane, shown with the layer tabs' rows or with the Play view
            // (then under the Play lanes, over the Matrix or alone)
            auto& layerRow = *rows[3];
            // 0.34.0 (the owner's correction): only while the sound has two layers; one layer's settings are the strip's
            const bool layerShown = (shown || playShown) && viewState.twoLayers;
            // (its 8 under the lane for the cards' shadows; in the Play view the hint line's 6 under it, so the row stops there)
            const int layerY = top + juce::roundToInt(m.layerTop);
            const int layerH = juce::roundToInt(m.layerHeight) + 8;
            layerRow.setBounds(0, layerY, 1280, shown ? layerH : juce::jmax(juce::roundToInt(m.layerHeight), juce::jmin(layerH, bottom - layerY)));
            layerRow.setVisible(layerShown);
            if (layerShown)
                layerRow.lookAgain(); // its layer, its cards, its places
            else
                nameLayerAliases(); // its second names leave with it
        }
        if (onlyModulation)
        {
            // 0.22.0 (D591, the designer's Matrix tab): the modulation lane at the editor's foot, 13 over the hint line as
            // the effects lane ends on a layer tab; the Matrix list takes the height over it
            namespace h = coolsynth::ui::designHeights;
            const float shift = static_cast<float>(bottom - top) - static_cast<float>(h::effectsToHint) - m.laneHeight - m.stripTop;
            m.stripTop += shift;
            m.modulatorTop += shift;
        }
        // the Matrix's modulation lane alone at the foot (above): the Layer lane, shown with the Play view, keeps the top
        const std::array<std::pair<float, float>, 3> spans { std::pair { m.sourcesTop, m.sourcesHeight }, std::pair { m.filtersTop, m.filtersHeight },
                                                             std::pair { m.effectsTop, m.effectsHeight } };
        for (int r = 0; r < 3; ++r)
        {
            auto& row = *rows[static_cast<std::size_t>(r)];
            const int y = top + juce::roundToInt(spans[static_cast<std::size_t>(r)].first);
            // the lane (WP29), its padding the room over its cards for the card in hand's frame (D406), the gap of 8
            // under it
            row.setBounds(0, y, 1280, juce::roundToInt(spans[static_cast<std::size_t>(r)].second) + 8);
            row.setVisible(shown);
            if (shown)
                row.lookAgain(); // its layer, its cards, its places
        }
        // WP29: the modulation lane, its label and chips the strip's, 4 of the board's ground over and under it as the
        // lanes have; the modulator row's panel a section over it, from the label's right to the lane's, 4 over the panel
        // to the lane's foot
        const int laneY = top + juce::roundToInt(m.stripTop), rowY = top + juce::roundToInt(m.modulatorTop) - 4;
        const int laneBottom = laneY + juce::roundToInt(m.laneHeight);
        const int rowX = static_cast<int>(ModulatorRow::boardX), rowRightEdge = static_cast<int>(rowRight); // WP37: 38, the strip's right
        sourceStrip->setBounds(0, laneY - 4, 1280, laneBottom + 4 - (laneY - 4));
        const bool cardHidden = viewState.modulatorRowFolded; // 0.29.0 (item 11): the row 0 high, the strip's lane whole
        modRow->setBounds(rowX, rowY, rowRightEdge - rowX, cardHidden ? 0 : laneBottom - rowY);
        sourceStrip->covered.clear();
        if (! cardHidden)
            sourceStrip->covered.add(modRow->getBounds().translated(0, -(laneY - 4)));
        const bool laneShown = shown || onlyModulation;
        for (auto* s : std::initializer_list<Section*> { sourceStrip.get(), modRow.get() })
            s->setVisible(laneShown);
        rows[2]->setVisible(shown);
        if (laneShown)
        {
            const juce::ScopedValueSetter<bool> laying(layingOut, true);
            sourceStrip->place(4.0f, m.laneHeight);
            modRow->place(4.0f, viewState.modulatorRowFolded);
            sourceStrip->lookAgain();
        }
        // closed when hidden, and when the rows come into view or leave it (0.22.0: the Matrix tab keeps the knob's box of
        // a settings card's knob while the lane is laid out again)
        // 0.34.0: a Layer lane card's big screen stays open over the Play view's Layer lane
        if (! (laneShown || playShown) || shown != was || onlyModulation != wasOnly)
            closeAll();
        if (floating->source() != nullptr)
            floating->show(floating->source()); // over its card, which may have moved
    }

    void Rack::noteFilled()
    {
        for (int l = 0; l < 2; ++l)
        {
            std::set<juce::String> filled;
            for (const int section : { 0, 1, 3 })
                for (const auto& slot : interfaceModel.slotsOf(section, l))
                    if (! slot.empty)
                        filled.insert((slot.code.startsWith("F") ? juce::String("M") : juce::String(l == 1 ? "B" : "A")) + "." + slot.code);
            // 0.32.0 (D647): a slot emptied forgets its card's size; the next card in it starts at four knobs
            for (const auto& was : viewState.filledCards[static_cast<std::size_t>(l)])
                if (filled.count(was) == 0)
                    viewState.cardSizes.erase(was);
            viewState.filledCards[static_cast<std::size_t>(l)] = std::move(filled);
        }
    }

    void Rack::clickedOn(const juce::Component* c)
    {
        const auto within = [c](const juce::Component& top)
        {
            for (auto* at = c; at != nullptr; at = at->getParentComponent())
                if (at == &top)
                    return true;
            return false;
        };
        if (knobBox->isOpen() && ! within(*knobBox))
            knobBox->close();
        if (floating->source() != nullptr && ! within(*floating) && ! within(*knobBox))
            fold();
        if (lfoEditor->isOpen() && ! within(*lfoEditor) && ! within(*knobBox)) // 0.33.0: the LFO editor as the full view
            fold();
    }

    void Rack::closeAll()
    {
        knobBox->close();
        fold();
    }

    screens::Picture Rack::screenOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return {};
        return rows[static_cast<std::size_t>(row)]->card(place).screenNow();
    }

    std::optional<juce::Path> Rack::screenLiveCurveOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return std::nullopt;
        return rows[static_cast<std::size_t>(row)]->card(place).screenLiveCurve();
    }

    juce::Rectangle<int> Rack::screenAreaOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return {};
        return rows[static_cast<std::size_t>(row)]->card(place).screenBoundsNow();
    }

    std::optional<juce::Point<float>> Rack::screenMarkOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return std::nullopt;
        return rows[static_cast<std::size_t>(row)]->card(place).screenMarkNow();
    }

    void Rack::pointAt(const juce::Component* c)
    {
        for (auto& r : rows)
        {
            r->label->setLit(c != nullptr && c == r->label.get());
            if (r->masterLabel != nullptr)
                r->masterLabel->setLit(c != nullptr && c == r->masterLabel.get());
        }
    }

    bool Rack::screenDimmedOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return false;
        return rows[static_cast<std::size_t>(row)]->card(place).screenDimmed();
    }

    namespace
    {
        /** WP34 bundle 2 ("The combine block"): G2's and G3's Combine and Amount leave the card for the block between it
            and the card before; the card's view only: the controller's and the DAW's pages of G2 and G3 keep them. The
            places after them move up. */
        mainKnobs::Settings withoutCombine(mainKnobs::Settings s)
        {
            const auto combined = [](const mainKnobs::Setting& x) { return x.id.endsWith(".combine") || x.id.endsWith(".amount"); };
            std::vector<mainKnobs::Setting> all;
            for (const auto& x : s.main)
                if (! combined(x))
                    all.push_back(x);
            const auto mainKept = all.size();
            for (const auto& x : s.rest)
                if (! combined(x))
                    all.push_back(x);
            if (mainKept == 4 && all.size() == s.rest.size() + 4)
                return s; // neither was there
            mainKnobs::Settings out;
            for (std::size_t k = 0; k < 4 && k < all.size(); ++k)
                out.main[k] = all[k];
            if (all.size() > 4)
                out.rest.assign(all.begin() + 4, all.end());
            return out;
        }
    }

    // ---- a setting's words for the hint line, of the synth alone (the panel's Rack and the web trial's link) ----------
    namespace settingWords
    {
    namespace
    {
        juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
        {
            return id.isEmpty() ? nullptr : synth.getValueTreeState().getParameter(id);
        }
    }

    juce::String envMoves(SynthAudioProcessor& synth, int layer)
    {
        auto& modRoutings = synth.getModRoutings();
        auto& interfaceModel = synth.getInterfaceModel();
        // what Env 2 moves through the knob: the EG card's Target (D582), else P1's first setting, as the Matrix's fixed row
        // names it
        if (auto* target = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(
                pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2Target"))))
        {
            if (target->getIndex() == sv3::env2Target::pitch)
                return "Pitch";
            if (target->getIndex() == sv3::env2Target::cutoffPitch)
                return "Cutoff and Pitch";
        }
        for (const auto& r : modRoutings.rows())
            if (r.kind == RoutingRow::Kind::builtIn && r.layer == layer && r.source == static_cast<int>(sv3::ModSource::env2) && r.targetSetting.isNotEmpty())
                return r.targetSetting;
        const auto slots = interfaceModel.slotsOf(1, layer);
        if (! slots.empty() && ! slots[0].empty)
        {
            const auto s = mainKnobs::settingsOf(synth.getValueTreeState(), mainKnobs::Kind::filter, slots[0].typeId.upToLastOccurrenceOf(".", false, false), slots[0].typeName);
            if (s.main[0].name.isNotEmpty())
                return s.main[0].name;
        }
        return "Filter 1";
    }

    juce::String ownFileWords(SynthAudioProcessor& synth, const Place& place)
    {
        const auto parameter = [&synth](const juce::String& id) { return parameterOf(synth, id); };
        // 0.26.0: a source slot's Tune ("pA.g1.tune"): the note found in the player's file; its Files ("pA.g1.files"): how
        // the folder plays
        const auto& id = place.setting.id;
        if (! id.startsWith("p") || id.length() < 6 || id.substring(2, 4) != ".g")
            return {};
        const int layer = id[1] == 'B' ? 1 : 0, slot = id.substring(4, 5).getIntValue();
        const auto file = slot >= 1 && slot <= 3 ? synth.getUserFile(layer, slot) : juce::String();
        if (file.isEmpty() || ! coolsynth::samples::cardOf(synth, { layer, slot }).has_value())
            return {};
        const auto onDisk = sv3::UserLibrary::instance().fileFor(file);
        auto* p = parameter(id);
        if (id.endsWith(".tune"))
        {
            if (onDisk.isDirectory())
                return {};
            if (synth.userFileMeasuring(layer, slot))
                return "pitch: measuring";
            const double note = synth.getUserFileNote(layer, slot);
            if (note < -1.5)
                return {}; // a sound saved before Tune, Tune Off: never measured
            if (note < 0.0)
                return "no clear pitch: plays at C4";
            const bool off = p != nullptr && p->getValue() < 0.5f;
            const auto named = sv3::fileNames::describe(note);
            return (synth.userFileNoteByName(layer, slot) ? named.upToFirstOccurrenceOf(" ", false, false) + " from its name" : "found " + named)
                   + (off ? " when on" : "");
        }
        if (! onDisk.isDirectory())
            return {};
        const auto members = sv3::UserLibrary::kitFiles(onDisk);
        const int count = members.size();
        const int mode = p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : 0;
        const auto files = juce::String(count) + (count == 1 ? " file" : " files");
        if (mode == sv3::folderMode::keymap)
        {
            int named = 0;
            for (const auto& m : members)
                if (sv3::fileNames::noteIn(m.getFileNameWithoutExtension()) >= 0)
                    ++named;
            if (named == 0)
                return files + ", none with a note name: played as a kit";
            return juce::String(named) + " files on their keys" + (named < count ? ", " + juce::String(count - named) + " without a note name left out" : juce::String());
        }
        if (mode == sv3::folderMode::roundRobin)
            return files + " in turn";
        if (mode == sv3::folderMode::random)
            return files + " at random";
        return files + ", one a key";
    }

    juce::String gainWords(SynthAudioProcessor& synth, const Place& place)
    {
        const auto parameter = [&synth](const juce::String& id) { return parameterOf(synth, id); };
        // a source slot's Normalize ("pA.g1.norm") or its Sample (the chooser of a Sample or Grain card) with the player's
        // file in it: the gain the file was levelled by (D446 showed none; WP15 bundle 7)
        const auto& id = place.setting.id;
        if (id.endsWith(".tune") || id.endsWith(".files"))
            return ownFileWords(synth, place);
        const bool normalize = id.endsWith(".norm");
        const bool sample = place.setting.name == "Sample" && place.setting.chooser;
        if (! (normalize || sample) || ! id.startsWith("p") || id.length() < 6 || id.substring(2, 4) != ".g")
            return {};
        const int layer = id[1] == 'B' ? 1 : 0, slot = id.substring(4, 5).getIntValue();
        if (slot < 1 || slot > 3 || synth.getUserFile(layer, slot).isEmpty())
            return {};
        if (! coolsynth::samples::cardOf(synth, { layer, slot }).has_value())
            return {}; // levelled only as a Sample or Grain card plays it (a Wavetable's file is not)
        if (synth.userFileMeasuring(layer, slot))
            return "gain: measuring";
        const float db = synth.getUserFileGain(layer, slot);
        const auto amount = (std::abs(db) < 0.05f ? juce::String("0.0") : (db > 0.0f ? "+" : "") + juce::String(db, 1)) + " dB";
        auto* on = parameter(id.upToLastOccurrenceOf(".", true, false) + "norm");
        return "gain " + amount + (on != nullptr && on->getValue() < 0.5f ? " when on" : "");
    }

    juce::String describe(SynthAudioProcessor& synth, const Place& place)
    {
        auto& modRoutings = synth.getModRoutings();
        const auto parameter = [&synth](const juce::String& id) { return parameterOf(synth, id); };
        // WP11's line before the mouse's words: "A · P2 Ladder · Cutoff: 12.0 kHz · mod: Warmth -35 %, Env 2"
        auto* p = parameter(place.setting.id);
        juce::String text = place.where + dot + place.setting.name + ": " + (p != nullptr ? p->getCurrentValueAsText() : juce::String());
        for (int envLayer = 0; envLayer < 2; ++envLayer)
            if (p != nullptr && place.setting.id == Rack::envKnobId(envLayer))
            {
                // WP34 bundle 2: "A · Ladder · Env: +20 % · how far Env 2 moves Cutoff", signed as it runs both ways
                const auto value = p->getCurrentValueAsText();
                text = place.where + dot + place.setting.name + ": " + (p->convertFrom0to1(p->getValue()) >= 0.005f && ! value.startsWith("+") ? "+" + value : value)
                       + dot + "how far Env 2 moves " + envMoves(synth, envLayer); // 0.34.0 (D664): "A · Filter Env · Env Amount: +20 % · how far Env 2 moves Cutoff"
            }
        // 0.19.0 (D582): the designer's two words for his two new parts
        if (place.setting.id.endsWith(".voice.env2Target"))
            text << dot << "what the envelope moves: every filter's cutoff, every source's pitch or both";
        else if (place.setting.id.endsWith(".voice.wheelToGlfo1"))
            text << dot << "how far the mod wheel raises Layer LFO 1's depth";
        else if (place.setting.id.endsWith(".voice.velToP1")) // 0.34.0 (D664): Velocity to Cutoff follows every cutoff, as the envelope
            text << dot << "how far velocity moves every filter's cutoff";
        juce::StringArray by;
        for (const auto& row : modRoutings.movers(place.setting.id))
            by.add(modRoutings.sourceName(row.layer, row.source) + (row.kind == RoutingRow::Kind::builtIn ? juce::String() : " " + percent(row.amount)));
        if (! by.isEmpty())
            text << dot << "mod: " << by.joinIntoString(", ");
        if (const auto wide = soundWideWords(place.setting.id); wide.isNotEmpty())
            text << dot << wide; // WP15 E10: the Notes card's arp with Own arp off plays both layers
        if (const auto gain = gainWords(synth, place); gain.isNotEmpty())
            text << dot << gain; // WP15 bundle 7: what Normalize levelled the player's file by
        return text;
    }

    }

    juce::String Rack::envKnobId(int layer) { return pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2ToP1"); }

    juce::String Rack::egIntWords(int layer) const
    {
        // 0.18.1: EG int is the first filter's Env, by the filter's card name ("the first filter's Env (Ladder)")
        const auto slots = interfaceModel.slotsOf(1, layer);
        if (slots.empty() || slots[0].empty)
            return "the first filter's Env";
        return "the first filter's Env (" + coolsynth::ui::names::nameOf(synth.getValueTreeState(), slots[0].typeId.upToLastOccurrenceOf(".", false, false), false) + ")";
    }

    juce::String Rack::envMoves(int layer) const { return settingWords::envMoves(synth, layer); }

    CardView Rack::viewOf(int row, int place) const { return viewOf(row, place, layer()); }

    CardView Rack::viewOf(int row, int place, int l) const
    {
        CardView v;
        const juce::String letterOf = l == 1 ? "B" : "A";
        v.layer = l;
        v.owner = letterOf;
        auto& state = synth.getValueTreeState();
        if (row == 3)
        {
            // 0.34.0 (D665, the drawing low-row-2-2026-12-23): the Layer lane, Output, Range, Voices, Layers; Range and
            // Layers only while layer B holds anything (one layer: Output and Voices); no slot, never folded
            const bool two = ! interfaceModel.layerEmpty(1);
            static const char* const codes[] { "OUTPUT", "RANGE", "VOICES", "LAYERS" };
            const auto& which = mainKnobs::laneCards;
            if (place == 5)
            {
                // 0.35.0: the chosen modulator's big screen, opened by the modulator row's ›; never in the lane
                v.kind = mainKnobs::Kind::layer;
                v.code = "MOD";
                v.named = "Modulator";
                const auto* source = sources::find(modScreenKey);
                v.empty = source == nullptr || modScreenSettings.empty();
                if (! v.empty)
                {
                    v.layer = modScreenLayer;
                    v.owner = modScreenLayer == 1 ? "B" : "A";
                    v.modulator = modScreenKey;
                    v.label = source->name;
                    v.named = source->name;
                    for (std::size_t i = 0; i < modScreenSettings.size(); ++i)
                        (i < v.settings.main.size() ? v.settings.main[i] : v.settings.rest.emplace_back()) = modScreenSettings[i];
                }
                return v;
            }
            if (place == 4)
            {
                // 0.34.0 (the owner's correction): one layer's whole screen, opened by the strip's low row's ›; no card
                // of the lane (with two layers the lane's four hold it all)
                v.kind = mainKnobs::Kind::layer;
                v.named = "Layer";
                v.empty = ! mainKnobs::layerCardShown(mainKnobs::LayerCard::more, two);
                v.code = "MORE"; // empty or not: never named in the lane (Card::show)
                if (! v.empty)
                {
                    v.label = "Layer " + juce::String(l == 1 ? "B" : "A");
                    v.settings = mainKnobs::layerSettings(mainKnobs::LayerCard::more, l, mainKnobs::unisonMode(state, l));
                }
                return v;
            }
            if (place < 0 || place > 3 || ! mainKnobs::layerCardShown(which[place], two))
            {
                v.empty = true;
                v.kind = mainKnobs::Kind::layer;
                v.named = juce::String(place >= 0 && place <= 3 ? mainKnobs::layerCardName(which[place]) : "Layer");
                return v;
            }
            v.empty = false;
            v.kind = mainKnobs::Kind::layer;
            v.code = codes[place];
            v.label = mainKnobs::layerCardName(which[place]);
            v.named = v.label;
            if (place == 3)
                v.owner = "AB"; // both layers': the Layers card names no layer
            v.settings = mainKnobs::layerSettings(which[place], l, mainKnobs::unisonMode(state, l), mainKnobs::splitByKeyMode(state));
            return v;
        }
        if (row < 2 && place == 3)
            return envelopeCardView(l, row == 0);
        return slotView(synth, row, place, l);
    }

    CardView Rack::slotView(SynthAudioProcessor& synth, int row, int place, int l)
    {
        CardView v;
        v.layer = l;
        v.owner = l == 1 ? "B" : "A";
        auto& state = synth.getValueTreeState();
        v.section = row == 0 ? 0 : row == 1 ? 1 : 3;
        v.slot = place;
        v.kind = row == 0 ? mainKnobs::Kind::source : row == 1 ? mainKnobs::Kind::filter : mainKnobs::Kind::effect;
        const auto slots = synth.getInterfaceModel().slotsOf(v.section, l);
        if (place < 0 || place >= static_cast<int>(slots.size()))
            return v;
        const auto& slot = slots[static_cast<std::size_t>(place)];
        v.code = slot.code;
        if (slot.code.startsWith("F"))
            v.owner = "M";
        v.typeId = slot.typeId;
        v.empty = slot.empty;
        // 0.11.0 (WP34 bundle 3): its name in words by the one rule (names::nameOf), an empty slot's "Source 2"
        v.named = coolsynth::ui::names::nameOf(state, slot.typeId.upToLastOccurrenceOf(".", false, false), true);
        if (! v.empty)
        {
            v.typeName = slot.typeName;
            v.settings = mainKnobs::panelWords(mainKnobs::settingsOf(state, v.kind, slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName),
                                               v.kind, slot.typeName); // the panel's words (0.11.0 repair: "Src 3 > Cut")
            // 0.34.0 (D664): P1's card no longer carries Env (WP34 bundle 2's withEnvKnob): Env Amount is Filter Env's
            if (row == 0 && place > 0)
                v.settings = withoutCombine(std::move(v.settings)); // WP34 bundle 2: on the combine block between the cards
            // its head's name (WP29): the type as shown ("Saturator", "Distortion"), numbered in slot order where its
            // group holds more than one of it, "VA 1", "VA 2"; the numbering is the shared rule's (0.11.0, WP34 bundle 3)
            v.label = coolsynth::ui::names::nameOf(state, slot.typeId.upToLastOccurrenceOf(".", false, false), false);
        }
        return v;
    }

    CardView Rack::slotCardOf(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        namespace clip = coolsynth::ui::clip;
        const auto spot = clip::Spot::ofPrefix(prefix);
        if (! spot.has_value() || ! spot->slot())
            return {};
        using K = clip::Spot::Kind;
        const int row = spot->kind == K::source ? 0 : spot->kind == K::filter ? 1 : 2;
        const int place = spot->index - 1 + (spot->kind == K::master ? pv::partInsertSlots : 0);
        auto v = slotView(synth, row, place, spot->kind == K::master ? 0 : spot->layer);
        return v.typeId == prefix + ".type" ? v : CardView {};
    }

    juce::String Rack::says() const
    {
        juce::StringArray out;
        out.add("the rack of layer " + juce::String(layer() == 1 ? "B" : "A") + ":");
        for (const auto& r : rows)
            out.add("  " + r->says());
        // WP34: the right-hand column's two cards, "Amp env: Amp EG (Env 1, 1 destination): Attack 8.0 ms, ..., 13 hidden"
        for (int r = 0; r < 2; ++r)
        {
            const auto& card = rows[static_cast<std::size_t>(r)]->card(3);
            const int source = static_cast<int>(r == 0 ? sv3::ModSource::env1 : sv3::ModSource::env2);
            juce::StringArray targets;
            for (const auto& row : modRoutings.rows())
                if (row.layer == layer() && row.source == source && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f)
                    targets.addIfNotAlreadyThere(row.targetName);
            const auto used = targets.isEmpty() ? juce::String("not used") : juce::String(targets.size()) + (targets.size() == 1 ? " destination" : " destinations");
            const auto line = card.says(); // "Amp EG Env 1 (open, 4 knobs, 13 hidden): Attack 8.0 ms, ..."
            const auto values = line.fromFirstOccurrenceOf("): ", false, false);
            const int hidden = Rack::placesOf(card.view) - card.knobsShown;
            out.add("  " + pv::envelopeName(r + 1) + ": " + card.view.label + " (" + card.view.typeName + ", " + used + "): " + values
                    + (hidden > 0 ? ", " + juce::String(hidden) + " hidden" : juce::String()));
        }
        if (auto* card = floating->source())
        {
            // WP11 bundle 4: the controller's knob numbers on its knobs, as drawn
            juce::StringArray numbers;
            for (std::size_t i = 0; i < floating->controllerNumbers().size(); ++i)
                if (const int n = floating->controllerNumbers()[i]; n > 0)
                    numbers.add(".opened.knob." + juce::String(static_cast<int>(i) + 1) + " is the controller's knob " + juce::String(n));
            juce::ignoreUnused(card);
            out.add("  opened: " + floating->says() + (numbers.isEmpty() ? juce::String() : "; " + numbers.joinIntoString(", "))
                    + (floating->bigEditor() != nullptr ? "; its picture (.opened.picture): " + floating->bigEditor()->says() : juce::String()));
        }
        if (lfoEditor->isOpen()) // 0.33.0: the LFO editor (lfo.*)
            out.add("  " + lfoEditor->says());
        out.add("  the knob's box: " + knobBox->says());
        out.add("  " + sourceStrip->says());
        out.add("  " + modRow->says());
        return out.joinIntoString("\n");
    }

    juce::String Rack::modulationSays() const
    {
        // 0.22.0 (D591): the Matrix tab's modulation section, the layer last opened
        return "the modulation section of layer " + juce::String(layer() == 1 ? "B" : "A") + " (under the Matrix):\n  the knob's box: " + knobBox->says()
               + "\n  " + sourceStrip->says() + "\n  " + modRow->says();
    }

    void Rack::chooseSource(const juce::String& key)
    {
        if (sources::find(key) == nullptr)
            return;
        viewState.selectedModulator = key;
        synth.rememberViewState(false);
        sourceStrip->lookAgain();
        modRow->lookAgain();
        // 0.29.0 (the designer's note of 20 December, item 11): the card hidden by the Mods eye stays hidden; a tile
        // chooses without opening it (0.15.0 to 0.28.0 the click unfolded the row, WP15 E15)
    }

    void Rack::toggleModulatorRow()
    {
        viewState.modulatorRowFolded = ! viewState.modulatorRowFolded;
        synth.rememberViewState();
        if (actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::modulatorLinesChanged()
    {
        if (! layingOut && actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::modulatorChosenAgain()
    {
        if (modRow != nullptr)
            modRow->lookAgain();
    }

    void Rack::paintLaneLabel(juce::Graphics& g, const kit::Skin& skin, const juce::String& text, juce::Rectangle<float> box, juce::Colour tab, juce::Colour words,
                              bool joined, bool idle)
    {
        laneLabel(g, skin, text, box, tab, words, false, joined, idle);
    }

    void Rack::paintDashedTile(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, std::optional<juce::Colour> fill) { dashedTile(g, area, colour, fill); }

    void Rack::paintSideColumnOf(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> column, bool smaller)
    {
        paintSideColumn(g, skin, column, smaller, false, std::nullopt);
    }

    juce::Font Rack::tileFont() { return addFont(); }

    void Rack::restLive(double secondsNow)
    {
        liveNow = secondsNow;
        if (! shownNow)
            return;
        for (auto& r : rows)
            r->restLive();
        if (floating->source() != nullptr)
            floating->showCompressor(sv3::LiveMeters {});
    }

    juce::String Rack::compressorSaysOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return {};
        auto& card = rows[static_cast<std::size_t>(row)]->card(place);
        return card.says() + " | hint: " + card.getHelpText();
    }

    void Rack::showLive(const coolsynth::synth::v3::LiveFrame& frame, double secondsNow)
    {
        liveNow = secondsNow;
        if (! shownNow && ! onlyModulation)
            return;
        const auto& live = frame.layers[static_cast<std::size_t>(layer())];
        const float follower = frame.followers[static_cast<std::size_t>(layer())]; // 0.27.0: outside the layer's record
        sourceStrip->showLive(live, follower); // 0.22.0 (D591): the tiles' pictures run on the Matrix tab too
        modRow->showLive(live, follower);
        modRow->showKnobsLive(frame); // WP09: LFO 1 and 2 Rate in use
        if (! shownNow)
            return;
        for (auto& r : rows)
            r->showLive(frame);
        floating->showLive(frame);
        lfoEditor->showLive(frame); // 0.35.0: the Step Seq's playing step
    }

    juce::RangedAudioParameter* Rack::parameter(const juce::String& id) const
    {
        return id.isEmpty() ? nullptr : synth.getValueTreeState().getParameter(id);
    }

    void Rack::setOneValue(juce::RangedAudioParameter* p, float normalised)
    {
        if (p == nullptr)
            return;
        synth.performUndoableEdit(p->getName(64), [p, normalised]
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(normalised);
            p->endChangeGesture();
        });
    }

    int Rack::stopsOf(const juce::RangedAudioParameter& p) const
    {
        if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&p))
            return choice->choices.size();
        if (dynamic_cast<const juce::AudioParameterBool*>(&p) != nullptr)
            return 2;
        if (auto* integer = dynamic_cast<const juce::AudioParameterInt*>(&p))
            return integer->getRange().getLength() + 1;
        if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
        {
            const int n = p.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
            const auto& d = generic->currentDescriptor();
            if (n >= 1 && n <= d.usedParams)
            {
                const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                if (one.options != nullptr)
                    return juce::StringArray::fromTokens(one.options, "|", {}).size();
                if (one.unit == sv3::Unit::choice)
                    return juce::roundToInt(one.max - one.min) + 1;
            }
        }
        return 0;
    }

    juce::Colour Rack::sectionColour(mainKnobs::Kind kind) const
    {
        const auto& p = skin().colours;
        switch (kind)
        {
            case mainKnobs::Kind::source: return p.source;
            case mainKnobs::Kind::filter: return p.filter;
            case mainKnobs::Kind::effect: return p.effect;
            case mainKnobs::Kind::amp: case mainKnobs::Kind::notes: case mainKnobs::Kind::eg: case mainKnobs::Kind::layer: break;
        }
        return p.amp; // 0.34.0: the Layer lane's in the master's colour, as the Play view's Voices lane was
    }

    void Rack::bindKnob(Knob& knob, const Place& place, std::optional<juce::Colour> band)
    {
        knobPlaces[&knob] = place; // what a drop on it modulates (WP09)
        auto* p = parameter(place.setting.id);
        knob.name = place.setting.name;
        knob.lettered = place.setting.lettered;
        if (knob.lettered.isEmpty())
            knob.lettered = cardLettering(knob.name); // WP29: no name cut at the pitch
        knob.steps = p != nullptr ? stopsOf(*p) : 0;
        // a setting with a middle starts its band there (the drawing's data-bi: a pan, a pitch, an octave, a fine tune):
        // one that runs as far below 0 as above, from its 0. A level in dB (-60 to +6) has no middle.
        knob.bandFrom = 0.0f;
        const auto even = [](float low, float high) { return low < 0.0f && high > 0.0f && std::abs(low + high) <= 1.0e-4f * (high - low); };
        if (p != nullptr)
        {
            if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p))
            {
                const int n = p->getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& d = generic->currentDescriptor();
                if (n >= 1 && n <= d.usedParams)
                {
                    const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                    if (even(one.min, one.max))
                        knob.bandFrom = sv3::unitsToNormalised(one, 0.0f);
                }
            }
            else if (const auto range = p->getNormalisableRange(); even(range.start, range.end))
                knob.bandFrom = range.convertTo0to1(0.0f);
        }
        knob.band = band.value_or(skin().colours.valueBand);
        knob.describe = [this, place] { return describe(place); };
        // 0.34.0 (D665): the Layers card's Split, while Layer Mode is Split, shows the split note (layer B's Low key) and
        // moves both sides of it, B from the note and A up to the note under it, one undo step; by velocity (and dimmed in
        // Layer mode) it is the Velocity Split alone
        knob.travel.reset();
        if (auto* bLow = p; bLow != nullptr && place.setting.name == "Split" && place.setting.id == pv::mixParameterId(pv::Part::b, "keyLow"))
            if (auto* aHigh = parameter(pv::mixParameterId(pv::Part::a, "keyHigh")))
            {
                Knob::Travel t;
                t.position = [bLow] { return bLow->getValue(); };
                t.text = [bLow] { return bLow->getCurrentValueAsText(); };
                t.moveTo = [this, bLow, aHigh](float at)
                {
                    const auto places = mainKnobs::splitPlaces(*bLow, *aHigh, at);
                    model().dragTo(*bLow, places.bLow);
                    model().dragTo(*aHigh, places.aHigh);
                };
                t.fromText = [bLow](const juce::String& typed) -> std::optional<float>
                {
                    if (typed.trim().isEmpty())
                        return std::nullopt;
                    return bLow->getValueForText(typed);
                };
                t.gesture = { bLow, aHigh };
                t.resetTo = bLow->getDefaultValue();
                knob.travel = std::move(t);
            }
        // the knob menu (WP11, D402): its head the place, "A · P2 Ladder · Cutoff" (D448)
        knob.onMenu = [this, k = &knob, head = place.where + dot + place.setting.name]
        {
            if (actions.knobMenu)
                actions.knobMenu(*k, head);
        };
        knob.bind(p);
        knob.setTitle(place.setting.name);
        // a drawn ring dragged sets its modulation's amount (WP09: D389, D425), one undo step through its amount's
        // gesture, as the box's bar
        auto* k = &knob;
        knob.ringHandler.amountOf = [this, k](int ring) { const auto row = ringRow(*k, ring); return row.has_value() ? row->amount : 0.0f; };
        knob.ringHandler.draggable = [this, k](int ring)
        {
            const auto row = ringRow(*k, ring);
            return row.has_value() && row->kind != RoutingRow::Kind::builtIn && amountParameterOf(*row) != nullptr;
        };
        knob.ringHandler.begin = [this, k](int ring)
        {
            heldKnob = k;
            heldRings = shownOn(k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String()).rings;
            if (const auto row = ringRow(*k, ring))
                if (auto* amount = amountParameterOf(*row))
                {
                    heldAmount = amount; // closed at the end whatever the rings are then (WP15)
                    model().beginDrag(*amount);
                }
        };
        knob.ringHandler.set = [this, k](int ring, float amount)
        {
            if (const auto row = ringRow(*k, ring))
                modRoutings.setAmount(*row, amount);
            if (ringKnob(*k))
                repaints().ask(*k);
        };
        knob.ringHandler.letGo = [this](int)
        {
            if (auto* amount = std::exchange(heldAmount, nullptr))
                model().endDrag(*amount);
            heldKnob = nullptr;
            heldRings.clear();
        };
        knob.ringHandler.end = [this, k](int ring)
        {
            // WP36: a span let go at 0 removes its modulation, with its notice and Undo: the drag's step taken back,
            // then the removal a step of its own, so its Undo gives back the amount it had (as Board::armDragEnd)
            auto row = ringRow(*k, ring);
            const auto before = synth.undoRevision();
            if (auto* amount = std::exchange(heldAmount, nullptr))
                model().endDrag(*amount);
            const bool stepMade = synth.undoRevision() != before;
            heldKnob = nullptr;
            heldRings.clear();
            if (row.has_value() && row->kind != RoutingRow::Kind::builtIn && std::abs(row->amount) < 0.005f)
            {
                const auto source = row->source;
                if (stepMade)
                    (void) synth.undo();
                std::optional<RoutingRow> again;
                if (k->parameter() != nullptr)
                    for (const auto& r : modRoutings.movers(k->parameter()->getParameterID()))
                        if (r.source == source && r.layer == row->layer && ! again.has_value())
                            again = r;
                if (again.has_value())
                    (void) removeModulations({ *again });
            }
            if (ringKnob(*k))
                repaints().ask(*k);
            if (actions.changed)
                actions.changed();
        };
        // WP36: a click on the rest dot opens the knob's box
        knob.onRestDot = [this, k, place] { openBox(place, *k); };
        knob.ringHandler.zero = [this, k](int ring)
        {
            if (const auto row = ringRow(*k, ring))
                modRoutings.setAmount(*row, 0.0f); // one undo step
            if (ringKnob(*k))
                repaints().ask(*k);
            if (actions.changed)
                actions.changed();
        };
        knob.ringHandler.remove = [this, k](int ring)
        {
            if (const auto row = ringRow(*k, ring))
                (void) removeModulations({ *row }); // one undo step, its notice (WP15 E13)
            if (ringKnob(*k))
                repaints().ask(*k);
        };
        knob.ringHandler.hint = [this, k](int ring) { const auto row = ringRow(*k, ring); return row.has_value() ? ringWords(*row) : juce::String(); };
        (void) ringKnob(knob);
    }

    std::optional<RoutingRow> Rack::ringRow(const Knob& knob, int ring)
    {
        if (ring < 0 || knob.parameter() == nullptr)
            return std::nullopt;
        const auto id = knob.parameter()->getParameterID();
        if (&knob == heldKnob)
        {
            if (ring >= static_cast<int>(heldRings.size()))
                return std::nullopt;
            const auto& held = heldRings[static_cast<std::size_t>(ring)];
            for (const auto& row : modRoutings.movers(id))
                if (row.kind == held.kind && row.layer == held.layer && row.index == held.index && row.source == held.source)
                    return row;
            return std::nullopt;
        }
        const auto shown = shownOn(id);
        if (ring >= static_cast<int>(shown.rings.size()) || ring >= static_cast<int>(knob.rings.size()))
            return std::nullopt;
        return shown.rings[static_cast<std::size_t>(ring)];
    }

    juce::RangedAudioParameter* Rack::amountParameterOf(const RoutingRow& row) const
    {
        const auto part = row.layer == 1 ? pv::Part::b : pv::Part::a;
        if (row.kind == RoutingRow::Kind::matrix)
            return parameter(pv::matrixParameterId(part, row.index + 1, "amount"));
        if (row.kind == RoutingRow::Kind::effectRoute)
            return parameter(pv::effectRouteParameterId(part, row.index + 1, "amount"));
        return nullptr;
    }

    juce::String Rack::ringWords(const RoutingRow& row) const
    {
        const juce::String arrowWord(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        const auto head = modRoutings.sourceName(row.layer, row.source) + arrowWord + row.targetName + ": ";
        if (row.kind == RoutingRow::Kind::builtIn)
            return head + "fixed";
        return head + (row.amount > 0.0f ? "+" : "") + percent(row.amount) + dot + "drag" + dot + "Shift: fine" + dot + "double-click: remove" + dot
               + "Shift+double-click: 0";
    }

    bool Rack::setRingFromOutside(Knob& knob, int ring, float amount, juce::String& said)
    {
        const auto row = ringRow(knob, ring);
        if (! row.has_value())
        {
            said = "it has no ring " + juce::String(ring + 1);
            return false;
        }
        auto* p = amountParameterOf(*row);
        if (row->kind == RoutingRow::Kind::builtIn || p == nullptr)
        {
            said = "its ring " + juce::String(ring + 1) + " is a connection the engine always makes (fixed: not dragged)";
            return false;
        }
        // as a drag of it: one undo step, its order kept until it ends
        knob.ringHandler.begin(ring);
        knob.ringHandler.set(ring, juce::jlimit(-1.0f, 1.0f, amount));
        knob.ringHandler.end(ring);
        said = p->getCurrentValueAsText();
        return true;
    }

    bool Rack::ringKnob(Knob& knob)
    {
        std::vector<kit::Ring> rings;
        int count = 0;
        if (auto* p = knob.parameter())
        {
            const float v = knob.value();
            const auto shown = shownOn(p->getParameterID());
            if (&knob == heldKnob) // a ring dragged: the rings keep their order until the mouse is released (D425)
            {
                for (int i = 0; i < static_cast<int>(heldRings.size()); ++i)
                    if (const auto row = ringRow(knob, i))
                        rings.push_back(ringOf(*row, v));
            }
            else
                for (const auto& row : shown.rings)
                    rings.push_back(ringOf(row, v));
            // its description (WP12): what moves it, largest first, three named and the rest counted
            juce::StringArray moves;
            int more = 0;
            for (const auto& row : shown.rings)
            {
                if (moves.size() == 3)
                {
                    ++more;
                    continue;
                }
                moves.add(modRoutings.sourceName(row.layer, row.source) + " "
                          + (row.kind == RoutingRow::Kind::builtIn ? juce::String("fixed") : percent(row.amount))
                          + (row.bypassed ? " bypassed" : ""));
            }
            if (more > 0)
                moves.add("and " + juce::String(more) + " more");
            knob.setMovedBy(moves.isEmpty() ? juce::String() : "Modulated by " + moves.joinIntoString(", "));
        }
        else
            knob.setMovedBy({});
        // WP36: no count; every modulation kept for the rest dot and the spans
        const bool same = count == knob.count && rings.size() == knob.rings.size()
                          && std::equal(rings.begin(), rings.end(), knob.rings.begin(), [](const kit::Ring& a, const kit::Ring& b)
                                        { return a.colour == b.colour && a.from == b.from && a.to == b.to && a.source == b.source && a.active == b.active; });
        if (same)
            return false;
        knob.rings = std::move(rings);
        knob.count = count;
        if (! knob.parts.empty()) // its rest dot's name (nameMarks)
            knob.parts.front()->setVisible(knob.restDot().has_value());
        return true;
    }

    Rack::Shown Rack::shownOn(const juce::String& parameterId)
    {
        Shown shown;
        auto movers = modRoutings.movers(parameterId);
        // a modulation at 0 % gets no ring and no count (D425); the box still lists it
        movers.erase(std::remove_if(movers.begin(), movers.end(), [](const RoutingRow& r) { return std::abs(r.amount) < 1.0e-6f; }), movers.end());
        // largest first, sign ignored; equal ones keep the Matrix's order (stable). WP36: all of them on the knob (its one
        // ring shows them on demand), none counted
        std::stable_sort(movers.begin(), movers.end(), [](const RoutingRow& a, const RoutingRow& b) { return std::abs(a.amount) > std::abs(b.amount); });
        shown.rings = std::move(movers);
        return shown;
    }

    bool Rack::runsBothWays(const RoutingRow& row)
    {
        // the source's range (D425, as `bothWays` has it): LFOs, Step Seq, Chaos, Drift, Key, Random, Pitch Bend
        const auto both = [](int source)
        {
            for (const auto& s : sources::all())
                if (s.id == source)
                    return s.bothWays;
            return false; // the macros, MPE Pressure and Slide: one way
        };
        return (both(row.source) && row.curve != static_cast<int>(sv3::ModCurve::unipolar)) || (row.via > 0 && both(row.via));
    }

    float Rack::travelMovedBy(const RoutingRow& row, float value, float offset) const
    {
        // what the engine adds at the destination (ModMatrix.h addToDestination, Voice.cpp, Modulation.h buildSlotParams)
        // in the knob's travel. A slot's own setting and an effect's take the offset in their 0 to 1 travel; the rest are
        // the engine's own units.
        const auto field = row.targetId.fromLastOccurrenceOf(".", false, false);
        auto* p = row.targetId.isNotEmpty() ? parameter(row.targetId) : nullptr;
        if (p != nullptr && row.kind == RoutingRow::Kind::matrix)
        {
            const auto range = p->getNormalisableRange();
            const float plain = p->convertFrom0to1(value);
            const auto travelOf = [&](float units) { return range.convertTo0to1(juce::jlimit(range.start, range.end, units)); };
            if (field == "pan") // a source's and the Amp's Pan: the offset in -1 to 1, the knob's whole travel 2 of it
                return juce::jlimit(0.0f, 1.0f, value + 0.5f * offset);
            if (field == "rate" && row.targetId.contains(".lfo")) // LFO 1 and 2 Rate: 4 octaves an amount of 1, held to 8
                return travelOf(plain * std::exp2(juce::jlimit(-8.0f, 8.0f, offset * sv3::matrixRateOctaves)));
            if (row.targetId.endsWith(".mix.level")) // the Amp's Level: the voice's gain 1 plus the offset, held in 0 to 1
            {
                const float gain = juce::jlimit(0.0f, 1.0f, 1.0f + offset);
                return gain <= 0.0f ? 0.0f : travelOf(plain + juce::Decibels::gainToDecibels(gain));
            }
        }
        return juce::jlimit(0.0f, 1.0f, value + offset);
    }

    kit::Ring Rack::ringOf(const RoutingRow& row, float value) const
    {
        // as far as the engine really moves the setting: the source's whole swing times the amount (0.9.7, WP23)
        const float to = travelMovedBy(row, value, row.amount);
        const float from = runsBothWays(row) ? travelMovedBy(row, value, -row.amount) : value;
        // a routing bypassed in the Matrix draws pale, as the Matrix draws its bypassed line (its bypassedOpacity, 0.4;
        // TODO 62): kept in view and in its place, but plainly not moving the knob
        const auto colour = sourceColour(row.source);
        return { row.bypassed ? colour.withMultipliedAlpha(0.4f) : colour, from, to, row.source, ! row.bypassed && ! row.stale && std::abs(row.amount) > 1.0e-6f };
    }

    std::optional<float> Rack::liveValueOf(const juce::RangedAudioParameter& p, const sv3::LiveFrame& frame) const
    {
        return coolsynth::panel::liveValueOf(p, frame, synth.getValueTreeState());
    }

    juce::String Rack::cardLettering(const juce::String& name)
    {
        // WP36: the 54 pitch less 2, measured in the face it is drawn in (0.25.0: a name past it at Inter 10 keeps its
        // whole words in the lettering before, so only names that never fitted are shortened)
        if (kit::shapedWidth(knobNameFont(name), name) > knobNameRoom)
            return shortKnobName(name);
        return {};
    }

    juce::Font Rack::knobNameFont(const juce::String& lettered)
    {
        if (kit::shapedWidth(Knob::nameFont(), lettered) <= knobNameRoom)
            return Knob::nameFont();
        return kit::cssFont(kit::Face::label, fallbackNameSize, fallbackNameTracking); // 0.13.0's (D560) lettering
    }

    juce::Rectangle<float> Rack::nameTextArea(const Knob& k)
    {
        const auto area = k.nameArea() + k.getPosition().toFloat();
        const auto lettered = k.lettered.isNotEmpty() ? k.lettered : k.name;
        const float w = kit::shapedWidth(knobNameFont(lettered), lettered);
        return area.withSizeKeepingCentre(w, area.getHeight()).translated(k.nameShift, 0.0f);
    }

    std::optional<juce::Rectangle<float>> Rack::countArea(Knob& k, std::optional<juce::Rectangle<float>> nextName, float right, float left)
    {
        k.nameShift = 0.0f;
        if (k.count <= 0)
            return std::nullopt;
        // in the name's own lettering, 3 after it, on its line (questions-2.html?q=4 way A); on whole pixels (D406)
        const auto name = nameTextArea(k);
        const float w = kit::shapedWidth(Knob::nameFont(), countText(k.count));
        const auto beside = [w](juce::Rectangle<float> n) { return juce::Rectangle<float> { std::ceil(n.getRight() + 3.0f), n.getY(), w, n.getHeight() }; }; // at least 3
        const auto fits = [&](juce::Rectangle<float> a) { return a.getRight() <= right && ! (nextName.has_value() && a.getRight() + 3.0f > nextName->getX()); };
        if (const auto area = beside(name); fits(area))
            return area;
        // a long neighbour (Cutoff beside Resonance, 0.10.1): the name and its count centred together under the knob, as
        // the drawing's knobWords() puts them, the name moved left on whole pixels
        const float shift = -std::ceil((3.0f + w) * 0.5f);
        const auto moved = name.translated(shift, 0.0f);
        if (const auto area = beside(moved); fits(area) && moved.getX() >= left)
        {
            k.nameShift = shift;
            return area;
        }
        return std::nullopt; // no room at all: left out, the box lists them all
    }

    juce::String Rack::countWords(const Place& place)
    {
        // WP11: "+2 · mod: Thickness +15 %, Velocity +10 % · click: modulation"
        const auto shown = shownOn(place.setting.id);
        juce::StringArray by;
        for (const auto& row : shown.counted)
            by.add(modRoutings.sourceName(row.layer, row.source) + " " + percent(row.amount));
        return countText(static_cast<int>(shown.counted.size())) + dot + "mod: " + by.joinIntoString(", ") + dot + "click: modulation";
    }

    juce::String Rack::knobSays(const Knob& k, const Place& place)
    {
        // each modulation with its amount, which have rings, the count, and the value in use the arc ends on (D443)
        // WP37: the name as the card letters it where it is short ("Octave (printed Oct)"), as the Arp lane's knobs say it
        // 0.15.0: the modulation card's Sync, Retrigger and One shot are upright switches; a click flips one
        // 0.19.0: the EG card's Target, a switch of three stops: a click on a word takes it, elsewhere the next
        juce::String text = (k.pill ? (k.pillOptions.size() > 2 ? "switch of " + k.pillOptions.joinIntoString(", ") + " (a click on a word takes it, elsewhere the next), "
                                                                : juce::String("switch (a click flips it), "))
                             : k.look().size < 30.0f ? "small knob, " : "knob, ") + k.name
                            + (k.look().size >= 30.0f && k.lettered.isNotEmpty() && k.lettered != k.name ? " (printed " + k.lettered + ")" : juce::String()) + " = " + k.valueText();
        for (int envLayer = 0; envLayer < 2; ++envLayer)
            if (place.setting.id == envKnobId(envLayer)) // WP34 bundle 2: "knob, Env = 20 % (pA.voice.env2ToP1, how far Env 2 moves Cutoff)"
                text << " (" << place.setting.id << ", how far Env 2 moves " << envMoves(envLayer) << ")"; // 0.34.0: Filter Env's Env Amount alone
        if (synth.isLocked(place.setting.id))
            text << ", locked (a padlock on its cap)"; // WP11 bundle 3, WP15 bundle 6
        if (k.learning())
            text << ", learning (MIDI learn waits for a control: the Learn tag)"; // WP29 bundle 5, WP36
        if (auto* p = k.parameter())
        {
            juce::StringArray mods;
            for (const auto& row : modRoutings.movers(place.setting.id))
                mods.add(modRoutings.sourceName(row.layer, row.source) + " "
                         + (row.kind == RoutingRow::Kind::builtIn ? "fixed " + percent(row.amount) : percent(row.amount))
                         + (row.bypassed ? " bypassed" : "") + (runsBothWays(row) ? " (both ways)" : ""));
            if (! mods.isEmpty())
                text << "; mod: " << mods.joinIntoString(", ");
            // WP36 (D535): the rest dot, the spans shown and the dashed track, and why
            if (k.restDot().has_value())
            {
                juce::Array<int> sources;
                for (const auto& r : k.rings)
                    if (r.active)
                        sources.addIfNotAlreadyThere(r.source);
                text << "; rest dot (" << (sources.size() > 1 ? juce::String(sources.size()) + " sources, ink" : juce::String("one source, its colour")) << ")";
            }
            for (const auto& span : k.spansShown())
                text << "; span " << juce::String(juce::jmin(span.from, span.to), 3) << " to " << juce::String(juce::jmax(span.from, span.to), 3)
                     << (k.sourceShown() > 0 ? " (" + modRoutings.sourceName(layer(), k.sourceShown()) + ")" : juce::String(" (its reach)"));
            if (const auto why = k.dashedWords(); why.isNotEmpty())
                text << "; dashed (" << why << ")";
            if (k.pinShown() > 0)
                text << "; pin " << k.pinShown() << (k.pinLit() ? " lit" : "");
            if (const auto live = k.liveShown())
                text << "; in use " << p->getText(*live, 64) << " (" << juce::String(*live, 3) << " of its travel)";
        }
        if (const auto wide = soundWideWords(place.setting.id); wide.isNotEmpty())
            text << "; " << wide; // WP15 E10
        if (const auto gain = gainWords(place); gain.isNotEmpty())
            text << "; " << gain; // WP15 bundle 7: Normalize's gain on the player's file
        if (k.idle())
            text << "; idle: " << k.idleWords(); // drawn pale (D404); WP15 E11's "slot off" among them
        return text;
    }

    namespace
    {
        /** A knob's ring or count as something to name (WP09, D443): it takes no mouse (the knob's body and the name's
            spot do), a click on the count opens the box. */
        class KnobMark final : public juce::Component, public Clickable
        {
        public:
            KnobMark()
            {
                setInterceptsMouseClicks(false, false);
                setAccessible(false); // the knob says its rings (WP12)
            }
            std::function<void()> onClick;
            void click() override
            {
                if (onClick)
                    onClick();
            }
        };
    }

    void Rack::nameMarks(const juce::String& name, Knob& k, const Place& place, juce::Component* count)
    {
        // WP36 (D535): one ring; its rest dot named ".mod" (a click opens the box), on the dot under the ring
        juce::ignoreUnused(count);
        if (k.parts.empty())
        {
            auto mark = std::make_unique<KnobMark>();
            mark->onClick = [this, &k, place] { openBox(place, k); };
            k.parts.push_back(std::move(mark));
            k.addChildComponent(*k.parts.back());
        }
        auto& dotPart = *k.parts.front();
        dotPart.setBounds(k.restDotArea().expanded(3.0f).getSmallestIntegerContainer());
        dotPart.setVisible(k.restDot().has_value());
        names.add(name + ".mod", dotPart, [this, &k, place]
        {
            if (! k.restDot().has_value())
                return juce::String("no rest dot (not modulated)");
            juce::StringArray by;
            for (const auto& row : shownOn(place.setting.id).rings)
                if (! row.bypassed)
                    by.add(modRoutings.sourceName(row.layer, row.source) + " " + (row.kind == RoutingRow::Kind::builtIn ? "fixed " + percent(row.amount) : percent(row.amount)));
            return "rest dot, modulated by " + by.joinIntoString(", ") + dot + "click: the box";
        });
        names.add(name, k, [this, &k, place] { return knobSays(k, place); });
    }

    juce::String Rack::describe(const Place& place) const { return settingWords::describe(synth, place); }

    juce::String Rack::headStateWords(const Place& place) const
    {
        juce::String text;
        if (const auto idle = interfaceModel.idleOf(place.setting.id); idle.idle())
            text << dot << "idle: " << idle.words();
        if (const auto gain = gainWords(place); gain.isNotEmpty())
            text << dot << gain;
        return text;
    }

    juce::String Rack::gainWords(const Place& place) const { return settingWords::gainWords(synth, place); }

    juce::String Rack::ownFileWords(const Place& place) const { return settingWords::ownFileWords(synth, place); }

    juce::Colour Rack::sourceColour(int source) const
    {
        // As the Matrix colours a source (Matrix::sourceColour, WP05): the macros their own, envelopes --env, LFOs, the
        // step sequencer, chaos and Drift --lfo, the rest --text (D382)
        const auto& p = skin().colours;
        using S = sv3::ModSource;
        for (int k = 0; k < sv3::macroCount; ++k) // the sound's 8 macros, each its own (D380)
            if (source == static_cast<int>(sv3::macroSource(k)))
                return p.macro[static_cast<std::size_t>(k)];
        switch (static_cast<S>(source))
        {
            case S::env1: case S::env2: case S::env3: case S::genv: case S::follower: return p.ringEnvelope; // on a card: Ice's darker ring colours (WP29)
            case S::lfo1: case S::lfo2: case S::glfo1: case S::glfo2: return p.ringLfo;
            case S::step: case S::chaos: case S::drift: return p.ringSeq; // 0.29.0: the lime, apart from the LFOs' yellow
            default: return p.ink;
        }
    }

    juce::Colour Rack::tagColour(const juce::String& code) const
    {
        const auto& p = skin().colours;
        if (code.startsWith("G"))
            return p.source;
        if (code.startsWith("P"))
            return p.filter;
        if (code.startsWith("F") || code.startsWith("I"))
            return p.effect;
        return p.ink; // AMP, EG: --text, lettered in --bg
    }

    void Rack::selectSlot(const CardView& v)
    {
        // a card clicked: the combine block a link of the chain put in hand lets go (D605)
        if (handSlot >= 0)
        {
            handLayer = handSlot = -1;
            rows[0]->poll();
        }
        // Amp EG and EG are no slot (WP34), but each can be the card in hand (0.12.2, WP34 release 6's lay-out): a click
        // makes it so, as the chain's Amp chip does (Board::openCard), the outline and a controller's knobs on it
        if (envelopeCard(v))
        {
            interfaceModel.takeEnvelopeCard(v.layer, v.kind == mainKnobs::Kind::amp);
            return;
        }
        // The Notes card (no longer on the panel) opened Home's Voice page, which holds its four (D379)
        if (v.kind == mainKnobs::Kind::notes)
        {
            using Model = coolsynth::ui::InterfaceModel;
            const int page = Model::voicePage;
            const bool there = interfaceModel.view() == Model::View::home && interfaceModel.part() == v.layer && interfaceModel.livePage() == page;
            if (! there)
            {
                interfaceModel.openHomeFor(v.layer);
                interfaceModel.clickPage(page);
            }
            return;
        }
        if (v.section < 0 || v.empty)
            return;
        // a second openSlot on the slot already open would open the type list on the MiniLab's screen
        if (interfaceModel.openSlotOf(v.layer, v.section) == v.slot)
            return;
        interfaceModel.openSlot(v.layer, v.section, v.slot);
    }

    bool Rack::takeCombine(int layer, int slotAfter)
    {
        // D605: a block stands only between two filled source slots side by side (the row's rule, RackRow::place); the
        // model's card (the source after it, Board::openCard) kept, so a card taken by any other way (a click, the chain,
        // a controller's browse knob) lets the block go
        const auto slots = interfaceModel.slotsOf(0, layer);
        const auto filled = [&slots](int i) { return i >= 0 && i < static_cast<int>(slots.size()) && ! slots[static_cast<std::size_t>(i)].empty; };
        if (slotAfter < 1 || slotAfter > 2 || ! filled(slotAfter) || ! filled(slotAfter - 1))
        {
            handLayer = handSlot = -1;
            return false;
        }
        const auto at = interfaceModel.knobsCard();
        handLayer = layer;
        handSlot = slotAfter;
        handWith = { at.layer, at.section, at.slot };
        rows[0]->poll();
        return true;
    }

    bool Rack::holdsCombine(int layer, int slotAfter) const
    {
        if (handSlot < 0 || handLayer != layer || handSlot != slotAfter || ! viewState.lidOpen)
            return false;
        const auto at = interfaceModel.knobsCard();
        return ! at.amp && ! at.notes && ! at.voices && std::array<int, 3> { at.layer, at.section, at.slot } == handWith;
    }

    juce::String Rack::combineInHand() const
    {
        if (! holdsCombine(handLayer, handSlot))
            return {};
        return "card." + juce::String(handLayer == 1 ? "B" : "A") + ".G" + juce::String(handSlot + 1) + ".combine";
    }

    juce::StringArray Rack::typeChoices(const CardView& v) const
    {
        // the types of the slot's kind in the engine's order, Off last (the two-faces mock-up)
        juce::StringArray out;
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId)))
        {
            for (int i = 1; i < type->choices.size(); ++i)
                if (pv::offersType(*type, i)) // not the sources that left (D590)
                    out.add(coolsynth::ui::names::shownType(v.section, type->choices[i])); // "Saturator" (0.11.0, WP34 bundle 3)
            if (! type->choices.isEmpty())
                out.add(type->choices[0]);
        }
        return out;
    }

    void Rack::showTypeList(const CardView& v, juce::Component& near)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId));
        if (type == nullptr)
            return;
        selectSlot(v);
        // the etched menu (D402): the types, "Off" last, the slot's lit; its head the module's name as its card heads it
        // ("Ladder · Type", 0.10.1: the cards lost their slot tags), an empty one's words ("Source 2 · Type"); the types
        // as shown, "Saturator", "Distortion" (0.11.0, WP34 bundle 3)
        Menu::Spec spec;
        spec.head = (v.label.isNotEmpty() ? v.label : v.named.isNotEmpty() ? v.named : v.code) + dot + "Type";
        spec.choice = true;
        spec.columns.push_back({});
        const int current = type->getIndex();
        for (int i = 1; i < type->choices.size(); ++i)
            if (pv::offersType(*type, i)) // not the sources that left (D590)
                spec.columns.front().items.push_back({ Menu::Item::Kind::row, coolsynth::ui::names::shownType(v.section, type->choices[i]), {}, i + 1, true, i == current });
        spec.columns.front().items.push_back({ Menu::Item::Kind::row, type->choices[0], {}, 1, true, current == 0 });
        const auto slot = v;
        Menu::showFor(near, std::move(spec), [this, slot, alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen == 0)
                return;
            interfaceModel.setSlotType(slot.layer, slot.section, slot.slot, chosen - 1); // one undo step
            sayTypeChange(slot);
            if (actions.changed)
                actions.changed();
        });
    }

    void Rack::sayTypeChange(const CardView& v)
    {
        // what a change of type did beside the type (WP15 E3, E4): "A · Wavetable: your file let go" (0.11.0, WP34
        // bundle 3: the slot's name as it is now)
        if (const auto& words = interfaceModel.typeChangeWords(); words.isNotEmpty() && actions.notice)
            if (parameter(v.typeId) != nullptr)
                actions.notice(coolsynth::ui::names::placeOf(synth.getValueTreeState(), v.typeId.upToLastOccurrenceOf(".", false, false)) + ": " + words);
    }

    bool Rack::chooseType(const CardView& v, const juce::String& typeName, juce::String& said)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId));
        if (type == nullptr || v.section < 0)
        {
            said = "it has no type to choose";
            return false;
        }
        // the shown word or the stored one: "Saturator" and "Drive" both (0.11.0, WP34 bundle 3)
        const int index = type->choices.indexOf(coolsynth::ui::names::storedType(typeName), true);
        if (index < 0)
        {
            said = "choose one of: " + typeChoices(v).joinIntoString(", ");
            return false;
        }
        interfaceModel.setSlotType(v.layer, v.section, v.slot, index); // one undo step
        viewState.cardSizes.erase(v.owner + "." + v.code); // 0.32.0 (D647): a new type starts at four knobs
        if (actions.changed)
            actions.changed();
        said = coolsynth::ui::names::shownType(v.section, type->choices[index]);
        if (const auto& words = interfaceModel.typeChangeWords(); words.isNotEmpty())
            said << ": " << words;
        return true;
    }

    namespace
    {
        namespace clip = coolsynth::ui::clip;

        /** The slot menu's and the modulator menu's row ids. */
        enum SlotRow { slotCopy = 1, slotCopyWithModulation, slotPaste, slotReset, slotClear, slotChangeType, slotSwapWith, slotKeep, slotCopyAcross,
                       slotCut, slotDuplicate,
                       slotTypeFirst = 100, slotSwapFirst = 200 };

        Menu::Item menuRow(int id, const juce::String& text, const juce::String& right = {}, bool enabled = true)
        {
            Menu::Item i;
            i.text = text;
            i.right = right;
            i.id = id;
            i.enabled = enabled;
            return i;
        }

        Menu::Item menuRule()
        {
            Menu::Item i;
            i.kind = Menu::Item::Kind::separator;
            return i;
        }

        /** The slot menu's rows' words for the web trial's link (Rack::slotRowKey). */
        const std::vector<std::pair<int, juce::String>>& slotRowKeys()
        {
            static const std::vector<std::pair<int, juce::String>> keys {
                { slotCut, "cut" }, { slotCopy, "copy" }, { slotPaste, "paste" }, { slotDuplicate, "duplicate" }, { slotClear, "delete" },
                { slotCopyWithModulation, "copyMods" }, { slotCopyAcross, "copyAcross" }, { slotChangeType, "type" }, { slotSwapWith, "swap" },
                { slotReset, "reset" }, { slotKeep, "keep" } };
            return keys;
        }

        int routesIn(const juce::String& text)
        {
            int n = 0;
            for (int at = text.indexOf("<ROUTE"); at >= 0; at = text.indexOf(at + 1, "<ROUTE"))
                ++n;
            return n;
        }

        juce::String copiedWords(const juce::String& where, const juce::String& text, bool withModulation)
        {
            if (! withModulation)
                return "Copied " + where;
            const int n = routesIn(text);
            return "Copied " + where + " with " + (n == 0 ? juce::String("no modulation") : juce::String(n) + (n == 1 ? " modulation" : " modulations"));
        }
    }

    std::optional<Rack::SlotMenu> Rack::slotMenuOf(SynthAudioProcessor& synth, const CardView& v)
    {
        if (slotless(v)) // 0.34.0: and a Layer lane card
            return std::nullopt;
        const auto spot = clip::Spot::ofCard(v.code, v.layer);
        auto& state = synth.getValueTreeState();
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(v.typeId));
        if (! spot.has_value() || type == nullptr)
            return std::nullopt;
        SlotMenu menu;
        menu.view = v;
        menu.at = *spot;
        const bool filled = ! v.empty;
        // Change type ›: the types of the slot's kind as the card's list has them, Off last, the current one lit
        auto change = menuRow(slotChangeType, "Change type");
        change.choice = true;
        const int current = type->getIndex();
        for (int i = 1; i < type->choices.size(); ++i)
        {
            if (! pv::offersType(*type, i)) // not the sources that left (D590)
                continue;
            auto t = menuRow(slotTypeFirst + i, coolsynth::ui::names::shownType(v.section, type->choices[i])); // "Saturator" (0.11.0, WP34 bundle 3)
            t.ticked = i == current;
            change.children.push_back(t);
        }
        {
            auto off = menuRow(slotTypeFirst, type->choices[0]);
            off.ticked = current == 0;
            change.children.push_back(off);
        }
        // Swap with ›: the slots of the same kind in both layers (D448), each with what it holds; dim where a type does not fit
        menu.partners = clip::swapPartners(*spot);
        const auto& partners = menu.partners;
        auto swapWith = menuRow(slotSwapWith, "Swap with", {}, ! partners.empty());
        for (std::size_t i = 0; i < partners.size(); ++i)
        {
            const auto& other = partners[i];
            auto* otherType = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(other.prefix() + ".type"));
            if (otherType == nullptr)
                continue;
            const auto otherName = otherType->getCurrentChoiceName();
            const bool fits = type->choices.contains(otherName) && otherType->choices.contains(type->getCurrentChoiceName());
            // 0.11.0 (WP34 bundle 3): "B · Ladder", "Master · Effect 2 (empty)"
            const auto otherPlace = coolsynth::ui::names::placeOf(state, other.prefix());
            swapWith.children.push_back(menuRow(slotSwapFirst + static_cast<int>(i), otherPlace + (otherType->getIndex() == 0 ? juce::String(" (empty)") : juce::String()),
                                                {}, fits));
        }
        const bool pastes = clip::fits(synth, clip::text(), *spot);
        const auto twin = filled ? clip::duplicateSlot(synth, *spot) : std::nullopt;
        auto& spec = menu.spec;
        spec.head = v.where().trimEnd();
        spec.mapName = v.nameBase() + ".menu"; // D443: read, clicked and pictured by name, its rows by their words
        spec.columns.push_back({});
        // 0.33.0: Bitwig's five first; an idle Paste or Duplicate with its reason on the right, where the key stands
        auto& items = spec.columns.front().items;
        items = { menuRow(slotCut, "Cut", "Ctrl+X", filled), menuRow(slotCopy, "Copy", "Ctrl+C", filled),
                  menuRow(slotPaste, "Paste", pastes ? juce::String("Ctrl+V") : clip::pasteRefusal(synth, clip::text(), *spot), pastes),
                  menuRow(slotDuplicate, "Duplicate", twin.has_value() || ! filled ? juce::String("Ctrl+D") : juce::String("no empty slot"), twin.has_value()),
                  menuRow(slotClear, "Delete", {}, filled), menuRule(),
                  menuRow(slotCopyWithModulation, "Copy with modulation", {}, filled) };
        // 0.16.1: "Copy to layer B" (or A): the tab row's Copy menu's row for this card, the same step; not on a master
        // effect, which has no other layer
        if (spot->kind != clip::Spot::Kind::master)
            items.push_back(menuRow(slotCopyAcross, juce::String("Copy to layer ") + (v.layer == 1 ? "A" : "B"), {}, filled));
        items.push_back(menuRule());
        items.push_back(change);
        items.push_back(swapWith);
        items.push_back(menuRule());
        items.push_back(menuRow(slotReset, "Reset", {}, filled));
        return menu;
    }

    std::optional<Rack::SlotMenu> Rack::slotMenuOf(const CardView& v)
    {
        auto menu = slotMenuOf(synth, v);
        // Keep this size (WP29, the pin's heir): an effect's card keeps its knobs or very narrow; the rack's own row
        if (menu.has_value() && ! v.empty && v.kind == mainKnobs::Kind::effect)
        {
            for (int i = 0; i < rows[2]->cardCount(); ++i)
                if (auto& card = rows[2]->card(i); card.view.nameBase() == v.nameBase())
                    menu->keepAt = card.fitShown;
            auto keepRow = menuRow(slotKeep, "Keep this size");
            keepRow.lens = true;
            keepRow.ticked = kept(v);
            menu->spec.columns.front().items.push_back(keepRow);
        }
        return menu;
    }

    juce::String Rack::pickSlotRow(SynthAudioProcessor& synth, const SlotMenu& menu, int chosen)
    {
        const auto& slot = menu.view;
        const auto& at = menu.at;
        const auto where = slot.where().trimEnd();
        juce::String said;
        if (chosen >= slotSwapFirst)
        {
            if (const auto i = static_cast<std::size_t>(chosen - slotSwapFirst); i < menu.partners.size())
                (void) clip::swap(synth, at, menu.partners[i], said);
        }
        else if (chosen >= slotTypeFirst)
        {
            auto& model = synth.getInterfaceModel();
            model.setSlotType(slot.layer, slot.section, slot.slot, chosen - slotTypeFirst); // one undo step
            // what a change of type did beside the type (WP15 E3, E4): "A · Wavetable: your file let go"
            if (const auto& words = model.typeChangeWords(); words.isNotEmpty())
                said = coolsynth::ui::names::placeOf(synth.getValueTreeState(), at.prefix()) + ": " + words;
        }
        else
            switch (chosen)
            {
                case slotCopy:
                case slotCopyWithModulation:
                {
                    const auto text = clip::copy(synth, at, chosen == slotCopyWithModulation);
                    clip::setText(text);
                    said = copiedWords(where, text, chosen == slotCopyWithModulation);
                    break;
                }
                case slotPaste: (void) clip::paste(synth, clip::text(), at, said); break;
                case slotCopyAcross:
                {
                    // 0.16.1: as the Copy menu's card row (Editor::showCopyMenu): one undo step; Undo offered where a
                    // card was replaced
                    auto* there = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(clip::acrossOf(at).prefix() + ".type"));
                    const bool replaced = there != nullptr && there->getIndex() != 0;
                    if (clip::copyAcross(synth, at, said) && replaced)
                        said = undoNotice::of(said);
                    break;
                }
                case slotReset: clip::reset(synth, at); said = "Reset " + where; break;
                case slotCut: cutSlot(synth, at, where, said); break;
                case slotDuplicate: (void) duplicateSlot(synth, at, said); break;
                case slotClear: deleteSlot(synth, at, where, said); break;
                default: return {};
            }
        return said;
    }

    juce::String Rack::pickSlotRow(const SlotMenu& menu, int chosen)
    {
        if (chosen == slotKeep)
        {
            toggleKeep(menu.view, menu.keepAt.value_or(effectsRow::Fit {}));
            return {};
        }
        if (slotRowKey(menu, chosen).isEmpty())
            return {};
        const auto said = pickSlotRow(synth, menu, chosen);
        if (said.isNotEmpty() && actions.notice)
            actions.notice(said);
        if (actions.changed)
            actions.changed();
        return said;
    }

    void Rack::cutSlot(SynthAudioProcessor& synth, const clip::Spot& at, const juce::String& where, juce::String& said)
    {
        clip::setText(clip::copy(synth, at, false));
        deleteSlot(synth, at, where, said);
        said = "Cut " + where + said.fromFirstOccurrenceOf(where, false, false);
    }

    void Rack::deleteSlot(SynthAudioProcessor& synth, const clip::Spot& at, const juce::String& where, juce::String& said)
    {
        const auto also = clip::clear(synth, at); // the routings that went with it (WP15 E3)
        said = undoNotice::of("Deleted " + where + (also.isNotEmpty() ? ": " + also : juce::String())); // as the x's
    }

    bool Rack::duplicateSlot(SynthAudioProcessor& synth, const clip::Spot& at, juce::String& said)
    {
        const auto to = clip::duplicateSlot(synth, at);
        if (! to.has_value())
        {
            said = "Duplicate: no empty slot of its kind";
            return false;
        }
        return clip::duplicate(synth, at, *to, said);
    }

    juce::String Rack::slotRowKey(const SlotMenu& menu, int id)
    {
        if (id >= slotSwapFirst)
        {
            const auto i = static_cast<std::size_t>(id - slotSwapFirst);
            return i < menu.partners.size() ? "swap:" + menu.partners[i].prefix() : juce::String();
        }
        if (id >= slotTypeFirst)
            return "type:" + juce::String(id - slotTypeFirst);
        for (const auto& [row, key] : slotRowKeys())
            if (row == id)
                return key;
        return {};
    }

    int Rack::slotRowId(const SlotMenu& menu, const juce::String& key)
    {
        if (key.startsWith("swap:"))
        {
            for (std::size_t i = 0; i < menu.partners.size(); ++i)
                if (menu.partners[i].prefix() == key.fromFirstOccurrenceOf(":", false, false))
                    return slotSwapFirst + static_cast<int>(i);
            return 0;
        }
        if (key.startsWith("type:"))
            return slotTypeFirst + key.fromFirstOccurrenceOf(":", false, false).getIntValue();
        for (const auto& [row, word] : slotRowKeys())
            if (word == key)
                return row;
        return 0;
    }

    void Rack::showSlotMenu(const CardView& v, juce::Component& near)
    {
        auto menu = slotMenuOf(v);
        if (! menu.has_value())
            return;
        auto spec = menu->spec;
        Menu::showFor(near, std::move(spec), [this, menu = std::move(*menu), alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen == 0)
                return;
            (void) pickSlotRow(menu, chosen);
        });
    }

    void Rack::showModulatorMenu(const juce::String& sourceKey, int forLayer, juce::Component& near)
    {
        const auto spot = clip::Spot::ofSource(sourceKey, forLayer);
        if (! spot.has_value())
            return;
        Menu::Spec spec;
        spec.head = spot->label();
        spec.mapName = "modrow.menu";
        spec.columns.push_back({});
        const bool pastes = clip::fits(synth, clip::text(), *spot);
        const auto twin = duplicatePlace(*spot);
        spec.columns.front().items = { menuRow(slotCut, "Cut", "Ctrl+X"), menuRow(slotCopy, "Copy", "Ctrl+C"),
                                       menuRow(slotPaste, "Paste", pastes ? juce::String("Ctrl+V") : clip::pasteRefusal(synth, clip::text(), *spot), pastes),
                                       menuRow(slotDuplicate, "Duplicate", twin.has_value() ? juce::String("Ctrl+D") : juce::String("none free"), twin.has_value()),
                                       menuRow(slotClear, "Delete"), menuRule(),
                                       menuRow(slotReset, "Reset") };
        Menu::showFor(near, std::move(spec), [this, at = *spot, alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen == 0)
                return;
            juce::String said;
            switch (chosen)
            {
                case slotCopy: clip::setText(clip::copy(synth, at, false)); said = "Copied " + at.label(); break;
                case slotPaste: (void) clip::paste(synth, clip::text(), at, said); break;
                case slotReset: clip::reset(synth, at); said = "Reset " + at.label(); break;
                case slotCut: cutSpot(at, at.label(), said); break;
                case slotDuplicate: (void) duplicateSpot(at, said); break;
                case slotClear: deleteSpot(at, at.label(), said); break;
                default: return;
            }
            if (said.isNotEmpty() && actions.notice)
                actions.notice(said);
            if (actions.changed)
                actions.changed();
        });
    }

    std::optional<Rack::Spotted> Rack::spotAt(const juce::Component* c) const
    {
        for (auto* at = c; at != nullptr; at = at->getParentComponent())
        {
            const CardView* view = nullptr;
            if (auto* card = dynamic_cast<const RackRow::Card*>(at))
                view = &card->view;
            else if (auto* open = dynamic_cast<const Unfolded*>(at); open != nullptr && open->source() != nullptr)
                view = &open->source()->view;
            if (view != nullptr)
            {
                if (slotless(*view))
                    return std::nullopt;
                if (const auto spot = clip::Spot::ofCard(view->code, view->layer))
                    return Spotted { *spot, view->where().trimEnd(), view->empty };
                return std::nullopt;
            }
            if (auto* modulators = dynamic_cast<const ModulatorRow*>(at))
            {
                if (modulators->source() == nullptr)
                    return std::nullopt;
                if (const auto spot = clip::Spot::ofSource(modulators->source()->key, layer()))
                    return Spotted { *spot, spot->label(), false };
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    bool Rack::copyAt(const juce::Component* c)
    {
        const auto found = spotAt(c);
        if (! found.has_value())
            return false;
        juce::String said;
        if (found->empty)
            said = "Copy: " + found->where + " is empty";
        else
        {
            clip::setText(clip::copy(synth, found->spot, false));
            said = "Copied " + found->where;
        }
        if (actions.notice)
            actions.notice(said);
        return true;
    }

    juce::String Rack::unfoldedTitle() const
    {
        const auto* card = floating->source();
        return card != nullptr ? card->getTitle() : juce::String();
    }

    void Rack::cutSpot(const clip::Spot& at, const juce::String& where, juce::String& said)
    {
        clip::setText(clip::copy(synth, at, false));
        deleteSpot(at, where, said);
        said = "Cut " + where + said.fromFirstOccurrenceOf(where, false, false);
    }

    std::optional<clip::Spot> Rack::duplicatePlace(const clip::Spot& at)
    {
        if (at.slot())
            return clip::duplicateSlot(synth, at);
        // a modulator: the next of its family on the layer with no tile (the Amp EG's and EG's envelopes never)
        juce::StringArray family;
        if (at.kind == clip::Spot::Kind::lfo || at.kind == clip::Spot::Kind::globalLfo)
        {
            for (int i = 1; i <= pv::partLocalLfos; ++i)
                family.add("lfo" + juce::String(i));
            for (int i = 1; i <= pv::partGlobalLfos; ++i)
                family.add("glfo" + juce::String(i));
        }
        else if (at.kind == clip::Spot::Kind::envelope)
            for (int i = 3; i <= pv::partEnvelopes; ++i)
                family.add("env" + juce::String(i));
        for (const auto& key : family)
            if (const auto other = clip::Spot::ofSource(key, at.layer); other.has_value() && ! (*other == at) && ! sourceStrip->shows(key))
                return other;
        return std::nullopt;
    }

    bool Rack::duplicateSpot(const clip::Spot& at, juce::String& said)
    {
        if (at.slot())
            return duplicateSlot(synth, at, said);
        const auto to = duplicatePlace(at);
        if (! to.has_value())
        {
            said = "Duplicate: none of its kind free";
            return false;
        }
        if (! clip::duplicate(synth, at, *to, said))
            return false;
        if (! to->slot())
            for (const auto& s : sources::all())
                if (const auto spot = clip::Spot::ofSource(s.key, at.layer); spot.has_value() && *spot == *to)
                {
                    sourceStrip->addSource(s.key); // its tile shown and chosen
                    break;
                }
        return true;
    }

    void Rack::deleteSpot(const clip::Spot& at, const juce::String& where, juce::String& said)
    {
        if (at.slot())
            return deleteSlot(synth, at, where, said);
        // a modulator: its routings in this layer taken out, its settings back to the start, its tile gone
        juce::String key;
        int id = -1;
        for (const auto& s : sources::all())
            if (const auto spot = clip::Spot::ofSource(s.key, at.layer); spot.has_value() && *spot == at)
            {
                key = s.key;
                id = s.id;
            }
        std::vector<coolsynth::ui::RoutingRow> going;
        for (const auto& row : routings().rows())
            if (row.layer == at.layer && row.source == id && row.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                going.push_back(row);
        if (! going.empty())
            routings().remove(going, "Delete " + where);
        clip::reset(synth, at);
        if (key.isNotEmpty())
            sourceStrip->dropSource(key);
        said = undoNotice::of("Deleted " + where + (going.empty() ? juce::String() : ": " + clip::removedWords(static_cast<int>(going.size()))));
    }

    bool Rack::cutAt(const juce::Component* c)
    {
        const auto found = spotAt(c);
        if (! found.has_value())
            return false;
        juce::String said;
        if (found->empty)
            said = "Cut: " + found->where + " is empty";
        else
            cutSpot(found->spot, found->where, said);
        if (actions.notice)
            actions.notice(said);
        if (actions.changed)
            actions.changed();
        return true;
    }

    bool Rack::duplicateAt(const juce::Component* c)
    {
        const auto found = spotAt(c);
        if (! found.has_value())
            return false;
        juce::String said;
        if (found->empty)
            said = "Duplicate: " + found->where + " is empty";
        else if (! duplicateSpot(found->spot, said) && actions.refused)
        {
            actions.refused(said);
            return true;
        }
        if (actions.notice)
            actions.notice(said);
        if (actions.changed)
            actions.changed();
        return true;
    }

    bool Rack::pasteAt(const juce::Component* c)
    {
        const auto found = spotAt(c);
        if (! found.has_value())
            return false;
        juce::String said;
        // a paste that does not fit is a refusal: said as important (WP12), shown as any notice
        if (! clip::paste(synth, clip::text(), found->spot, said) && actions.refused)
            actions.refused(said);
        else if (actions.notice)
            actions.notice(said);
        if (actions.changed)
            actions.changed();
        return true;
    }


    juce::RangedAudioParameter* Rack::lampOf(const CardView& v) const
    {
        return parameter(lampIdOf(v));
    }

    void Rack::toggleLamp(const CardView& v)
    {
        // the slot's switch, one undo step named as the host names it ("A Source 1 On"), as Own arp's
        if (auto* on = lampOf(v))
            synth.performUndoableEdit(on->getName(64), [on, value = on->getValue() >= 0.5f ? 0.0f : 1.0f]
            {
                on->beginChangeGesture();
                on->setValueNotifyingHost(value);
                on->endChangeGesture();
            });
    }

    bool Rack::foldedByPlayer(const CardView& v) const
    {
        // WP39: folded by the player (the smaller arrow, the lane's strip; a saved compact card read once as folded)
        if (v.empty)
            return false;
        const auto at = viewState.cardSizes.find(v.owner + "." + v.code);
        return at != viewState.cardSizes.end() && at->second == 2;
    }

    namespace
    {
        /** WP39: the cards a lane's strip folds: the Sources' or Filters' three, the layer's effects (0 to 5) or the
            master's (6 to 11); never Amp EG or EG. */
        std::pair<std::size_t, std::size_t> laneSlots(int which, bool master)
        {
            if (which == 2)
                return master ? std::pair<std::size_t, std::size_t> { 6, 12 } : std::pair<std::size_t, std::size_t> { 0, 6 };
            return { 0, 3 };
        }
    }

    bool Rack::laneFolded(int which, bool master) const
    {
        if (which < 0 || which >= static_cast<int>(rows.size()) || rows[static_cast<std::size_t>(which)] == nullptr)
            return false;
        const auto& row = *rows[static_cast<std::size_t>(which)];
        const auto [from, to] = laneSlots(which, master);
        bool any = false;
        for (std::size_t i = from; i < to && i < row.cards.size(); ++i)
            if (const auto& card = *row.cards[i]; ! card.view.empty)
            {
                if (card.size != effectsRow::Size::slim)
                    return false;
                any = true;
            }
        return any;
    }

    void Rack::foldLane(int which, bool master)
    {
        // WP39 (D545, D547): a click on a lane's name strip folds every card of the lane, or unfolds them all when all
        // are folded; the lane keeps its height. 0.34.0 (D665): the Layer lane's cards never fold; its strip does nothing
        if (which < 0 || which >= static_cast<int>(rows.size()) || which == 3 || rows[static_cast<std::size_t>(which)] == nullptr)
            return;
        const bool unfoldAll = laneFolded(which, master);
        const auto& row = *rows[static_cast<std::size_t>(which)];
        const auto [from, to] = laneSlots(which, master);
        for (std::size_t i = from; i < to && i < row.cards.size(); ++i)
            if (const auto& card = *row.cards[i]; ! card.view.empty && ! fixedCard(card.view))
            {
                const auto key = card.view.owner + "." + card.view.code;
                if (unfoldAll)
                {
                    viewState.cardSizes.erase(key);
                    viewState.pinnedCards.erase(key);
                }
                else
                    viewState.cardSizes[key] = 2;
            }
        fold();
        knobBox->close();
        if (which == 2)
        {
            ownPress = true; // the player's own click: laid out now
            fitEffects(true);
            return;
        }
        synth.rememberViewState();
        if (actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::unfold(RackRow::Card& card)
    {
        // one card unfolded at a time, as the two-faces mock-up has it
        knobBox->close();
        floating->show(&card);
    }

    bool Rack::openLayerMore()
    {
        // the Layer row's fifth card, never shown in the lane, holds the whole layer; its place set under the strip, where
        // the big screen opens (raised over the hint line, never past it)
        auto& row = *rows[3];
        if (row.cardCount() < 5)
            return false;
        auto& card = *row.cards[4];
        (void) card.show(viewOf(3, 4));
        if (card.view.empty)
            return false;
        card.area = { cardsX, static_cast<float>(bodyTop() + 4) - static_cast<float>(row.getY()), 1.0f, 1.0f };
        unfold(card);
        return floating->source() == &card;
    }

    bool Rack::openModulatorScreen(const juce::String& key, int layerShown, const std::vector<mainKnobs::Setting>& settings)
    {
        // 0.35.0: the Layer row's sixth card, never in the lane, holds the modulator; placed as the fifth (openLayerMore)
        auto& row = *rows[3];
        if (row.cardCount() < 6)
            return false;
        modScreenKey = key;
        modScreenLayer = layerShown;
        modScreenSettings = settings;
        auto& card = *row.cards[5];
        (void) card.show(viewOf(3, 5));
        if (card.view.empty)
            return false;
        card.area = { cardsX, static_cast<float>(bodyTop() + 4) - static_cast<float>(row.getY()), 1.0f, 1.0f };
        unfold(card);
        return floating->source() == &card;
    }

    void Rack::fold()
    {
        if (floating->source() != nullptr)
            floating->show(nullptr);
        if (lfoEditor != nullptr && lfoEditor->isOpen())
            lfoEditor->show({}, 0);
    }

    void Rack::openLfoScreen(const juce::String& key, int layer)
    {
        knobBox->close();
        if (floating->source() != nullptr)
            floating->show(nullptr);
        lfoEditor->show(key, layer);
    }

    int Rack::lfoGrid(int layer, const juce::String& key) const
    {
        const auto found = lfoGrids.find(juce::String(layer == 1 ? "B " : "A ") + key);
        return found != lfoGrids.end() ? found->second : 8;
    }

    void Rack::setLfoGrid(int layer, const juce::String& key, int steps)
    {
        lfoGrids[juce::String(layer == 1 ? "B " : "A ") + key] = juce::jlimit(1, pictureEdit::mostGrid, steps);
    }

    bool Rack::bigScreenOpen() const { return floating->source() != nullptr || (lfoEditor != nullptr && lfoEditor->isOpen()); }

    bool Rack::openFullView(const juce::String& cardName)
    {
        for (auto& r : rows)
            for (int i = 0; r != nullptr && i < r->cardCount(); ++i)
                if (auto& card = r->card(i); ! card.view.empty && card.view.nameBase() == cardName && card.isVisible())
                {
                    touchCard(card.view);
                    unfold(card);
                    return true;
                }
        return false;
    }

    bool Rack::clickEnvelopePicture(const juce::String& cardName)
    {
        for (auto& r : rows)
            for (int i = 0; r != nullptr && i < r->cardCount(); ++i)
                if (auto& card = r->card(i); ! card.view.empty && card.view.nameBase() == cardName && (envelopeCard(card.view) || sampleCard(card.view) || eqCard(card.view)) && card.isVisible())
                {
                    touchCard(card.view);
                    unfold(card);
                    return true;
                }
        return false;
    }

    // ---- 0.33.0 (D661, D648): the LFO's big screen, the drawn shape's editor ----------------------------------------------

    namespace
    {
        /** A starting shape's button (the drawing's .presets): a small picture of the shape 22 by 10 and its name, 26 high. */
        void paintShapeButton(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> box, const juce::String& name)
        {
            kit::drawCap(g, skin, box, false, true);
            const auto icon = juce::Rectangle<float>(box.getX() + 8.0f, box.getCentreY() - 5.0f, 22.0f, 10.0f);
            const auto shape = pictureEdit::shapeOf(pictureEdit::startingShape(name, 7u), 0.0f);
            g.setColour(skin.colours.buttonInk);
            g.strokePath(pictureEdit::lfoLine(shape, icon, false), juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            letter(g, kit::cssFont(kit::Face::labelBold, 11.0f, 0.0f), skin.colours.buttonInk, name, icon.getRight() + 5.0f, box.getCentreY());
            kit::noteDrawn("button", box, name);
        }

        float shapeButtonWidth(const juce::String& name) { return std::ceil(8.0f + 22.0f + 5.0f + widthOf(kit::cssFont(kit::Face::labelBold, 11.0f, 0.0f), name) + 8.0f); }

        /** The grid typed (the drawing's .typed): a field in the well's colours, its number in mono 12 semibold. */
        class GridField final : public juce::TextEditor
        {
        public:
            explicit GridField(const kit::Skin& s) : skin(s)
            {
                setJustification(juce::Justification::centred);
                setInputRestrictions(2, "0123456789");
                setSelectAllWhenFocused(true);
                setIndents(2, 3);
                setFont(kit::cssFont(kit::Face::monoBold, 12.0f));
                lookAgain();
            }
            void lookAgain()
            {
                const auto& p = skin.colours;
                setColour(juce::TextEditor::backgroundColourId, p.well);
                setColour(juce::TextEditor::textColourId, p.wellInk);
                setColour(juce::TextEditor::outlineColourId, p.hair);
                setColour(juce::TextEditor::focusedOutlineColourId, p.lfo);
                setColour(juce::TextEditor::highlightColourId, p.lfo.withAlpha(0.35f));
                setColour(juce::CaretComponent::caretColourId, p.wellInk);
                applyColourToAllText(p.wellInk);
            }

        private:
            const kit::Skin& skin;
        };
    }

    LfoScreen::LfoScreen(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        nameRegion("LFO editor");
        makeSeeThrough();
        setVisible(false);
        dimmer = std::make_unique<DimCover>(r);
        dimmer->setVisible(false);
        shadow = std::make_unique<FloatShadow>(skin(), *this, 12.0f);
        auto x = std::make_unique<RackSpot>();
        x->onClick = [this] { rack.fold(); };
        x->setTitle("Close");
        x->setHelpText("LFO editor" + dot + "Close (Escape or a click on the dimmed rows does the same)");
        addAndMakeVisible(*x);
        close = std::move(x);
        auto field = std::make_unique<GridField>(skin());
        field->setTitle("Grid");
        field->setHelpText("LFO editor" + dot + "Grid: its steps a cycle, 1 to 16, typed; Return sets it");
        auto* f = field.get();
        f->onReturnKey = [this, f] { setGrid(f->getText().getIntValue()); };
        f->onFocusLost = [this, f] { setGrid(f->getText().getIntValue()); };
        f->onEscapeKey = [this, f] { f->setText(juce::String(grid()), false); };
        addAndMakeVisible(*field);
        gridField = std::move(field);
        rings = std::make_unique<pictureEdit::FollowRings>();
        addChildComponent(*rings);
        for (const auto& name : pictureEdit::startingShapes())
        {
            auto b = std::make_unique<RackSpot>();
            b->setTitle(name);
            b->setHelpText("LFO editor" + dot + name + dot + "click: the drawn shape starts from it (one undo step)");
            b->onClick = [this, name] { startFrom(name); };
            auto* spot = b.get();
            b->look = [this, spot, name](juce::Graphics& g) { paintShapeButton(g, skin(), spot->getLocalBounds().toFloat(), name); };
            addAndMakeVisible(*b);
            shapeButtons.push_back(std::move(b));
        }
    }

    LfoScreen::~LfoScreen()
    {
        for (auto& k : pool)
        {
            rack.map().remove(*k);
            for (auto& part : k->parts)
                rack.map().remove(*part);
        }
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& b : shapeButtons)
            rack.map().remove(*b);
        for (auto* c : { gridField.get(), close.get(), dimmer.get() })
            if (c != nullptr)
                rack.map().remove(*c);
        if (edit != nullptr)
            rack.map().remove(*edit);
        if (stepEdit != nullptr)
            rack.map().remove(*stepEdit);
        rack.map().remove(*this);
    }

    void LfoScreen::showLive(const coolsynth::synth::v3::LiveFrame& frame)
    {
        if (! isStep() || stepEdit == nullptr)
            return;
        playingStep = juce::jlimit(0, 15, static_cast<int>(frame.layers[static_cast<std::size_t>(juce::jlimit(0, 1, layer))].stepPosition));
        (void) stepEdit->readValues();
    }

    bool LfoScreen::hitTest(int x, int y) { return static_cast<float>(x) < static_cast<float>(getWidth()) && static_cast<float>(y) < height; }

    int LfoScreen::grid() const { return rack.lfoGrid(layer, key); }

    void LfoScreen::setGrid(int steps)
    {
        if (! isOpen())
            return;
        if (steps >= 1)
            rack.setLfoGrid(layer, key, steps);
        if (auto* f = dynamic_cast<GridField*>(gridField.get()))
            f->setText(juce::String(grid()), false);
        if (edit != nullptr)
            edit->repaint();
    }

    void LfoScreen::startFrom(const juce::String& shapeName)
    {
        if (edit == nullptr)
            return;
        edit->write(pictureEdit::startingShape(shapeName, static_cast<std::uint32_t>(juce::Random::getSystemRandom().nextInt())), shapeName);
    }

    std::vector<Knob*> LfoScreen::knobs() const
    {
        std::vector<Knob*> out;
        for (auto& k : pool)
            if (k->isVisible())
                out.push_back(k.get());
        return out;
    }

    juce::Rectangle<int> LfoScreen::dimmedArea() const { return dimmer != nullptr && dimmer->isVisible() ? dimmer->getBounds() : juce::Rectangle<int>(); }

    void LfoScreen::follow(const juce::StringArray&) { rings->show({}, {}); } // a point moves no knob

    void LfoScreen::show(const juce::String& lfo, int onLayer)
    {
        // its names go; a closed screen hides and its dimmer with it
        for (auto& k : pool)
        {
            rack.map().remove(*k);
            for (auto& part : k->parts)
                rack.map().remove(*part);
        }
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& b : shapeButtons)
            rack.map().remove(*b);
        for (auto* c : { gridField.get(), close.get(), dimmer.get() })
            rack.map().remove(*c);
        if (edit != nullptr)
        {
            rack.map().remove(*edit);
            removeChildComponent(edit.get());
            edit.reset();
        }
        if (stepEdit != nullptr) // 0.35.0
        {
            rack.map().remove(*stepEdit);
            removeChildComponent(stepEdit.get());
            stepEdit.reset();
        }
        rack.map().remove(*this);
        key = lfo;
        layer = onLayer;
        if (key.isEmpty())
        {
            setVisible(false);
            dimmer->setVisible(false);
            return;
        }
        setUp();
        setVisible(true);
        toFront(false);
    }

    void LfoScreen::setUp()
    {
        skinShown = rack.skin().revision;
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        const int number = key.getLastCharacter() - '0';
        name = isStep() ? juce::String("Step Seq") : (key.startsWith("glfo") ? "Layer LFO " : "Voice LFO ") + juce::String(number); // 0.35.0: the Step Seq's
        const auto where = juce::String(layer == 1 ? "B" : "A") + dot + name;
        const auto prefix = pv::lfoParameterId(part, key, "");
        const juce::String base = isStep() ? "step" : "lfo"; // its MCP names
        // over the rows as a full view: its foot 4 over the rows' foot, from the left lane's cards
        const float w = juce::jmin(width, effectsRight - cardsX);
        const auto rowsNow = rack.rowsArea();
        float y = static_cast<float>(rowsNow.getBottom()) - 4.0f - height;
        y = juce::jmax(static_cast<float>(rowsNow.getY()) + 4.0f, y);
        setBounds(whole({ cardsX, y, w, height + 12.0f }));
        if (auto* board = getParentComponent())
        {
            if (dimmer->getParentComponent() != board)
                board->addChildComponent(*dimmer);
            dimmer->setBounds(rowsNow);
            dimmer->setVisible(true);
            dimmer->toBehind(this);
            if (shadow != nullptr && shadow->getParentComponent() == board)
                shadow->toBehind(this);
        }
        // the head line: the name 16 in, then "Grid [8] steps a cycle" 16 after it, x at the right
        const float nameEnd = 16.0f + widthOf(typeFont(), name);
        gridLabelX = nameEnd + 16.0f;
        const float fieldX = gridLabelX + widthOf(kit::cssFont(kit::Face::label, 10.0f), "Grid") + 4.0f;
        gridField->setBounds(whole({ fieldX, Unfolded::headLine * 0.5f - 11.0f, 28.0f, 22.0f }));
        gridAfterX = fieldX + 28.0f + 4.0f;
        static_cast<GridField&>(*gridField).lookAgain();
        static_cast<GridField&>(*gridField).setText(juce::String(grid()), false);
        close->setBounds(whole({ w - 26.0f, Unfolded::headLine * 0.5f - 11.0f, 22.0f, 22.0f }));
        // the starting shapes 6 apart at 16, 50, 26 high
        float bx = pictureX;
        for (std::size_t i = 0; i < shapeButtons.size(); ++i)
        {
            const auto& shapeName = pictureEdit::startingShapes()[static_cast<int>(i)];
            const float bw = shapeButtonWidth(shapeName);
            shapeButtons[i]->setBounds(whole({ bx, shapesY, bw, shapeButtonHeight }));
            shapeButtons[i]->setVisible(! isStep());
            bx += bw + 6.0f;
        }
        gridField->setVisible(! isStep()); // 0.35.0: the Step Seq has no grid nor starting shapes
        // the editor
        pictureEdit::Context c;
        c.parameter = [this](const juce::String& id) { return rack.parameter(id); };
        c.skin = [this]() -> const kit::Skin& { return skin(); };
        c.follow = [this](const juce::StringArray& ids) { follow(ids); };
        c.where = where;
        if (isStep())
        {
            // 0.35.0 (the drawing edit-eq-step-2026-12-23): its bars on the picture, 592 by 250 at 16, 50 as a card's big screen
            stepEdit = std::make_unique<pictureEdit::StepEditor>(std::move(c), layer, [this] { return playingStep; });
            addAndMakeVisible(*stepEdit);
            stepEdit->setPicture(whole({ pictureX, stepPictureY, pictureW, stepPictureH }));
        }
        else
        {
            edit = std::make_unique<pictureEdit::LfoEditor>(std::move(c), true, prefix, [this] { return grid(); });
            addAndMakeVisible(*edit);
            edit->setPicture(whole({ pictureX, pictureY, pictureW, pictureH }));
        }
        // the knobs on the drawing's grid: Speed, Start, Shape on the first row; Fade in, Trigger on the second
        struct Item
        {
            const char* field;
            const char* label;
            int row, column;
            const char* group;
        };
        static const Item items[] { { "sync", "Sync", 0, 0, "Speed" }, { "rate", "Rate", 0, 1, nullptr }, { "division", "Division", 0, 2, nullptr },
                                    { "phase", "Phase", 0, 3, "Start" }, { "smooth", "Smooth", 0, 4, "Shape" }, { "delay", "Delay", 1, 0, "Fade in" },
                                    { "fade", "Fade", 1, 1, nullptr }, { "retrigger", "Retrigger", 1, 2, "Trigger" }, { "oneShot", "One Shot", 1, 3, nullptr } };
        // 0.35.0: the Step Seq's, its Length on the picture's tab
        static const Item stepItems[] { { "division", "Division", 0, 0, "Speed" }, { "glide", "Glide", 0, 1, "Steps" }, { "retrigger", "Retrigger", 0, 2, "Trigger" } };
        const Item* const list = isStep() ? stepItems : items;
        const std::size_t count = isStep() ? std::size(stepItems) : std::size(items);
        while (pool.size() < count)
        {
            pool.push_back(std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), knobSize, false));
            pool.back()->showsIdle = true;
            pool.back()->wearRings();
            addChildComponent(*pool.back());
            auto spot = std::make_unique<RackSpot>(false);
            addChildComponent(*spot);
            names.push_back(std::move(spot));
        }
        captions.clear();
        const auto centreOf = [](int r, int col) { return juce::Point<float>(Unfolded::bigKnobX + Unfolded::bigPitch * static_cast<float>(col), Unfolded::bigKnobY + Unfolded::bigRowPitch * static_cast<float>(r)); };
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& it = list[i];
            auto& k = *pool[i];
            auto& spot = static_cast<RackSpot&>(*names[i]);
            const auto centre = centreOf(it.row, it.column);
            const Place place { mainKnobs::Setting { isStep() ? pv::stepParameterId(part, it.field) : pv::lfoParameterId(part, key, it.field), it.label }, where };
            k.pill = false;
            k.placement.reset();
            k.place(whole(cardKnobBox(centre - juce::Point<float>(22.0f, 22.0f))));
            rack.bindKnob(k, place, rack.skin().colours.lfoOnPlate);
            if (k.steps == 2) // Sync, Retrigger, One Shot: the upright pill in the knob's place, on its middle
            {
                const auto o = k.getPosition().toFloat();
                const float dialTop = centre.y - 22.0f;
                Knob::Placement at;
                at.track = juce::Rectangle<float> { centre.x - 7.0f, dialTop + 3.0f, 14.0f, 38.0f } - o;
                at.centre = at.track.getCentre();
                at.name = juce::Rectangle<float> { centre.x - 28.0f, dialTop + 45.0f, 56.0f, 10.35f } - o;
                at.number = juce::Rectangle<float> { centre.x - 28.0f, dialTop + 56.35f, 56.0f, 11.5f } - o;
                at.hit = juce::Rectangle<float> { centre.x - 26.0f, dialTop, 52.0f, 67.85f } - o;
                k.placement = at;
                k.pill = true;
            }
            k.setVisible(true);
            spot.setVisible(true);
            spot.setBounds(whole(k.nameArea().translated(k.nameShift, 0.0f) + k.getPosition().toFloat()));
            spot.onClick = [this, &k, place] { rack.openBox(place, k); };
            spot.setHelpText(place.where + dot + place.setting.name + dot + "click: modulation");
            rack.nameMarks(base + "." + juce::String(it.field), k, place, nullptr);
            rack.map().add(base + "." + juce::String(it.field) + ".name", spot, [&k] { return "the name of " + k.name + " (a click opens its box)"; });
            if (it.group != nullptr)
            {
                std::size_t last = i;
                while (last + 1 < count && list[last + 1].row == it.row && list[last + 1].group == nullptr)
                    ++last;
                const auto b = centreOf(list[last].row, list[last].column);
                const float left = centre.x - Unfolded::bigPitch * 0.5f + 4.0f;
                captions.push_back({ it.group, { left, centre.y - 36.0f, b.x + Unfolded::bigPitch * 0.5f - left, 12.0f } });
            }
        }
        for (std::size_t i = count; i < pool.size(); ++i)
        {
            pool[i]->setVisible(false);
            names[i]->setVisible(false);
        }
        rings->setBounds(getLocalBounds());
        rings->toFront(false);
        // the MCP's names
        auto& map = rack.map();
        map.add(base, *this, [this] { return says(); });
        map.add(base + ".close", *close, [this] { return "button, x: closes the " + juce::String(isStep() ? "Step Seq's big screen" : "LFO editor"); });
        map.add(base + ".dim", *dimmer, [this] { return "the rows dimmed under the " + juce::String(isStep() ? "Step Seq's big screen, " : "LFO editor, ") + juce::String(dimmer->getWidth()) + " by " + juce::String(dimmer->getHeight()) + " (a click closes it)"; });
        if (isStep())
        {
            auto* steps = stepEdit.get();
            map.add("step.picture", *steps, [steps] { return steps->says(); });
            remake();
            readValues();
            return;
        }
        map.add("lfo.grid", *gridField, [this] { return "field, Grid: " + juce::String(grid()) + " steps a cycle (a value 1 to 16 or a choice '8' types it)"; });
        auto* editor = edit.get();
        map.add("lfo.picture", *editor, [editor] { return editor->says(); });
        for (std::size_t i = 0; i < shapeButtons.size(); ++i)
        {
            const auto shapeName = pictureEdit::startingShapes()[static_cast<int>(i)];
            map.add("lfo.shape." + shapeName.removeCharacters(" "), *shapeButtons[i], [shapeName] { return "button, " + shapeName + ": the drawn shape starts from it"; });
        }
        remake();
        readValues();
    }

    void LfoScreen::lookAgain()
    {
        if (! isOpen())
            return;
        if (skinShown != rack.skin().revision)
            setUp();
        readValues();
    }

    void LfoScreen::readValues()
    {
        if (! isOpen())
            return;
        for (auto& k : pool)
            if (k->isVisible())
            {
                const bool moved = k->refresh();
                if (rack.ringKnob(*k) && ! moved)
                    rack.repaints().ask(*k);
            }
        if (edit != nullptr)
            (void) edit->readValues();
        if (stepEdit != nullptr)
            (void) stepEdit->readValues();
        bool idleMoved = false;
        for (auto& k : pool)
            idleMoved = k->takeIdleChange() || idleMoved;
        if (idleMoved)
            remake();
    }

    void LfoScreen::paintStill(juce::Graphics& g)
    {
        if (! isOpen())
            return;
        const auto& p = skin().colours;
        const juce::Rectangle<float> all { 0.0f, 0.0f, static_cast<float>(getWidth()), height };
        kit::noteDrawn("plate", all);
        g.setColour(p.floatGround);
        g.fillRoundedRectangle(all, 6.0f);
        g.setColour(p.hair);
        g.fillRect(9.0f, Unfolded::headLine - 1.0f, all.getWidth() - 18.0f, 1.0f);
        kit::noteDrawn("rule", { 9.0f, Unfolded::headLine - 1.0f, all.getWidth() - 18.0f, 1.0f }, "head line");
        if (isStep())
        {
            // 0.35.0 (the drawing): its dot in the Step Seq's lime, the name, the layer after it in the hint's words
            const float mid = Unfolded::headLine * 0.5f;
            const juce::Rectangle<float> lamp { 16.0f, mid - 6.0f, 12.0f, 12.0f };
            g.setColour(p.seqHue);
            g.fillEllipse(lamp);
            g.setColour(juce::Colours::black.withAlpha(0.55f));
            g.drawEllipse(lamp.reduced(0.75f), 1.5f);
            kit::noteDrawn("lamp", lamp, name);
            letter(g, typeFont(), p.ink, name, 36.0f, mid);
            kit::noteDrawn("name", { 36.0f, mid - 7.0f, widthOf(typeFont(), name), 14.0f }, name);
            const auto hint = juce::String("Layer ") + (layer == 1 ? "B" : "A");
            const auto small = kit::cssFont(kit::Face::label, 11.0f);
            const float hintX = 36.0f + widthOf(typeFont(), name) + 10.0f;
            letter(g, small, p.dim, hint, hintX, mid);
            kit::noteDrawn("label", { hintX, mid - 6.0f, widthOf(small, hint), 12.0f }, hint);
        }
        else
        {
        // the name in the LFOs' colour, "Grid" and "steps a cycle" around the field
        letter(g, typeFont(), p.lfoOnPlate, name, 16.0f, Unfolded::headLine * 0.5f);
        kit::noteDrawn("name", { 16.0f, Unfolded::headLine * 0.5f - 7.0f, widthOf(typeFont(), name), 14.0f }, name);
        const auto small = kit::cssFont(kit::Face::label, 10.0f);
        letter(g, small, p.dim, "Grid", gridLabelX, Unfolded::headLine * 0.5f);
        letter(g, small, p.dim, "steps a cycle", gridAfterX, Unfolded::headLine * 0.5f);
        kit::noteDrawn("label", { gridLabelX, Unfolded::headLine * 0.5f - 6.0f, widthOf(small, "Grid"), 12.0f }, "Grid");
        kit::noteDrawn("label", { gridAfterX, Unfolded::headLine * 0.5f - 6.0f, widthOf(small, "steps a cycle"), 12.0f }, "steps a cycle");
        }
        { const auto ink = crossInk(all.getWidth()); paintCross(g, p.dim, ink.withCentre({ ink.getCentreX(), Unfolded::headLine * 0.5f })); }
        kit::noteDrawn("cross", close->getBounds().toFloat(), "close");
        for (const auto& c : captions)
        {
            letter(g, kit::cssFont(kit::Face::labelBold, 10.0f), p.dim, c.words, c.at.getX(), c.at.getCentreY());
            kit::noteDrawn("caption", c.at, c.words);
        }
        kit::drawRaisedEdge(g, skin(), all, 6.0f);
        for (auto& k : pool)
            if (k->isVisible())
                RackRow::Card::paintKnobStill(g, rack, *k, {});
    }

    juce::String LfoScreen::says() const
    {
        if (! isOpen())
            return "the LFO editor, closed";
        const auto b = getBounds();
        if (isStep()) // 0.35.0
            return "Step Seq's big screen, " + juce::String(layer == 1 ? "B" : "A") + ", " + juce::String(getWidth()) + " by " + juce::String(juce::roundToInt(height))
                   + " at " + juce::String(b.getX()) + ", " + juce::String(b.getY()) + ", " + juce::String(knobs().size())
                   + " knobs (Division, Glide, Retrigger), the rows dimmed (x, Escape or a click on the dimmed rows closes it); "
                   + (stepEdit != nullptr ? stepEdit->says() : juce::String());
        return "LFO editor, " + juce::String(layer == 1 ? "B" : "A") + dot + name + ", " + juce::String(getWidth()) + " by " + juce::String(juce::roundToInt(height)) + " at "
               + juce::String(b.getX()) + ", " + juce::String(b.getY()) + ", the grid " + juce::String(grid()) + " steps a cycle, starting shapes "
               + pictureEdit::startingShapes().joinIntoString(", ") + ", " + juce::String(knobs().size()) + " knobs, the rows dimmed (x, Escape or a click on the dimmed rows closes it); "
               + (edit != nullptr ? edit->says() : juce::String());
    }

    juce::String Unfolded::says() const
    {
        if (from == nullptr)
            return {};
        const auto b = getBounds();
        return shown.nameBase() + ", " + juce::String(knobsAcross) + " across, " + juce::String(rows) + (rows == 1 ? " row, " : " rows, ")
               + juce::String(juce::roundToInt(width)) + " by " + juce::String(juce::roundToInt(height)) + " at " + juce::String(b.getX()) + ", "
               + juce::String(b.getY());
    }

    namespace
    {
        const juce::Component* sectionOf(const juce::Component* c, const juce::Component* board); // below, with the drags
    }

    void Rack::openBox(const Place& place, juce::Component& at)
    {
        // beside the knob, as after a drop (8 px, its top on the card's), to its left at the right edge, with a tail; the
        // knob ringed while it stands (WP27 pick 4 A; before, over the knob, D444 view 1)
        auto* board = rows[0]->getParentComponent();
        const auto* knob = dynamic_cast<const Knob*>(&at);
        const auto own = knob != nullptr ? knob->box() : at.getBounds();
        auto area = board != nullptr && at.getParentComponent() != nullptr ? board->getLocalArea(at.getParentComponent(), own).toFloat() : own.toFloat();
        if (knob != nullptr && knob->look().size >= 30.0f)
            area = area.withSizeKeepingCentre(knobColumn, area.getHeight());
        // beside the knob, its top 30 over the knob's middle (D489, WP29's knobBox()); a bar's middle for a bar
        float middle = area.getCentreY();
        if (knob != nullptr && board != nullptr && knob->getParentComponent() != nullptr)
            middle = board->getLocalPoint(knob, knob->centre()).y;
        knobBox->openBeside(place, area, middle);
        knobBox->setOpener(&at);
        if (focus::cameByKeys()) // opened from the keys (WP12): the focus into it
            knobBox->focusOn(-1);
    }

    juce::StringArray Rack::chooserChoices(const Place& place) const
    {
        // every stop of the setting, by the name the setting gives it
        juce::StringArray out;
        if (auto* p = parameter(place.setting.id))
        {
            const int stops = stopsOf(*p);
            for (int i = 0; i < stops; ++i)
                if (pv::offersChoice(*p, i)) // not the play mode's Kit (D590)
                    out.add(p->getText(stops > 1 ? static_cast<float>(i) / static_cast<float>(stops - 1) : 0.0f, 128));
        }
        return out;
    }

    bool Rack::chooseSetting(const Place& place, const juce::String& choice, juce::String& said)
    {
        auto* p = parameter(place.setting.id);
        const auto choices = chooserChoices(place);
        if (p == nullptr || ! choices.contains(choice.trim(), true))
        {
            said = "choose one of: " + choices.joinIntoString(", ");
            return false;
        }
        // its stop among all the setting's stops, offered or not
        const int stops = stopsOf(*p);
        int index = 0;
        for (int i = 0; i < stops; ++i)
            if (p->getText(stops > 1 ? static_cast<float>(i) / static_cast<float>(stops - 1) : 0.0f, 128).equalsIgnoreCase(choice.trim()))
            {
                index = i;
                break;
            }
        interfaceModel.beginDrag(*p); // one undo step; the slot reads the file or sample in once
        interfaceModel.dragTo(*p, stops > 1 ? static_cast<float>(index) / static_cast<float>(stops - 1) : 0.0f);
        interfaceModel.endDrag(*p);
        said = choices[choices.indexOf(choice.trim(), true)];
        return true;
    }

    void Rack::showChooser(const Place& place, juce::Component& near)
    {
        auto* p = parameter(place.setting.id);
        if (p == nullptr)
            return;
        // a Sample or Grain card's sample: the browser on Samples as that card's (D442, WP10 chunk 11)
        if (actions.openSamples)
            if (const auto slot = coolsynth::samples::slotOfSampleSetting(synth, place.setting.id))
            {
                actions.openSamples(slot->layer, slot->slot);
                return;
            }
        // a file's list on a card: the etched menu (D402), every choice the setting has (WP21: as built; only Sample's
        // Style still comes here, Sample and Grain open the browser)
        const auto choices = chooserChoices(place);
        const auto current = p->getCurrentValueAsText();
        Menu::Spec spec;
        spec.choice = true;
        spec.columns.push_back({});
        for (int i = 0; i < choices.size(); ++i)
            spec.columns.front().items.push_back({ Menu::Item::Kind::row, choices[i], {}, i + 1, true, choices[i] == current });
        Menu::showFor(near, std::move(spec), [this, place, alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen == 0)
                return;
            juce::String said;
            (void) chooseSetting(place, chooserChoices(place)[chosen - 1], said);
            if (actions.changed)
                actions.changed();
        });
    }

    void Rack::showRouting(const std::optional<RoutingRow>& row)
    {
        if (actions.showRouting)
            actions.showRouting(row);
    }

    void Rack::backToLayer()
    {
        if (actions.backToLayer)
            actions.backToLayer();
    }

    // ---- A lane's sizes (WP29's sizeLane; the effects' rule, WP06 effects row, D382, D384) ------------------------------

    namespace effectsRow
    {
        float widthOf(const std::vector<Fit>& fits)
        {
            float total = 0.0f;
            for (const auto& f : fits)
                total += widthOf(f);
            return total + gap * static_cast<float>(juce::jmax(0, static_cast<int>(fits.size()) - 1));
        }

        std::vector<Fit> loadLayout(const std::vector<Cell>& cells, float space)
        {
            // 0.32.0 (D647): a row as a sound loads, laid out once: every card at four knobs (or all it has); if that
            // does not fit, the last cards fold, from the right; then from the left each card takes one more knob in
            // turn while there is room, while it still hides settings
            std::vector<Fit> fits(cells.size());
            const auto placesAt = [&cells](std::size_t i) { return juce::jmax(1, cells[i].places); };
            const auto total = [&]
            {
                for (auto& f : fits)
                    f.tab = ! f.slim;
                return widthOf(fits);
            };
            for (std::size_t i = 0; i < cells.size(); ++i)
                fits[i].knobs = juce::jmin(4, placesAt(i));
            // the first card never folds while it fits at fewer knobs (a lone master effect in its half of the row)
            for (std::size_t i = cells.size(); i-- > 1 && total() > space;)
                fits[i].slim = true;
            while (! cells.empty() && total() > space && fits[0].knobs > 1)
                --fits[0].knobs;
            if (! cells.empty() && total() > space)
                fits[0].slim = true;
            for (bool grew = true; grew;)
            {
                grew = false;
                for (std::size_t i = 0; i < cells.size(); ++i)
                {
                    if (fits[i].slim || fits[i].knobs >= placesAt(i))
                        continue;
                    ++fits[i].knobs;
                    if (total() > space)
                        --fits[i].knobs;
                    else
                        grew = true;
                }
            }
            (void) total();
            return fits;
        }

        std::vector<Fit> hold(const std::vector<Cell>& cells, const std::vector<int>& order, float space)
        {
            // 0.32.0 (D647): after the load only the player's clicks change a card: each keeps its size (a card new to
            // the row at four knobs); while the row is over, the others step down, the one touched longest ago first
            // (`order`; the last in it is the card the player touched last, which gives way only when nothing else can):
            // a wide card back to four knobs first, then a card at four knobs folds
            std::vector<Fit> fits(cells.size());
            const auto placesAt = [&cells](std::size_t i) { return juce::jmax(1, cells[i].places); };
            const auto normalAt = [&](std::size_t i) { return juce::jmin(4, placesAt(i)); };
            const auto total = [&]
            {
                for (auto& f : fits)
                    f.tab = ! f.slim;
                return widthOf(fits);
            };
            for (std::size_t i = 0; i < cells.size(); ++i)
            {
                fits[i].slim = cells[i].startSlim;
                fits[i].knobs = cells[i].startKnobs > 0 ? juce::jlimit(1, placesAt(i), cells[i].startKnobs) : normalAt(i);
            }
            const auto at = [](int i) { return static_cast<std::size_t>(i); };
            const int newest = order.empty() ? -1 : order.back();
            for (int pass = 0; pass < 2 && total() > space; ++pass)
            {
                const bool keptToo = pass == 1; // Keep this size: steps down only when no other card can
                while (total() > space)
                {
                    std::optional<int> pick;
                    for (const int i : order)
                        if (i != newest && (keptToo || ! cells[at(i)].kept) && ! fits[at(i)].slim && fits[at(i)].knobs > normalAt(at(i)))
                        {
                            pick = i;
                            break;
                        }
                    if (pick.has_value())
                    {
                        fits[at(*pick)].knobs = normalAt(at(*pick));
                        continue;
                    }
                    for (const int i : order)
                        if (i != newest && (keptToo || ! cells[at(i)].kept) && ! fits[at(i)].slim)
                        {
                            pick = i;
                            break;
                        }
                    if (! pick.has_value())
                        break;
                    fits[at(*pick)].slim = true;
                }
            }
            // nothing else can give way: the newest card itself narrows, down to one knob, then folds
            while (newest >= 0 && total() > space && ! fits[at(newest)].slim)
            {
                if (fits[at(newest)].knobs > 1)
                    --fits[at(newest)].knobs;
                else
                    fits[at(newest)].slim = true;
            }
            (void) total();
            return fits;
        }

        std::vector<Fit> fit(const std::vector<Cell>& cells, const std::vector<int>& order, float space, bool)
        {
            // 0.32.0 (D647): a row none of whose cards has a size yet (a sound just loaded, the panel's first look) is
            // laid out once to fill it; any other row holds its cards' sizes
            const bool fresh = std::none_of(cells.begin(), cells.end(), [](const Cell& c) { return c.startSlim || c.startKnobs > 0; });
            return fresh ? loadLayout(cells, space) : hold(cells, order, space);
        }

        juce::String word(const Fit& f)
        {
            return f.slim ? juce::String("folded") : juce::String(f.knobs) + (f.knobs == 1 ? " knob" : " knobs");
        }
    }

    int Rack::placesOf(const CardView& v)
    {
        if (v.empty)
            return 0;
        if (! v.settings.rest.empty())
            return 4 + static_cast<int>(v.settings.rest.size());
        int last = 0;
        for (std::size_t k = 0; k < 4; ++k)
            if (v.settings.main[k].id.isNotEmpty())
                last = static_cast<int>(k) + 1;
        return juce::jmax(1, last);
    }

    bool Rack::effectsInHalves(const std::vector<CardView>& views)
    {
        int masters = 0;
        for (std::size_t i = 6; i < views.size() && i < 12; ++i)
            masters += views[i].empty ? 0 : 1;
        return masters > mostMastersBeforeHalves;
    }

    void Rack::openAlone(const CardView& v)
    {
        // 0.31.0 (D641, the designer's point 3): in the row's halves, an effect added or opened by hand where its section
        // has no room for it whole (its first four knobs, or all it has) opens, and the others of that section fold
        if (v.empty || v.kind != mainKnobs::Kind::effect)
            return;
        std::vector<CardView> views;
        for (int i = 0; i < 12; ++i)
            views.push_back(viewOf(2, i));
        if (! effectsInHalves(views))
            return;
        const auto key = v.owner + "." + v.code;
        std::size_t at = views.size();
        for (std::size_t i = 0; i < views.size(); ++i)
            if (! views[i].empty && views[i].owner + "." + views[i].code == key)
                at = i;
        if (at == views.size())
            return;
        // full: the lane's rule had to fold or narrow a card of the section (one the player did not fold) to fit it
        const auto fits = effectFits(views);
        const std::size_t from = at < 6 ? 0 : 6;
        bool full = false;
        for (std::size_t i = from; i < from + 6; ++i)
            if (! views[i].empty && (i == at || ! foldedByPlayer(views[i])))
                full = full || fits[i].slim || fits[i].knobs < juce::jmin(4, placesOf(views[i]));
        if (! full)
            return;
        for (std::size_t i = from; i < from + 6; ++i)
            if (i != at && ! views[i].empty)
            {
                const auto other = views[i].owner + "." + views[i].code;
                viewState.cardSizes[other] = 2;
                viewState.pinnedCards.erase(other);
            }
        viewState.cardSizes.erase(key);
        viewState.pinnedCards.erase(key);
        viewState.touch(key);
    }

    bool Rack::kept(const CardView& v) const { return viewState.pinnedCards.count(v.owner + "." + v.code) > 0; }

    std::vector<effectsRow::Fit> Rack::effectFits(const std::vector<CardView>& views) const
    {
        // WP38 (Q7 B): two lanes, each fitted in its own width by the rule: the layer's six in 40 to 910 (the left lane's
        // 870), the master's six in 946 to 1260 (the right column's 314); in each the cards 8 apart and its "+" (40, or
        // 150 with none) 8 after them
        std::vector<effectsRow::Fit> out(views.size());
        const auto& newestFirst = holdsEffects() ? laidOutOrder : viewState.touchedCards;
        const auto lanes = effectsLanes(effectsInHalves(views)); // 0.31.0: halves from the fifth master effect on
        for (int group = 0; group < 2; ++group)
        {
            const std::size_t from = group == 0 ? 0 : 6, to = std::min(views.size(), group == 0 ? std::size_t { 6 } : std::size_t { 12 });
            const float room = group == 0 ? lanes.leftRoom : effectsRight - lanes.rightCardX;
            int filled = 0;
            for (std::size_t i = from; i < to; ++i)
                filled += views[i].empty ? 0 : 1;
            const float space = room - (filled < 6 ? gap + (filled > 0 ? plusWidth : wideAddWidth) : 0.0f);
            std::vector<effectsRow::Cell> cells;
            std::vector<std::size_t> viewOf; // each cell's view
            for (std::size_t i = from; i < to; ++i)
            {
                const auto& v = views[i];
                if (v.empty)
                    continue;
                effectsRow::Cell c;
                c.card = v.owner + "." + v.code;
                c.places = placesOf(v);
                if (const auto found = viewState.cardSizes.find(c.card); found != viewState.cardSizes.end())
                {
                    c.startSlim = found->second == 2;
                    c.startKnobs = found->second > 100 ? found->second - 100 : 0;
                }
                c.kept = viewState.pinnedCards.count(c.card) > 0;
                cells.push_back(c);
                viewOf.push_back(i);
            }
            if (cells.empty())
                continue;
            // touched longest ago first (D391): the cards never touched, the last in the lane first, then the touched
            // ones, the oldest first; held, the lane keeps the order it was placed with
            const auto order = stepDownOrder(cells, newestFirst); // 0.32.0: a card new to the row last
            const auto fitted = effectsRow::fit(cells, order, space, true);
            for (std::size_t c = 0; c < fitted.size() && c < viewOf.size(); ++c)
                out[viewOf[c]] = fitted[c];
        }
        return out;
    }

    std::vector<int> Rack::stepDownOrder(const std::vector<effectsRow::Cell>& cells, const juce::StringArray& newestFirst) const
    {
        const auto fresh = [&](std::size_t i) { return ! heldFit(cells[i].card).has_value(); };
        std::vector<int> order;
        for (int i = static_cast<int>(cells.size()); --i >= 0;)
            if (! fresh(static_cast<std::size_t>(i)) && ! newestFirst.contains(cells[static_cast<std::size_t>(i)].card))
                order.push_back(i);
        for (int t = newestFirst.size(); --t >= 0;)
            for (std::size_t i = 0; i < cells.size(); ++i)
                if (cells[i].card == newestFirst[t] && ! fresh(i))
                    order.push_back(static_cast<int>(i));
        for (std::size_t i = 0; i < cells.size(); ++i)
            if (fresh(i))
                order.push_back(static_cast<int>(i));
        return order;
    }

    const juce::StringArray& Rack::touchedOrder() const noexcept { return viewState.touchedCards; }

    std::optional<effectsRow::Fit> Rack::heldFit(const juce::String& card) const
    {
        const auto found = viewState.cardSizes.find(card);
        if (found == viewState.cardSizes.end())
            return std::nullopt;
        effectsRow::Fit f;
        f.slim = found->second == 2;
        f.knobs = found->second > 100 ? found->second - 100 : 4;
        f.tab = ! f.slim;
        return f;
    }

    void Rack::storeFits(const std::vector<effectsRow::Cell>& cells, const std::vector<effectsRow::Fit>& fits)
    {
        for (std::size_t i = 0; i < cells.size() && i < fits.size(); ++i)
            viewState.cardSizes[cells[i].card] = fits[i].slim ? 2 : 100 + juce::jlimit(1, 40, fits[i].knobs);
    }

    void Rack::nameLayerAliases()
    {
        static const std::pair<const char*, const char*> voices[] { { "closed.voices.mode", "Mode" }, { "closed.voices.voices", "Voices" },
                                                                    { "closed.voices.glide", "Glide" }, { "glide", "Glide" }, { "closed.voices.bend", "Bend" },
                                                                    { "closed.voices.accent", "Accent" }, { "closed.voices.threshold", "Threshold" },
                                                                    { "closed.voices.slide", "Slide" } };
        static const std::pair<const char*, const char*> layers[] { { "tab.balance", "Balance" }, { "tab.detune", "Detune" }, { "tab.spread", "Spread" } };
        // only the second names that lead into the Layer lane (or nowhere): with one layer the strip's low row gives
        // these names to its own controls (0.34.0, the owner's correction), and they stay
        const auto dropOurs = [this](const char* alias)
        {
            auto* target = names.find(alias);
            if (target == nullptr || names.nameOf(*target).startsWith("layer."))
                names.removeAlias(alias);
        };
        for (const auto& [alias, name] : voices)
            dropOurs(alias);
        for (const auto& [alias, name] : layers)
            dropOurs(alias);
        auto& lane = *rows[3];
        if (! lane.isVisible())
            return;
        for (int i = 0; i < lane.cardCount(); ++i)
        {
            const auto& card = lane.card(i);
            if (card.view.empty || ! card.isVisible())
                continue;
            std::vector<mainKnobs::Setting> all(card.view.settings.main.begin(), card.view.settings.main.end());
            all.insert(all.end(), card.view.settings.rest.begin(), card.view.settings.rest.end());
            const auto knobOf = [&all, base = card.view.nameBase()](const char* name) -> juce::String
            {
                for (std::size_t k = 0; k < all.size(); ++k)
                    if (all[k].name == name && all[k].id.isNotEmpty())
                        return base + ".knob." + juce::String(static_cast<int>(k) + 1);
                return {};
            };
            const auto aliasAll = [this, &knobOf](const auto& list)
            {
                for (const auto& [alias, name] : list)
                    if (const auto target = knobOf(name); target.isNotEmpty())
                        names.addAlias(alias, target);
            };
            if (card.view.code == "VOICES")
                aliasAll(voices);
            else if (card.view.code == "LAYERS")
                aliasAll(layers);
        }
    }

    void Rack::widen(RackRow::Card& card)
    {
        // 0.32.0 (D647): four more of its own knobs in the row, the others stepping down; the row laid out at once. A
        // card the row cannot give one more knob (Amp EG and EG stand alone in their lane) opens its full view
        const auto& v = card.view;
        if (v.empty)
            return;
        const auto key = v.owner + "." + v.code;
        const int before = card.fitShown.slim ? 0 : card.fitShown.knobs;
        const auto old = viewState.cardSizes.find(key) != viewState.cardSizes.end() ? std::optional<int>(viewState.cardSizes[key]) : std::nullopt;
        if (! fixedCard(v) && before > 0 && before < placesOf(v))
        {
            viewState.cardSizes[key] = 100 + juce::jmin(placesOf(v), before + 4);
            viewState.touch(key);
            if (v.kind == mainKnobs::Kind::effect)
            {
                ownPress = true;
                fitEffects(true);
            }
            else
            {
                synth.rememberViewState();
                if (layerCard(v)) // 0.34.0 (D665): a Layer lane card wider in its lane
                    rows[3]->lookAgain();
                else if (v.section == 0 || v.section == 1)
                    if (auto& row = rows[static_cast<std::size_t>(v.section)]; row != nullptr)
                        row->lookAgain(); // laid out now, so its size can be read
                if (actions.viewChanged)
                    actions.viewChanged();
            }
            if (card.fitShown.knobs > before && ! card.fitShown.slim)
                return;
            if (old.has_value())
                viewState.cardSizes[key] = *old;
            else
                viewState.cardSizes.erase(key);
            if (v.kind == mainKnobs::Kind::effect)
                fitEffects(true);
            else if (layerCard(v))
                rows[3]->lookAgain();
            else if (v.section == 0 || v.section == 1)
                if (auto& row = rows[static_cast<std::size_t>(v.section)]; row != nullptr)
                    row->lookAgain();
            if (actions.viewChanged)
                actions.viewChanged();
        }
        unfold(card);
    }

    void Rack::fitEffects(bool remember)
    {
        if (remember)
            synth.rememberViewState();
        // a card touched while a mouse button is held is laid out again when it is let go, so nothing moves under a
        // drag (the user's pick, D391, over waiting until the mouse leaves the row)
        // A touch from outside (the host's automation, a controller) waits while the pointer rests on the row, so no
        // card moves or changes size under it; it is laid out when the pointer leaves (WP15 bundle 7)
        const bool button = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
        if ((button || holdsEffects()) && ! remember)
        {
            fitWaits = true;
            return;
        }
        fitWaits = false;
        auto& effects = *rows[2];
        if (! effects.isVisible())
            return; // laid out when it comes into view
        std::vector<CardView> views;
        for (int i = 0; i < effects.cardCount(); ++i)
            views.push_back(effects.card(i).view);
        if (effectFits(views) != effects.shownFits) // the cards as they are, placed again
            effects.place(laneTopPad, measures().effectsHeight);
        if (! button)
            ownPress = false; // the let-go laid out: later touches from outside wait again while the pointer rests
        // an opened effect card whose card turned very narrow closes (WP34: it holds every setting, whatever the card
        // shows; it follows its card's place)
        if (auto* card = floating->source(); card != nullptr && card->effect() && card->size != effectsRow::Size::whole)
            fold();
        else if (card != nullptr)
            floating->lookAgain();
    }

    void Rack::pointerOn(const juce::Component* c)
    {
        // the pointer on the effects row: its cards or the row between them (WP15 bundle 7). Nothing in the rack moves by
        // itself under a resting pointer: the sources and filters keep their columns (D406), the effects row waits
        auto& effects = *rows[2];
        pointerOnEffects = c != nullptr && effects.isVisible() && (c == &effects || effects.isParentOf(c));
        if (! pointerOnEffects)
            ownPress = false; // the pointer gone, a touch waiting is laid out at once (noteTouches)
        // WP39 (Q2 A): a card's x drawn only while the pointer is on the card or the card has the keys' focus; its room
        // kept, so the name never moves
        const auto* focused = focus::current();
        for (const auto& row : rows)
            if (row != nullptr)
                for (const auto& card : row->cards)
                {
                    const auto in = [&card](const juce::Component* x) { return x != nullptr && (x == card.get() || card->isParentOf(x)); };
                    card->setCrossShown(card->isVisible() && (in(c) || in(focused)));
                }
    }

    bool Rack::holdsEffects() const
    {
        // held while the pointer rests on the row, except after the player's own press or click there, which lays the
        // row out at its let-go (D391, the user's pick over waiting until the mouse leaves the row)
        return pointerOnEffects && ! ownPress;
    }

    void Rack::noteEffectsLaidOut()
    {
        if (! holdsEffects())
            laidOutOrder = viewState.touchedCards;
    }

    void Rack::touchCard(const CardView& v)
    {
        if (v.empty)
            return;
        // 0.32.0 (D647): every card's touch counts for the order its row steps down in; only the effects row is laid out
        if (v.kind != mainKnobs::Kind::effect)
        {
            if (viewState.touch(v.owner + "." + v.code))
                synth.rememberViewState(false);
            return;
        }
        ownPress = true; // the player's own: the row is laid out at its let-go, the pointer on it or not (D391)
        if (viewState.touch(v.owner + "." + v.code))
        {
            synth.rememberViewState(false);
            fitEffects(false);
        }
    }

    void Rack::stepDown(const CardView& v)
    {
        // WP29: the effect's arrow turns its card very narrow; WP39: the smaller arrow folds any card of the Sources,
        // Filters and both effects lanes (58 wide), never Amp EG, EG or Notes
        if (v.empty || slotless(v))
            return;
        const auto key = v.owner + "." + v.code;
        viewState.cardSizes[key] = 2;
        if (auto* card = floating->source(); card != nullptr && card->view.nameBase() == v.nameBase())
            fold();
        if (v.kind == mainKnobs::Kind::effect)
        {
            ownPress = true; // the player's own click: laid out now
            fitEffects(true);
            return;
        }
        synth.rememberViewState();
        if (actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::openWhole(const CardView& v)
    {
        // WP39: the bigger arrow on a folded card, or a click on its body: normal again
        if (v.empty || slotless(v))
            return;
        const auto key = v.owner + "." + v.code;
        // 0.32.0 (D647): open at four knobs (or all it has), the card touched last; the others step down
        viewState.cardSizes[key] = 100 + juce::jmin(4, juce::jmax(1, placesOf(v)));
        viewState.touch(key);
        if (v.kind != mainKnobs::Kind::effect)
        {
            synth.rememberViewState();
            if (actions.viewChanged)
                actions.viewChanged();
            return;
        }
        ownPress = true; // the player's own click: laid out now
        viewState.pinnedCards.erase(key); // opened whole by hand: no longer kept very narrow
        // 0.32.0 (D647): no longer openAlone: in a full row the others step down, touched longest ago first
        fitEffects(true);
    }

    void Rack::toggleKeep(const CardView& v, effectsRow::Fit shown)
    {
        // Keep this size (WP29, the pin's heir, in the head's menu): the card keeps the knobs it has, or very narrow, and
        // gives way only when no other card can; let go, the lane's rule sizes it again
        if (v.kind != mainKnobs::Kind::effect || v.empty)
            return;
        const auto key = v.owner + "." + v.code;
        ownPress = true; // the player's own click: laid out now
        if (viewState.pinnedCards.erase(key) == 0)
        {
            viewState.pinnedCards.insert(key);
            viewState.cardSizes[key] = shown.slim ? 2 : 100 + juce::jlimit(1, 40, shown.knobs);
        }
        else
            viewState.cardSizes.erase(key);
        rows[2]->lookAgain();
        fitEffects(true);
    }

    void Rack::noteTouches(bool parametersMoved)
    {
        bool changed = false;
        if (const auto loads = synth.soundLoads(); loads != seenLoads)
        {
            // a sound loaded is no touch: every card starts whole; a kept size stays while its slot is still filled (D384)
            seenLoads = loads;
            noteFilled();
            // 0.32.0 (D647): every row is laid out once for the new sound, to fill it (effectsRow::loadLayout): no size
            // kept from the sound before, Keep this size included
            viewState.pinnedCards.clear();
            viewState.cardSizes.clear();
            viewState.touchedCards.clear();
            for (auto& w : watched)
                for (std::size_t i = 0; i < w.values.size(); ++i)
                    w.seen[i] = w.values[i] != nullptr ? w.values[i]->load(std::memory_order_relaxed) : 0.0f;
            synth.rememberViewState();
            changed = true;
            // the sources and filters rows laid out afresh too (the board placed them before the sizes were cleared)
            for (int r = 0; r < 2; ++r)
                if (rows[static_cast<std::size_t>(r)]->isVisible())
                    rows[static_cast<std::size_t>(r)]->lookAgain();
        }
        else if (parametersMoved)
        {
            // a setting of an effect's slot changed by a controller, the host's automation or the mouse touches its card;
            // a routing moves no setting, so it touches nothing
            for (auto& w : watched)
            {
                bool moved = false;
                for (std::size_t i = 0; i < w.values.size(); ++i)
                    if (w.values[i] != nullptr)
                        if (const float now = w.values[i]->load(std::memory_order_relaxed); now != w.seen[i])
                        {
                            w.seen[i] = now;
                            moved = true;
                        }
                if (moved && viewState.touch(w.card))
                    changed = true;
            }
            if (changed)
                synth.rememberViewState(false);
        }
        if (changed || (fitWaits && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() && ! holdsEffects()))
            fitEffects(false);
    }

    // ---- Clear and the "+" tiles (WP29) ---------------------------------------------------------------------------------

    void Rack::clearSlot(const CardView& v)
    {
        // × on the head (WP29): Clear, as the slot menu's, one undo step
        if (v.empty || v.section < 0 || slotless(v))
            return;
        const auto spot = coolsynth::ui::clip::Spot::ofCard(v.code, v.layer);
        if (! spot.has_value())
            return;
        if (auto* card = floating->source(); card != nullptr && card->view.nameBase() == v.nameBase())
            fold();
        const auto also = coolsynth::ui::clip::clear(synth, *spot); // the routings that went with it (WP15 E3)
        // "Cleared A · Ladder: 2 modulations removed · Undo brings it back" (after 0.11.0: as unpin's, it names Undo)
        if (actions.notice)
            actions.notice(undoNotice::of("Cleared " + v.where().trimEnd() + (also.isNotEmpty() ? ": " + also : juce::String())));
        if (actions.changed)
            actions.changed();
    }

    bool Rack::clearCardInHand()
    {
        // WP39 (Q2 A): Delete or Backspace clears the card in hand (the card a click last took), as its x: one undo step,
        // the same notice and Undo. Only a filled slot's card of the layer in view; never Amp EG, EG or Voices
        if (! shownNow)
            return false;
        const auto inHand = interfaceModel.knobsCard();
        if (inHand.none() || inHand.amp || inHand.notes || inHand.voices || inHand.layer != layer())
            return false;
        for (const auto& row : rows)
            if (row != nullptr)
                for (const auto& card : row->cards)
                    if (const auto& v = card->view; ! v.empty && card->isVisible() && v.section == inHand.section && v.slot == inHand.slot)
                    {
                        clearSlot(v);
                        return true;
                    }
        return false;
    }

    int Rack::firstEmptySlot(int row, bool master) const
    {
        const int section = row == 0 ? 0 : row == 1 ? 1 : 3;
        const auto slots = interfaceModel.slotsOf(section, layer());
        for (std::size_t i = 0; i < slots.size(); ++i)
            if (slots[i].empty && (row < 2 || slots[i].code.startsWith("F") == master))
                return static_cast<int>(i);
        return -1;
    }

    juce::StringArray Rack::addChoices(int row, bool master) const
    {
        // the type list of the group's first empty slot, without "Off" (WP29 fork 2 A)
        const int slot = firstEmptySlot(row, master);
        if (slot < 0)
            return {};
        auto choices = typeChoices(viewOf(row, slot));
        choices.removeString("Off");
        return choices;
    }

    bool Rack::addType(int row, bool master, const juce::String& type, juce::String& said)
    {
        const int slot = firstEmptySlot(row, master);
        if (slot < 0)
        {
            said = "no empty slot left";
            return false;
        }
        if (type.equalsIgnoreCase("Off"))
        {
            said = "Off is not a type to add";
            return false;
        }
        const bool done = chooseType(viewOf(row, slot), type, said); // one undo step, as the card's type list
        if (done && row == 2)
            addedEffect(slot);
        return done;
    }

    void Rack::addedEffect(int slot)
    {
        // 0.31.0 (D641): a new effect in the row's halves opens where its section is full, the others there fold
        // 0.32.0 (D647): a new effect at four knobs, the card touched last; in a full row the others step down, touched
        // longest ago first (0.31.0's openAlone folded every other card of its half)
        const auto v = viewOf(2, slot);
        if (v.empty)
            return;
        viewState.touch(v.owner + "." + v.code);
        ownPress = true; // the player's own: laid out now
        fitEffects(true);
    }

    void Rack::showAddMenu(int row, bool master, juce::Component& near, const juce::String& mapName)
    {
        // WP29 fork 2 A: today's type menu at the "+", the list of the card's name and Change type ›, no "Off" in it; a
        // pick fills the group's first empty slot, one undo step
        const int slot = firstEmptySlot(row, master);
        if (slot < 0)
            return;
        const auto v = viewOf(row, slot);
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId));
        if (type == nullptr)
            return;
        const juce::String l = layer() == 1 ? "B" : "A";
        Menu::Spec spec;
        spec.head = row == 0 ? "Add a source to Layer " + l : row == 1 ? "Add a filter or shaper to Layer " + l
                  : master ? juce::String("Add a master effect") : "Add an effect to Layer " + l;
        spec.choice = true;
        spec.mapName = mapName;
        const auto itemOf = [&](int index)
        {
            Menu::Item item;
            item.text = coolsynth::ui::names::shownType(v.section, type->choices[index]); // "Saturator", "Distortion" (0.11.0, WP34 bundle 3)
            item.id = index + 1;
            return item;
        };
        if (row == 1)
        {
            // the drawing's two heads: the filters, then the shapers
            static const juce::StringArray shapers { "Crusher", "Folder", "Drive" };
            Menu::Column filters, shaping;
            filters.head = "Filters";
            shaping.head = "Shapers";
            for (int i = 1; i < type->choices.size(); ++i)
                (shapers.contains(type->choices[i]) ? shaping : filters).items.push_back(itemOf(i));
            spec.columns.push_back(std::move(filters));
            if (! shaping.items.empty())
                spec.columns.push_back(std::move(shaping));
        }
        else
        {
            // two columns past 8 rows (the drawing's); not the sources that left (D590)
            std::vector<int> offered;
            for (int i = 1; i < type->choices.size(); ++i)
                if (pv::offersType(*type, i))
                    offered.push_back(i);
            const int count = static_cast<int>(offered.size());
            const int perColumn = count > 8 ? (count + 1) / 2 : juce::jmax(1, count);
            for (int i = 0; i < count; i += perColumn)
            {
                Menu::Column column;
                for (int k = i; k < juce::jmin(count, i + perColumn); ++k)
                    column.items.push_back(itemOf(offered[static_cast<std::size_t>(k)]));
                spec.columns.push_back(std::move(column));
            }
        }
        Menu::showFor(near, std::move(spec), [this, v, row, slot, alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen <= 1)
                return;
            interfaceModel.setSlotType(v.layer, v.section, v.slot, chosen - 1); // one undo step
            if (row == 2)
                addedEffect(slot);
            sayTypeChange(v);
            if (actions.changed)
                actions.changed();
        });
    }

    // ---- A source dragged onto a knob (WP09: D389, D420, D425, D427, D429, D444) ------------------------------------

    namespace
    {
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));

        /** WP11's amount in a drag's words: signed, "+25 %" (the Matrix's own words have no plus). */
        juce::String signedPercent(float a) { return (a > 0.0f ? "+" : "") + percent(a); }

        /** The component's section: the board's child it lies in. */
        const juce::Component* sectionOf(const juce::Component* c, const juce::Component* board)
        {
            for (auto* at = c; at != nullptr; at = at->getParentComponent())
                if (at->getParentComponent() == board)
                    return at;
            return nullptr;
        }

        bool showsOn(const juce::Component& c, const juce::Component* board)
        {
            for (auto* at = &c; at != nullptr && at != board; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return true;
        }

        /** A knob's or a bar's setting, and its name as printed. */
        juce::RangedAudioParameter* settingOf(juce::Component* control, juce::String& name)
        {
            if (auto* k = dynamic_cast<Knob*>(control))
            {
                name = k->name;
                return k->parameter();
            }
            if (auto* b = dynamic_cast<RackBar*>(control))
            {
                name = b->place.setting.name;
                return b->parameterOf();
            }
            return nullptr;
        }
    }

    bool Rack::dragOn() const { return dragging != nullptr && dragging->on(); }

    std::optional<Place> Rack::placeOf(const juce::Component& c) const
    {
        if (auto* bar = dynamic_cast<const RackBar*>(&c))
            return bar->place;
        if (const auto found = knobPlaces.find(&c); found != knobPlaces.end())
            return found->second;
        return std::nullopt;
    }

    juce::Component* Rack::dropTargetAt(juce::Point<float> tip) const
    {
        auto* board = dragging->getParentComponent();
        if (board == nullptr || ! board->getLocalBounds().toFloat().contains(tip))
            return nullptr;
        auto* under = board->getComponentAt(tip.roundToInt());
        // 0.22.0 (D591): on the Matrix tab a tile lands only on the Pinned bar's knobs
        if (onlyModulation && (pinnedBar == nullptr || under == nullptr || ! pinnedBar->isParentOf(under)))
            return nullptr;
        for (auto* at = under; at != nullptr && at != board; at = at->getParentComponent())
        {
            if (dynamic_cast<Knob*>(at) != nullptr || dynamic_cast<RackBar*>(at) != nullptr)
                return at;
            // a knob's name, its count or a bar's name lie over it: the knob or bar under them
            if (auto* parent = at->getParentComponent(); parent != nullptr && parent != board)
                for (auto* sibling : parent->getChildren())
                    if (sibling != at && sibling->isVisible() && (dynamic_cast<Knob*>(sibling) != nullptr || dynamic_cast<RackBar*>(sibling) != nullptr))
                    {
                        const auto here = parent->getLocalPoint(board, tip);
                        const auto* knob = dynamic_cast<Knob*>(sibling);
                        const auto box = knob != nullptr ? knob->box() : sibling->getBounds();
                        if (box.toFloat().contains(here))
                            return sibling;
                    }
        }
        return nullptr;
    }

    juce::String Rack::dragWordsOver(int source, juce::Component* control)
    {
        // WP11's words for packages 9 and 10, "While dragging"
        const int l = layer();
        const auto from = modRoutings.sourceName(l, source);
        if (control == nullptr)
            return from + dot + "drop onto a highlighted knob: modulate";
        juce::String name;
        auto* p = settingOf(control, name);
        const auto id = p != nullptr ? p->getParameterID() : juce::String();
        const auto target = id.isNotEmpty() ? modRoutings.targetName(l, id) : juce::String();
        if (target.isEmpty()) // Always, Balance, Detune, Spread, the macros
            return from + " can't modulate " + name + ".";
        using Reach = coolsynth::ui::ModRoutings::Reach;
        switch (modRoutings.reach(l, source, id))
        {
            case Reach::yes:
                return from + arrow + target + dot + "drop: modulate";
            case Reach::already:
                for (const auto& row : modRoutings.rows())
                    if (row.source == source && row.targetId == id && (row.layer == l || id.startsWith("f")))
                        return from + arrow + target + ": " + signedPercent(row.amount) + dot + "drop: modulation";
                return from + arrow + target + dot + "drop: modulation";
            case Reach::full:
                return slotsFullWords(modRoutings, l, id);
            case Reach::cannot:
                break;
        }
        return from + " can't modulate " + target + ".";
    }

    juce::String Rack::slotsFullWords(coolsynth::ui::ModRoutings& routings, int l, const juce::String& id)
    {
        RoutingRow::Kind kind = RoutingRow::Kind::matrix;
        (void) routings.rowKindFor(l, id, kind);
        return "Layer " + juce::String(l == 1 ? "B" : "A") + ": all "
               + (kind == RoutingRow::Kind::effectRoute ? juce::String("effect mod slots") : juce::String("24 mod slots")) + " in use.";
    }

    std::vector<DragLayer::Lit> Rack::lightUp(const std::function<bool(juce::Component&)>& passes, juce::StringArray& found, bool anyOnCard,
                                              std::vector<Knob*>* knobsOut)
    {
        // WP36: with `knobsOut` a knob that passes is listed there (its own marks show it: its dashed track, its span),
        // never ringed; a very narrow card's small knobs each on their own one band
        if (onlyModulation)
            return {}; // 0.22.0 (D591): the Matrix tab's tiles land on the Pinned bar only, which never lights
        if (knobsOut != nullptr)
        {
            std::vector<DragLayer::Lit> parts;
            auto* board = dragging->getParentComponent();
            if (board == nullptr)
                return parts;
            const auto uncovered = [&](juce::Component& c, juce::Point<float> at)
            {
                return sectionOf(board->getComponentAt(at.roundToInt()), board) == sectionOf(&c, board);
            };
            std::function<void(juce::Component&)> visit = [&](juce::Component& c)
            {
                if (! c.isVisible())
                    return;
                if (auto* k = dynamic_cast<Knob*>(&c))
                {
                    if (passes(*k) && uncovered(*k, board->getLocalPoint(k, k->centre())))
                    {
                        knobsOut->push_back(k);
                        found.add(names.nameOf(*k));
                    }
                    return;
                }
                if (auto* b = dynamic_cast<RackBar*>(&c))
                {
                    const auto area = board->getLocalArea(b, b->getLocalBounds()).toFloat();
                    if (passes(*b) && uncovered(*b, area.getCentre()))
                    {
                        parts.push_back({ DragLayer::Lit::Kind::bar, area });
                        found.add(names.nameOf(*b));
                    }
                    return;
                }
                for (auto* child : c.getChildren())
                    visit(*child);
            };
            for (auto* section : sections())
                if (section != knobBox.get() && showsOn(*section, board))
                    visit(*section);
            return parts;
        }
        // a knob a full ring on its next track, a compact bar its edge, a very narrow card its outline when all its small
        // knobs pass (D444 view 2, way C: its small knobs unchanged), else each small knob that passes a ring of its own
        // (0.9.6, TODO 52); only what shows, and not what an unfolded card or the box lies over
        std::vector<DragLayer::Lit> parts;
        auto* board = dragging->getParentComponent();
        if (board == nullptr)
            return parts;
        struct Slim
        {
            int shown = 0;
            std::vector<Knob*> passing;
        };
        std::map<RackRow::Card*, Slim> slimCards; // its small knobs shown, and those that pass
        const auto uncovered = [&](juce::Component& c, juce::Point<float> at)
        {
            return sectionOf(board->getComponentAt(at.roundToInt()), board) == sectionOf(&c, board);
        };
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            if (auto* k = dynamic_cast<Knob*>(&c))
            {
                if (k->look().size < 30.0f) // a very narrow card's small knob
                {
                    if (auto* card = dynamic_cast<RackRow::Card*>(k->getParentComponent()))
                    {
                        auto& slim = slimCards[card];
                        ++slim.shown;
                        if (passes(*k))
                            slim.passing.push_back(k);
                    }
                    return;
                }
                const auto middle = board->getLocalPoint(k, k->centre());
                if (passes(*k) && uncovered(*k, middle))
                {
                    const float r = kit::knobGeometry(k->look()).outer + 2.0f; // WP36: round its one ring
                    parts.push_back({ DragLayer::Lit::Kind::ring, juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(middle) });
                    found.add(names.nameOf(*k));
                }
                return;
            }
            if (auto* b = dynamic_cast<RackBar*>(&c))
            {
                const auto area = board->getLocalArea(b, b->getLocalBounds()).toFloat();
                if (passes(*b) && uncovered(*b, area.getCentre()))
                {
                    parts.push_back({ DragLayer::Lit::Kind::bar, area });
                    found.add(names.nameOf(*b));
                }
                return;
            }
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* section : sections())
            if (section != knobBox.get() && showsOn(*section, board))
                visit(*section);
        for (const auto& [card, slim] : slimCards)
        {
            const int passed = static_cast<int>(slim.passing.size());
            if (passed == 0 || card->getParentComponent() == nullptr)
                continue;
            if (anyOnCard || passed == slim.shown)
            {
                const auto area = board->getLocalArea(card->getParentComponent(), card->area);
                if (uncovered(*card, area.getCentre()))
                {
                    parts.push_back({ DragLayer::Lit::Kind::card, area });
                    found.add(names.nameOf(*card));
                }
                continue;
            }
            // some of them: each that passes a ring on the track past its own (a small knob's ring 10.5, Knob.cpp)
            for (auto* k : slim.passing)
            {
                const auto middle = board->getLocalPoint(k, k->centre());
                if (uncovered(*k, middle))
                {
                    constexpr float r = 10.5f + 3.0f;
                    parts.push_back({ DragLayer::Lit::Kind::ring, juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(middle) });
                    found.add(names.nameOf(*k));
                }
            }
        }
        return parts;
    }

    void Rack::startDrag(int source, const juce::Component& from)
    {
        auto* board = dragging->getParentComponent();
        if (board == nullptr)
            return;
        knobBox->close();
        dragCard = nullptr;
        pinKnob = 0;
        dragSource = source;
        dragLayerIndex = layer();
        lit.clear();
        outlineSource(0); // the drag lights its own (WP15 E14)
        // what can take the source (D420, D427, questions-6.html?q=2 way A): WP36, a knob's empty track dashed, a compact
        // bar lit by its edge
        using Reach = coolsynth::ui::ModRoutings::Reach;
        std::vector<Knob*> taking;
        auto parts = lightUp([&](juce::Component& c)
        {
            juce::String name;
            auto* p = settingOf(&c, name);
            return p != nullptr && modRoutings.reach(dragLayerIndex, source, p->getParameterID()) == Reach::yes;
        }, lit, false, &taking);
        dashKnobs(Knob::dashDrag, taking);
        const auto chip = board->getLocalArea(&from, from.getLocalBounds()).toFloat();
        dragging->start(modRoutings.sourceName(dragLayerIndex, source), sourceColour(source), { chip.getCentreX(), chip.getY() }, std::move(parts));
        dragWords = dragWordsOver(source, nullptr);
    }

    std::vector<DragLayer::Lit> Rack::lightFor(int source, juce::StringArray& found, std::vector<Knob*>* knobs)
    {
        found.clear();
        using Reach = coolsynth::ui::ModRoutings::Reach;
        const int l = layer();
        return lightUp([&](juce::Component& c)
        {
            juce::String name;
            auto* p = settingOf(&c, name);
            return p != nullptr && modRoutings.reach(l, source, p->getParameterID()) == Reach::yes;
        }, found, false, knobs);
    }

    void Rack::dashKnobs(Knob::Dash why, const std::vector<Knob*>& now)
    {
        auto& held = dashedKnobs[static_cast<int>(why)];
        for (auto& k : held)
            if (k != nullptr && std::find(now.begin(), now.end(), k.getComponent()) == now.end())
                k->setDashed(why, false);
        held.clear();
        for (auto* k : now)
        {
            k->setDashed(why, true);
            held.emplace_back(k);
        }
    }

    juce::String Rack::knobMarksSays()
    {
        juce::StringArray spans, dashed;
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            if (auto* k = dynamic_cast<Knob*>(&c))
            {
                const auto name = names.nameOf(*k);
                if (name.isEmpty())
                    return;
                if (! k->spansShown().empty())
                    spans.add(name + " (" + (k->sourceShown() > 0 ? modRoutings.sourceName(layer(), k->sourceShown()) : juce::String("its reach")) + ")");
                if (const auto why = k->dashedWords(); why.isNotEmpty())
                    dashed.add(name + " (" + why + ")");
                return;
            }
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* section : sections())
            visit(*section);
        if (spans.isEmpty() && dashed.isEmpty())
            return {};
        return "spans: " + (spans.isEmpty() ? juce::String("none") : spans.joinIntoString(", ")) + "; dashed: "
               + (dashed.isEmpty() ? juce::String("none") : dashed.joinIntoString(", "));
    }

    void Rack::armSpans(int source)
    {
        armedSpanSource = source;
        showSpans();
    }

    std::vector<Knob*> Rack::knobsShowingSpanOf(int source) const
    {
        std::vector<Knob*> out;
        for (const auto& k : spanKnobs)
            if (k != nullptr && source > 0 && k->sourceShown() == source && ! k->spansShown().empty())
                out.push_back(k.getComponent());
        return out;
    }

    void Rack::showSpans()
    {
        // WP36 (D535): a selected, hovered or armed source's span on every knob it moves now in the layer in view; the
        // armed one first. Draggable: a drag on it sets its amount.
        const int l = layer();
        const auto moves = [&](Knob& k, int source)
        {
            if (source <= 0 || k.parameter() == nullptr)
                return false;
            const auto id = k.parameter()->getParameterID();
            for (const auto& row : modRoutings.movers(id))
                if (row.source == source && ! row.stale && ! row.bypassed && std::abs(row.amount) > 1.0e-6f && (row.layer == l || id.startsWith("f")))
                    return true;
            return false;
        };
        std::vector<Knob*> now;
        if (armedSpanSource > 0 || outlineFrom > 0)
        {
            juce::StringArray ignored;
            (void) lightUp([&](juce::Component& c)
            {
                auto* k = dynamic_cast<Knob*>(&c);
                return k != nullptr && (moves(*k, armedSpanSource) || moves(*k, outlineFrom));
            }, ignored, false, &now);
        }
        for (auto& k : spanKnobs)
            if (k != nullptr && std::find(now.begin(), now.end(), k.getComponent()) == now.end())
                k->showSource(0, false);
        spanKnobs.clear();
        for (auto* k : now)
        {
            k->showSource(moves(*k, armedSpanSource) ? armedSpanSource : outlineFrom, true);
            spanKnobs.emplace_back(k);
        }
    }

    void Rack::moveDrag(juce::Point<float> tip)
    {
        if (! dragOn())
            return;
        dragging->moveTo(tip);
        if (dragCard != nullptr)
        {
            // a card by its head (0.35.0): the lifted card follows the pointer; the insertion line marks the gap
            const auto gap = insertionAt(tip);
            dragging->setInsertion(gap.has_value() ? std::optional<juce::Rectangle<float>>(gap->line) : std::nullopt);
            dragWords = cardDragWords(gap);
            return;
        }
        if (pinKnob > 0)
        {
            // a free place (WP34 q1 C): only the pinnable setting under the pointer lit, the 2.6 ring as a drag's
            juce::RangedAudioParameter* setting = nullptr;
            juce::String name;
            auto* control = pinTargetAt(tip, setting, name);
            std::vector<DragLayer::Lit> parts;
            std::vector<Knob*> under;
            lit.clear();
            if (auto* board = dragging->getParentComponent(); control != nullptr && board != nullptr)
            {
                // WP36: a knob's empty track dashed, any other control lit by its edge
                auto* k = dynamic_cast<Knob*>(control);
                if (k != nullptr && ! k->fader)
                    under.push_back(k);
                else
                    parts.push_back({ DragLayer::Lit::Kind::bar, board->getLocalArea(control, control->getLocalBounds()).toFloat() });
                lit.add(names.nameOf(*control));
            }
            dashKnobs(Knob::dashDrag, under);
            dragging->setLit(std::move(parts));
            const auto knob = "Knob " + juce::String(pinKnob);
            dragWords = control != nullptr ? knob + dot + "drop: pin " + name : knob + dot + "drop onto a setting: pin it";
            return;
        }
        dragWords = dragWordsOver(dragSource, dropTargetAt(tip));
    }

    juce::RangedAudioParameter* Rack::settingOfPart(const juce::Component& c, juce::String& name) const
    {
        auto* part = const_cast<juce::Component*>(&c);
        if (auto* p = settingOf(part, name))
            return p;
        // the combine block's mode word (WP34): Combine
        if (auto* block = dynamic_cast<RackRow::Combine*>(c.getParentComponent()))
            if (auto* p = block->modeSetting(&c))
            {
                name = "Combine";
                return p;
            }
        // any other setting control whose knob menu offers Pin to knob (0.11.0 repair): the tab row's read-outs, Balance
        // to Bend; pick mode rings it in a rounded box and a click pins it, as the menu does
        if (auto* control = dynamic_cast<const coolsynth::controls::SettingControl*>(&c))
            if (auto* p = control->parameter())
            {
                name = control->settingName();
                return p;
            }
        return nullptr;
    }

    juce::Component* Rack::pinTargetAt(juce::Point<float> tip, juce::RangedAudioParameter*& setting, juce::String& name) const
    {
        setting = nullptr;
        auto* control = dropTargetAt(tip);
        if (control == nullptr)
            return nullptr;
        // the eight strip knobs beside the place (its parent's) are what is pinned to, never a setting to pin
        if (pinPlate != nullptr && control->getParentComponent() == pinPlate.getComponent())
            return nullptr;
        auto* p = settingOfPart(*control, name);
        if (p == nullptr || ! synth.canPin(p->getParameterID()))
            return nullptr;
        setting = p;
        return control;
    }

    void Rack::startPinDrag(int knob, const juce::Component& from)
    {
        auto* board = dragging->getParentComponent();
        if (board == nullptr || knob < 1 || knob > 8)
            return;
        knobBox->close();
        dragCard = nullptr;
        dragSource = 0;
        pinKnob = knob;
        pinPlate = from.getParentComponent();
        dragLayerIndex = layer();
        lit.clear();
        outlineSource(0);
        // the macro's ghost (22 high, at least 74 wide) reading "Knob 3" in the ink, the line from the place's "+"
        const auto place = board->getLocalArea(&from, from.getLocalBounds()).toFloat();
        dragging->start("Knob " + juce::String(knob), skin().colours.ink, place.getCentre(), {});
        dragWords = "Knob " + juce::String(knob) + dot + "drop onto a setting: pin it";
    }

    void Rack::moveDrag(const juce::MouseEvent& e) { moveDrag(e.getEventRelativeTo(dragging.get()).position); }

    juce::String Rack::dropDrag(const juce::MouseEvent& e) { return dropDrag(e.getEventRelativeTo(dragging.get()).position); }

    juce::String Rack::dropDrag(juce::Point<float> tip)
    {
        if (! dragOn())
            return {};
        dragging->moveTo(tip);
        if (dragCard != nullptr)
        {
            // a card let go in a gap of its lane (0.35.0): moved there with clip::move, the cards between one place
            // along, one undo step; the host's parameters stay with the places
            const auto gap = insertionAt(tip);
            auto* held = std::exchange(dragCard, nullptr);
            dragging->stop();
            dashKnobs(Knob::dashDrag, {}); // WP36: the dashed tracks go with it
            lit.clear();
            dragWords.clear();
            const auto notice = [this](const juce::String& text)
            {
                if (actions.notice)
                    actions.notice(text);
                return text;
            };
            if (! gap.has_value())
                return notice("Nothing moved.");
            const auto a = coolsynth::ui::clip::Spot::ofCard(held->view.code, held->view.layer);
            if (! a.has_value())
                return notice("Nothing moved.");
            const auto from = held->view;
            juce::String said;
            if (! coolsynth::ui::clip::move(synth, *a, gap->toIndex, said))
                return notice(said.isNotEmpty() ? said : juce::String("Nothing moved."));
            if (actions.changed)
                actions.changed();
            return notice("Dragged " + (from.label.isNotEmpty() ? from.label : from.typeName) + " " + gap->between + ": " + said);
        }
        if (pinKnob > 0)
        {
            // a free place let go (WP34 q1 C): on a pinnable setting it is pinned there, one undo step; elsewhere nothing
            juce::RangedAudioParameter* setting = nullptr;
            juce::String name;
            auto* control = pinTargetAt(tip, setting, name);
            const int knob = std::exchange(pinKnob, 0);
            dragging->stop();
            dashKnobs(Knob::dashDrag, {}); // WP36: the dashed tracks go with it
            lit.clear();
            dragWords.clear();
            if (control == nullptr || setting == nullptr)
                return "Nothing pinned.";
            synth.pinToKnob(setting->getParameterID(), knob - 1);
            if (actions.changed)
                actions.changed();
            const auto words = name + " pinned to knob " + juce::String(knob);
            if (actions.notice)
                actions.notice(words);
            return words;
        }
        auto* control = dropTargetAt(tip);
        const int source = dragSource, l = dragLayerIndex;
        dragging->stop();
        dashKnobs(Knob::dashDrag, {}); // WP36: the dashed tracks go with it
        lit.clear();
        dragWords.clear();
        return modulateWith(control, l, source);
    }

    juce::String Rack::modulateWith(juce::Component* control, int l, int source)
    {
        const auto notice = [this](const juce::String& text)
        {
            if (actions.notice)
                actions.notice(text);
            return text;
        };
        const auto from = modRoutings.sourceName(l, source);
        if (control == nullptr)
            return notice("No modulation added.");
        juce::String name;
        auto* p = settingOf(control, name);
        const auto id = p != nullptr ? p->getParameterID() : juce::String();
        const auto target = id.isNotEmpty() ? modRoutings.targetName(l, id) : juce::String();
        const auto place = placeOf(*control);
        using Reach = coolsynth::ui::ModRoutings::Reach;
        const auto reach = target.isNotEmpty() ? modRoutings.reach(l, source, id) : Reach::cannot;
        if (reach == Reach::cannot || ! place.has_value())
            return notice(from + " can't modulate " + (target.isNotEmpty() ? target : name) + ".");
        if (reach == Reach::full)
            return notice(dragWordsOver(source, control));
        // +25 %, or -25 % where the room above the value is short (WP15's polish), one undo step
        const float amount = dropAmount(p->getValue(), source);
        if (reach == Reach::yes && modRoutings.add(l, source, id, amount) < 0)
            return notice(from + " can't modulate " + target + ".");
        // the box beside the knob, its top on the card's (D420); a knob's .kb is 48 wide, a bar its own
        auto* board = dragging->getParentComponent();
        if (board == nullptr)
            return notice("No modulation added.");
        auto own = control->getBounds().toFloat();
        if (auto* k = dynamic_cast<Knob*>(control))
            own = k->box().toFloat();
        auto anchor = board->getLocalArea(control->getParentComponent(), own);
        if (auto* k = dynamic_cast<Knob*>(control); k != nullptr && k->look().size >= 30.0f)
            anchor = anchor.withSizeKeepingCentre(knobColumn, anchor.getHeight());
        // its top 30 over the knob's middle (D489, WP29's knobBox()); a bar's middle for a bar
        float middle = anchor.getCentreY();
        if (auto* k = dynamic_cast<Knob*>(control); k != nullptr && k->getParentComponent() != nullptr)
            middle = board->getLocalPoint(k, k->centre()).y;
        if (actions.changed)
            actions.changed();
        knobBox->openBeside(*place, anchor, middle);
        knobBox->setOpener(control);
        if (reach == Reach::already)
            return "The box of " + target + " opened: " + from + " modulates it already.";
        return notice("Modulation added: " + from + arrow + target + ": " + signedPercent(amount));
    }

    void Rack::cancelDrag()
    {
        dragCard = nullptr;
        pinKnob = 0;
        if (! dragOn())
            return;
        dragging->stop();
        dashKnobs(Knob::dashDrag, {}); // WP36: the dashed tracks go with it
        lit.clear();
        dragWords.clear();
    }

    void Rack::outlineSource(int source)
    {
        // what a chip, the modulator row or a macro's name moves in the layer in view (WP15 E14), as a drag lights what
        // could take it, in the source's colour; only on a layer's tab, and never while a drag is on
        if (source <= 0 || ! shownNow || dragOn())
            source = 0;
        if (source == 0 && outlineFrom == 0)
            return;
        juce::StringArray found;
        std::vector<DragLayer::Lit> parts;
        std::vector<Knob*> knobsMoved;
        if (source > 0)
        {
            const int l = layer();
            parts = lightUp([&](juce::Component& c)
            {
                juce::String name;
                auto* p = settingOf(&c, name);
                if (p == nullptr)
                    return false;
                const auto id = p->getParameterID();
                // a routing that moves it now: its source, an amount, not bypassed; a master effect's from either layer
                for (const auto& row : modRoutings.movers(id))
                    if (row.source == source && ! row.stale && ! row.bypassed && std::abs(row.amount) > 1.0e-6f && (row.layer == l || id.startsWith("f")))
                        return true;
                return false;
            }, found, true, &knobsMoved);
        }
        outlineFrom = source;
        outlinedParts = found;
        // WP36: the knobs show the source's span on their ring; a compact bar keeps its outline
        dragging->outline(source > 0 ? sourceColour(source) : juce::Colour(), std::move(parts));
        showSpans();
    }

    std::vector<DragLayer::Lit> Rack::partsShowing(const juce::String& parameterId, juce::StringArray& found, std::vector<Knob*>* knobs)
    {
        // WP33's hover ring: the drag's shapes on what shows the setting (a very narrow card's outline for its small knob);
        // WP36: with `knobs`, the knobs listed there and not ringed
        if (parameterId.isEmpty() || ! shownNow || dragOn())
            return {};
        return lightUp([&](juce::Component& c)
        {
            juce::String name;
            auto* p = settingOf(&c, name);
            return p != nullptr && p->getParameterID() == parameterId;
        }, found, true, knobs);
    }

    juce::Component* Rack::combineShowing(const juce::String& parameterId) const
    {
        if (parameterId.isEmpty() || ! shownNow)
            return nullptr;
        for (const auto& row : rows)
            if (row != nullptr && row->isVisible())
                for (const auto& b : row->combines)
                    if (b != nullptr && b->isVisible() && b->holds(parameterId))
                        return b.get();
        return nullptr;
    }

    juce::String Rack::dimmedArrow(const juce::Component* spot) const
    {
        if (spot == nullptr)
            return {};
        if (floating != nullptr && floating->source() != nullptr && floating->isParentOf(spot))
            return floating->dimmedWhy(spot);
        for (const auto& row : rows)
            if (row != nullptr)
                for (const auto& card : row->cards)
                    if (card->isParentOf(spot))
                        return card->dimmedWhy(spot);
        return {};
    }

    juce::Component* Rack::hiddenOn(const juce::String& parameterId) const
    {
        if (parameterId.isEmpty() || ! shownNow)
            return nullptr;
        for (const auto& row : rows)
            if (row != nullptr && row->isVisible())
                for (const auto& card : row->cards)
                    if (auto* part = card->hiding(parameterId))
                        return part;
        return nullptr;
    }

    juce::String Rack::outlineSays() const
    {
        if (outlineFrom == 0)
            return {};
        return modRoutings.sourceName(layer(), outlineFrom) + " moves "
               + (outlinedParts.isEmpty() ? juce::String("nothing in view") : outlinedParts.joinIntoString(", ")) + ", its span shown in its colour";
    }

    float Rack::dropAmount(float value, int source)
    {
        // Vital starts a drop from the room left to the top, at least 25 % (modulation_manager.cpp,
        // kDefaultModulationRatio), which still runs past the top near it; here the swing is kept whole by going down
        // where the room above is short. A source that runs both ways swings round the value either way: the sign
        // changes nothing, it stays +25 %.
        constexpr float amount = 0.25f;
        bool bothWays = false;
        for (const auto& s : sources::all())
            if (s.id == source)
                bothWays = s.bothWays;
        return ! bothWays && 1.0f - value < amount - 1.0e-4f && value >= amount ? -amount : amount;
    }

    juce::String Rack::amountWords(float amount) { return signedPercent(amount); }

    juce::String Rack::removeModulations(const std::vector<RoutingRow>& asked)
    {
        const auto words = removeModulationsFrom(modRoutings, asked);
        if (words.isEmpty())
            return {};
        if (actions.notice)
            actions.notice(words);
        if (actions.changed)
            actions.changed();
        return words;
    }

    juce::String Rack::removeModulationsFrom(coolsynth::ui::ModRoutings& routings, const std::vector<RoutingRow>& asked)
    {
        std::vector<RoutingRow> gone;
        for (const auto& r : asked)
            if (r.kind != RoutingRow::Kind::builtIn)
                gone.push_back(r);
        if (gone.empty())
            return {};
        // the step and the notice named by what goes (WP15 E9's grammar: the step carries its layer and slot)
        const auto& first = gone.front();
        const auto target = first.targetName;
        const auto from = routings.sourceName(first.layer, first.source);
        const bool one = gone.size() == 1;
        routings.remove(gone, one ? "Remove " + from + dot + target : "Remove all modulation" + dot + target);
        return undoNotice::of(one ? "Modulation removed: " + from + arrow + target
                                  : juce::String(static_cast<int>(gone.size())) + " modulations removed from " + target);
    }

    bool Rack::startCardDrag(const juce::Component& part)
    {
        // a card held by its head (WP29): the card, from its head or any of its parts
        RackRow::Card* card = nullptr;
        for (auto* at = &part; at != nullptr && card == nullptr; at = at->getParentComponent())
            card = dynamic_cast<RackRow::Card*>(const_cast<juce::Component*>(at));
        auto* board = dragging->getParentComponent();
        if (card == nullptr || board == nullptr || card->view.empty || card->view.section < 0 || card->getParentComponent() == nullptr)
            return false;
        knobBox->close();
        fold();
        outlineSource(0);
        dragCard = card;
        pinKnob = 0;
        dragSource = 0;
        dragLayerIndex = layer();
        lit.clear();
        const auto& p = skin().colours;
        const auto held = board->getLocalArea(card->getParentComponent(), card->area);
        const auto ground = card->view.kind == mainKnobs::Kind::source ? p.laneSources : card->view.kind == mainKnobs::Kind::filter ? p.laneFilters : p.laneEffects;
        const auto name = card->view.label.isNotEmpty() ? card->view.label : card->view.typeName;
        // 0.35.0: the card itself lifts, its picture as the board shows it (the board paints the rows' kept images), at
        // the board's scale
        juce::Image picture;
        if (! held.isEmpty())
            picture = board->createComponentSnapshot(held.getSmallestIntegerContainer(), true,
                                                     juce::jmax(1.0f, juce::Component::getApproximateScaleFactorForComponent(board)));
        dragging->startCard(name, p.labelTabs ? p.ink : sectionColour(card->view.kind), { held.getX() + 22.0f, held.getY() + 13.0f }, held, ground,
                            picture, sectionColour(card->view.kind));
        dragWords = cardDragWords(std::nullopt);
        return true;
    }

    std::vector<RackRow::Card*> Rack::laneOfHeld() const
    {
        // the filled cards of the held one's lane and group (the layer's or the master's), not the Amp or Notes card
        std::vector<RackRow::Card*> lane;
        if (dragCard == nullptr || dragCard->getParentComponent() == nullptr)
            return lane;
        for (auto* c : dragCard->getParentComponent()->getChildren())
            if (auto* card = dynamic_cast<RackRow::Card*>(c); card != nullptr && card->isVisible() && ! card->view.empty && card->view.section >= 0
                && card->view.section == dragCard->view.section && card->view.owner == dragCard->view.owner
                && coolsynth::ui::clip::Spot::ofCard(card->view.code, card->view.layer).has_value())
                lane.push_back(card);
        std::sort(lane.begin(), lane.end(), [](const RackRow::Card* a, const RackRow::Card* b) { return a->area.getX() < b->area.getX(); });
        return lane;
    }

    std::optional<Rack::Insertion> Rack::insertionAt(juce::Point<float> tip) const
    {
        // 0.35.0 (the drawing loose-ends-2026-12-23, part 1): the gap of the held card's lane nearest the tip, by the
        // cards' middles; none off the lane's height or at the card's own place
        auto* board = dragging->getParentComponent();
        const auto lane = laneOfHeld();
        if (board == nullptr || lane.empty())
            return std::nullopt;
        auto* row = dragCard->getParentComponent();
        std::vector<juce::Rectangle<float>> areas;
        for (auto* card : lane)
            areas.push_back(board->getLocalArea(row, card->area));
        float top = areas.front().getY(), foot = areas.front().getBottom();
        for (const auto& a : areas)
        {
            top = juce::jmin(top, a.getY());
            foot = juce::jmax(foot, a.getBottom());
        }
        if (tip.y < top - 12.0f || tip.y > foot + 12.0f || tip.x < areas.front().getX() - 60.0f || tip.x > areas.back().getRight() + 60.0f)
            return std::nullopt;
        const int count = static_cast<int>(lane.size());
        const int held = static_cast<int>(std::find(lane.begin(), lane.end(), dragCard) - lane.begin());
        // the gap by the cards' middles; a tip on a card's very middle takes that card's place
        int gap = 0;
        while (gap < count
               && (gap > held ? areas[static_cast<std::size_t>(gap)].getCentreX() <= tip.x : areas[static_cast<std::size_t>(gap)].getCentreX() < tip.x))
            ++gap;
        if (held >= count || gap == held || gap == held + 1)
            return std::nullopt;
        const auto indexOf = [](const RackRow::Card* c) { return coolsynth::ui::clip::Spot::ofCard(c->view.code, c->view.layer)->index; };
        const auto nameOf = [](const RackRow::Card* c) { return c->view.label.isNotEmpty() ? c->view.label : c->view.typeName; };
        Insertion out;
        out.toIndex = gap > held ? indexOf(lane[static_cast<std::size_t>(gap - 1)]) : indexOf(lane[static_cast<std::size_t>(gap)]);
        float x = 0.0f;
        if (gap == 0)
        {
            x = areas.front().getX() - 3.0f;
            out.between = "before " + nameOf(lane.front());
        }
        else if (gap == count)
        {
            x = areas.back().getRight() + 3.0f;
            out.between = "after " + nameOf(lane.back());
        }
        else
        {
            x = (areas[static_cast<std::size_t>(gap - 1)].getRight() + areas[static_cast<std::size_t>(gap)].getX()) * 0.5f;
            out.between = "between " + nameOf(lane[static_cast<std::size_t>(gap - 1)]) + " and " + nameOf(lane[static_cast<std::size_t>(gap)]);
        }
        out.line = { x - 1.5f, top - 3.0f, 3.0f, foot - top + 6.0f };
        return out;
    }

    std::optional<juce::Point<float>> Rack::gapTip(const juce::Component& c, bool after) const
    {
        auto* board = dragging->getParentComponent();
        const auto lane = laneOfHeld();
        const auto* card = dynamic_cast<const RackRow::Card*>(&c);
        if (board == nullptr || card == nullptr || std::find(lane.begin(), lane.end(), card) == lane.end())
            return std::nullopt;
        // a quarter in from the side: the gap on that side by the cards' middles
        const auto a = board->getLocalArea(card->getParentComponent(), card->area);
        return juce::Point<float>(after ? a.getRight() - a.getWidth() * 0.25f : a.getX() + a.getWidth() * 0.25f, a.getCentreY());
    }

    juce::String Rack::cardDragWords(const std::optional<Insertion>& gap) const
    {
        if (dragCard == nullptr)
            return {};
        const auto nameOf = [](const CardView& v) { return v.label.isNotEmpty() ? v.label : v.typeName; };
        const juce::String stays = "the DAW's lanes and learned controls stay with the place";
        if (gap.has_value())
            return "Drop to move " + nameOf(dragCard->view) + " " + gap->between + dot + "Escape: put it back" + dot + stays;
        return nameOf(dragCard->view) + dot + "drag along its lane: the line marks where it goes" + dot + "Escape: put it back";
    }

    juce::String Rack::dragSays() const
    {
        if (! dragOn())
            return "no drag on";
        if (dragCard != nullptr)
        {
            const auto gap = insertionAt(dragging->tip());
            return "dragging the card " + names.nameOf(*dragCard) + " by its head, lifted, its place an empty slot; "
                   + (gap.has_value() ? "the insertion line " + gap->between + " (a drop moves it to place " + juce::String(gap->toIndex) + ")"
                                      : juce::String("no insertion line (a drop here moves nothing)"));
        }
        if (pinKnob > 0)
        {
            juce::RangedAudioParameter* setting = nullptr;
            juce::String name;
            auto* target = pinTargetAt(dragging->tip(), setting, name);
            return "dragging knob " + juce::String(pinKnob) + "'s free place, over "
                   + (target != nullptr ? names.nameOf(*target) + " (" + name + ", a drop pins it)" : juce::String("nothing to pin")) + "; lit: "
                   + (lit.isEmpty() ? juce::String("nothing") : lit.joinIntoString(", "));
        }
        auto* control = dropTargetAt(dragging->tip());
        return "dragging " + modRoutings.sourceName(dragLayerIndex, dragSource) + ", over "
               + (control != nullptr ? names.nameOf(*control) : juce::String("nothing")) + "; lit: "
               + (lit.isEmpty() ? juce::String("nothing") : lit.joinIntoString(", "));
    }
}
