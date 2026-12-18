#include "plugin/panel/PlayStrip.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>

#include "interface/CombineModes.h"
#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Trace.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/Part.h"
#include "synth/v3/SoundUnit.h"
#include "presets/FactoryPresets.h"

/*
    Layout, in design pixels, read off docs/design/mockups/coolsynth-redesign-r1.html (WP29, 0.10.0): the top bar from
    0 to 47 as coolsynth-etched-window.html had it (D406), the strip's two plates from 52 to 164 (its M.strip and
    topStrip()), the lid's row and the Macros strip under it (its tabRow() and macroStrip()). Everything is where the
    drawing has it; the departures are named where they are made.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String editedWords(" (edited)"); // after an edited sound's name (D421)

        // The top bar (0.15.0, WP40, the designer's board): y 0 to 48, its rule at 47; its caps and wells 28 high at 10,
        // 10 apart, every text's capitals on their middle, 24. Each cap as wide as its words in Inter 600 11 and 24 more
        // (TODO 66: sized from the lettering drawn, no longer the old lettering's measure); the title 16 to 177.
        constexpr float barTop = 10.0f, barHeight = 28.0f, barMiddle = barTop + barHeight * 0.5f, inBar = barMiddle - barTop;
        constexpr float titleX = 16.0f, titleRoom = 161.0f;
        const juce::Rectangle<float> previousArea { 201.0f, barTop, 28.0f, barHeight };
        const juce::Rectangle<float> nameArea { 239.0f, barTop, 210.0f, barHeight };
        const juce::Rectangle<float> nextArea { 459.0f, barTop, 28.0f, barHeight };
        constexpr float nameRoom = 180.0f; // the name's room in its well: 11 in, its arrow after it
        // Save (0.9.5, K12): the bar's cap 10 after "›", always shown; Revert and the room line after it (roomX)
        float saveRight();
        float roomStart();
        constexpr float tempoWidth = 85.0f, barGap = 10.0f;
        float capWidth(const juce::String& words, bool lens = false) { return std::ceil(widthOf(type::cap(), words) + 24.0f + (lens ? 14.0f : 0.0f)); }
        // the Arp cap, its lens in it (WP10 chunk 7): it switches the arp the Arp and Chord box edits
        float arpWidth()
        {
            static const float w = capWidth("Arp", true);
            return w;
        }
        juce::Rectangle<float> prefsArea()
        {
            static const float w = capWidth("Prefs");
            return { 1264.0f - w, barTop, w, barHeight };
        }

        // Panic (D404): the kit's cap as Prefs is, the bar's gap before Prefs. As the drawing's flex row would place it,
        // the parts before it (the load, the tempo, the Arp cap) move left, and the room line has as
        // much less room. The load's room is as wide as "CPU 100%", its widest, and its reading stands at the room's
        // right, so the gap before Panic stays 10 at every reading (D406). Measured at first use, when the fonts are there.
        float panicWidth()
        {
            static const float w = capWidth("Panic");
            return w;
        }
        juce::Rectangle<float> panicArea() { return { prefsArea().getX() - barGap - panicWidth(), barTop, panicWidth(), barHeight }; }
        // Undo and Redo (WP15, TODO 53): square caps as "‹" and "›", 28 wide, the bar's gap between them and before Panic;
        // the parts before them move left by their room, as for Panic (D406)
        juce::Rectangle<float> redoArea() { return { panicArea().getX() - barGap - previousArea.getWidth(), barTop, previousArea.getWidth(), barHeight }; }
        juce::Rectangle<float> undoArea() { return redoArea().translated(-(previousArea.getWidth() + barGap), 0.0f); }
        juce::Rectangle<float> loadArea()
        {
            static const float w = std::ceil(widthOf(type::silk(), "CPU 100%")); // its lettering, Inter 500 10
            return { undoArea().getX() - barGap - w, barTop, w, barHeight };
        }
        // the voices sounding of the most allowed (D404, D406): its room as wide as "88/88 voices"; it stands 10 before
        // the CPU reading, the room it does not need between it and the tempo
        float voicesWidth()
        {
            static const float w = std::ceil(widthOf(type::silk(), "88/88 voices"));
            return w;
        }
        // 0.16.1: the dot between the voices and the CPU reading, a space each side, in their lettering
        float voicesDotRoom()
        {
            static const float w = std::ceil(widthOf(type::silk(), juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "))));
            return w;
        }
        juce::Rectangle<float> tempoArea() { return { loadArea().getX() - barGap - voicesWidth() - barGap - tempoWidth, barTop, tempoWidth, barHeight }; }
        // TAP (0.9.5, D474 A, WP19 Part 2): its cap the bar's gap before the tempo, in the app only; the Arp cap and the
        // room line then stand its room and gap further left
        float tapWidth()
        {
            static const float w = capWidth("TAP");
            return w;
        }
        juce::Rectangle<float> tapArea() { return { tempoArea().getX() - barGap - tapWidth(), barTop, tapWidth(), barHeight }; }
        float beforeArp(bool tap) { return (tap ? tapArea() : tempoArea()).getX(); }
        juce::Rectangle<float> roomArea(bool tap) { return { roomStart(), barTop, beforeArp(tap) - barGap - arpWidth() - barGap - roomStart(), barHeight }; }
        juce::Rectangle<float> arpArea(bool tap) { return { beforeArp(tap) - barGap - arpWidth(), barTop, arpWidth(), barHeight }; }
        // Revert (WP10 chunk 6, D430): the bar's cap 10 after Save; the room line after it then, the bar's gap on
        // Save (K12, 0.9.5) 10 after "›" and always there, so it does not move when Revert comes
        juce::Rectangle<float> saveArea()
        {
            static const float w = capWidth("Save");
            return { nextArea.getRight() + barGap, barTop, w, barHeight };
        }
        float saveRight() { return saveArea().getRight(); }
        float roomStart() { return saveRight() + barGap; }
        juce::Rectangle<float> revertArea()
        {
            static const float w = capWidth("Revert");
            return { saveRight() + barGap, barTop, w, barHeight };
        }
        // The strip (0.15.0, WP40, the designer's board): its two plates from 58 to 184 (126 high, one short of his 127: PlayStrip::height), 10 round, 10 apart, the second
        // 440 wide as his; the chain on the first, layer A's and B's rows of 42 at 75 and 127 and the master's between
        // them at 101, the layer letters' middle at 32; the scope at the first plate's right, 12 in, its head at 66 and its
        // box from 84
        constexpr float stripY = 58.0f, stripH = 126.0f, plate1X = 16.0f, plate1W = 798.0f, plate2X = 824.0f, plate2W = 440.0f;
        constexpr float scopeX = plate1X + plate1W - 12.0f - 200.0f, scopeW = 200.0f, scopeHeadY = 66.0f, scopeBoxY = 84.0f, scopeBoxH = 80.0f;
        constexpr float chainX = 44.0f, chainW = scopeX - 12.0f - chainX, rowA = 75.0f, rowB = 127.0f, rowH = 42.0f, masterY = 101.0f;
        constexpr float letterX = 26.0f, letterW = 12.0f;
        constexpr float joinW = 20.0f, crowdJoinW = 10.0f, crowdH = 28.0f, emptyBoxW = 300.0f;
        constexpr std::array<float, 3> crowdYs { 70.0f, 106.0f, 142.0f };
        const juce::Rectangle<float> scopeBox { scopeX, scopeBoxY, scopeW, scopeBoxH };
        // WP32's scope (coolsynth-redesign-r3.html, scope()): the head 14 high, the stage in 128 and who at the right in 72;
        // the line under the box, 11 high, the note in 104 from 2 in and the sync in 96 at the right; the trace 1.3 wide,
        // swinging 34 either side of the box's middle; "Play a note" in 80 by 12 from (60, middle - 16). 200 wide, not the
        // designer's 180: the engine's 192 columns, one pixel each
        constexpr float scopeHeadW = 128.0f, scopeWhoW = 72.0f, scopeLineY = scopeBoxY + scopeBoxH + 1.0f, scopeLineH = 11.0f;
        constexpr float scopeNoteW = 104.0f, scopeSyncW = 96.0f, scopeTraceWidth = 1.3f;
        const juce::Rectangle<float> scopeLine { scopeX, scopeLineY, scopeW, scopeLineH };
        // Always (the second plate, the designer's sizes): its upright label the plate's left 22, joined; the knobs 52 by 76
        // at ax + 31 + 55.3 i, their dials 41 across from 84 (middle 104.5), the names from 126 and the values from 142; a
        // hairline at ax + 203; the faders 52 wide, their tracks' middles at ax + 238.7 + 55.4 i (the middles of his
        // names, his meter columns 10.5 right of them), from 68, 76 high, the names from 147 and the values from 162
        constexpr float alwaysX = plate2X, alwaysKnobSize = 44.0f, alwaysDial = 41.0f, alwaysKnobY = 104.5f, alwaysLabelW = 22.0f;
        float alwaysCentreX(int i) { return std::round(alwaysX + 57.0f + 55.3f * static_cast<float>(i)); } // on whole pixels
        constexpr float hairX = alwaysX + 203.0f;
        float faderX(int i) { return std::round(alwaysX + 238.7f + 55.4f * static_cast<float>(i)); } // on whole pixels
        // 0.16.1 (the owner's finding: the handle's top cut off at the top of its travel): the box from 60, so the handle,
        // 15 across round the travel's ends, lies whole inside it (60.5 at the top, 151.5 at the foot); the track and the
        // words stay where they were
        constexpr float faderTop = 68.0f, faderTravel = 76.0f, faderBoxTop = 60.0f, faderBoxW = 52.0f, faderBoxH = 116.0f;
        // The Macros strip (WP29's macroStrip), in its own section: the plate 8 under the section's top, 64 high, from 16
        // to 1264, 8 round; its upright label at 20; eight places of 152 from 44
        constexpr float macroPlateTop = 8.0f, macroPlateH = 64.0f, macroX0 = 44.0f, macroPlace = 152.0f, macroKnobSize = 44.0f;
        float macroPlaceX(int i) { return macroX0 + macroPlace * static_cast<float>(i); }
        // A place's measures in its section, per face. The lid closed (WP29, WP31): the places 64 high 8 down, 152 apart
        // from 44, the knob's middle 24 in, its words from 52: the name at 10, the value at 25, the tag at 40. The lid
        // open (WP40, D566, the designer's Pinned bar): the bar 88 high 10 down, its box from 44 to 1258, 16 to 92; the
        // places 145 by 64 at 22, 151 apart from 50, each its own plate; the knob's middle 36 in, its dial 54.55; the
        // words from 69: the tag at 10 (14 high; his 9.5 on whole pixels), the name at 27 (14), the value at 39 (12); a
        // free place's dotted ring 48 round the knob's middle with its number. His x on a pinned place since 0.16.1 (the
        // knob's menu unpins, as before).
        struct PinPlaces
        {
            float top, height, x0, pitch, width, centreX, dial, textX, nameTop, nameHeight, valueTop, valueHeight, tagTop, tagHeight, handleTop, pickSize;
            [[nodiscard]] float x(int i) const { return x0 + pitch * static_cast<float>(i); }
            [[nodiscard]] float text(int i) const { return x(i) + textX; }
            [[nodiscard]] float room() const { return width - textX - 4.0f; } // a name's or a tag's most width
        };
        constexpr PinPlaces closedPlaces { macroPlateTop, macroPlateH, macroX0, macroPlace, macroPlace - 2.0f, 24.0f, 48.0f, 52.0f, 10.0f, 14.0f, 25.0f, 13.0f, 40.0f, 15.0f, 9.0f, 32.0f };
        constexpr PinPlaces openPlaces { 22.0f, 64.0f, 50.0f, 151.0f, 145.0f, 36.0f, 54.55f, 69.0f, 27.0f, 14.0f, 39.0f, 12.0f, 10.0f, 14.0f, 27.0f, 48.0f };
        constexpr float pinnedBarTop = 10.0f, barPlateHeight = 88.0f, pinnedBoxX = 44.0f, pinnedBoxRight = 1258.0f;
        const PinPlaces& placesOf(bool open) { return open ? openPlaces : closedPlaces; }

        /** A Pinned knob in its place for the face: its box the place, its dial, its name and value lines. */
        void placePinKnob(coolsynth::controls::Knob& knob, int i, bool open)
        {
            const auto& P = placesOf(open);
            knob.dial = P.dial;
            knob.setBounds(juce::Rectangle<float> { P.x(i), 0.0f, P.width, P.top + P.height }.getSmallestIntegerContainer());
            coolsynth::controls::Knob::Placement at;
            at.centre = { P.centreX, P.top + P.height * 0.5f };
            at.name = { P.textX + (open ? 0.0f : 8.0f), P.top + P.nameTop, P.width - P.textX - (open ? 4.0f : 8.0f), P.nameHeight };
            at.number = { P.textX, P.top + P.valueTop, 60.0f + (open ? 10.0f : 0.0f), P.valueHeight };
            at.numberJustification = juce::Justification::centredLeft;
            at.hit = open ? juce::Rectangle<float> { 0.0f, P.top, P.width, P.height } // the whole place
                          : juce::Rectangle<float> { 0.0f, P.top + 4.0f, 112.0f, P.height - 4.0f }; // the dial, the value and the tag
            knob.placement = at;
        }
        constexpr int chainChips = 2 * coolsynth::synth::v3::liveLayerTraces + 6; // 13 a layer, 6 master effects

        // The strip's lettering (WP29's F): a chip's name F.chip, its second line F.chipD, the small words F.small, the
        // upright labels F.lab, a macro's name F.name, a tag F.tag, a macro's number F.badge; the joins and the letters
        /** A source's combine mode as the engine plays it (WP34): the mode's word while it acts on the source before it,
            empty where the engine does nothing with it. The rule is combine::idleWhy (CombineModes.h), the one the
            combine block and the idle rules read. `typeId` is the source's, "pA.g2.type". */
        juce::String combineActing(SynthAudioProcessor& synth, const juce::String& typeId)
        {
            const auto prefix = typeId.upToFirstOccurrenceOf(".", true, false);                        // "pA."
            const int g = typeId.fromFirstOccurrenceOf(".g", false, false).getIntValue();              // 2
            const auto link = coolsynth::ui::combine::linkOf(synth.getValueTreeState(), synth.getModRoutings(), prefix, g);
            return link.mode != "Off" && coolsynth::ui::combine::acts(link) ? link.mode : juce::String();
        }

        juce::Font chipFont() { return type::cap(); }
        juce::Font chipRoom() { return type::cap(); } // 0.15.0 (TODO 66): the chips sized from the lettering drawn in them
        juce::Font chipLineFont() { return kit::cssFont(kit::Face::mono, 10.0f); }
        juce::Font labelFont() { return kit::cssFont(kit::Face::labelBold, 10.0f); }
        juce::Font macroNameFont() { return type::capBig(); }
        juce::Font macroTagFont() { return kit::cssFont(kit::Face::labelBold, 9.0f); }
        juce::Font macroNumberFont() { return kit::cssFont(kit::Face::mono, 9.0f); }
        juce::Font joinFont() { return kit::cssFont(kit::Face::label, 12.0f); }
        juce::Font rowLetterFont() { return kit::cssFont(kit::Face::labelBold, 12.0f); }
        const juce::String missingWords(juce::CharPointer_UTF8("! Missing"));


        /** A chip's second line (WP29): the SVF's and the Ladder's Mode (D442 view 2), a VA's shape, the list setting
            found in the slot's descriptor by its id; null for every other type. `prefix` is the slot's, "pA.p1". */
        juce::RangedAudioParameter* modeSettingOf(juce::AudioProcessorValueTreeState& state, const juce::String& prefix, const juce::String& type)
        {
            const char* id = type == "SVF" || type == "Ladder" ? "mode" : type == "VA" ? "shape" : nullptr;
            if (id == nullptr)
                return nullptr;
            for (int n = 1; n <= pv::genericParameterCount; ++n)
                if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(prefix + ".p" + juce::String(n))))
                {
                    const auto& d = p->currentDescriptor();
                    const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                    if (n <= d.usedParams && one.options != nullptr && std::strcmp(one.id, id) == 0)
                        return p;
                }
            return nullptr;
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** A stage's section colour (WP29's hueOnWell: the sources', the filters', the effects', the Amp's). */
        juce::Colour hueOf(const kit::Palette& p, int family)
        {
            return family == 0 ? p.source : family == 1 ? p.filter : family == 2 ? p.effect : p.amp;
        }

        /** An arrow drawn (the kit's faces lack U+2192): `length` long from `x`, its head 2.5 each way, on `y`. */
        void arrowAt(juce::Graphics& g, juce::Colour colour, float x, float y, float length, float thickness = 1.2f)
        {
            constexpr float head = 2.5f;
            juce::Path arrow;
            arrow.startNewSubPath(x, y);
            arrow.lineTo(x + length, y);
            arrow.startNewSubPath(x + length - head, y - head);
            arrow.lineTo(x + length, y);
            arrow.lineTo(x + length - head, y + head);
            g.setColour(colour);
            g.strokePath(arrow, juce::PathStrokeType(thickness, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            kit::noteDrawn("mark", arrow.getBounds().expanded(thickness * 0.5f), "arrow");
        }
        constexpr float arrowLength = 8.0f;

        /** The title (0.13.0, D560), as the designer's look draws it in place of his TT Racing word mark: COOLSYNTH in
            Archivo ExtraBold, white, 0.04 em apart, narrowed to 0.89 and slanted 12 degrees, cut by three speed lines
            (the look's titleFill: clear at 61 to 63, 72 to 75 and 83 to 88 % of its line), a pink fringe 0.6 to its
            left and a cyan one 0.6 to its right (its two drop shadows). From `x` (0.15.0: the designer's board), its
            capitals' middle on `middle`, at most titleRoom wide (16 to 177); its size the largest to that
            width, at most the look's 25. */
        void paintTitle(juce::Graphics& g, const kit::Palette& p, float x, float middle)
        {
            const float room = titleRoom;
            constexpr float squeeze = 0.89f, slant = 0.21256f; // tan 12 degrees
            const auto at = [](float px) { return kit::cssFont(kit::Face::title, px, 0.04f); };
            const juce::String word("COOLSYNTH");
            float size = 25.0f;
            // the slant adds the capitals' height times tan 12 at the right (Archivo's capitals 0.687 em)
            if (const float wide = (widthOf(at(size), word) - 0.04f * size) * squeeze + 0.687f * size * slant; wide > room)
                size *= room / wide;
            const auto font = at(size);
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(font, word, 0.0f, 0.0f);
            juce::Path ink;
            glyphs.createPath(ink);
            // the em box as CSS lays a line of 1: its top half the leading above the ascent
            const float em = size, top = -(font.getAscent() - (font.getHeight() - em) * 0.5f);
            const float cap = capHeightOf(font);
            const float baseline = middle + cap * 0.5f;
            // narrowed and slanted about the capitals' middle, its left edge at x
            ink.applyTransform(juce::AffineTransform::scale(squeeze, 1.0f).followedBy(juce::AffineTransform::shear(-slant, 0.0f)));
            const auto bounds = ink.getBounds();
            ink.applyTransform(juce::AffineTransform::translation(x - bounds.getX(), baseline));
            // the speed lines: the line's box cut where the fill is clear
            juce::Path kept;
            float from = 0.0f;
            for (const auto& [a, b] : { std::pair { 0.61f, 0.63f }, std::pair { 0.72f, 0.75f }, std::pair { 0.83f, 0.88f } })
            {
                kept.addRectangle(x - 10.0f, baseline + top + em * from, room + 40.0f, em * (a - from));
                from = b;
            }
            kept.addRectangle(x - 10.0f, baseline + top + em * from, room + 40.0f, em * (1.2f - from));
            kit::noteDrawn("text", ink.getBounds(), "COOLSYNTH");
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(kept);
            g.setColour(juce::Colour(255, 61, 122).withAlpha(0.85f));
            g.fillPath(ink, juce::AffineTransform::translation(-0.6f, 0.0f));
            g.setColour(juce::Colour(126, 203, 242).withAlpha(0.85f));
            g.fillPath(ink, juce::AffineTransform::translation(0.6f, 0.0f));
            g.setColour(p.logoSecond);
            g.fillPath(ink);
        }

        /** Words upright, read from the bottom (the drawing's writing-mode vertical-rl turned 180 degrees), centred in
            `area`. */
        void letterUpright(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, juce::Rectangle<float> area)
        {
            juce::Graphics::ScopedSaveState s(g);
            const auto c = area.getCentre();
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, c.x, c.y));
            const auto box = juce::Rectangle<float>(area.getHeight(), area.getWidth()).withCentre(c);
            letterCaps(g, font, colour, text, box.getX(), c.y, box.getWidth(), juce::Justification::centred);
        }

        // Volume's turn (D406): the master volume's travel, then the boost's above it, as InterfaceModel's fader 4
        constexpr float boostShare = coolsynth::ui::InterfaceModel::masterBoostTravel, volumeTurn = 1.0f + boostShare, maxBoost = 12.0f;
        // The four faders' meters (WP32, coolsynth-redesign-r3.html's fader() and M.meter), from the fader's centre cx and
        // its track's top ty: two columns 3 wide at cx + 7 and cx + 11, from ty + 6 to ty + 64 (-60 to 0 dB over 58, one
        // pixel about one dB); the top cell 7 by 4 at ty; the -6 dB mark 3 by 1 at cx + 15 in the ink; the peak tick 3 by
        // 1.5. They rise at once and fall 20 dB in 1.7 s (the IEC 60268-10 Type I return, LevelBar's), the tick held 1 s.
        constexpr float meterDx = 7.0f, meterColumnW = 3.0f, meterColumnStep = 4.0f, meterCellW = 7.0f, meterCellH = 4.0f;
        constexpr float meterColumnTop = 6.0f, meterColumnH = 70.0f, meterMarkDx = 15.0f, meterMarkW = 3.0f, meterTickH = 1.5f;
        /** A level's height up a meter, in the meter's own rows (0 its top cell's top): whole pixels. */
        int meterRowOf(float db) { return juce::roundToInt(meterColumnTop + meterColumnH * (1.0f - levels::meterFraction(db))); }

        // WP32's chip with its bar (coolsynth-redesign-r3.html's M.chip and M.short): 0.15.0: 42 high, all 1 lower than in 40: the name at 6, 14 high; the second
        // line at 20, 12 high; the bar at 34, 4 high, 6 in from each side, round 1; the notch 2 by 8 from 32; the -6 dB
        // mark 1 by 6 from 33; the tick 2 wide. The crowded chain's short chip (28 high): the name at 4, 14 high; the bar
        // at 20, 3 high, 4 in; the notch 2 by 6 from 19; no mark. Each lettering's box centred on its middle (letter()).
        constexpr float chipNameMiddle = 6.0f + 7.0f, chipLineMiddle = 20.0f + 6.0f, shortNameMiddle = 4.0f + 7.0f;
        constexpr float chipBarInset = 6.0f, chipBarTop = 34.0f, chipBarHeight = 4.0f, notchTop = 32.0f, notchHeight = 8.0f, markTop = 33.0f, markHeight = 6.0f;
        constexpr float shortBarInset = 4.0f, shortBarTop = 19.0f, shortBarHeight = 3.0f, shortNotchTop = 18.0f, shortNotchHeight = 6.0f;
        constexpr float notchWidth = 2.0f, tickWidth = 2.0f;
        constexpr float barTintShare = 0.22f; // the track from -6 dB on: 22 % amber over the well
        const juce::String silentWord("Silent");

        /** A level as the hint line says it, in whole dB: "-9 dB", "+2 dB", "-inf dB" for nothing. */
        juce::String wholeDb(float db)
        {
            if (db <= levels::floorDb + 0.05f)
                return "-inf dB";
            const int n = juce::roundToInt(db);
            return (n > 0 ? "+" : "") + juce::String(n) + " dB";
        }
        /** A level as read_screen says it, to a tenth: "-9.0 dB", "-inf dB". */
        juce::String tenthDb(float db)
        {
            return db <= levels::floorDb + 0.05f ? juce::String("-inf dB") : juce::String(db, 1) + " dB";
        }
    }

    /** A fader's meter (0.10.2, WP32; Volume's the "Out" meter of 0.10.0): two columns 3 wide, 7 and 11 right of the
        track, from 6 under its top to its foot, -60 to 0 dB straight; the fill in mFill to -6 dB, mAmber above; the
        peak tick held a second. Its top cell, 7 by 4 at the track's top: on Volume a rectangle, red while a clip of the
        output's soft clip is held (1.5 s), when Volume's value line says "Clip"; on Layer A, Layer B and Effects a
        triangle, filled amber while a level over 0 dBFS is held (1.5 s), hollow otherwise; never red there (nothing
        clips there). The columns' tracks and the -6 dB mark are in the strip's kept image; this paints the fills, the
        ticks and the cell, and only when one of them moved a pixel or the cell changed (WP32 "What redraws each frame").
        It leaves its fader's thumb alone: the thumb lies over the meter, as the drawing has it. */
    class PlayStrip::Meter final : public juce::Component
    {
    public:
        Meter(PlayStrip& s, int which) : fader(which), strip(s)
        {
            // the mouse finds it, for its line on the hint line (WP11), which follows the meter (D429)
            setMouseClickGrabsKeyboardFocus(false);
            showHint();
        }

        const int fader;            // 0 Layer A, 1 Layer B, 2 Effects, 3 Volume
        std::array<LevelBar, 2> columns; // left, right: each its level and its held peak, in dBFS
        bool lampLit = false;       // Volume: the clip's cell red; the others: the triangle filled
        double lampUntil = -1.0e9;

        [[nodiscard]] bool volume() const noexcept { return fader == 3; }

        /** The meter as drawn now, in its own rows: each column's fill top and amber's start (-1: none), its tick's top
            (-1: none), and the lamp. */
        struct Drawn
        {
            std::array<int, 2> fillTop { -1, -1 }, tickTop { -1, -1 };
            bool lamp = false;
            bool operator==(const Drawn&) const = default;
        };
        [[nodiscard]] Drawn drawnNow() const
        {
            Drawn d;
            for (std::size_t c = 0; c < 2; ++c)
            {
                if (const int row = meterRowOf(columns[c].levelDb()); columns[c].levelDb() > levels::meterLowDb && row < juce::roundToInt(meterColumnTop + meterColumnH))
                    d.fillTop[c] = row;
                if (columns[c].peakDb() > levels::meterLowDb)
                    d.tickTop[c] = meterRowOf(std::min(columns[c].peakDb(), levels::meterHighDb)) - 1;
            }
            d.lamp = lampLit;
            return d;
        }

        /** One record's peaks (linear, 1.0 is 0 dBFS, the largest since the last read) and, on Volume, whether the
            output passed the soft clip's knee; at `now` in seconds. */
        void show(float left, float right, bool clipped, double now)
        {
            columns[0].show(left, levels::busFullScale, false, now);
            columns[1].show(right, levels::busFullScale, false, now);
            const bool lampNow = volume() ? clipped : std::max(std::abs(left), std::abs(right)) > levels::busFullScale;
            if (lampNow)
                lampUntil = now + levels::lampHoldSeconds;
            const bool lit = now < lampUntil;
            if (volume() && lit != lampLit && strip.faders[3] != nullptr)
                strip.faders[3]->setAlarmWords(lit ? juce::String("Clip") : juce::String()); // Volume's value line
            lampLit = lit;
            showHint();
            if (const auto now_ = drawnNow(); ! (now_ == drawnAs))
            {
                drawnAs = now_;
                strip.repaints().ask(*this);
            }
        }

        /** The thumb's half of the first column stays the fader's: only from the second column on is the meter's. */
        bool hitTest(int x, int) override { return x >= 4; }

        /** A press, drag, wheel or double-click on the meter is its fader's, as if made on the fader (0.10.4, WP33); the
            meter keeps its hover words. */
        void mouseDown(const juce::MouseEvent& e) override { if (auto* k = knob()) k->mouseDown(e.getEventRelativeTo(k)); }
        void mouseDrag(const juce::MouseEvent& e) override { if (auto* k = knob()) k->mouseDrag(e.getEventRelativeTo(k)); }
        void mouseUp(const juce::MouseEvent& e) override { if (auto* k = knob()) k->mouseUp(e.getEventRelativeTo(k)); }
        void mouseDoubleClick(const juce::MouseEvent& e) override { if (auto* k = knob()) k->mouseDoubleClick(e.getEventRelativeTo(k)); }
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            if (auto* k = knob())
                k->mouseWheelMove(e.getEventRelativeTo(k), wheel);
        }

        void paint(juce::Graphics& g) override
        {
            const auto& p = strip.skin().colours;
            // the fader's thumb lies over the meter (the drawing draws it after): not painted over. 0.13.0 (D560): the
            // designer's round thumb, so only its circle is left out and the meter beside it stays whole
            if (const auto* k = strip.faders[static_cast<std::size_t>(fader)].get(); k != nullptr && k->placement.has_value())
            {
                const auto thumb = kit::faderThumb(k->placement->track + k->getPosition().toFloat(), k->value()) - getPosition().toFloat();
                juce::Path kept;
                kept.addRectangle(getLocalBounds().toFloat().expanded(2.0f));
                kept.addEllipse(thumb);
                kept.setUsingNonZeroWinding(false);
                g.reduceClipRegion(kept);
            }
            const int foot = juce::roundToInt(meterColumnTop + meterColumnH);
            const int amberFrom = meterRowOf(levels::hardDb);
            for (std::size_t c = 0; c < 2; ++c)
            {
                const float x = meterColumnStep * static_cast<float>(c);
                if (const int top = drawnAs.fillTop[c]; top >= 0)
                {
                    const int fillFrom = std::max(top, amberFrom);
                    g.setColour(p.meterFill);
                    g.fillRect(x, static_cast<float>(fillFrom), meterColumnW, static_cast<float>(foot - fillFrom));
                    if (top < amberFrom)
                    {
                        g.setColour(p.meterAmber);
                        g.fillRect(x, static_cast<float>(top), meterColumnW, static_cast<float>(amberFrom - top));
                    }
                    kit::noteDrawn("meter", { x, static_cast<float>(top), meterColumnW, static_cast<float>(foot - top) }, top < amberFrom ? "amber" : "fill");
                }
                if (const int tick = drawnAs.tickTop[c]; tick >= 0)
                {
                    g.setColour(p.meterTick);
                    g.fillRect(x, static_cast<float>(tick), meterColumnW, meterTickH);
                    kit::noteDrawn("mark", { x, static_cast<float>(tick), meterColumnW, meterTickH }, "peak tick");
                }
            }
            if (volume())
            {
                g.setColour(lampLit ? p.red : p.hair);
                g.fillRect(0.0f, 0.0f, meterCellW, meterCellH);
                kit::noteDrawn("clip", { 0.0f, 0.0f, meterCellW, meterCellH }, lampLit ? "lit" : "dark");
            }
            else
            {
                juce::Path triangle;
                if (lampLit)
                {
                    triangle.addTriangle(0.0f, meterCellH, meterCellW * 0.5f, 0.0f, meterCellW, meterCellH);
                    g.setColour(p.meterOver);
                    g.fillPath(triangle);
                }
                else
                {
                    // hollow: its 1 px edge inside the cell
                    triangle.addTriangle(0.5f, meterCellH - 0.5f, meterCellW * 0.5f, 0.5f, meterCellW - 0.5f, meterCellH - 0.5f);
                    g.setColour(p.hair);
                    g.strokePath(triangle, juce::PathStrokeType(1.0f));
                }
                kit::noteDrawn("mark", { 0.0f, 0.0f, meterCellW, meterCellH }, lampLit ? "over, filled" : "over, hollow");
            }
        }

        /** To a screen reader (WP12): a progress bar named "Out" (Volume's) or "Layer A meter", its words read when
            asked, raising nothing. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            struct Level final : juce::AccessibilityTextValueInterface
            {
                explicit Level(Meter& m) : meter(m) {}
                bool isReadOnly() const override { return true; }
                juce::String getCurrentValueAsString() const override
                {
                    return meter.peakWords() + (meter.lampLit ? (meter.volume() ? ", clipped" : ", over 0 dB") : "");
                }
                void setValueAsString(const juce::String&) override {}
                Meter& meter;
            };
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::progressBar, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<Level>(*this) });
        }

        /** The louder side as the meter shows it, "-6.0 dB peak"; silence at the meter's floor "-inf dB", the DAW term
            (0.9.6, WP21). */
        [[nodiscard]] juce::String peakWords() const
        {
            const float db = std::max(columns[0].levelDb(), columns[1].levelDb());
            return db <= levels::floorDb + 0.05f ? juce::String("-inf dB") : juce::String(db, 1) + " dB peak";
        }

        /** Its name on the hint line and to a screen reader: "Out" (Volume's, as since 0.10.0), "Layer A meter". */
        [[nodiscard]] juce::String nameWords() const
        {
            static const char* const names[] { "Layer A meter", "Layer B meter", "Effects meter", "Out" };
            return names[fader];
        }

    private:
        /** WP11's words: "Out: -6.0 dB peak", "Out: -inf dB" in silence; "Layer A meter: +1.0 dB peak, over 0 dB"; then
            where a drag goes (WP33): " · drag: Layer A fader". */
        void showHint()
        {
            static const char* const faderNames[] { "Layer A", "Layer B", "FX send", "Volume" }; // WP37: the third a send
            const auto words = nameWords() + ": " + peakWords() + (lampLit && ! volume() ? juce::String(", over 0 dB") : juce::String())
                               + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 drag: ")) + faderNames[fader] + " fader";
            if (words != getHelpText())
                setHelpText(words);
        }

        [[nodiscard]] coolsynth::controls::Knob* knob() const { return strip.faders[static_cast<std::size_t>(fader)].get(); }

        PlayStrip& strip;
        Drawn drawnAs;
    };

    /** A chip of the chain (0.10.0, WP29): its click, its hint and its name in the map. The chip is in the strip's kept
        image (its well, its words, its bar's track); this paints only what moves on the bar (0.10.2, WP32): the fill,
        amber past -6 dB, the notch and the peak tick. A click shows its stage on the scope and makes its card the card in
        hand. */
    class PlayStrip::ChipView final : public juce::Component, public Clickable
    {
    public:
        explicit ChipView(PlayStrip& s) : strip(s)
        {
            setWantsKeyboardFocus(true); // WP12: Return and Space choose it
            setMouseClickGrabsKeyboardFocus(false); // the board gives the keys to the editor (Board::mouseDown)
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

        Chip chip;
        LevelBar bar;
        bool voice = false;       // a voice stage, G1 to P3: "a voice"; else the bus
        juce::String restWords;   // its hint with nothing playing: "A · P1 Ladder · click: scope and edit"

        void place(const Chip& c)
        {
            if (c.card != chip.card)
            {
                bar.reset(); // another stage in this place: its bar starts at rest
                drawnAs = {};
                wordsFor = {};
            }
            chip = c;
            voice = c.row < 2 && c.block.wave >= 0 && c.block.wave < coolsynth::synth::v3::liveTraceAmp;
            setBounds(whole(c.area));
        }

        /** The bar as it would be drawn now, in design pixels: its state, the fill's end and the tick's place. */
        struct Drawn
        {
            int state = 0, fillEnd = -1, tick = -1;
            bool operator==(const Drawn&) const = default;
        };
        [[nodiscard]] Drawn drawnNow(bool crowded) const
        {
            Drawn d;
            d.state = static_cast<int>(bar.state());
            if (bar.drawn())
            {
                const float w = barTrackArea(chip.area, crowded).getWidth();
                d.fillEnd = juce::roundToInt(levels::barFraction(bar.levelDb()) * w);
                d.tick = bar.peakDb() > levels::barLowDb ? juce::roundToInt(levels::barFraction(bar.peakDb()) * w) : -1;
            }
            return d;
        }

        /** After the bar took a record: its rows repainted when a pixel or its state moved (WP32 "What redraws each
            frame"); its hint's words when their numbers moved. */
        void follow(bool crowded)
        {
            const auto now = drawnNow(crowded);
            if (! (now == drawnAs))
            {
                drawnAs = now;
                strip.repaints().askArea(*this, barStripOf(chip.area, crowded) + (chip.area.getPosition() - getPosition().toFloat()).roundToInt());
            }
            const std::array<int, 3> words { static_cast<int>(bar.state()), juce::roundToInt(bar.levelDb()), juce::roundToInt(bar.peakDb()) };
            if (words != wordsFor)
            {
                wordsFor = words;
                const auto line = hintWords();
                if (line != getHelpText())
                    setHelpText(line);
            }
        }

        /** The hint line pointing at it (WP32): its level, its peak, what follows it and whether that bends; with nothing
            playing, its click's words. */
        [[nodiscard]] juce::String hintWords() const
        {
            const auto stage = chip.block.code.isEmpty() ? juce::String("Amp") : chip.block.word.isNotEmpty() ? chip.block.word : chip.block.name;
            const auto unit = voice ? juce::String(" a voice") : juce::String();
            switch (bar.state())
            {
                case LevelBar::State::rest:
                    return restWords;
                case LevelBar::State::silent:
                    return stage + ": silent, under " + wholeDb(levels::silentDb) + unit + " while notes play.";
                case LevelBar::State::lit:
                case LevelBar::State::hard:
                    break;
            }
            const bool hot = bar.state() == LevelBar::State::hard;
            return stage + ": " + wholeDb(bar.levelDb()) + unit + ", peak " + wholeDb(bar.peakDb()) + (hot ? ": hot. " : ". ")
                   + strip.followsWords(chip.card, hot) + ".";
        }

        void paint(juce::Graphics& g) override
        {
            if (! bar.drawn())
                return;
            const auto& p = strip.skin().colours;
            const bool crowded = strip.laid.crowded;
            const auto offset = chip.area.getPosition() - getPosition().toFloat();
            const auto track = barTrackArea(chip.area, crowded).translated(-chip.area.getX(), -chip.area.getY()) + offset;
            const float w = track.getWidth(), h = track.getHeight();
            const float x6 = std::round(levels::barFraction(levels::hardDb) * w);
            const float end = levels::barFraction(bar.levelDb()) * w;
            // a muted layer's row lies under the plate's colour at 60 % in the kept image (U6): its bar's parts the same
            const bool muted = chip.row == strip.picture.muted;
            const auto ink = [&](juce::Colour c) { return muted ? c.interpolatedWith(p.strip, 0.6f) : c; };
            // the fill up to -6 dB (0.13.0, D560: the designer's grey levelFill), amber beyond it, and the notch standing
            // out at its end
            if (end > 0.0f)
            {
                g.setColour(ink(p.levelFill));
                g.fillRoundedRectangle(track.getX(), track.getY(), std::min(end, x6), h, 1.0f);
            }
            if (bar.state() == LevelBar::State::hard)
            {
                g.setColour(ink(p.barAmber));
                if (end > x6)
                    g.fillRect(track.getX() + x6, track.getY(), end - x6, h);
                const float top = (crowded ? shortNotchTop : notchTop) + offset.y;
                const juce::Rectangle<float> notch { track.getX() + end - notchWidth * 0.5f - 0.5f, top, notchWidth, crowded ? shortNotchHeight : notchHeight };
                g.fillRoundedRectangle(notch, 1.0f);
                kit::noteDrawn("mark", notch, "notch");
            }
            // the peak held, in the well's ink
            if (bar.peakDb() > levels::barLowDb)
            {
                const float at = levels::barFraction(bar.peakDb()) * w;
                g.setColour(ink(p.barTick));
                g.fillRect(track.getX() + at - tickWidth * 0.5f, track.getY(), tickWidth, h);
            }
        }

        void click() override { strip.chooseChip(chip); }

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

        /** For its name's value in read_screen: "chip, A · P1 Ladder, LP24 under it, chosen: the scope shows it". */
        [[nodiscard]] juce::String says() const
        {
            const auto& b = chip.block;
            const juce::String owner = chip.row == 0 ? "A" : chip.row == 1 ? "B" : "Master";
            auto words = "chip, " + (b.code.isEmpty() ? owner + dot + "Amp" : b.place.isNotEmpty() ? b.place : owner + dot + b.code + " " + b.name); // names (0.11.0, WP34 bundle 3)
            if (strip.laid.crowded)
                words << ", its short name " << chip.shown << " shown (the chain crowded)";
            if (chip.detail.isNotEmpty() && b.missing.isEmpty())
                words << ", " << chip.detail << " under it";
            if (b.missing.isNotEmpty()) // K15: "! Missing" in the red under its name
                words << ", " << missingWords << " shown in the red, " << b.missing << " (file missing)";
            if (chip.row == strip.picture.muted)
                words << ", muted (layer " << (chip.row == 0 ? "B" : "A") << " solo)";
            if (strip.chosen == chip.card)
                words << ", chosen: the scope shows it";
            // its bar (WP32): the state, then the level and the held peak on its scale
            words << ", bar " << LevelBar::nameOf(bar.state());
            if (bar.state() == LevelBar::State::silent)
                words << " (under " << tenthDb(levels::silentDb) << (voice ? " a voice" : "") << " while notes play, the bar empty)";
            else if (bar.state() != LevelBar::State::rest)
                words << ": level " << tenthDb(bar.levelDb()) << (voice ? " a voice" : "") << ", peak " << tenthDb(bar.peakDb());
            else
                words << " (nothing playing, its track only)";
            return words + " (a click shows it on the scope and opens the lid on its card)";
        }

    private:
        PlayStrip& strip;
        Drawn drawnAs;
        std::array<int, 3> wordsFor {};
    };

    /** The scope (0.10.2, WP32): the stage the strip asked the engine for, from the record's scope, over its box in the
        strip's kept image (its well and dotted middle line, the head above it). The 192 columns a pixel each from the
        box's left + 4, each from its smallest to its largest sample joined to the next, 1.3 wide, in the stage's colour,
        swinging 28 either side of the middle at the window's peak; under the box the note and its frequency, and synced or
        free-running. Nothing playing: a flat line, "Play a note" in the box, "No note" under it. It repaints the box only
        when a column moved half a pixel, the line under it only when its words changed. It takes no click. */
    class PlayStrip::Scope final : public juce::Component
    {
    public:
        explicit Scope(PlayStrip& s) : strip(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
        }

        static constexpr int columns = coolsynth::synth::v3::liveScopeColumns;
        int stage = -1, who = 0, note = -1;
        float hz = 0.0f, peak = 0.0f;
        bool resting = true;
        juce::String noteWords { "No note" }, syncWords;
        std::array<float, columns> low {}, high {}; // -1 to 1 of the swing, as drawn

        /** The record's scope; `heard` false (its layer at the bottom of its Level, 0.9.7 WP23): drawn flat, as silence.
            Asks its own repaints. */
        void show(const coolsynth::synth::v3::LiveScope& s, bool heard)
        {
            stage = s.stage;
            who = s.who;
            note = s.note;
            hz = s.hz;
            peak = s.peak;
            bool any = false;
            for (const auto v : s.minMax)
                any = any || v != 0;
            const bool rest = s.who == 0 || (s.note < 0 && ! any);
            std::array<float, columns> lo {}, hi {};
            if (! rest && heard)
                for (std::size_t c = 0; c < lo.size(); ++c)
                {
                    lo[c] = static_cast<float>(s.minMax[2 * c]) / 127.0f;
                    hi[c] = static_cast<float>(s.minMax[2 * c + 1]) / 127.0f;
                }
            // the words under the box: "E4 · 329.6 Hz", "on E4 · 329.6 Hz" for all voices, "E4 · no pitch"; "No note"
            juce::String words { "No note" }, sync;
            if (! rest)
            {
                if (s.note >= 0)
                    words = (s.who == 2 ? juce::String("on ") : juce::String()) + juce::MidiMessage::getMidiNoteName(s.note, true, true, 4) + dot
                            + (s.hz > 0.0f ? hzWords(s.hz) : juce::String("no pitch"));
                sync = s.hz > 0.0f ? juce::String("synced to its pitch") : juce::String("free-running");
            }
            showDrawn(rest, lo, hi, words, sync);
        }

        /** Nothing to show: at rest. */
        void showRest() { showDrawn(true, {}, {}, "No note", {}); stage = -1; who = 0; note = -1; hz = 0.0f; peak = 0.0f; }

        /** Its largest swing from the middle line as last drawn, over the swing. */
        [[nodiscard]] float peakDrawn() const
        {
            float largest = 0.0f;
            for (std::size_t c = 0; c < low.size(); ++c)
                largest = std::max({ largest, std::abs(low[c]), std::abs(high[c]) });
            return largest;
        }

        /** The box and the line under it, in its own coordinates. */
        [[nodiscard]] juce::Rectangle<int> boxArea() const { return whole(scopeBox.translated(-static_cast<float>(getX()), -static_cast<float>(getY()))); }
        [[nodiscard]] juce::Rectangle<int> lineArea() const { return whole(scopeLine.translated(-static_cast<float>(getX()), -static_cast<float>(getY()))); }

        void paint(juce::Graphics& g) override
        {
            const auto& p = strip.skin().colours;
            const auto box = scopeBox.translated(-static_cast<float>(getX()), -static_cast<float>(getY()));
            const float middle = box.getY() + scopeBoxH * 0.5f, left = box.getX() + PlayStrip::scopeColumnsFrom;
            if (g.clipRegionIntersects(boxArea()))
            {
                if (resting)
                {
                    // the flat line, 1.2 wide in the well's dim, and "Play a note" over it
                    g.setColour(p.wellDim);
                    g.fillRect(left, middle - 0.6f, static_cast<float>(columns), 1.2f);
                    letter(g, type::silk(), p.wellDim, "Play a note", box.getX() + 60.0f, middle - 16.0f + 6.0f, 80.0f, juce::Justification::centred);
                }
                else
                {
                    // each column from its top to its bottom, joined to its neighbour (its top reaches the last one's
                    // bottom and the other way): the drawing's path of uprights, 1.3 wide, square ends so a flat run shows
                    juce::Path trace;
                    const auto yOf = [&](float v) { return middle - PlayStrip::scopeSwingPixels * juce::jlimit(-1.0f, 1.0f, v); };
                    for (std::size_t c = 0; c < low.size(); ++c)
                    {
                        const float top = c > 0 ? std::max(high[c], low[c - 1]) : high[c];
                        const float bottom = c > 0 ? std::min(low[c], high[c - 1]) : low[c];
                        const float x = left + static_cast<float>(c) + 0.5f;
                        const float y0 = yOf(top) - scopeTraceWidth * 0.5f, y1 = yOf(bottom) + scopeTraceWidth * 0.5f;
                        trace.addRectangle(x - scopeTraceWidth * 0.5f, y0, scopeTraceWidth, y1 - y0);
                    }
                    g.setColour(strip.scopeHue());
                    g.fillPath(trace);
                }
            }
            if (g.clipRegionIntersects(lineArea()))
            {
                // under the box: the note in Plex at the left, synced or free at the right, both in the plate's dim
                const float y = scopeLineY - static_cast<float>(getY()) + scopeLineH * 0.5f;
                letter(g, chipLineFont(), p.dim, noteWords, box.getX() + 2.0f, y, scopeNoteW);
                if (syncWords.isNotEmpty())
                    letter(g, type::silk(), p.dim, syncWords, box.getX() + scopeNoteW, y, scopeSyncW, juce::Justification::centredRight);
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
        }

    private:
        void showDrawn(bool rest, const std::array<float, columns>& lo, const std::array<float, columns>& hi, const juce::String& words, const juce::String& sync)
        {
            float moved = 0.0f;
            for (std::size_t c = 0; c < lo.size(); ++c)
                moved = std::max({ moved, std::abs(lo[c] - low[c]), std::abs(hi[c] - high[c]) });
            if (rest != resting || moved * PlayStrip::scopeSwingPixels >= 0.5f)
            {
                resting = rest;
                low = lo;
                high = hi;
                ++strip.traceRepaintCount;
                strip.repaints().askArea(*this, boxArea());
            }
            if (words != noteWords || sync != syncWords)
            {
                noteWords = words;
                syncWords = sync;
                strip.repaints().askArea(*this, lineArea());
            }
        }

        PlayStrip& strip;
    };

    /** "→ Out" on the chain (0.10.2, WP32 fork 2 A): a click shows the main output on the scope, all voices. Nothing
        drawn: the words are in the strip's kept image. */
    class PlayStrip::OutSpot final : public juce::Component, public Clickable
    {
    public:
        explicit OutSpot(PlayStrip& s) : strip(s)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            // titled as printed, the arrow with it: the output meter is "Out"; the hint line starts with the name
            setTitle(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 Out")));
            setHelpText("Out" + dot + "the main output on the scope, all voices" + dot + "click");
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void click() override { strip.chooseOutput(); }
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
        [[nodiscard]] juce::String says() const
        {
            return juce::String("button, ") + juce::String(juce::CharPointer_UTF8("\xe2\x86\x92")) + " Out, the main output"
                   + (strip.chosen == PlayStrip::outputCard ? ", chosen: the scope shows it, all voices" : ", not chosen") + " (a click shows it on the scope)";
        }

    private:
        PlayStrip& strip;
    };

    /** The join between two sources on the chain (WP34): the "+" or the combine mode's word, painted with the chain; this
        is its click spot and its name, chain.A.G2.join. A click does what the chip after it does: its card in hand, its
        stage on the scope. */
    class PlayStrip::JoinView final : public juce::Component, public Clickable
    {
    public:
        explicit JoinView(PlayStrip& s) : strip(s)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        juce::String card;  // the source after it, "A.G2"
        juce::String words; // "join, Sync (VA 2 synced to VA 1)"
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void click() override
        {
            for (const auto& c : strip.laid.chips)
                if (c.card == card)
                {
                    strip.chooseChip(c);
                    return;
                }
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

    private:
        PlayStrip& strip;
    };

    /** A macro's name and its grip (WP09): a press that moves 5 drags the macro onto a knob, as a chip is dragged. It
        paints nothing: the name and the grip are in the Macros strip's kept image. */
    class PlayStrip::MacroName final : public juce::Component, public Clickable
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
        /** A press let go without a move (after 0.11.0): the macro selected, as its knob's click. */
        std::function<void()> onClick;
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
                if (onMenu && getLocalBounds().contains(e.getPosition()))
                    onMenu();
                return;
            }
            if (! press.up(e) && getLocalBounds().contains(e.getPosition()))
                click();
        }
    };

    /** A macro's handle (q14 A, after 0.11.0): a press that moves 5 drags the macro onto a knob, as its name's does; a press
        let go without a move arms the macro (WP35: a drag on any knob then sets how much it moves there), again ends it;
        a right click the knob's menu. Tab reaches it, Return or Space arm, a button to the screen reader ("Arm Warmth").
        It paints nothing: the handle is in the Macros strip's kept image. */
    class PlayStrip::MacroHandle final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        MacroHandle()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(true);
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        }
        PressDrag press;
        std::function<void()> onMenu, onClick;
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
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override
        {
            return { getLocalBounds().toFloat().expanded(2.0f), 5.0f, false };
        }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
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
                if (onMenu && getLocalBounds().contains(e.getPosition()))
                    onMenu();
                return;
            }
            if (! press.up(e) && getLocalBounds().contains(e.getPosition()))
                click();
        }
    };

    /** A free knob's "+" (0.11.0, WP34 bundle 4, q1 A and C): a click starts pick mode (a second click ends it), a press
        that moves 5 drags the place onto a setting, a right click the knob's menu. It paints nothing: the "+" is the
        knob's own. 32 across round the knob's middle, shown only on a free knob (macro.N.pick). */
    class PlayStrip::PickSpot final : public juce::Component, public Clickable
    {
    public:
        PickSpot()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setAccessible(false); // the knob carries its name and its kind (WP12)
        }
        PressDrag press;
        std::function<void()> onClick, onMenu;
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
                if (onMenu && getLocalBounds().contains(e.getPosition()))
                    onMenu();
                return;
            }
            if (! press.up(e) && getLocalBounds().contains(e.getPosition()))
                click();
        }
    };

    /** A pinned place's x in the open Pinned bar (0.16.1, the designer's board: 7 from the place's right, 4 from its
        foot, Inter 14 in the dim ink): a click, Return or Space unpins its knob, one undo step. Drawn live only while
        `shown` (the pointer on the place, or the keys' focus on it), as a card's x (WP39); its room is always there. */
    class PlayStrip::UnpinCross final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        UnpinCross()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(true);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        std::function<void()> onClick;
        std::function<void(juce::Graphics&)> look;
        bool shown = false;
        void click() override
        {
            if (onClick)
                onClick();
        }
        void paint(juce::Graphics& g) override
        {
            if (shown && look)
                look(g);
        }
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! focus::isPressKey(key))
                return false;
            click();
            return true;
        }
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override
        {
            return { getLocalBounds().toFloat().expanded(1.0f), 3.0f, false };
        }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }
    };

    /** A layer's letter on the chain: its words on the hint line (WP11), nothing drawn (the letter is in the image). */
    class PlayStrip::LetterSpot final : public juce::Component
    {
    public:
        LetterSpot()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setAccessible(false); // its words are the hint line's (WP12)
        }
    };

    /** The lid's row (0.10.0; 0.10.1, WP30: the same in both faces): the right end of the tab row under the strip, the
        Macros button and the lid's button ("Close the lid ▴", "Open the lid ▾"), over the Chord lane with the lid closed.
        Its buttons are the strip's, their bodies in this row's kept image. */
    class PlayStrip::LidRow final : public Section
    {
    public:
        LidRow(Context c, PlayStrip& s) : Section(std::move(c)), strip(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
        }

        void paintStill(juce::Graphics& g) override
        {
            paintPanel(g);
            const auto o = getPosition().toFloat();
            strip.lid.paintStill(g, PlayStrip::lidButtonArea(strip.lidShownOpen) - o);
            strip.macrosButton.paintStill(g, PlayStrip::macrosButtonArea(strip.lidShownOpen) - o);
        }

        /** Its buttons where they stand on the board, whatever its own place: both faces show both (WP30 fork 1 A). */
        void place()
        {
            const auto o = getPosition().toFloat();
            strip.lid.setBounds(whole(PlayStrip::lidButtonArea(strip.lidShownOpen) - o));
            strip.macrosButton.setBounds(whole(PlayStrip::macrosButtonArea(strip.lidShownOpen) - o));
            strip.macrosButton.setVisible(true);
            remake();
        }

        void resized() override { place(); }
        void moved() override { place(); }

    private:
        PlayStrip& strip;
    };

    /** The Macros strip (0.10.0, WP29's macroStrip): the plate with its upright label and the eight macros, each its
        knob, number, grip, name, value and tag. Its knobs and names are the strip's. */
    class PlayStrip::MacroPlate final : public Section
    {
    public:
        MacroPlate(Context c, PlayStrip& s) : Section(std::move(c)), strip(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
        }

        void paintStill(juce::Graphics& g) override
        {
            paintPanel(g);
            strip.paintMacroStrip(g, *this);
        }

    private:
        PlayStrip& strip;
    };

    Section& PlayStrip::lidRow() noexcept { return *lidRowSection; }
    Section& PlayStrip::macroStrip() noexcept { return *macroPlate; }

    juce::Rectangle<float> PlayStrip::lidButtonArea(bool open)
    {
        // WP29's tabRow: lidW = tw('Close the lid ▴') + 28, its right end 16 from the board's; with the lid closed its
        // button stands at the very same place and width (WP30 fork 1 A), so it never moves. The drawing's 1169, 95 wide
        // is 1173, 91 wide by JUCE's text; the Macros button and the Chord lane under it follow.
        if (open)
        {
            // WP40: the designer's "Close the lid", its words in Inter and 12 each side, ending the tab row at 1264
            const float w = std::ceil(widthOf(type::cap(), "Close the lid") + 24.0f);
            return { 1264.0f - w, openTabRowTop, w, openTabRowHeight };
        }
        const float w = CapButton::roomyWidth(juce::String(juce::CharPointer_UTF8("Close the lid \xe2\x96\xb4")));
        return { 1264.0f - w, static_cast<float>(height) + 8.0f, w, 26.0f };
    }

    juce::Rectangle<float> PlayStrip::macrosButtonArea(bool open)
    {
        if (open)
        {
            // WP40: the designer's Hide pinned, "Pinned (N)" while the bar is hidden, the wider of the two (N's 8 for any),
            // 8 before Close the lid
            const float w = std::ceil(std::max(widthOf(type::cap(), "Hide pinned"), widthOf(type::cap(), "Pinned (8)")) + 24.0f);
            return { lidButtonArea(true).getX() - 8.0f - w, openTabRowTop, w, openTabRowHeight };
        }
        // WP31's pinnedButton(): right-aligned 8 left of the lid's, the wider of "Pinned (N) ▾" and "▴" + 28, so it never
        // jumps (the figures are one width: N's 8 stands for any)
        const float w = std::max(CapButton::roomyWidth(juce::String(juce::CharPointer_UTF8("Pinned (8) \xe2\x96\xbe"))),
                                 CapButton::roomyWidth(juce::String(juce::CharPointer_UTF8("Pinned (8) \xe2\x96\xb4"))));
        return { lidButtonArea(false).getX() - 8.0f - w, static_cast<float>(height) + 8.0f, w, 26.0f };
    }

    PlayStrip::PlayStrip(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          previous(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9")), false),
          next(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), false),
          prefs(skin(), repaints(), "Prefs", false),
          panic(skin(), repaints(), "Panic", false),
          lid(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Open the lid \xe2\x96\xbe")), false),
          macrosButton(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Pinned (0) \xe2\x96\xbe")), false),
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
                   const float room = nameRoom - (edited ? widthOf(font, editedWords) : 0.0f);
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
                   letterCaps(g, type::silk(), skin().colours.dim, roomFitted(text, static_cast<float>(room.getWidth())), 0.0f, inBar);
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
                     // 0.16.1 (the designer's top bar): one line with the CPU reading, "14/16 voices · CPU 18%": the
                     // count, then the dot centred in the room before the reading's first letter
                     const float w = static_cast<float>(voices.getWidth()) - voicesDotRoom();
                     letterCaps(g, fittedTo(type::silk(), text, w), skin().colours.topDim, text, 0.0f, inBar, w, juce::Justification::centredRight);
                     letterCaps(g, type::silk(), skin().colours.topDim, dot.trim(), w, inBar, voicesDotRoom(), juce::Justification::centred);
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
                   // 60 % and red from 90 %, the page's darker pair on silver (D406); "No audio" in the red
                   const int percent = text.retainCharacters("0123456789").getIntValue();
                   // "No audio" in a red that reads at 4.5 to 1 on each bar (measured: 5.3 on graphite, 4.7 on silver)
                   const auto& c = skin().colours;
                   const auto ink = text.startsWith("CPU") ? cpuColour(c, percent) : c.alarmOnDark;
                   const float w = static_cast<float>(load.getWidth());
                   letterCaps(g, fittedTo(type::silk(), text, w), ink, text, 0.0f, inBar, w, juce::Justification::centredRight);
               })
    {
        // the lid's row and the Macros strip, sections of their own the board lays out under the strip (0.10.0)
        lidRowSection = std::make_unique<LidRow>(context, *this);
        macroPlate = std::make_unique<MacroPlate>(context, *this);
        previous.square = next.square = true;
        for (auto* b : { &previous, &next, &prefs, &panic, &arp, &tap, &revert, &saveCap, &undoCap, &redoCap })
            b->onTop = true; // the top bar sits on the dark frame in both looks (WP29)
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
            const auto shown = room.text();
            if (roomFitted(shown, static_cast<float>(room.getWidth())) != shown)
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
        lid.centred = true; // WP29's tab row: the words centred in the button
        arp.kind = CapButton::Kind::toggle;
        // the Macros button (0.10.0): the Macros strip under the tab row, shown or hidden; filled while it shows
        macrosButton.centred = true;
        macrosButton.kind = CapButton::Kind::fold;
        macrosButton.speakAs("Pinned");
        macrosButton.lit = [this] { return synth.getViewState().macrosShown(); };
        macrosButton.onClick = [this]
        {
            trace("the Pinned button clicked");
            if (actions.toggleMacros)
                actions.toggleMacros();
        };

        for (auto* b : { &previous, &next, &prefs, &panic, &arp })
            addAndMakeVisible(*b);
        lidRowSection->addAndMakeVisible(lid);
        lidRowSection->addChildComponent(macrosButton);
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
        prefs.setBounds(whole(prefsArea()));
        showLid(synth.getViewState().lidOpen);
        showMacrosButton();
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

        // The Macros strip (WP29's macroStrip): eight places of 152 from 44, each its knob 44 across in the macro's colour,
        // its number, grip, name, value to the right and tag; in its own section (macroStrip())
        for (int i = 0; i < 8; ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), macroKnobSize, true);
            knob->showsIdle = true; // D404
            knob->band = skin().colours.macro[static_cast<std::size_t>(i)];
            knob->valueWordsInLine = false; // K10's "→ Glide" on its tag
            knob->ground = Knob::Ground::strip;
            // WP36: the closed lid's larger knob, 48 (the layout draft's slot); WP40: the open lid's 54.55, the designer's
            placePinKnob(*knob, i, lidShownOpen);
            // the knob menu (WP11): its one learn row learns the macro itself (D448), its head the place, "Macro 3 · Warmth"
            knob->onClick = [this, i]
            {
                // a free "+" (0.11.0, WP34 bundle 4, q1 A): pick mode, the next click on a setting pins it
                if (kindsShown[static_cast<std::size_t>(i)] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::free) && onPick)
                    onPick(i + 1);
                // a macro (after 0.11.0): selected, what it moves outlined until a click elsewhere or Esc; a turn selects nothing
                else if (kindsShown[static_cast<std::size_t>(i)] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::macro) && onSelectMacro)
                    onSelectMacro(i + 1);
            };
            knob->onMenu = [this, i]
            {
                auto& k = *macros[static_cast<std::size_t>(i)];
                const auto place = "Macro " + juce::String(i + 1);
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), k.name == place ? place : place + dot + k.name, k);
            };
            macroPlate->addAndMakeVisible(*knob);
            macros[static_cast<std::size_t>(i)] = std::move(knob);
        }
        for (int i = 0; i < 8; ++i) // over the knobs: the name and grip take the press that drags
        {
            auto spot = std::make_unique<MacroName>();
            const int source = static_cast<int>(coolsynth::synth::v3::macroSource(i));
            auto* at = spot.get();
            spot->getProperties().set(modSourceKey(), source); // what it moves outlined while it is hovered (WP15 E14)
            spot->press.begin = [this, source, at] { if (actions.startDrag) actions.startDrag(source, *at); };
            spot->press.move = [this](const juce::MouseEvent& e) { if (actions.moveDrag) actions.moveDrag(e); };
            spot->press.drop = [this](const juce::MouseEvent& e) { if (actions.dropDrag) actions.dropDrag(e); };
            spot->onMenu = [this, i] { if (auto& k = *macros[static_cast<std::size_t>(i)]; k.onMenu) k.onMenu(); };
            spot->onClick = [this, i] { if (onSelectMacro) onSelectMacro(i + 1); }; // shown only on a macro (placeMacroNames)
            macroPlate->addAndMakeVisible(*spot);
            macroNames[static_cast<std::size_t>(i)] = std::move(spot);
            // the handle (q14 A): the name's drag, a lid closed opened first; its press without a move selects
            auto handle = std::make_unique<MacroHandle>();
            auto* h = handle.get();
            handle->getProperties().set(modSourceKey(), source); // pointed at, what it moves outlined, as the name
            handle->press.begin = [this, source, h]
            {
                if (onHandleDrag)
                    onHandleDrag();
                if (actions.startDrag)
                    actions.startDrag(source, *h);
            };
            handle->press.move = [this](const juce::MouseEvent& e) { if (actions.moveDrag) actions.moveDrag(e); };
            handle->press.drop = [this](const juce::MouseEvent& e) { if (actions.dropDrag) actions.dropDrag(e); };
            handle->onMenu = [this, i] { if (auto& k = *macros[static_cast<std::size_t>(i)]; k.onMenu) k.onMenu(); };
            handle->onClick = [this, i] { if (onArmMacro) onArmMacro(i + 1); }; // WP35: its click arms, again ends it
            macroPlate->addAndMakeVisible(*handle);
            macroHandles[static_cast<std::size_t>(i)] = std::move(handle);
        }
        for (int i = 0; i < 8; ++i) // over the knobs (0.11.0, WP34 bundle 4): a free knob's "+", a click picks, a drag pins
        {
            auto spot = std::make_unique<PickSpot>();
            auto* at = spot.get();
            spot->onClick = [this, i] { if (onPick) onPick(i + 1); };
            spot->press.begin = [this, i, at] { if (onPinDrag) onPinDrag(i + 1, *at); };
            spot->press.move = [this](const juce::MouseEvent& e) { if (actions.moveDrag) actions.moveDrag(e); };
            spot->press.drop = [this](const juce::MouseEvent& e) { if (actions.dropDrag) actions.dropDrag(e); };
            spot->onMenu = [this, i] { if (auto& k = *macros[static_cast<std::size_t>(i)]; k.onMenu) k.onMenu(); };
            spot->setHelpText("Knob " + juce::String(i + 1) + " is free" + dot + "click: pick a setting" + dot + "drag onto a setting: pin it" + dot
                              + "right-click: menu");
            macroPlate->addChildComponent(*spot);
            pickSpots[static_cast<std::size_t>(i)] = std::move(spot);
        }
        for (int i = 0; i < 8; ++i) // 0.16.1: a pinned place's x in the open bar, over its knob
        {
            auto cross = std::make_unique<UnpinCross>();
            cross->onClick = [this, i] { if (onUnpin) onUnpin(i + 1); };
            cross->look = [this](juce::Graphics& g)
            {
                kit::wordInk(g, skin().colours.dim);
                g.setFont(kit::cssFont(kit::Face::label, 14.0f));
                kit::shapedText(g, juce::String(juce::CharPointer_UTF8("\xc3\x97")), juce::Rectangle<float> { 0.0f, 0.0f, 14.0f, 14.0f },
                                juce::Justification::centred, false);
            };
            macroPlate->addChildComponent(*cross);
            unpinCrosses[static_cast<std::size_t>(i)] = std::move(cross);
        }
        // Always (WP29): Glide, Brightness and Space, 44 across on 92, their words from 114, the value band in ink
        static const char* const alwaysNames[] { "Glide", "Brightness", "Space" };
        for (int j = 0; j < 3; ++j)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), alwaysKnobSize, false);
            knob->showsIdle = true; // D404: Glide on an empty layer
            knob->ground = Knob::Ground::strip; // WP36
            knob->name = alwaysNames[j];
            knob->bandFrom = j == 0 ? 0.0f : 0.5f; // Brightness and Space have a middle (the drawing's bip)
            const float cx = alwaysCentreX(j);
            // 0.15.0: the designer's 52 by 70 box from 84, its dial 41 across, the name from 126 and the value from 142
            knob->dial = alwaysDial;
            knob->setBounds(whole({ cx - 26.0f, alwaysKnobY - 24.5f, 52.0f, 76.0f }));
            Knob::Placement at;
            at.centre = { 26.0f, 24.5f };
            at.name = { 1.0f, 126.0f - (alwaysKnobY - 24.5f), 50.0f, 12.0f };
            at.number = { 1.0f, 142.0f - (alwaysKnobY - 24.5f), 50.0f, 12.0f };
            at.hit = { 2.0f, 0.0f, 48.0f, 76.0f };
            knob->placement = at;
            // the knob menu (WP11): Glide, Brightness and Space learn their setting, as knobs 6 to 8 follow the card (D448)
            knob->onMenu = [this, j]
            {
                auto& k = *always[static_cast<std::size_t>(j)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), k.name, k);
            };
            addAndMakeVisible(*knob);
            always[static_cast<std::size_t>(j)] = std::move(knob);
        }
        // The four faders (WP29): Layer A, Layer B, Effects, the three volumes a controller's faders 1 to 3 move, and
        // Volume, the Master fader with its boost above 0 dB; each turns as a knob does (Knob::fader), up and down
        // WP37: the third is "FX send" as the layout draft names it: it sets the share of each layer sent into the master
        // effects (volumeFx scales PartMix::fx, the rest joining after them), not the effects' return level
        static const char* const faderNames[] { "Layer A", "Layer B", "FX send", "Volume" };
        // the old panel's places their MIDI learn takes: the faders 1 to 3 (10 to 12), the Master fader (9)
        static constexpr int learnPlaces[] { 10, 11, 12, 9 };
        for (int j = 0; j < 4; ++j)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), alwaysKnobSize, false);
            knob->showsIdle = true;
            knob->fader = true;
            knob->name = faderNames[j];
            const float cx = faderX(j);
            knob->setBounds(whole({ cx - faderBoxW * 0.5f, faderBoxTop, faderBoxW, faderBoxH }));
            Knob::Placement at;
            at.track = { faderBoxW * 0.5f - 2.0f, faderTop - faderBoxTop, 4.0f, faderTravel };
            at.centre = at.track.getCentre();
            at.name = { 0.0f, faderTop + faderTravel + 3.0f - faderBoxTop, faderBoxW, 12.0f };
            at.number = { 0.0f, faderTop + faderTravel + 18.0f - faderBoxTop, faderBoxW, 12.0f };
            at.hit = { 0.0f, 0.0f, faderBoxW, faderBoxH };
            knob->placement = at;
            knob->onMenu = [this, j]
            {
                if (actions.learnMenu)
                    actions.learnMenu(learnPlaces[j], *faders[static_cast<std::size_t>(j)]);
            };
            addAndMakeVisible(*knob);
            faders[static_cast<std::size_t>(j)] = std::move(knob);
        }
        faders[3]->travel = volumeTravel();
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
            // idle with its reason (WP15 E16: a Free one turns, "not assigned"); Rename… in its menu; its tag (0.10.0)
            map.add("macro." + juce::String(i + 1), k, [this, i, &k]
            {
                const auto& tag = macroTags[static_cast<std::size_t>(i)];
                return "knob, " + k.name + (k.lettered.isNotEmpty() ? " (printed " + k.lettered + ")" : juce::String()) // WP37
                       + (k.hasSetting() ? " = " + k.valueText() : juce::String(" (no setting)"))
                       + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String()) // WP15 bundle 6
                       + (k.idle() ? ", idle: " + k.idleWords() : juce::String())
                       + (tag.isNotEmpty() ? ", its tag " + tag : juce::String())
                       + ", " + kindWords(i)
                       + (markedMacro == i + 1 ? juce::String(", selected (what it moves outlined; a click elsewhere or Esc lets it go)") : juce::String())
                       + (macroPlate->isVisible() ? juce::String() : juce::String(", in the Pinned strip, hidden (the pinned button shows it)"));
            });
            // its name and grip, dragged onto a knob (WP09, D443): the MCP's drag takes it; its right click the knob's menu;
            // a click selects the macro (after 0.11.0)
            map.add("macro." + juce::String(i + 1) + ".name", *macroNames[static_cast<std::size_t>(i)],
                    [&k] { return "macro name, " + k.name + " (a click: what it moves outlined; drag it onto a knob: the drag tool; .menu: the knob's menu, with Rename)"; });
            // its handle (q14 A): the drag tool takes it as the name; a click selects
            map.add("macro." + juce::String(i + 1) + ".handle", *macroHandles[static_cast<std::size_t>(i)],
                    [this, i, &k] { return "macro handle, " + k.name + (armedPlace == i + 1 ? juce::String(", armed") : juce::String()) + " (drag it onto a knob: the drag tool, a lid closed opened; a click arms it, a drag on a knob then sets its amount; armed, a click ends it)"; });
            // a free knob's "+" (0.11.0, WP34 bundle 4): its click starts pick mode, the drag tool's macro.N pins by a drop
            map.add("macro." + juce::String(i + 1) + ".pick", *pickSpots[static_cast<std::size_t>(i)], [this, i]
            {
                return pickSpots[static_cast<std::size_t>(i)]->isVisible()
                           ? "free place, a click starts pick mode (the next click on a setting pins it); a second click or Esc ends it; "
                             "drag macro." + juce::String(i + 1) + " onto a setting with the drag tool to pin it"
                             + (litPlace == i + 1 ? juce::String("; its place lit (pointed at, or pick mode's)") : juce::String())
                           : juce::String("no free place (knob ") + juce::String(i + 1) + " is not free)";
            });
            // 0.16.1: a pinned place's x in the open bar; its click unpins, as the knob menu's Unpin
            map.add("macro." + juce::String(i + 1) + ".unpin", *unpinCrosses[static_cast<std::size_t>(i)], [this, i]
            {
                const auto& x = *unpinCrosses[static_cast<std::size_t>(i)];
                return x.isVisible() ? "button, x: Unpin " + model.knobName(i + 1) + " (knob " + juce::String(i + 1)
                                           + " turns free, one undo step)" + (x.shown ? ", drawn now" : ", not drawn now (the pointer on the place or the keys on it draw it)")
                                     : juce::String("no x (knob ") + juce::String(i + 1) + " is not pinned, or the Pinned bar of the open lid is not shown)";
            });
        }
        static const char* const alwaysIds[] { "glide", "brightness", "space" };
        for (int j = 0; j < 3; ++j)
        {
            auto& k = *always[static_cast<std::size_t>(j)];
            map.add(alwaysIds[j], k, [&k]
            {
                return "knob, " + k.name + " = " + k.valueText() + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String())
                       + (k.idle() ? ", idle: " + k.idleWords() : juce::String());
            });
        }
        // the faders (0.10.0): their new names, their old ones kept as second names (volumeA, volumeB, volumeFx, volume)
        static const char* const faderIds[] { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" };
        static const char* const faderOldIds[] { "volumeA", "volumeB", "volumeFx", "volume" };
        for (int j = 0; j < 4; ++j)
        {
            auto& k = *faders[static_cast<std::size_t>(j)];
            map.add(faderIds[j], k, [this, &k, j]
            {
                return "fader, " + k.name + " = " + k.valueText()
                       + (k.alarmWordsShown().isNotEmpty() ? ", " + k.alarmWordsShown() + " shown in the red in its value line" : juce::String())
                       + (k.locked() ? juce::String(", locked (a padlock on its thumb)") : juce::String())
                       + (k.idle() ? ", idle: " + k.idleWords() : juce::String()) // the faders' reasons too (WP26 N7)
                       + "; " + faderMeterSays(j);                                // its meter (0.10.2, WP32)
            });
            map.addAlias(faderOldIds[j], faderIds[j]);
        }
        map.add("lid", lid, [this]
        {
            return juce::String("button, ") + (lid.isLit() ? "the lid open, lit (a click closes it)" : "the lid closed, unlit (a click opens it)");
        });
        map.add("pinned", macrosButton, [this]
        {
            // 0.10.1 (WP30): in both faces at one place; each face keeps its own (open: under the tab row; closed: above
            // the hint line). 0.10.3 (WP31): "Pinned (N)", WP29's `macros` kept as its second name for one release
            const bool open = synth.getViewState().macrosShown();
            const juce::String where = lidShownOpen ? "under the tab row" : "above the hint line";
            if (lidShownOpen) // WP40: the designer's Hide pinned in the tab row; the bar's shown state kept per computer
                return juce::String("button, \"") + macrosButton.text() + "\", "
                       + (open ? "the Pinned bar shown under the tab row (a click hides it; the panel 98 shorter)"
                               : "the Pinned bar hidden (a click shows it under the tab row)")
                       + ", " + juce::String(model.pinnedCount()) + " pins and macros";
            return juce::String("button, \"") + macrosButton.text() + "\", "
                   + (open ? "the Pinned strip open " + where + ", filled (a click closes it)"
                           : "the Pinned strip closed (a click opens it " + where + ")")
                   + ", " + juce::String(model.pinnedCount()) + " pins and macros";
        });
        map.addAlias("macros", "pinned");

        name.titleOf = [](const juce::String& shown) // WP12, before the first poll: "Sound: Supersaw", "Sound: Supersaw, edited"
        { return "Sound: " + (shown.endsWith(" (edited)") ? shown.dropLastCharacters(9) + ", edited" : shown); };
        poll();

        // a meter on each fader (0.10.2, WP32; Volume's the "Out" meter of 0.10.0): its two columns 7 and 11 right of the
        // track, its top cell over them; read_screen gives each with its fader's line, Volume's also as meter.out
        for (int j = 0; j < 4; ++j)
        {
            auto& meter = meters[static_cast<std::size_t>(j)];
            meter = std::make_unique<Meter>(*this, j);
            addAndMakeVisible(*meter);
            meter->setBounds(whole({ faderX(j) + meterDx, faderTop, meterCellW, faderTravel }));
            meter->setTitle(meter->nameWords());
        }
        map.add("meter.out", *meters[3], [this] { return meterSays(); });

        // the chain's chips (WP29): a view for each chip it can show, hidden until a picture shows it
        for (int i = 0; i < chainChips; ++i)
        {
            chipViews.push_back(std::make_unique<ChipView>(*this));
            addChildComponent(*chipViews.back());
        }
        // the scope (WP32): its head, box and the line under it; the head and the box's well are in the kept image, the
        // trace and the line its own; it takes no click
        scope = std::make_unique<Scope>(*this);
        addAndMakeVisible(*scope);
        scope->setBounds(whole({ scopeX, scopeHeadY, scopeW, scopeLineY + scopeLineH - scopeHeadY }));
        scope->setTitle("Scope");
        scope->setHelpText("Scope" + dot + "the chosen stage's newest voice, synced to its pitch; a chip or Out on the chain chooses the stage");
        map.add("scope", *scope, [this] { return scopeSays(); });
        // "→ Out" (WP32 fork 2 A): a click chooses the main output for the scope; shown while the chain prints it
        outSpot = std::make_unique<OutSpot>(*this);
        addChildComponent(*outSpot);
        map.add("chain.out", *outSpot, [this] { return outSpot->says(); });
        for (std::size_t r = 0; r < letters.size(); ++r)
        {
            letters[r] = std::make_unique<LetterSpot>();
            addAndMakeVisible(*letters[r]);
            // picture.A, picture.B (U6, D443): the layer's sound and whether it is muted or solo; the chips are chain.*
            auto& spot = *letters[r];
            map.add(r == 0 ? "picture.A" : "picture.B", spot, [&spot] { return "display, " + spot.getHelpText(); });
        }
        // the slots' switches (WP10, D390): a slot switched off is left out of the chain (D417)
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
        // the sources' combine modes (WP34): the "+" before a source becomes its mode's word; a view a join can take
        for (const auto part : { pv::Part::a, pv::Part::b })
            for (int i = 1; i <= pv::partGeneratorSlots; ++i)
            {
                combines.push_back(synth.getValueTreeState().getRawParameterValue(pv::fixedParameterId({ part, pv::SlotKind::generator, i }, "combine")));
                // FM at Amount 0 does nothing (combine::idleWhy): the join follows Amount crossing 0 (0.11.0 bundle 3)
                amounts.push_back(synth.getValueTreeState().getRawParameterValue(pv::fixedParameterId({ part, pv::SlotKind::generator, i }, "amount")));
            }
        shownCombines = combinesNow();
        for (int i = 0; i < 2 * (pv::partGeneratorSlots - 1); ++i)
        {
            joinViews.push_back(std::make_unique<JoinView>(*this));
            addChildComponent(*joinViews.back());
        }
        showPicture(pictureNow());
    }

    PlayStrip::~PlayStrip()
    {
        if (meters[3] != nullptr)
            map.remove(*meters[3]);
        if (scope != nullptr)
            map.remove(*scope);
        if (outSpot != nullptr)
            map.remove(*outSpot);
        for (auto& v : chipViews)
            map.remove(*v);
        for (auto& v : joinViews)
            map.remove(*v);
        for (auto& l : letters)
            if (l != nullptr)
                map.remove(*l);
        map.remove(macrosButton);
        for (auto& k : macros)
            if (k != nullptr)
                map.remove(*k);
        for (auto& n : macroNames)
            if (n != nullptr)
                map.remove(*n);
        for (auto& n : pickSpots)
            if (n != nullptr)
                map.remove(*n);
        for (auto& n : unpinCrosses)
            if (n != nullptr)
                map.remove(*n);
    }

    void PlayStrip::remakeAll()
    {
        remake();
        macroPlate->remake();
        lidRowSection->remake();
    }

    void PlayStrip::showLive(const coolsynth::synth::v3::LiveFrame& frame, double secondsNow)
    {
        // the faders' meters (WP32): each layer after its fader, the effects' bus after the master's slots, the output
        // after the soft clip with its clip, each left and right
        const auto& m = frame.meters;
        meters[0]->show(m.layerFader[0][0], m.layerFader[0][1], false, secondsNow);
        meters[1]->show(m.layerFader[1][0], m.layerFader[1][1], false, secondsNow);
        meters[2]->show(m.effects[0], m.effects[1], false, secondsNow);
        meters[3]->show(frame.outputPeakLeft, frame.outputPeakRight, frame.outputClipped != 0, secondsNow);
        // the scope (WP32): the stage asked for, from the record's scope; a layer's stage while that layer sits at the
        // bottom of its Level (SoundUnit::silentLevelDb) drawn flat, as it is not heard (0.9.7, WP23)
        followScopeAsk();
        const int code = frame.scope.stage;
        bool heard = true;
        if (code >= 0 && code < coolsynth::synth::v3::liveScopeMaster)
            heard = frame.layers[static_cast<std::size_t>((code / 16) & 1)].ampLevelDb > coolsynth::synth::v3::SoundUnit::silentLevelDb;
        scope->show(frame.scope, heard);
        // D563: the head's words change when the default moves to the tail and back
        if (const bool tail = defaultOnTail(); tail != headOnTail)
        {
            headOnTail = tail;
            repaint();
        }
        followBars(&frame, secondsNow);
    }

    void PlayStrip::rest(double secondsNow)
    {
        for (auto& m : meters)
            m->show(0.0f, 0.0f, false, secondsNow);
        scope->showRest();
        followBars(nullptr, secondsNow);
    }

    void PlayStrip::followBars(const coolsynth::synth::v3::LiveFrame* frame, double secondsNow)
    {
        // each chip's stage from the record's meters (WP32): G1 to P3 the loudest voice before its Amp in voice units,
        // from the Amp on the layer's bus, the master's effects their slot's; playing while its layer has a voice (a
        // master effect: either layer)
        std::uint64_t silent = 0;
        const bool anyPlaying = frame != nullptr && (frame->layers[0].voices > 0 || frame->layers[1].voices > 0);
        for (std::size_t i = 0; i < laid.chips.size() && i < chipViews.size(); ++i)
        {
            auto& v = *chipViews[i];
            const auto& c = laid.chips[i];
            float peak = 0.0f;
            bool playing = false;
            if (frame != nullptr && c.block.wave >= 0)
            {
                const auto wave = static_cast<std::size_t>(c.block.wave);
                if (c.row < 2)
                {
                    const auto row = static_cast<std::size_t>(c.row);
                    peak = wave < frame->meters.layerStage[row].size() ? frame->meters.layerStage[row][wave] : 0.0f;
                    playing = frame->layers[row].voices > 0;
                }
                else
                {
                    peak = wave < frame->meters.masterStage.size() ? frame->meters.masterStage[wave] : 0.0f;
                    playing = anyPlaying;
                }
            }
            v.bar.show(peak, v.voice ? levels::voiceFullScale : levels::busFullScale, playing, secondsNow);
            v.follow(laid.crowded);
            if (v.bar.state() == LevelBar::State::silent && i < 64)
                silent |= std::uint64_t { 1 } << i;
        }
        if (silent != silentShown)
            showSilent(silent);
    }

    void PlayStrip::showSilent(std::uint64_t silent)
    {
        // the chips' names dim and "Silent" stands on their second line (a crowded chip's bar dotted): a still part, so
        // each set of silent chips has its kept image, the last few kept, so notes starting and stopping cost no remake
        silentShown = silent;
        showLayout("silent " + juce::String::toHexString(static_cast<juce::int64>(silent)), 4);
    }

    std::optional<PlayStrip::BarReading> PlayStrip::barOf(const juce::String& card) const
    {
        for (std::size_t i = 0; i < laid.chips.size() && i < chipViews.size(); ++i)
            if (laid.chips[i].card == card)
            {
                const auto& v = *chipViews[i];
                return BarReading { v.bar.state(), v.bar.levelDb(), v.bar.peakDb(), v.voice };
            }
        return std::nullopt;
    }

    juce::Rectangle<float> PlayStrip::barTrackArea(juce::Rectangle<float> area, bool crowded)
    {
        const float inset = crowded ? shortBarInset : chipBarInset;
        return { area.getX() + inset, area.getY() + (crowded ? shortBarTop : chipBarTop), area.getWidth() - 2.0f * inset,
                 crowded ? shortBarHeight : chipBarHeight };
    }

    juce::Rectangle<int> PlayStrip::barStripOf(juce::Rectangle<float> area, bool crowded)
    {
        // the track's width and a pixel more each side (the notch and the tick stand a pixel past a full bar's end), the
        // notch's height
        const float inset = crowded ? shortBarInset : chipBarInset;
        const float top = crowded ? shortNotchTop : notchTop, tall = crowded ? shortNotchHeight : notchHeight;
        return juce::Rectangle<float>(inset - 2.0f, top, area.getWidth() - 2.0f * inset + 4.0f, tall).getSmallestIntegerContainer();
    }

    bool PlayStrip::bendsWhatItIsGiven(const juce::String& type)
    {
        // WP32's clipping map, the stages that bend by design: the Ladder's and the SVF's drive (tanh), the Drive
        // processor and the Drive effect, the feedback of the Delay, the Pitch effect and the Comb, the Flanger's line
        static const juce::StringArray bending { "Ladder", "SVF", "Drive", "Delay", "Pitch", "Flanger", "Comb" };
        return bending.contains(type);
    }

    juce::String PlayStrip::followsWords(const juce::String& card, bool hot) const
    {
        // "Goes on to the Amp and LoFi; nothing after it bends", the stages after it on its row (a source: past the other
        // sources, which sum beside it); the last of a layer's row goes on to the master's effects, the last of those to
        // the output
        std::size_t at = laid.chips.size();
        for (std::size_t i = 0; i < laid.chips.size(); ++i)
            if (laid.chips[i].card == card)
                at = i;
        if (at == laid.chips.size())
            return {};
        const auto& self = laid.chips[at];
        std::vector<const Chip*> after;
        for (std::size_t i = at + 1; i < laid.chips.size(); ++i)
            if (laid.chips[i].row == self.row && laid.chips[i].block.colour != 0)
                after.push_back(&laid.chips[i]);
        if (after.empty() && self.row < 2)
            for (const auto& c : laid.chips)
                if (c.row == 2)
                    after.push_back(&c);
        const auto nameOf = [](const Chip& c)
        {
            // the Amp and a filter or shaper with "the", an effect by its name: "the Amp and LoFi"; the type as shown,
            // "the Saturator", "Distortion" (0.11.0, WP34 bundle 3)
            const auto name = c.block.code.isEmpty() ? juce::String("Amp") : c.block.word.isNotEmpty() ? c.block.word : c.block.name;
            return c.block.colour == 1 || c.block.colour == 3 ? "the " + name : name;
        };
        const auto listOf = [](const juce::StringArray& names)
        {
            if (names.size() <= 1)
                return names.joinIntoString({});
            return names.joinIntoString(", ", 0, names.size() - 1) + " and " + names[names.size() - 1];
        };
        if (after.empty())
            return "Goes on to the output; only its soft clip bends, past " + juce::String(juce::Decibels::gainToDecibels(coolsynth::plugin::LiveState::clipKnee), 1) + " dB";
        juce::StringArray names, bending;
        for (const auto* c : after)
        {
            names.add(nameOf(*c));
            if (bendsWhatItIsGiven(c->block.code.isEmpty() ? juce::String("Amp") : c->block.name))
                bending.add(nameOf(*c));
        }
        auto words = "Goes on to " + listOf(names) + "; ";
        if (bending.isEmpty())
        {
            words << "nothing after it bends";
            const auto own = self.block.code.isEmpty() ? juce::String("Amp") : self.block.name;
            if (hot && bendsWhatItIsGiven(own))
                words << ", so it is heard as " << nameOf(self) << "'s own drive";
        }
        else
        {
            words << listOf(bending) << " after it " << (bending.size() == 1 ? "bends" : "bend");
            if (hot)
                words << ", so it is heard as " << bending[0] << "'s drive";
        }
        return words;
    }

    std::vector<float> PlayStrip::tracePeaks() const { return { scope->peakDrawn() }; }

    juce::Rectangle<float> PlayStrip::scopeBoxArea() { return scopeBox; }
    juce::Rectangle<float> PlayStrip::scopeLineArea() { return scopeLine; }

    juce::String PlayStrip::hzWords(float hz)
    {
        return juce::String(hz, 1) + " Hz";
    }

    PlayStrip::ScopeReading PlayStrip::scopeShown() const
    {
        ScopeReading r;
        r.asked = scopeCodeNow();
        r.layer = layerInView();
        r.head = scopeHead();
        r.whoWords = scopeWhoWords();
        r.stage = scope->stage;
        r.who = scope->who;
        r.note = scope->note;
        r.hz = scope->hz;
        r.peak = scope->peak;
        r.resting = scope->resting;
        r.noteWords = scope->noteWords;
        r.syncWords = scope->syncWords;
        r.low = scope->low;
        r.high = scope->high;
        return r;
    }

    bool PlayStrip::meterClipLit() const { return meters[3]->lampLit; }

    PlayStrip::MeterReading PlayStrip::meterOf(int fader) const
    {
        const auto& m = *meters[static_cast<std::size_t>(juce::jlimit(0, 3, fader))];
        MeterReading r;
        const auto drawn = m.drawnNow();
        for (std::size_t c = 0; c < 2; ++c)
        {
            r.levelDb[c] = m.columns[c].levelDb();
            r.peakDb[c] = m.columns[c].peakDb();
            r.fillTop[c] = drawn.fillTop[c];
            r.tickTop[c] = drawn.tickTop[c];
        }
        r.amberFrom = meterRowOf(levels::hardDb);
        r.foot = juce::roundToInt(meterColumnTop + meterColumnH);
        r.lamp = m.lampLit;
        r.area = m.getBounds();
        return r;
    }

    juce::String PlayStrip::faderMeterSays(int fader) const
    {
        // "meter left -12.0 dB, right -13.0 dB, peak -9.0 dB and -10.0 dB, not over"; Volume's "..., no clip" or
        // "clipped: its cell red, Clip in its value line"; levels as its hint says them (0.9.6), "-inf dB" for silence
        const auto& m = *meters[static_cast<std::size_t>(juce::jlimit(0, 3, fader))];
        const auto words = "meter left " + tenthDb(m.columns[0].levelDb()) + ", right " + tenthDb(m.columns[1].levelDb()) + ", peak "
                           + tenthDb(m.columns[0].peakDb()) + " and " + tenthDb(m.columns[1].peakDb());
        if (m.volume())
            return words + (m.lampLit ? ", clipped: its cell red, Clip in its value line" : ", no clip");
        return words + (m.lampLit ? ", over 0 dBFS: its triangle amber" : ", not over");
    }

    juce::String PlayStrip::meterSays() const
    {
        return "meter, Out (on Volume's fader): " + faderMeterSays(3).fromFirstOccurrenceOf("meter ", false, false);
    }

    void PlayStrip::showLid(bool open)
    {
        lidShownOpen = open;
        // WP40: the designer's "Close the lid" in the tab row; "Open the lid ▾" where it was with the lid closed
        lid.setText(juce::String(juce::CharPointer_UTF8(open ? "Close the lid" : "Open the lid \xe2\x96\xbe")));
        lid.setHelpText((open ? juce::String("Close lid: back to the sound list") : juce::String("Open lid: edit layers and modulation"))
                        + dot + "click");
        lidRowSection->place();
        lid.refresh();
        // WP40: the Pinned knobs in the face's places (the open lid's bar, the closed lid's strip)
        if (macros[7] != nullptr && macroNames[7] != nullptr && macroHandles[7] != nullptr && macroPlate != nullptr) // built
        {
            for (int i = 0; i < 8; ++i)
                placePinKnob(*macros[static_cast<std::size_t>(i)], i, open);
            placeMacroNames();
            macroPlate->remake();
        }
        showMacrosButton(); // its words follow the face (WP40)
    }

    void PlayStrip::showMacrosButton()
    {
        // WP31: "Pinned (N) ▾" while the strip is hidden, filled and "▴" while it shows; N counts pins and macros. WP40,
        // the lid open: the designer's plain "Hide pinned" while the bar shows, "Pinned (N)" while it is hidden
        macrosShownOpen = synth.getViewState().macrosShown();
        pinnedShownCount = model.pinnedCount();
        macrosButton.filled = macrosShownOpen && ! lidShownOpen;
        if (lidShownOpen)
            macrosButton.setText(macrosShownOpen ? juce::String("Hide pinned") : "Pinned (" + juce::String(pinnedShownCount) + ")");
        else
            macrosButton.setText("Pinned (" + juce::String(pinnedShownCount) + ") "
                                 + juce::String(juce::CharPointer_UTF8(macrosShownOpen ? "\xe2\x96\xb4" : "\xe2\x96\xbe")));
        macrosButton.setHelpText((macrosShownOpen ? juce::String(lidShownOpen ? "Hide pinned: hide the Pinned bar" : "Pinned: hide the Pinned strip")
                                                  : juce::String(lidShownOpen ? "Pinned: show the Pinned bar" : "Pinned: show the Pinned strip"))
                                 + dot + "click");
        macrosButton.refresh();
        lidRowSection->remake();
    }

    std::vector<Knob*> PlayStrip::knobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : macros)
            all.push_back(k.get());
        for (const auto& k : always)
            all.push_back(k.get());
        for (const auto& k : faders)
            all.push_back(k.get());
        return all;
    }

    bool PlayStrip::followController()
    {
        // K11 (D467 B): the controller's numbers on the knobs that hold its controls now, F1 to F4 on the four faders;
        // nothing with no controller. K10 (D467 A): a free macro's tag says where its knob went.
        const auto all = knobs();
        juce::StringArray ids;
        for (auto* k : all)
            ids.add(k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String());
        const auto badges = model.controllerBadgesOf(ids);
        bool changed = false;
        for (std::size_t i = 0; i < all.size() && i < marksShown.size() && i < badges.size(); ++i)
        {
            changed = changed || badges[i] != marksShown[i];
            marksShown[i] = badges[i];
            all[i]->setControllerMarks(badges[i]); // WP12: its description says them
        }
        // WP31: K10's "→ Glide" stand-in is gone; knob 5 is Glide itself now, its tag "Default"
        for (auto& k : macros)
            if (k->valueWordsShown().isNotEmpty())
            {
                k->setValueWords({});
                changed = true;
            }
        changed = followTags() || changed;
        return changed;
    }

    bool PlayStrip::followTags()
    {
        bool changed = false;
        for (int m = 0; m < 8; ++m)
            if (const auto tag = macroTagOf(m); tag != macroTags[static_cast<std::size_t>(m)])
            {
                macroTags[static_cast<std::size_t>(m)] = tag;
                changed = true;
                // the count in the tag moved: the name's and the handle's hint follow ("moves nothing yet" or not)
                if (macroNames[static_cast<std::size_t>(m)] != nullptr && macroHandles[static_cast<std::size_t>(m)] != nullptr)
                {
                    macroNames[static_cast<std::size_t>(m)]->setHelpText(nameHint(m));
                    macroHandles[static_cast<std::size_t>(m)]->setHelpText(handleHint(m));
                }
            }
        return changed;
    }

    juce::String PlayStrip::placeWordsOf(const juce::String& id) const
    {
        // the pin's tag is the place by the one rule since 0.11.0 (WP34 bundle 3): "A · Ladder", "A · VA 2", no code
        return model.pinTagOf(id).words;
    }

    juce::String PlayStrip::pinnedSettingName(const juce::RangedAudioParameter& p)
    {
        auto name = pv::settingNameOf(p);
        for (const auto* lead : { "Env 1 ", "Env 2 ", "Env 3 ", "LFO 1 ", "LFO 2 " }) // its slot is in its place, as knobName
            if (name.startsWith(lead))
                name = name.substring(static_cast<int>(std::strlen(lead)));
        return name;
    }

    juce::String PlayStrip::macroTagOf(int macro) const
    {
        // WP31's tags: a pin's "A · Ladder", a macro's "Macro · 3 settings", a default's "Default", none on a free knob
        return model.knobTag(macro + 1);
    }

    juce::Point<float> PlayStrip::marksOrigin(int knob) const
    {
        // a macro's after its value, in the Macros strip; an Always knob's and a fader's on one line over them (3 under the plate's top); the
        // lid open (WP40), on the value's line 46 in from the text
        if (knob < 8)
        {
            const auto& P = placesOf(lidShownOpen);
            return lidShownOpen ? juce::Point<float> { P.text(knob) + 40.0f, P.top + P.valueTop } // clear of a macro's handle (WP40)
                                : juce::Point<float> { macroPlaceX(knob) + 116.0f, macroPlateTop + 26.0f };
        }
        if (knob < 11)
            return { alwaysCentreX(knob - 8) - 26.0f, stripY + 3.0f };
        return { faderX(knob - 11) - 26.0f, stripY + 3.0f };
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

    void PlayStrip::bindKnobs()
    {
        auto& state = synth.getValueTreeState();
        // The sound's 8 macros (D375, D380), named as Home's two Macros pages name them: the sound's own names, else
        // the roles on 1 to 4. A macro with no name that no routing of either layer reads is the drawing's "Free" knob,
        // faint, with no grip. A macro a routing reads but the sound does not name has its plain name, "Macro 5" (D401).
        const std::array<coolsynth::ui::Page, 2> pages { model.livePageAt(coolsynth::ui::InterfaceModel::macrosPage),
                                                         model.livePageAt(coolsynth::ui::InterfaceModel::moreMacrosPage) };
        for (int i = 0; i < 8; ++i)
        {
            auto& k = *macros[static_cast<std::size_t>(i)];
            const auto& page = pages[static_cast<std::size_t>(i / 4)];
            // WP31: a pin and a free 5 to 8's default are named as their setting ("Cutoff", "Glide A")
            const auto kind = model.knobKind(i + 1);
            const bool free = kind == coolsynth::ui::InterfaceModel::KnobKind::free;
            // WP15 E16: a Free knob turns like any other, its macro's value kept with the sound for when a routing reads
            // it; it stays pale, idle with "not assigned" (InterfaceModel::idleReason)
            auto* p = state.getParameter(page.ids[static_cast<std::size_t>(i % 4)]);
            const auto& label = page.labels[static_cast<std::size_t>(i % 4)];
            k.name = free ? juce::String("Free")
                          : kind != coolsynth::ui::InterfaceModel::KnobKind::macro ? model.knobName(i + 1)
                                                                                  : (label.isNotEmpty() ? label : "Macro " + juce::String(i + 1));
            // WP37: a pin under its setting's own name letters the panel's short one ("Oct", "Res"); a renamed one as named
            k.lettered = {};
            if (kind == coolsynth::ui::InterfaceModel::KnobKind::pin)
                if (auto* target = model.knobTarget(i + 1); target != nullptr && pinnedSettingName(*target) == k.name)
                    k.lettered = mainKnobs::panelShortName(k.name);
            freeShown[static_cast<std::size_t>(i)] = free;
            kindsShown[static_cast<std::size_t>(i)] = static_cast<int>(kind);
            k.drawsNothing = free; // the dashed "+" ring in its place (WP31)
            // the knob drawn as its setting's own (WP31): a pin's arc in its section's colour, a default's in Amp's, a
            // macro's in its own
            {
                using Section = coolsynth::ui::InterfaceModel::Section;
                const auto& c = skin().colours;
                const auto hueOf = [&c](Section section)
                {
                    switch (section)
                    {
                        case Section::sources: return c.source;
                        case Section::filters: return c.filter;
                        case Section::effects: return c.effect;
                        case Section::modulation: return c.envelope;
                        case Section::amp: break;
                    }
                    return c.amp;
                };
                // Ice's macro colours lightened by 45 % on the strip's dark track (WP31 "The tags", as WP29's tags)
                juce::Colour hue = c.light ? c.macro[static_cast<std::size_t>(i)].interpolatedWith(juce::Colours::white, 0.45f)
                                           : c.macro[static_cast<std::size_t>(i)];
                if (kind == coolsynth::ui::InterfaceModel::KnobKind::pin)
                {
                    const juce::String pinned = synth.pinOf(i).parameterId;
                    hue = hueOf(model.pinTagOf(pinned).section);
                    // WP37: a modulator's setting in its lane's colour: Env 1 and Env 2 the envelope lanes' purple, the
                    // Modulation lane's the blue
                    if (model.pinTagOf(pinned).section == Section::modulation)
                        hue = pinned.contains(".env1.") || pinned.contains(".env2.") ? c.laneEnvelopeHue : c.laneModulationHue;
                }
                else if (kind == coolsynth::ui::InterfaceModel::KnobKind::defaultPin)
                    hue = c.amp;
                k.band = hue;
                tagHues[static_cast<std::size_t>(i)] = hue;
            }
            if (free && p != nullptr) // D444: the Free knob's line starts with its printed word, "Free · Macro 6: 50 %"
                k.describe = [i, p] { return "Free" + dot + "Macro " + juce::String(i + 1) + ": " + p->getCurrentValueAsText(); };
            else if (p != nullptr && kind != coolsynth::ui::InterfaceModel::KnobKind::macro)
            {
                // a pin (WP33): the place first, as a card knob's line, "Knob 1 · A · P1 Ladder · Cutoff: 1.69 kHz · Env 2
                // and LFO 1 move it"; renamed "Knob 7, Shimmer Tail · Master · F2 Reverb · Mix: 25 %"; a default "Knob 5 ·
                // Glide A: 0.0 ms · Default". The knob's own tail says the right-click.
                const bool pinned = kind == coolsynth::ui::InterfaceModel::KnobKind::pin;
                k.describe = [this, i, p, &k, pinned]
                {
                    auto words = "Knob " + juce::String(i + 1);
                    auto* target = model.knobTarget(i + 1);
                    // on Volume its turn's words, the Boost included (0.11.0 repair): as the Volume fader reads
                    const auto value = k.travel.has_value() && k.travel->text ? k.travel->text() : p->getCurrentValueAsText();
                    if (pinned && target != nullptr)
                    {
                        const auto own = pinnedSettingName(*target);
                        words << (k.name != own ? ", " + k.name : juce::String()) << dot << placeWordsOf(target->getParameterID()) << dot << own
                              << ": " << value;
                    }
                    else
                        words << dot << k.name << ": " << value << dot << "Default";
                    if (target != nullptr)
                        if (const auto moved = model.movedBy(target->getParameterID()); moved.isNotEmpty())
                            words << dot << moved;
                    return words;
                };
            }
            else if (p != nullptr) // U8 (0.9.5): its name and value, then what it moves, "moves A · P2 Ladder Cutoff +40 %"
                // q14 A: then the handle, "· drag the handle onto a knob to assign" (one that moves nothing: "· moves
                // nothing yet · drag the handle onto a knob")
                k.describe = [this, i, p, &k]
                {
                    const auto moves = macroMoves(i);
                    return k.name + ": " + p->getCurrentValueAsText()
                           + (moves.isEmpty() ? dot + "moves nothing yet" + dot + "drag the handle onto a knob" : moves + dot + "drag the handle onto a knob to assign");
                };
            else
                k.describe = nullptr;
            // a knob on Volume, its default or a pin (0.11.0 repair): the Volume fader's turn, the Boost above 0 dB
            // included, so the knob, the fader and get_sound read one Volume and move along one travel
            if (auto* target = kind != coolsynth::ui::InterfaceModel::KnobKind::macro && ! free ? model.knobTarget(i + 1) : nullptr;
                target != nullptr && target->getParameterID() == juce::String(coolsynth::parameters::ids::volumeMaster))
                k.travel = volumeTravel();
            else
                k.travel.reset();
            k.bind(p);
            // pointing at it or turning it lights what it moves, as its name does (U8, WP15 E14)
            k.getProperties().set(modSourceKey(), static_cast<int>(coolsynth::synth::v3::macroSource(i)));
        }
        placeMacroNames();
        const auto part = model.part() == 1 ? pv::Part::b : pv::Part::a;
        always[0]->bind(state.getParameter(pv::voiceParameterId(part, "glide")));
        {
            // Glide names its layer while both layers play (WP27 repair): "Glide A" on the knob, "A · Glide" on the hint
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
        faders[0]->bind(state.getParameter(coolsynth::parameters::ids::volumeA));
        faders[1]->bind(state.getParameter(coolsynth::parameters::ids::volumeB));
        faders[2]->bind(state.getParameter(coolsynth::parameters::ids::volumeFx));
        faders[3]->bind(state.getParameter(coolsynth::parameters::ids::volumeMaster));
        for (auto& k : always)
            k->band = skin().colours.ink; // WP29: the Always knobs' band in ink
        for (auto& k : faders)
            k->band = skin().colours.ink;
        for (auto* k : knobs())
        {
            k->setTitle(k->name);
            k->setHelpText(k->hint());
        }
    }

    juce::Rectangle<float> PlayStrip::gripArea(int macro) const
    {
        // q14 A's handle: 15 square at (wx, y + 9), where the drawing's grip was
        const auto& P = placesOf(lidShownOpen);
        // the lid open (WP40): at the place's right end, 2 under the value's line top (clear of a long name), 4 in, so the name keeps the place's 72
        if (lidShownOpen)
            return { P.x(juce::jlimit(0, 7, macro)) + P.width - 4.0f - handleSize, P.top + P.valueTop + 2.0f, handleSize, handleSize };
        return { P.text(juce::jlimit(0, 7, macro)), P.top + P.handleTop, handleSize, handleSize };
    }

    void PlayStrip::paintHandle(juce::Graphics& g, int macro) const
    {
        // q14 A: 15 square, round 3, in the macro's colour; its 1 px edge Ice's ink (the colour alone is under 3 to 1 on
        // Ice's plate), Fresh the colour itself; a four-way arrow of 1.3 in white on Ice, the frame's colour on Fresh,
        // drawn in a 13 square inside the edge
        const auto& p = skin().colours;
        const auto area = gripArea(macro);
        const auto hue = p.macro[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        // armed (WP35): filled in the ink, the arrows as ever; apart from its colour at a glance, in both looks
        const bool armed = armedPlace == macro + 1;
        kit::noteDrawn(armed ? "handle armed" : "handle", area, juce::String(macro + 1));
        g.setColour(armed ? p.ink : hue);
        g.fillRoundedRectangle(area, 3.0f);
        g.setColour(armed || p.light ? p.ink : hue);
        g.drawRoundedRectangle(area.reduced(0.5f), 2.5f, 1.0f);
        juce::Path arrows;
        const auto line = [&arrows](float x1, float y1, float x2, float y2) { arrows.startNewSubPath(x1, y1); arrows.lineTo(x2, y2); };
        line(6.5f, 1.8f, 6.5f, 11.2f);
        line(1.8f, 6.5f, 11.2f, 6.5f);
        for (const auto& [ax, ay, bx, by, cx, cy] : { std::array<float, 6> { 4.7f, 3.6f, 6.5f, 1.8f, 8.3f, 3.6f }, std::array<float, 6> { 4.7f, 9.4f, 6.5f, 11.2f, 8.3f, 9.4f },
                                                     std::array<float, 6> { 3.6f, 4.7f, 1.8f, 6.5f, 3.6f, 8.3f }, std::array<float, 6> { 9.4f, 4.7f, 11.2f, 6.5f, 9.4f, 8.3f } })
        {
            arrows.startNewSubPath(ax, ay);
            arrows.lineTo(bx, by);
            arrows.lineTo(cx, cy);
        }
        g.setColour(p.light ? juce::Colours::white : p.desk);
        g.strokePath(arrows, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                     juce::AffineTransform::translation(area.getX() + 1.0f, area.getY() + 1.0f));
    }

    juce::String PlayStrip::nameHint(int macro) const
    {
        const auto& k = *macros[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        if (model.macroSettingCount(macro + 1) == 0)
            return k.name + " moves nothing yet" + dot + "drag the handle onto a knob";
        return k.name + dot + "drag the handle onto a knob to assign";
    }

    juce::String PlayStrip::handleHint(int macro) const
    {
        // WP35: "Warmth · drag onto a knob to assign · click: arm"; armed, "click: done"
        const auto& k = *macros[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        const auto click = armedPlace == macro + 1 ? juce::String("click: done") : juce::String("click: arm");
        if (model.macroSettingCount(macro + 1) == 0)
            return k.name + " moves nothing yet" + dot + "drag onto a knob to assign" + dot + click;
        return k.name + dot + "drag onto a knob to assign" + dot + click;
    }

    float PlayStrip::macroNameMiddle(int macro) const
    {
        // the name's line (y + 10, 14 high) with the font's box centred in it, as CSS sets a line: its capitals' middle
        juce::ignoreUnused(macro);
        const auto font = macroNameFont();
        const auto& P = placesOf(lidShownOpen);
        const float lineMiddle = P.top + P.nameTop + P.nameHeight * 0.5f;
        return lineMiddle - font.getHeight() * 0.5f + font.getAscent() - capHeightOf(font) * 0.5f;
    }

    juce::String PlayStrip::kindWords(int macro) const
    {
        using Kind = coolsynth::ui::InterfaceModel::KnobKind;
        const auto kind = static_cast<Kind>(kindsShown[static_cast<std::size_t>(juce::jlimit(0, 7, macro))]);
        auto* target = model.knobTarget(macro + 1);
        switch (kind)
        {
            case Kind::pin:
                return "a pin to " + model.knobTag(macro + 1) + dot + macros[static_cast<std::size_t>(macro)]->name
                       + (target != nullptr ? " (" + target->getParameterID() + ")" : juce::String());
            case Kind::defaultPin:
                return "its default, " + macros[static_cast<std::size_t>(macro)]->name
                       + (target != nullptr ? " (" + target->getParameterID() + ")" : juce::String());
            case Kind::macro:
                return "a macro moving " + model.knobTag(macro + 1).fromFirstOccurrenceOf(dot, false, false);
            case Kind::free:
                break;
        }
        return "free (a click on its \"+\", macro." + juce::String(macro + 1) + ".pick, starts pick mode: the next click on a setting pins it)";
    }

    bool PlayStrip::hasGrip(int macro) const
    {
        return kindsShown[static_cast<std::size_t>(juce::jlimit(0, 7, macro))] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::macro);
    }

    juce::Rectangle<float> PlayStrip::macroNameArea(int macro) const
    {
        // the name, from after the handle to its end (in its 90), the name's line high
        const auto& k = *macros[static_cast<std::size_t>(juce::jlimit(0, 7, macro))];
        const auto& P = placesOf(lidShownOpen);
        const float wx = P.text(juce::jlimit(0, 7, macro));
        // WP31: only a macro has its handle; the lid open (WP40) it sits on the value's line, not before the name
        const float grip = hasGrip(macro) && ! lidShownOpen ? handleSize + handleToName : 0.0f;
        const float w = std::min(P.width - P.textX - grip, std::ceil(widthOf(macroNameFont(), k.lettered.isNotEmpty() ? k.lettered : k.name)));
        return { wx + grip, P.top + P.nameTop, w, P.nameHeight };
    }

    void PlayStrip::placeMacroNames()
    {
        for (int i = 0; i < 8; ++i)
        {
            auto& spot = *macroNames[static_cast<std::size_t>(i)];
            const auto& k = *macros[static_cast<std::size_t>(i)];
            spot.setBounds(whole(macroNameArea(i)));
            spot.setVisible(hasGrip(i)); // WP31: a pin and a default are one setting, no source to drag
            // q14 A: "Warmth · drag the handle onto a knob to assign" (was "Warmth · drag onto a knob: modulate")
            spot.setHelpText(nameHint(i));
            auto& handle = *macroHandles[static_cast<std::size_t>(i)];
            handle.setBounds(whole(gripArea(i)));
            handle.setVisible(hasGrip(i));
            handle.setHelpText(handleHint(i));
            handle.setTitle((armedPlace == i + 1 ? "Disarm " : "Arm ") + k.name); // the reader's button (WP35)
            // a free knob's "+" (0.11.0, WP34 bundle 4): 32 across round the knob's middle, only on a free knob
            if (pickSpots[static_cast<std::size_t>(i)] == nullptr)
                continue;
            auto& pick = *pickSpots[static_cast<std::size_t>(i)];
            const auto& P = placesOf(lidShownOpen); // WP40: the open bar's dotted ring, 48
            pick.setBounds(whole(juce::Rectangle<float>(P.pickSize, P.pickSize).withCentre({ P.x(i) + P.centreX, P.top + P.height * 0.5f })));
            pick.setVisible(kindsShown[static_cast<std::size_t>(i)] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::free));
            // 0.16.1: a pinned place's x in the open bar, 14 square, the designer's x 7 from the place's right and 4
            // from its foot (its glyph 9.3 wide centred in it)
            if (auto& cross = unpinCrosses[static_cast<std::size_t>(i)]; cross != nullptr)
            {
                const bool pinned = kindsShown[static_cast<std::size_t>(i)] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::pin);
                cross->setBounds(whole({ std::round(P.x(i) + P.width - 7.0f - 9.3f - 2.35f), P.top + P.height - 4.0f - 14.0f, 14.0f, 14.0f }));
                cross->setVisible(lidShownOpen && pinned);
                cross->setTitle("Unpin " + model.knobName(i + 1));
                cross->setHelpText("Unpin " + model.knobName(i + 1) + " from knob " + juce::String(i + 1) + dot + "click");
                if (! cross->isVisible() && cross->shown)
                    cross->shown = false;
            }
        }
    }

    void PlayStrip::pointerOn(const juce::Component* c)
    {
        // 0.16.1: as a card's x (WP39): drawn only while the pointer is on its place (the place's knob, which covers the
        // whole place in the open bar, or the x) or the keys' focus is on one of them
        const auto* focused = focus::current();
        for (int i = 0; i < 8; ++i)
        {
            auto& cross = unpinCrosses[static_cast<std::size_t>(i)];
            if (cross == nullptr)
                continue;
            const auto* knob = macros[static_cast<std::size_t>(i)].get();
            const auto on = [&](const juce::Component* x)
            { return x != nullptr && (x == cross.get() || x == knob || (knob != nullptr && knob->isParentOf(x))); };
            const bool shown = cross->isVisible() && (on(c) || on(focused));
            if (shown != cross->shown)
            {
                cross->shown = shown;
                repaints().ask(*cross);
            }
        }
    }

    bool PlayStrip::unpinCrossDrawn(int knob) const
    {
        const auto* cross = juce::isPositiveAndBelow(knob - 1, 8) ? unpinCrosses[static_cast<std::size_t>(knob - 1)].get() : nullptr;
        return cross != nullptr && cross->isVisible() && cross->shown;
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
        t.text = [this] { return model.volumeText(); }; // one reading for the fader, knob 8 and get_sound (0.11.0 repair)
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
        // 0.11.0 (WP34 bundle 3): a slot's place in words, "A · VA 2", "Master · Reverb 2"; its type as shown
        namespace names = coolsynth::ui::names;
        const auto placeOfSlot = [this](const auto& slot)
        { return names::placeOf(synth.getValueTreeState(), slot.typeId.upToLastOccurrenceOf(".", false, false)); };
        const auto named = [&](Block& b, const auto& slot, int section)
        {
            b.word = names::shownType(section, slot.typeName);
            b.place = placeOfSlot(slot);
        };
        for (int layer = 0; layer < 2; ++layer)
        {
            if (model.layerEmpty(layer))
                continue;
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
                        now.off.add(placeOfSlot(slot));
                    else
                    {
                        row.push_back({ slot.code, slot.typeName, section, section * 3 + static_cast<int>(i) });
                        named(row.back(), slot, section);
                        // the chip's second line (WP29): a filter's Mode, a VA's shape, as the card prints it
                        if (auto* mode = modeSettingOf(synth.getValueTreeState(), slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName))
                            row.back().mode = mode->getCurrentValueAsText();
                        if (section == 0 && slot.code.startsWith("G"))
                            row.back().missing = synth.missingUserFile(layer, slot.code.substring(1).getIntValue()); // K15
                        // WP34: the combine mode's word in the "+"'s place while it acts on the slot right before
                        if (section == 0 && i > 0 && ! slots[i - 1].empty && plays(slots[i - 1]))
                            row.back().join = combineActing(synth, slot.typeId);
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
                    now.off.add(placeOfSlot(slot));
                else
                {
                    row.push_back({ slot.code, slot.typeName, 2, sv3::liveTraceInsert(static_cast<int>(i)) });
                    named(row.back(), slot, 3);
                }
            }
        }
        const auto effects = model.slotsOf(3, 0);
        for (std::size_t i = static_cast<std::size_t>(pv::partInsertSlots); i < effects.size(); ++i) // F1 to F6, the chain at the end
        {
            const auto& slot = effects[i];
            if (slot.empty)
                continue;
            if (! plays(slot))
                now.off.add(placeOfSlot(slot));
            else
            {
                now.effects.push_back({ slot.code, slot.typeName, 2, static_cast<int>(i) - pv::partInsertSlots });
                named(now.effects.back(), slot, 3);
            }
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

    std::uint32_t PlayStrip::combinesNow() const
    {
        std::uint32_t modes = 0;
        for (std::size_t i = 0; i < combines.size() && i < 10; ++i)
            if (combines[i] != nullptr)
                modes |= static_cast<std::uint32_t>(juce::jlimit(0, 7, static_cast<int>(std::lround(combines[i]->load())))) << (3 * i);
        // and whether each Amount is above 0, past the six modes' 18 bits (0.11.0 bundle 3: FM at Amount 0 reads "+")
        for (std::size_t i = 0; i < amounts.size() && i < 10; ++i)
            if (amounts[i] != nullptr && amounts[i]->load() > 0.0f)
                modes |= std::uint32_t { 1 } << (18 + i);
        return modes;
    }

    float PlayStrip::joinWidthOf(const juce::String& word, bool crowded)
    {
        if (word.isEmpty() || word == "+")
            return crowded ? crowdJoinW : joinW;
        return 3.0f + std::ceil(widthOf(kit::cssFont(kit::Face::label, crowded ? 10.0f : 11.0f), word)) + 3.0f; // the lettering drawn (0.15.0)
    }

    juce::String PlayStrip::sourceNameOf(int layer, const juce::String& code) const
    {
        // WP34's words: the type, numbered in slot order when the layer's sources hold two or more of it ("VA 2"); the
        // shared rule's numbering since 0.11.0 (WP34 bundle 3, names::nameOf)
        return coolsynth::ui::names::nameOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(layer, code));
    }

    PlayStrip::Chain PlayStrip::layOutChain(const Picture& drawn)
    {
        // topStrip() of coolsynth-redesign-r1.html: each layer's chips from 44, a "+" between sources and an arrow after
        // them, 14 apart; the master effects after a bracket from both rows, then "→ Out". Wider than the chain's 568
        // with "→ Out" (the drawing allows the master's sum alone; here nothing reaches the scope), the three short
        // lines of 26: A, B, then the master effects after "A + B →".
        // a chip's word: its type as shown, "Saturator", "Distortion" (0.11.0, WP34 bundle 3)
        const auto nameOf = [](const Block& b) { return b.code.isEmpty() ? juce::String("Amp") : b.word.isNotEmpty() ? b.word : b.name; };
        const auto lineOf = [](const Block& b) { return b.missing.isNotEmpty() ? missingWords : b.mode; };
        const auto cardOf = [](int row, const Block& b)
        { return juce::String(row == 0 ? "A" : row == 1 ? "B" : "M") + "." + (b.code.isEmpty() ? juce::String("AMP") : b.code); };
        // a chip at least as wide as "Silent" on its second line, and 16 (WP32: 52), so the word never cuts; the crowded
        // rule below measures with these widths
        const auto fullWidth = [&](const Block& b)
        {
            const auto line = lineOf(b);
            const float widest = std::max({ widthOf(chipRoom(), nameOf(b)), line.isNotEmpty() ? widthOf(chipLineFont(), line) : 0.0f,
                                            widthOf(chipLineFont(), silentWord) });
            return std::max(36.0f, std::ceil(widest) + 16.0f);
        };
        const auto shortWidth = [&](const Block& b) { return std::max(30.0f, std::ceil(widthOf(chipRoom(), shortNameOf(nameOf(b)))) + 10.0f); };
        const float outWidth = arrowLength + std::ceil(widthOf(type::silk(), " Out"));

        Chain out;
        out.empty = { drawn.layers[0].empty(), drawn.layers[1].empty() };
        const std::array<float, 2> rowsY { rowA, rowB };
        float maxX = chainX;
        for (int r = 0; r < 2; ++r)
        {
            const auto& line = drawn.layers[static_cast<std::size_t>(r)];
            float x = chainX;
            for (std::size_t i = 0; i < line.size(); ++i)
            {
                if (i > 0) // a "+" (or the combine mode's word, WP34) before a source, an arrow before the rest
                {
                    const bool plus = line[i].colour == 0;
                    const auto word = plus ? (line[i].join.isNotEmpty() ? line[i].join : juce::String("+")) : juce::String();
                    const float w = plus ? joinWidthOf(word, false) : joinW;
                    out.joins.push_back({ { x, rowsY[static_cast<std::size_t>(r)], w, rowH }, word, plus ? 0 : 1, false, plus ? cardOf(r, line[i]) : juce::String() });
                    x += w;
                }
                Chip c;
                c.block = line[i];
                c.row = r;
                c.area = { x, rowsY[static_cast<std::size_t>(r)], fullWidth(line[i]), rowH };
                c.shown = nameOf(line[i]);
                c.detail = lineOf(line[i]);
                c.card = cardOf(r, line[i]);
                out.chips.push_back(c);
                x += c.area.getWidth();
            }
            out.ends[static_cast<std::size_t>(r)] = line.empty() ? -1.0f : x;
            // an empty layer's dashed box counts as its row's length: the bracket and the master's chips after it, not
            // over it (the drawing's maxX leaves the box out and would draw them over a short layer A's empty B)
            maxX = std::max(maxX, line.empty() ? chainX + emptyBoxW : x);
        }
        out.right = maxX;
        if (! drawn.effects.empty())
        {
            out.bracketX = maxX + 4.0f;
            float x = out.bracketX + 16.0f;
            for (std::size_t i = 0; i < drawn.effects.size(); ++i)
            {
                if (i > 0)
                {
                    out.joins.push_back({ { x, masterY, joinW, rowH }, "", 1, false });
                    x += joinW;
                }
                Chip c;
                c.block = drawn.effects[i];
                c.row = 2;
                c.area = { x, masterY, fullWidth(drawn.effects[i]), rowH };
                c.shown = nameOf(drawn.effects[i]);
                c.detail = lineOf(drawn.effects[i]);
                c.card = cardOf(2, drawn.effects[i]);
                out.chips.push_back(c);
                x += c.area.getWidth();
            }
            out.joins.push_back({ { x + 2.0f, masterY, outWidth, rowH }, "Out", 2, false });
            out.right = x + 2.0f + outWidth;
        }
        if (out.right <= chainX + chainW)
            return out;

        Chain crowd;
        crowd.crowded = true;
        crowd.empty = out.empty;
        const auto line = [&](const std::vector<Block>& list, int row, float y, bool lead)
        {
            float x = chainX;
            if (lead)
            {
                crowd.joins.push_back({ { x, y, 38.0f, crowdH }, "A + B", 3, true });
                x += 40.0f;
            }
            // a line still wider than the chain's room with short names (the fullest sounds, which the drawing has no case
            // for): its widest chips by their first three letters, one at a time until it fits, so it never reaches the
            // scope (0.11.0, WP34 bundle 3: no slot codes)
            // the joins before each chip: a "+" or the combine mode's word (WP34, 600 10, no arrow) before a source, an
            // arrow before the rest
            const auto joinOf = [&](std::size_t i)
            {
                const bool plus = row < 2 && list[i].colour == 0;
                return plus ? (list[i].join.isNotEmpty() ? list[i].join : juce::String("+")) : juce::String();
            };
            std::vector<juce::String> shown;
            std::vector<float> widths;
            float sum = x + (lead ? outWidth + 2.0f : 0.0f);
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                shown.push_back(shortNameOf(nameOf(list[i])));
                widths.push_back(shortWidth(list[i]));
                sum += widths.back() + (i > 0 ? joinWidthOf(joinOf(i), true) : 0.0f);
            }
            // 0.11.0 (WP34 bundle 3): a chip that still does not fit drops to its word's first three letters ("Sam",
            // "Wav"), widest first; never to its slot's code. One type reads alike on a line (0.11.0 repair, D524: six
            // Compressors read "Com" and "Comp"): every chip of the cut chip's type is cut with it
            const auto threeOf = [&](std::size_t i) { return nameOf(list[i]).substring(0, 3); };
            const auto threeWidth = [&](std::size_t i) { return std::max(30.0f, std::ceil(widthOf(chipRoom(), threeOf(i))) + 10.0f); };
            while (sum > chainX + chainW)
            {
                std::size_t widest = list.size();
                for (std::size_t i = 0; i < list.size(); ++i)
                    if (list[i].code.isNotEmpty() && shown[i] != threeOf(i) && threeWidth(i) < widths[i]
                        && (widest == list.size() || widths[i] > widths[widest]))
                        widest = i;
                if (widest == list.size())
                    break;
                const auto type = nameOf(list[widest]);
                for (std::size_t i = 0; i < list.size(); ++i)
                    if (list[i].code.isNotEmpty() && nameOf(list[i]) == type && shown[i] != threeOf(i) && threeWidth(i) < widths[i])
                    {
                        const float w = threeWidth(i);
                        sum -= widths[i] - w;
                        shown[i] = threeOf(i);
                        widths[i] = w;
                    }
            }
            // 0.15.0: with Inter's wider letters and the chain's 546 the fullest lines (thirteen chips, two combine words)
            // still pass the scope after every cut: their chips narrower alike, by whole pixels, each word fitted to its
            // chip as it is drawn (fittedTo), so the line never reaches the scope
            if (sum > chainX + chainW)
            {
                float chipsSum = 0.0f;
                for (const auto w : widths)
                    chipsSum += w;
                const float scale = chipsSum > 0.0f ? std::max(0.0f, chipsSum - (sum - (chainX + chainW))) / chipsSum : 1.0f;
                for (auto& w : widths)
                {
                    const float narrower = std::floor(w * scale);
                    sum -= w - narrower;
                    w = narrower;
                }
            }
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                if (i > 0)
                {
                    const bool plus = row < 2 && list[i].colour == 0;
                    const auto word = joinOf(i);
                    const float w = plus ? joinWidthOf(word, true) : crowdJoinW;
                    crowd.joins.push_back({ { x, y, w, crowdH }, word, plus ? 0 : 1, true, plus ? cardOf(row, list[i]) : juce::String() });
                    x += w;
                }
                Chip c;
                c.block = list[i];
                c.row = row;
                c.area = { x, y, widths[i], crowdH };
                c.shown = shown[i];
                c.card = cardOf(row, list[i]);
                crowd.chips.push_back(c);
                x += c.area.getWidth();
            }
            return x;
        };
        for (int r = 0; r < 2; ++r)
        {
            const float end = line(drawn.layers[static_cast<std::size_t>(r)], r, crowdYs[static_cast<std::size_t>(r)], false);
            crowd.ends[static_cast<std::size_t>(r)] = drawn.layers[static_cast<std::size_t>(r)].empty() ? -1.0f : end;
            crowd.right = std::max(crowd.right, end);
        }
        if (! drawn.effects.empty())
        {
            const float x = line(drawn.effects, 2, crowdYs[2], true);
            crowd.joins.push_back({ { x + 2.0f, crowdYs[2], outWidth, crowdH }, "Out", 2, true });
            crowd.right = std::max(crowd.right, x + 2.0f + outWidth);
        }
        return crowd;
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
            { "Compressor", "Comp" }, { "Stutter", "Stut" },
            { "Saturator", "Sat" }, { "Distortion", "Dist" } // the two Drives as shown (0.11.0, WP34 bundle 3)
        };
        for (const auto& [name, brief] : list)
            if (type == name)
                return brief;
        return type;
    }

    void PlayStrip::showPicture(Picture now)
    {
        picture = std::move(now);
        laid = layOutChain(picture);
        // the chosen stage goes with its chip, "→ Out" with its words (printed after the master's effects)
        const bool outPrinted = std::any_of(laid.joins.begin(), laid.joins.end(), [](const Join& j) { return j.kind == 2; });
        if (chosen == outputCard ? ! outPrinted
                                 : chosen.isNotEmpty() && std::none_of(laid.chips.begin(), laid.chips.end(), [this](const Chip& c) { return c.card == chosen; }))
            chosen.clear();
        for (std::size_t i = 0; i < chipViews.size(); ++i)
        {
            auto& v = *chipViews[i];
            map.remove(v);
            if (i >= laid.chips.size())
            {
                v.setVisible(false);
                continue;
            }
            const auto& c = laid.chips[i];
            v.place(c);
            // WP11: "A · Sample · click: edit", "A · Amp · click: edit", "Master · Reverb 2 · click: edit" (0.11.0, WP34
            // bundle 3: the slot's name by the one rule, no code)
            const juce::String owner = c.row == 0 ? "A" : c.row == 1 ? "B" : "Master";
            const auto place = c.block.code.isEmpty() ? owner + dot + "Amp" : c.block.place.isNotEmpty() ? c.block.place : owner + dot + c.block.code + " " + c.block.name;
            v.setTitle(place + (c.row == picture.muted ? dot + "muted" : juce::String())); // "A · VA" (WP12), "· muted" (U6)
            v.restWords = place + (c.block.missing.isNotEmpty() ? dot + c.block.missing + " (file missing)" : juce::String())
                          + dot + "click: scope and edit";
            v.setVisible(true);
            // chain.A.G1, chain.A.amp, chain.A.I1, chain.master.F1 (WP29: glass.* renamed, still by place)
            const auto mapName = "chain." + (c.row == 2 ? juce::String("master") : owner) + "." + (c.block.code.isEmpty() ? juce::String("amp") : c.block.code);
            map.add(mapName, v, [&v] { return v.says(); });
        }
        showJoins();
        // the hints once every chip is placed (a level's words name what follows it); the silent chips as their bars
        // stand, kept across the new picture where a chip kept its stage
        std::uint64_t silent = 0;
        for (std::size_t i = 0; i < laid.chips.size() && i < chipViews.size(); ++i)
        {
            auto& v = *chipViews[i];
            if (const auto words = v.hintWords(); words != v.getHelpText())
                v.setHelpText(words);
            if (v.bar.state() == LevelBar::State::silent && i < 64)
                silent |= std::uint64_t { 1 } << i;
        }
        for (std::size_t r = 0; r < letters.size(); ++r)
        {
            const float y = laid.crowded ? crowdYs[r] : (r == 0 ? rowA : rowB);
            const float h = laid.crowded ? crowdH : rowH;
            letters[r]->setBounds(whole({ letterX - 4.0f, y + h * 0.5f - 8.0f, letterW + 8.0f, 16.0f }));
        }
        placeOpening();
        showLetterHints();
        watchModes();
        placeOutSpot();
        followScopeAsk();
        remake();
        showSilent(silent);
    }

    void PlayStrip::showJoins()
    {
        // WP34: each join between two sources its spot and name, "chain.A.G2.join": "join, Sync (VA 2 synced to VA 1)";
        // the "+" "join, + (VA 2 mixed with VA 1)"
        for (auto& v : joinViews)
            map.remove(*v);
        std::size_t used = 0;
        for (const auto& j : laid.joins)
        {
            if (j.card.isEmpty() || used >= joinViews.size())
                continue;
            const Chip* after = nullptr;
            const Chip* before = nullptr;
            for (const auto& c : laid.chips)
            {
                if (c.card == j.card)
                    after = &c;
                else if (std::abs(c.area.getRight() - j.area.getX()) < 0.5f && std::abs(c.area.getY() - j.area.getY()) < 0.5f)
                    before = &c;
            }
            if (after == nullptr || before == nullptr)
                continue;
            auto& v = *joinViews[used++];
            const int layer = after->row;
            const juce::String owner = layer == 0 ? "A" : "B";
            const auto self = sourceNameOf(layer, after->block.code), other = sourceNameOf(layer, before->block.code);
            const auto mode = after->block.join;
            juce::String how;
            if (mode == "Sync")
                how = self + " synced to " + other;
            else if (mode == "Ring")
                how = self + " ring-modulated by " + other;
            else if (mode == "FM")
                how = self + " FM from " + other;
            else if (mode == "AM")
                how = self + " AM from " + other;
            else if (mode == "Live")
                how = self + " live from " + other;
            else
                how = self + " mixed with " + other;
            v.card = j.card;
            v.words = "join, " + j.text + " (" + how + ")";
            v.setBounds(whole(j.area));
            v.setTitle(owner + dot + j.text);
            if (const auto hint = owner + dot + (mode.isEmpty() ? how : mode + ": " + how) + dot + "click: scope and edit"; hint != v.getHelpText())
                v.setHelpText(hint);
            v.setVisible(true);
            map.add("chain." + owner + "." + after->block.code + ".join", v, [&v] { return v.words; });
        }
        for (; used < joinViews.size(); ++used)
            joinViews[used]->setVisible(false);
    }

    void PlayStrip::placeOutSpot()
    {
        if (outSpot == nullptr)
            return;
        for (const auto& j : laid.joins)
            if (j.kind == 2)
            {
                outSpot->setBounds(whole(j.area));
                outSpot->setVisible(true);
                return;
            }
        outSpot->setVisible(false);
    }

    void PlayStrip::placeOpening()
    {
        if (openingLineShown)
            openingLine.setBounds(whole({ chainX, (laid.crowded ? crowdYs[1] + crowdH * 0.5f : rowB + rowH * 0.5f) - 8.0f, chainW, 16.0f }));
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

    void PlayStrip::chooseChip(const Chip& c)
    {
        // WP29: the chip's stage on the scope, filled; its card the card in hand, the lid open on its layer's tab. A
        // master effect's card is the layer in view's (a master effect has no layer)
        chosen = c.card;
        trace("the chain's chip " + c.card + " clicked");
        followScopeAsk(); // the engine keeps the picture before until two cycles of the new stage are written (WP32)
        remake();
        int layer = c.row;
        if (layer == 2)
        {
            const auto& view = synth.getViewState();
            layer = view.tab < 2 ? view.tab : view.lastLayerTab;
        }
        if (actions.openCard)
            actions.openCard(layer, c.card);
    }

    void PlayStrip::chooseOutput()
    {
        // WP32 fork 2 A: "→ Out" shows the main output on the scope, all voices, framed on the newest voice's pitch
        chosen = outputCard;
        trace("the chain's Out clicked");
        followScopeAsk();
        remake();
    }

    const PlayStrip::Chip* PlayStrip::chosenChip() const
    {
        if (chosen.isEmpty() || chosen == outputCard)
            return nullptr;
        for (const auto& c : laid.chips)
            if (c.card == chosen)
                return &c;
        return nullptr;
    }

    int PlayStrip::layerInView() const
    {
        const auto& view = synth.getViewState();
        return juce::jlimit(0, 1, view.tab < 2 ? view.tab : view.lastLayerTab);
    }

    int PlayStrip::scopeCodeNow() const
    {
        // LiveTap::askScope's codes: a layer's G1 .. I6 at layer x 16 + 0 .. 12, the master's F1 .. F6 at 32 + 0 .. 5, the
        // main output 48; -1 the default, the newest voice after its Amp in the layer in view (WP32's settled default)
        if (chosen == outputCard)
            return coolsynth::synth::v3::liveScopeOutput;
        if (const auto* c = chosenChip(); c != nullptr && c->block.wave >= 0)
            return c->row < 2 ? c->row * 16 + c->block.wave : coolsynth::synth::v3::liveScopeMaster + c->block.wave;
        return -1;
    }

    void PlayStrip::followScopeAsk()
    {
        const int code = scopeCodeNow(), layer = layerInView();
        if (code == askedCode && layer == askedLayer)
            return;
        askedCode = code;
        askedLayer = layer;
        synth.getLiveState().askScope(code, layer);
    }

    bool PlayStrip::defaultOnTail() const
    {
        // the engine moved the default to the main output: the voice ended, its delay or reverb still heard (D563)
        return scopeCodeNow() < 0 && scope != nullptr && scope->stage == coolsynth::synth::v3::liveScopeOutput && scope->who != 0;
    }

    juce::String PlayStrip::scopeWhoWords() const
    {
        // a voice stage (G1 to the Amp) the newest voice; a bus (an insert, a master effect, the output) all voices: what
        // the engine scopes for the code (its LiveScope::who, 1 or 2), so the head can stand in the kept image
        const int code = scopeCodeNow();
        if (defaultOnTail())
            return "Tail"; // D563: the default, its voice ended, follows what is heard
        const bool voice = code < 0 || (code < coolsynth::synth::v3::liveScopeMaster && code % 16 <= coolsynth::synth::v3::liveTraceAmp);
        return voice ? juce::String("Newest voice") : juce::String("All voices");
    }

    juce::Colour PlayStrip::scopeHue() const
    {
        // the stage's section colour (WP32's hueOnWell): the chosen chip's; the default the Amp's; the main output the
        // meters' (the OUT meter's fill, WP32's mFill: the LFO colour in both looks, bright on the dark well)
        const auto& p = skin().colours;
        if (chosen == outputCard || defaultOnTail())
            return p.lfo;
        if (const auto* c = chosenChip())
            return hueOf(p, c->block.colour);
        return p.amp;
    }

    juce::String PlayStrip::scopeHead() const
    {
        // "Scope · A · Ladder", "Scope · Master · Delay", "Scope · Output"; nothing chosen "Scope · A · Amp", the layer in
        // view's
        if (chosen == outputCard)
            return "Scope" + dot + "Output";
        if (const auto* c = chosenChip())
            return "Scope" + dot + (c->row == 2 ? juce::String("Master") : c->row == 1 ? juce::String("B") : juce::String("A")) + dot
                   + (c->block.code.isEmpty() ? juce::String("Amp") : c->block.word.isNotEmpty() ? c->block.word : c->block.name);
        if (defaultOnTail())
            return "Scope" + dot + "Output";
        return "Scope" + dot + (layerInView() == 1 ? juce::String("B") : juce::String("A")) + dot + "Amp";
    }

    juce::String PlayStrip::scopeSays() const
    {
        // "scope, Scope · A · Ladder, Newest voice (the stage A.P1, chosen), E4 at 329.6 Hz, synced to its pitch, its trace
        // moving, peak -12.0 dB; under the box: E4 · 329.6 Hz, synced to its pitch"
        const int code = scopeCodeNow();
        auto words = "scope, " + scopeHead() + ", " + scopeWhoWords();
        if (chosen == outputCard)
            words << " (the main output, chosen by Out)";
        else if (chosen.isNotEmpty())
            words << " (the stage " << chosen << ", chosen)";
        else
            words << " (nothing chosen: the newest voice after its Amp in layer " << (layerInView() == 1 ? "B" : "A") << ")";
        words << ", asked code " << code << " in layer " << (layerInView() == 1 ? "B" : "A");
        if (scope->resting)
            words << ", nothing playing: a flat line, Play a note in the box, No note under it";
        else
        {
            words << ", stage code " << scope->stage << ", " << (scope->who == 2 ? "all voices" : "the newest voice");
            if (scope->note >= 0)
                words << ", note " << juce::MidiMessage::getMidiNoteName(scope->note, true, true, 4) << " (" << scope->note << ")";
            else
                words << ", no note";
            words << (scope->hz > 0.0f ? ", frequency " + hzWords(scope->hz) + ", synced to its pitch" : juce::String(", no pitch, free-running"));
            words << ", its trace " << (scope->peakDrawn() > 0.01f ? "moving" : "flat") << ", peak "
                  << (scope->peak > 0.0f ? juce::String(juce::Decibels::gainToDecibels(scope->peak), 1) + " dB" : juce::String("-inf dB"));
            words << "; under the box: " << scope->noteWords << (scope->syncWords.isNotEmpty() ? ", " + scope->syncWords : juce::String());
        }
        return words + " (a chip's click or Out on the chain chooses the stage; it takes no click itself)";
    }

    juce::Colour PlayStrip::cpuColour(const kit::Palette& c, int percent)
    {
        // 4.5 to 1 or better on the top bar, which lies on the dark frame in both looks (WP29): the top bar's ink, the
        // filters' colour from 60 %, the red on a dark ground from 90 % (0.9.6, TODO 62)
        return percent >= 90 ? c.alarmOnDark : percent >= 60 ? c.filter : c.topInk;
    }

    void PlayStrip::placeVoices()
    {
        // 0.16.1 (the designer's top bar): one line, "14/16 voices · CPU 18%": its room ends at the CPU reading's first
        // letter, the dot and its spaces the last of it, whatever the reading's width
        const auto text = load.text();
        const float right = static_cast<float>(load.getRight()) - std::ceil(widthOf(fittedTo(type::silk(), text, static_cast<float>(load.getWidth())), text));
        const float w = voicesWidth() + voicesDotRoom();
        voices.setBounds(whole({ right - w, barTop, w, barHeight }));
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
        // "A: VA (Saw under it) + Noise → SVF (LP12 under it) → Amp → Chorus; B: empty; the master: Delay
        // → Out; off, left out: none; two rows", each chip with what it shows where that is not its whole name
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        const auto line = [&](int row)
        {
            juce::String s;
            bool first = true;
            for (std::size_t i = 0; i < laid.chips.size(); ++i)
            {
                const auto& c = laid.chips[i];
                if (c.row != row)
                    continue;
                if (! first)
                    s << (row < 2 && c.block.colour == 0 ? (c.block.join.isNotEmpty() ? " " + c.block.join + " " : juce::String(" + ")) : arrow); // WP34: "Sync"
                first = false;
                // the slot by its name, "VA 2", "Saturator" (0.11.0, WP34 bundle 3: no codes)
                s << (c.block.code.isEmpty() ? juce::String("Amp")
                      : c.block.place.isNotEmpty() ? c.block.place.fromFirstOccurrenceOf(dot, false, false)
                                                   : c.block.code + " " + c.block.name);
                // WP32: a stage quiet while notes play, "Silent" on its second line and its name dimmed, or a crowded chip's
                // bar dotted
                const bool silent = i < 64 && (silentShown >> i & 1u) != 0u;
                if (c.block.missing.isNotEmpty())
                    s << " (" << (laid.crowded ? juce::String("a red dot") : missingWords + " under it in the red") << ", " << c.block.missing << " (file missing))"; // K15
                else if (silent && ! laid.crowded)
                    s << " (silent: Silent under it, dimmed)";
                else if (c.detail.isNotEmpty())
                    s << " (" << c.detail << " under it)";
                if (laid.crowded && c.shown != (c.block.code.isEmpty() ? juce::String("Amp") : c.block.word.isNotEmpty() ? c.block.word : c.block.name))
                    s << " (shown " << c.shown << ")";
                if (silent && laid.crowded)
                    s << " (silent: its bar dotted)";
            }
            return s;
        };
        juce::StringArray lines;
        for (int row = 0; row < 2; ++row)
        {
            const auto chips = line(row);
            lines.add(juce::String(row == 0 ? "A: " : "B: ") + (chips.isEmpty() ? juce::String("empty") : chips)
                      + (picture.muted == row ? juce::String(" (muted, layer ") + (row == 0 ? "B" : "A") + " solo)" : juce::String()));
        }
        const auto effects = line(2);
        lines.add("the master: " + (effects.isEmpty() ? juce::String("no effects") : effects + arrow + "Out"));
        lines.add("off, left out: " + (picture.off.isEmpty() ? juce::String("none") : picture.off.joinIntoString(", ")));
        lines.add(laid.crowded ? juce::String("crowded: three short lines") : juce::String("two rows"));
        if (chosen.isNotEmpty())
            lines.add("chosen " + chosen);
        return lines.joinIntoString("; ");
    }

    void PlayStrip::lookAgain()
    {
        // "Look again" (WP03's structure epoch): rebinds the knobs (another layer, another sound's macro names) and
        // makes the kept images again only when what is printed changed
        bindKnobs();
        if (model.pinnedCount() != pinnedShownCount) // "Pinned (N)" (WP31)
            showMacrosButton();
        auto now = pictureNow();
        std::array<juce::String, 8> names;
        for (int i = 0; i < 8; ++i)
            names[static_cast<std::size_t>(i)] = macros[static_cast<std::size_t>(i)]->name + "\x02" + macros[static_cast<std::size_t>(i)]->lettered + (macros[static_cast<std::size_t>(i)]->hasSetting() ? "" : "\x01");
        showLetterHints(); // another sound in a layer
        const bool glideRenamed = always[0]->name != shownGlideName; // "Glide A" while both layers play (WP27)
        shownGlideName = always[0]->name;
        const bool tagsMoved = followTags();
        if (now != picture)
            showPicture(std::move(now));
        if (names != shownNames || tagsMoved)
        {
            shownNames = names;
            macroPlate->remake();
        }
        if (glideRenamed)
            remake();
        readValues();
        poll();
    }

    void PlayStrip::readValues()
    {
        // a slot switched on or off (WP10, D417): the chain leaves it out or shows it again; a second line's setting
        // changed (a filter's Mode, a VA's shape): its words follow it
        const bool modeMoved = std::any_of(modesShown.begin(), modesShown.end(), [](const auto& m) { return m.first->getValue() != m.second; });
        const auto combinedNow = combinesNow(); // WP34: a source's combine mode, its word on the chain
        if (const auto on = switchesNow(); on != shownSwitches || modeMoved || combinedNow != shownCombines)
        {
            shownSwitches = on;
            shownCombines = combinedNow;
            if (auto now = pictureNow(); now != picture)
                showPicture(std::move(now));
            else
                watchModes();
        }
        bool idleMoved = false, macroIdleMoved = false;
        for (auto* k : knobs())
        {
            if (k->refresh())
                k->setHelpText(k->hint());
            if (k->takeIdleChange())
            {
                const bool isMacro = std::any_of(macros.begin(), macros.end(), [k](const auto& m) { return m.get() == k; });
                (isMacro ? macroIdleMoved : idleMoved) = true;
            }
        }
        if (idleMoved)
            remake(); // an idle knob's still part is pale (D404)
        if (macroIdleMoved)
            macroPlate->remake();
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
        // U8 (WP15): each target from the routings, the largest first, "A · Ladder Cutoff +40 %": its layer, then the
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
            // a slot by its name, "A · VA 2 Detune +40 %" (0.11.0, WP34 bundle 3); else as the Matrix draws it
            const auto& tag = row.targetTag;
            const bool slot = tag.length() >= 2 && juce::String("GPIF").containsChar(tag[0]) && tag.substring(1).containsOnly("0123456789");
            auto what = slot ? row.targetName.fromFirstOccurrenceOf(dot, false, false).replace(dot, " ")
                             : (row.targetTag + " " + row.targetType + " " + row.targetSetting).trim();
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
        // solo switched (U6): the muted row darkened or lit again; solo is no setting, so no structure change tells it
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
        // the opening's line (0.9.5): on the chain's layer B row while the app waits for its first note and B is empty
        if (const bool opening = synth.openingShows() && model.layerEmpty(1); opening != openingLineShown)
        {
            openingLineShown = opening;
            openingLine.say(opening ? openingLead() + " " + openingRest() : juce::String());
            placeOpening();
            remake();
        }
        if (load.refresh())
            placeVoices();
        voices.refresh();
        const auto& view = synth.getViewState();
        if (view.lidOpen != lidShownOpen)
            showLid(view.lidOpen); // its words and width are in the lid row's kept image
        if (view.macrosShown() != macrosShownOpen)
            showMacrosButton();
        if (view.tab != tabShown) // the chain's letter of the layer in view in ink; the scope's default head and ask follow
        {
            tabShown = view.tab;
            if (scope != nullptr)
                followScopeAsk();
            remake();
        }
        if (followController()) // K10, K11: the marks and the tags are in the kept images
            remakeAll();
        lid.refresh();
        macrosButton.refresh();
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

    void PlayStrip::paintKnobStill(juce::Graphics& g, const Knob& k, juce::Point<float> origin, bool free, bool dimName, bool nameToo) const
    {
        // a knob's still part (D404: pale while idle; the drawing's free knob all of it at 40 %, its pointer too), and
        // its name where `nameToo`, in the dim lettering at full strength when idle or free (D483)
        const auto& p = skin().colours;
        const auto centre = origin + k.centre();
        const auto name = k.nameArea() + origin;
        const auto still = [&]
        {
            if (k.fader)
            {
                if (k.placement.has_value())
                    kit::drawFaderStill(g, skin(), k.placement->track + origin, k.travel.has_value() ? k.travel->mark : -1.0f);
            }
            else
            {
                kit::drawKnobStill(g, skin(), centre, k.look());
                if (k.travel.has_value() && k.travel->mark >= 0.0f)
                    kit::drawKnobMark(g, skin(), centre, k.look(), k.travel->mark);
            }
        };
        if (! k.hasSetting() || free)
        {
            g.beginTransparencyLayer(Knob::idleOpacity);
            still();
            if (! k.hasSetting() && ! k.fader)
                kit::drawKnobMoving(g, skin(), centre, { k.look().size, 0.0f, k.band, true, k.bandFrom, k.look().dial, k.look().raised });
            g.endTransparencyLayer();
        }
        else if (k.idle())
        {
            g.beginTransparencyLayer(Knob::idleOpacity);
            still();
            g.endTransparencyLayer();
        }
        else
            still();
        if (nameToo)
            letter(g, Knob::nameFont(), dimName ? p.dim : p.ink, k.name, name.getX(), name.getCentreY(), name.getWidth(), juce::Justification::centred);
    }

    void PlayStrip::paintChip(juce::Graphics& g, const Chip& c, bool silent) const
    {
        // WP29's chip(): a well, 6 round; its name in its section's colour, its second line in the well's dim; chosen,
        // filled in its colour over the well with a 2 px edge inside it and lettered in the well's ink. Crowded: its
        // short name centred, a red dot for a missing file. Its level bar's still part along its foot (WP32): the track,
        // tinted amber from -6 dB on, the -6 dB mark; silent (notes playing, the stage quiet), its words in the well's dim
        // and "Silent" on its second line, a crowded chip's bar dotted instead
        const auto& p = skin().colours;
        const auto hue = hueOf(p, c.block.colour);
        const bool isChosen = chosen == c.card;
        const auto a = c.area;
        kit::noteDrawn("chip", a, c.shown);
        g.setColour(isChosen ? p.well.interpolatedWith(hue, p.chosenFill) : p.well);
        g.fillRoundedRectangle(a, 6.0f);
        if (isChosen)
        {
            g.setColour(hue);
            g.drawRoundedRectangle(a.reduced(1.0f), 5.0f, 2.0f);
        }
        const auto ink = silent ? p.wellDim : isChosen ? p.wellInk : hue;
        // the bar's track
        const auto track = barTrackArea(a, laid.crowded);
        kit::noteDrawn("bar", track, c.card);
        if (laid.crowded && silent)
        {
            // dotted: squares as high as the bar, one bar's height apart (the drawing's dotted border)
            g.setColour(p.wellDim);
            const float side = track.getHeight();
            for (float x = track.getX(); x + side <= track.getRight() + 0.01f; x += 2.0f * side)
                g.fillRect(x, track.getY(), side, side);
            kit::noteDrawn("mark", track, "silent dots");
        }
        else
        {
            const float x6 = std::round(levels::barFraction(levels::hardDb) * track.getWidth());
            g.setColour(p.barTrack);
            g.fillRoundedRectangle(track, 1.0f);
            // from -6 dB on, the track tinted with 22 % amber over the well, round at its right end only
            juce::Path tint;
            tint.addRoundedRectangle(track.getX() + x6, track.getY(), track.getWidth() - x6, track.getHeight(), 1.0f, 1.0f, false, true, false, true);
            g.setColour(p.well.interpolatedWith(p.barAmber, barTintShare));
            g.fillPath(tint);
            if (! laid.crowded)
            {
                g.setColour(p.barMark);
                g.fillRect(track.getX() + x6, a.getY() + markTop, 1.0f, markHeight);
            }
        }
        if (laid.crowded)
        {
            letter(g, fittedTo(chipFont(), c.shown, a.getWidth() - 6.0f), ink, c.shown, a.getX() + 3.0f, a.getY() + shortNameMiddle, a.getWidth() - 6.0f, juce::Justification::centred);
            if (c.block.missing.isNotEmpty())
            {
                g.setColour(p.alarmOnDark);
                g.fillEllipse(a.getRight() - 7.0f, a.getY() + 3.0f, 4.0f, 4.0f);
                kit::noteDrawn("mark", { a.getRight() - 7.0f, a.getY() + 3.0f, 4.0f, 4.0f }, "missing");
            }
            return;
        }
        // 0.13.0 (D560): the chip keeps the size the old lettering measured; a wider name is drawn smaller to fit it
        letter(g, fittedTo(chipFont(), c.shown, a.getWidth() - 16.0f), ink, c.shown, a.getX() + 8.0f, a.getY() + chipNameMiddle, a.getWidth() - 16.0f);
        // a missing file keeps its "! Missing" in the red: it says why the stage is silent
        const auto line = silent && c.block.missing.isEmpty() ? silentWord : c.detail;
        if (line.isNotEmpty())
        {
            const auto lineInk = c.block.missing.isNotEmpty() ? p.alarmOnDark : silent ? p.wellDim : isChosen ? p.wellInk : p.wellDim;
            letter(g, chipLineFont(), lineInk, line, a.getX() + 8.0f, a.getY() + chipLineMiddle, a.getWidth() - 16.0f);
        }
    }

    void PlayStrip::paintJoin(juce::Graphics& g, const Join& j) const
    {
        // a "+" or an arrow between chips (600 12, 11 crowded; ink on Ice, dim on Fresh); "→ Out" and "A + B →" in the
        // small words, dim
        const auto& p = skin().colours;
        const auto ink = p.labelTabs ? p.ink : p.dim;
        const float middle = j.area.getCentreY();
        if (j.kind == 0 && j.text != "+") // a combine mode's word (WP34): 600 11, 10 crowded, no arrow
            letter(g, kit::cssFont(kit::Face::label, j.small ? 10.0f : 11.0f), ink, j.text, j.area.getX(), middle, j.area.getWidth(), juce::Justification::centred);
        else if (j.kind == 0)
            letter(g, kit::cssFont(kit::Face::label, j.small ? 11.0f : 12.0f), ink, j.text, j.area.getX(), middle, j.area.getWidth(), juce::Justification::centred);
        else if (j.kind == 1)
        {
            const float length = std::min(arrowLength, j.area.getWidth() - 4.0f);
            arrowAt(g, ink, j.area.getCentreX() - length * 0.5f, middle, length);
        }
        else if (j.kind == 2) // "→ Out"
        {
            arrowAt(g, p.dim, j.area.getX(), middle, arrowLength);
            letter(g, type::silk(), p.dim, j.text, j.area.getX() + arrowLength + widthOf(type::silk(), " "), middle); // the drawing's "→ Out"
        }
        else // "A + B →"
        {
            const auto words = j.text + " ";
            letter(g, type::silk(), p.dim, words, j.area.getX(), middle);
            arrowAt(g, p.dim, j.area.getX() + widthOf(type::silk(), words), middle, arrowLength);
        }
    }

    void PlayStrip::paintChain(juce::Graphics& g) const
    {
        const auto& p = skin().colours;
        const int tab = synth.getViewState().tab;
        // the layer letters, the one in view in ink (and the master's M on the crowded third line)
        for (int r = 0; r < 2; ++r)
        {
            const float y = laid.crowded ? crowdYs[static_cast<std::size_t>(r)] : (r == 0 ? rowA : rowB);
            const float h = laid.crowded ? crowdH : rowH;
            letter(g, rowLetterFont(), tab == r ? p.ink : p.dim, r == 0 ? "A" : "B", letterX, y + h * 0.5f, letterW, juce::Justification::centred);
        }
        if (laid.crowded && ! picture.effects.empty())
            letter(g, rowLetterFont(), p.dim, "M", letterX, crowdYs[2] + crowdH * 0.5f, letterW, juce::Justification::centred);
        // an empty layer: the dashed box with its words; layer B's holds the opening's words while they show (0.9.5)
        for (int r = 0; r < 2; ++r)
        {
            if (! laid.empty[static_cast<std::size_t>(r)])
                continue;
            const float y = laid.crowded ? crowdYs[static_cast<std::size_t>(r)] : (r == 0 ? rowA : rowB);
            const float h = laid.crowded ? crowdH : rowH;
            if (r == 1 && openingLineShown)
            {
                // its amber lead, then 6 after it the rest in ink, in the chip's lettering, the small words if too long
                const auto lead = openingLead(), rest = openingRest();
                auto font = chipFont();
                if (widthOf(font, lead) + 6.0f + widthOf(font, rest) > chainW)
                    font = type::silk();
                letter(g, font, p.amber, lead, chainX, y + h * 0.5f);
                letter(g, font, p.ink, rest, chainX + widthOf(font, lead) + 6.0f, y + h * 0.5f, chainW - widthOf(font, lead) - 6.0f);
                continue;
            }
            if (laid.crowded)
                continue; // the drawing's crowded lines leave an empty layer's line bare
            const juce::Rectangle<float> box { chainX, y, emptyBoxW, h };
            juce::Path edge;
            edge.addRoundedRectangle(box.reduced(0.5f), 5.5f);
            juce::Path dashed;
            const float dashes[] { 3.0f, 3.0f };
            juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
            g.setColour(p.source);
            g.fillPath(dashed);
            kit::noteDrawn("box", box, "empty");
            letter(g, chipFont(), p.ink, "+ Add a source to start Layer " + juce::String(r == 0 ? "A" : "B"), box.getX(), box.getY() + (h - 2.0f) * 0.5f,
                   box.getWidth() - 2.0f, juce::Justification::centred);
        }
        for (const auto& j : laid.joins)
            paintJoin(g, j);
        // the bracket from both rows to the master's line: M0 0 H6 V48 H0 M6 24 H12 at (bx, rowA + 20)
        if (laid.bracketX >= 0.0f && ! laid.crowded)
        {
            const float x = laid.bracketX, y = rowA + rowH * 0.5f, span = rowB - rowA;
            juce::Path bracket;
            bracket.startNewSubPath(x, y);
            bracket.lineTo(x + 6.0f, y);
            bracket.lineTo(x + 6.0f, y + span);
            bracket.lineTo(x, y + span);
            bracket.startNewSubPath(x + 6.0f, y + span * 0.5f);
            bracket.lineTo(x + 12.0f, y + span * 0.5f);
            g.setColour(p.labelTabs ? p.ink : p.dim);
            g.strokePath(bracket, juce::PathStrokeType(1.4f));
            kit::noteDrawn("mark", bracket.getBounds().expanded(0.7f), "bracket");
        }
        for (std::size_t i = 0; i < laid.chips.size(); ++i)
            paintChip(g, laid.chips[i], i < 64 && (silentShown >> i & 1u) != 0u);
        // a muted layer (U6): its row under the plate's own colour at 60 %, "Muted" under its letter (after its row on the
        // crowded lines), dim
        if (picture.muted == 0 || picture.muted == 1)
        {
            const auto m = static_cast<std::size_t>(picture.muted);
            const float y = laid.crowded ? crowdYs[m] : (m == 0 ? rowA : rowB);
            const float h = laid.crowded ? crowdH : rowH;
            if (laid.ends[m] >= 0.0f)
            {
                g.setColour(p.strip.withAlpha(0.6f));
                g.fillRect(juce::Rectangle<float>(chainX - 2.0f, y - 1.0f, laid.ends[m] - chainX + 4.0f, h + 2.0f));
            }
            const auto font = kit::cssFont(kit::Face::labelBold, 8.0f);
            if (laid.crowded)
                letter(g, font, p.dim, "Muted", std::max(laid.ends[m], chainX) + 8.0f, y + h * 0.5f);
            else
            {
                const float w = widthOf(font, "Muted");
                letter(g, font, p.dim, "Muted", std::max(plate1X + 3.0f, letterX + letterW * 0.5f - w * 0.5f), y + h * 0.5f + 13.0f);
            }
        }
    }

    void PlayStrip::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        // the top bar: the logo, the buttons, the displays' glass
        paintTitle(g, p, titleX, barMiddle);
        previous.paintStill(g, previousArea);
        next.paintStill(g, nextArea);
        prefs.paintStill(g, prefsArea());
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
        paintRule(g, 47.0f); // 0.15.0: the face from 48 (the designer's board)

        // the strip's two plates, 10 round (WP29's M.strip)
        for (const auto plate : { juce::Rectangle<float> { plate1X, stripY, plate1W, stripH }, juce::Rectangle<float> { plate2X, stripY, plate2W, stripH } })
        {
            kit::noteDrawn("strip", plate);
            g.setColour(p.strip);
            g.fillRoundedRectangle(plate, 10.0f);
        }
        paintChain(g);

        // the scope (WP32): its head, the stage in its colour (ink on Ice) and who at the right in the dim, its well and
        // dotted middle line; the trace and the line under the box are the Scope's
        {
            const auto headInk = p.labelTabs ? p.ink : scopeHue();
            letter(g, type::silk(), headInk, scopeHead(), scopeX, scopeHeadY + 7.0f, scopeHeadW);
            letter(g, type::silk(), p.dim, scopeWhoWords(), scopeX + scopeHeadW, scopeHeadY + 7.0f, scopeWhoW, juce::Justification::centredRight);
            kit::noteDrawn("screen", scopeBox, "scope");
            g.setColour(p.well);
            g.fillRoundedRectangle(scopeBox, 6.0f);
            const float dashes[] { 2.0f, 3.0f };
            g.setColour(p.wellDim.withMultipliedAlpha(0.5f));
            g.drawDashedLine({ scopeX + 4.0f, scopeBoxY + scopeBoxH * 0.5f, scopeX + scopeW - 4.0f, scopeBoxY + scopeBoxH * 0.5f }, dashes, 2, 0.6f);
        }

        // Always: its upright label (on Ice a card-coloured tab), Glide, Brightness and Space, the hairline, the faders
        {
            // 0.15.0 (the designer's board): the plate's left 22, its whole height, joined as a lane's label strip (its
            // left corners the plate's 10, its right edge square on the plate), his labelFill with the label ink
            const juce::Rectangle<float> label { alwaysX, stripY, alwaysLabelW, stripH };
            juce::Path tag;
            tag.addRoundedRectangle(label.getX(), label.getY(), label.getWidth(), label.getHeight(), 10.0f, 10.0f, true, false, true, false);
            g.setColour(p.labelFill);
            g.fillPath(tag);
            kit::noteDrawn("label", label, "Always");
            letterUpright(g, labelFont(), p.labelInk, "Always", label);
        }
        for (const auto& k : always)
            paintKnobStill(g, *k, k->getPosition().toFloat(), false, k->hasSetting() && k->idle(), true);
        g.setColour(p.fadersLine);
        g.fillRect(hairX, stripY + 10.0f, 1.0f, stripH - 20.0f); // the designer's 68, 10 in from the plate's ends
        kit::noteDrawn("rule", { hairX, stripY + 10.0f, 1.0f, stripH - 20.0f });
        // each fader's meter (WP32): its two columns beside the track, unlit, and the -6 dB mark beside the right one in
        // the ink, so amber's start is shown by place (the fills, the ticks and the top cell are the Meter's)
        for (int j = 0; j < 4; ++j)
        {
            const float x = faderX(j) + meterDx;
            g.setColour(p.meterTrack);
            for (int c = 0; c < 2; ++c)
                g.fillRect(x + meterColumnStep * static_cast<float>(c), faderTop + meterColumnTop, meterColumnW, meterColumnH);
            kit::noteDrawn("meter", { x, faderTop + meterColumnTop, meterColumnStep + meterColumnW, meterColumnH }, "columns");
            const juce::Rectangle<float> mark { faderX(j) + meterMarkDx, faderTop + static_cast<float>(meterRowOf(levels::hardDb)), meterMarkW, 1.0f };
            g.setColour(p.ink);
            g.fillRect(mark);
            kit::noteDrawn("mark", mark, "-6 dB");
        }
        for (const auto& k : faders)
            paintKnobStill(g, *k, k->getPosition().toFloat(), false, k->hasSetting() && k->idle(), true);
        // K11 (D467 B): the controller's marks over the Always knobs and the faders that hold its controls
        for (int i = 8; i < static_cast<int>(marksShown.size()); ++i)
            if (const auto& marks = marksShown[static_cast<std::size_t>(i)]; ! marks.isEmpty())
            {
                const auto o = marksOrigin(i);
                paintControllerBadges(g, skin(), o.x, o.y, marks);
            }
    }

    juce::Rectangle<float> PlayStrip::placeArea(int knob) const
    {
        // q1's lit place: the knob's x - 4, the plate's top + 3, 148 by 58, in the Macros strip
        if (knob < 1 || knob > 8 || macros[static_cast<std::size_t>(knob - 1)] == nullptr)
            return {};
        const auto at = macros[static_cast<std::size_t>(knob - 1)]->getPosition().toFloat();
        if (lidShownOpen) // WP40: the open bar's place, its own plate
            return juce::Rectangle<float>(0.0f, openPlaces.top, openPlaces.width, openPlaces.height) + at;
        return juce::Rectangle<float>(-4.0f, 11.0f, 148.0f, 58.0f) + at;
    }

    void PlayStrip::lightPlace(int knob)
    {
        const int now = juce::isPositiveAndNotGreaterThan(knob, 8) ? knob : 0;
        if (now == litPlace)
            return;
        litPlace = now;
        showPlaces();
    }

    void PlayStrip::markMacro(int knob)
    {
        const int now = juce::isPositiveAndNotGreaterThan(knob, 8) ? knob : 0;
        if (now == markedMacro)
            return;
        markedMacro = now;
        showPlaces();
    }

    void PlayStrip::showPlaces()
    {
        // each lit or marked state's still picture kept beside the plain one (WP08's showLayout): the pointer on a "+" and
        // off it, a macro selected and let go, copy kept pictures, they redraw nothing
        if (macroPlate == nullptr)
            return;
        if (litPlace == 0 && markedMacro == 0 && armedPlace == 0)
            macroPlate->showLayout("still", 4);
        else
            macroPlate->showLayout("lit " + juce::String(litPlace) + " marked " + juce::String(markedMacro) + " armed " + juce::String(armedPlace), 4);
    }

    void PlayStrip::markArmed(int knob)
    {
        const int now = juce::isPositiveAndNotGreaterThan(knob, 8) ? knob : 0;
        if (now == armedPlace)
            return;
        armedPlace = now;
        placeMacroNames(); // the handle's hint and title: "click: done", "Disarm Warmth"
        showPlaces();
    }

    bool PlayStrip::isMacroPart(const juce::Component* c) const
    {
        for (auto* at = c; at != nullptr && at != this; at = at->getParentComponent())
            for (int i = 0; i < 8; ++i)
                if (at == macros[static_cast<std::size_t>(i)].get() || at == macroNames[static_cast<std::size_t>(i)].get()
                    || at == macroHandles[static_cast<std::size_t>(i)].get())
                    return true;
        return false;
    }

    void PlayStrip::paintMacroStrip(juce::Graphics& g, const Section& section) const
    {
        // WP29's macroStrip(): the plate, 8 round, its upright label, then the eight places. WP40 (D566), the lid open:
        // the designer's Pinned bar, 88 high 10 down, its label strip 22 wide joined at its left as a lane's, a box from
        // 44 to 1258 (6 in), each place its own plate
        const auto& p = skin().colours;
        const bool bar = lidShownOpen;
        const auto& P = placesOf(bar);
        const float y = P.top;
        const juce::Rectangle<float> plate = bar ? juce::Rectangle<float> { 16.0f, pinnedBarTop, 1248.0f, barPlateHeight }
                                                 : juce::Rectangle<float> { 16.0f, y, 1248.0f, macroPlateH };
        kit::noteDrawn("strip", plate); // the open bar's too (WP40)
        // 0.13.0 (D560): the designer's grain on the Pinned strip, and its plain tag as Always's
        kit::drawLaneGround(g, skin(), plate, bar ? 10.0f : 8.0f, p.strip, section.boardOrigin());
        if (bar)
        {
            // the lanes' name strip (WP37's laneLabel): 22 wide, joined at the bar's left, its left corners the bar's
            const juce::Rectangle<float> label { 16.0f, pinnedBarTop, 22.0f, barPlateHeight };
            juce::Path tag;
            tag.addRoundedRectangle(label.getX(), label.getY(), label.getWidth(), label.getHeight(), 10.0f, 10.0f, true, false, true, false);
            g.setColour(p.labelFill);
            g.fillPath(tag);
            letterUpright(g, labelFont(), p.labelInk, "Pinned", label.withTrimmedLeft(5.0f).withWidth(12.0f));
            kit::noteDrawn("label", label, "Pinned");
            const juce::Rectangle<float> box { pinnedBoxX, pinnedBarTop + 6.0f, pinnedBoxRight - pinnedBoxX, barPlateHeight - 12.0f };
            kit::noteDrawn("pinned box", box);
        }
        else
        {
            const juce::Rectangle<float> label { 20.0f, y + 4.0f, 16.0f, macroPlateH - 8.0f };
            juce::Path tag;
            tag.addRoundedRectangle(label, 4.0f);
            kit::drawTagShadow(g, skin(), tag);
            g.setColour(p.labelFill);
            g.fillPath(tag);
            letterUpright(g, labelFont(), p.labelInk, "Pinned", label.withTrimmedLeft(2.0f).withWidth(12.0f));
        }
        for (int i = 0; i < 8; ++i)
        {
            // WP31's pinnedStrip(): the number, the knob drawn as its setting's own, the name, the value and the tag
            const auto& k = *macros[static_cast<std::size_t>(i)];
            const auto kind = static_cast<coolsynth::ui::InterfaceModel::KnobKind>(kindsShown[static_cast<std::size_t>(i)]);
            const bool free = kind == coolsynth::ui::InterfaceModel::KnobKind::free;
            const bool macro = kind == coolsynth::ui::InterfaceModel::KnobKind::macro;
            const float px = P.x(i), wx = P.text(i);
            if (bar) // WP40: each place its own plate, the small buttons' fill, 6 round
            {
                const juce::Rectangle<float> place { px, y, P.width, P.height };
                g.setColour(p.smallFill);
                g.fillRoundedRectangle(place, 6.0f);
                kit::noteDrawn("place", place, juce::String(i + 1));
            }
            // q1's lit place (0.11.0 repair): pick mode's knob, or a free "+" the pointer rests on; the ink at 10 % (Fresh),
            // 14 % (Ice), its edge 1.5 in the ink, radius 6, under the place's parts
            const bool lit = litPlace == i + 1;
            // the selected macro (after 0.11.0): its place in the macro's own colour, as the lit place in the ink
            if (markedMacro == i + 1 && ! lit)
            {
                const auto place = placeArea(i + 1);
                const auto hue = p.macro[static_cast<std::size_t>(i)];
                g.setColour(hue.withAlpha(p.light ? 0.14f : 0.10f));
                g.fillRoundedRectangle(place, 6.0f);
                g.setColour(hue);
                g.drawRoundedRectangle(place.reduced(0.75f), 5.25f, 1.5f);
                kit::noteDrawn("macro selected", place, juce::String(i + 1));
            }
            if (lit)
            {
                const auto place = placeArea(i + 1);
                g.setColour(p.ink.withAlpha(p.light ? 0.14f : 0.10f));
                g.fillRoundedRectangle(place, 6.0f);
                g.setColour(p.ink);
                g.drawRoundedRectangle(place.reduced(0.75f), 5.25f, 1.5f);
                kit::noteDrawn("pick place", place, juce::String(i + 1));
            }
            // the place's number: the lid closed at its top left; open (WP40), the designer's badge on the knob's middle,
            // 18 across in the chosen tab's colours, the digit in JetBrains Mono Medium 10
            const auto badge = [&]
            {
                const auto centre = k.getPosition().toFloat() + k.centre();
                const auto disc = juce::Rectangle<float>(18.0f, 18.0f).withCentre(centre);
                g.setColour(lit ? p.tabOnInk : p.tabOn);
                g.fillEllipse(disc);
                letter(g, kit::cssFont(kit::Face::monoBold, 10.0f), lit ? p.tabOn : p.tabOnInk, juce::String(i + 1), disc.getX(), disc.getCentreY(),
                       disc.getWidth(), juce::Justification::centred);
                kit::noteDrawn("number", disc, juce::String(i + 1));
            };
            if (! bar)
                letter(g, macroNumberFont(), lit ? p.ink : p.dim, juce::String(i + 1), px + 2.0f, y + 6.0f + 6.0f, 10.0f);
            if (free && bar)
            {
                // WP40 (D566): an empty place, the designer's dotted ring 48 round the knob's middle, 2 wide in the dim
                // ink, and its number; lit, the ring whole in the ink. No name, no "Free".
                const auto centre = k.getPosition().toFloat() + k.centre();
                const auto ring = juce::Rectangle<float>(48.0f, 48.0f).withCentre(centre).reduced(1.0f);
                kit::noteDrawn("free ring", ring);
                g.setColour(lit ? p.ink : p.dim);
                if (lit)
                    g.drawEllipse(ring, 2.0f);
                else
                {
                    juce::Path edge, dotted;
                    edge.addEllipse(ring);
                    const float dashes[] { 0.01f, 4.0f };
                    juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createDashedStroke(dotted, edge, dashes, 2);
                    g.fillPath(dotted);
                }
                badge();
                continue;
            }
            if (free)
            {
                // a free 1 to 4: a dashed ring of 30 with "+", and "Free", both dim; lit, the ring whole and all in the ink
                const auto centre = k.getPosition().toFloat() + k.centre();
                const auto ring = juce::Rectangle<float>(30.0f, 30.0f).withCentre(centre).reduced(0.75f);
                kit::noteDrawn("free ring", ring);
                const auto ink = lit ? p.ink : p.dim;
                g.setColour(ink);
                if (lit)
                    g.drawEllipse(ring, 1.5f);
                else
                {
                    juce::Path edge, dashed;
                    edge.addEllipse(ring);
                    const float dashes[] { 3.0f, 3.0f };
                    juce::PathStrokeType(1.5f).createDashedStroke(dashed, edge, dashes, 2);
                    g.fillPath(dashed);
                }
                const float arm = 5.0f;
                g.fillRect(juce::Rectangle<float>(2.0f * arm, 1.6f).withCentre(centre));
                g.fillRect(juce::Rectangle<float>(1.6f, 2.0f * arm).withCentre(centre));
                letter(g, macroNameFont(), ink, k.name, wx, y + 10.0f + 7.0f, macroPlace - 58.0f);
                continue;
            }
            paintKnobStill(g, k, k.getPosition().toFloat(), false, false, false);
            if (bar)
                badge();
            if (macro) // the handle (q14 A, was D420's grip of dots), a macro's only
                paintHandle(g, i);
            const bool dimName = k.hasSetting() && k.idle();
            const float nx = wx + (macro && ! bar ? handleSize + handleToName : 0.0f); // WP40: the open bar's handle is on the value's line
            letter(g, macroNameFont(), dimName ? p.dim : p.ink, k.lettered.isNotEmpty() ? k.lettered : k.name, nx, y + P.nameTop + P.nameHeight * 0.5f,
                   P.room() - (nx - wx)); // WP37: "Oct", "Res" on a pin under its setting's name
            // its tag at y 40, 15 high, at most 94 wide, words 5 in (WP31 "The tags"): a pin's words in its section's
            // colour on the well, Fresh with an edge in it; a macro's in the well's ink, a neutral edge; a default's
            // "Default" in the dim ink on no fill, a dashed edge
            // armed (WP35): "Armed" in its place, on the macro's colour, lettered as the handle's arrows, Ice's edge the ink
            const bool armed = macro && armedPlace == i + 1;
            auto tagWords = armed ? juce::String("Armed") : macroTags[static_cast<std::size_t>(i)];
            // WP40: the open bar's place has 72 for the words; a macro's "Macro · 3 settings" is "Macro · 3" there
            if (bar && macro && ! armed && std::ceil(widthOf(macroTagFont(), tagWords)) + 12.0f > P.room())
                tagWords = tagWords.upToLastOccurrenceOf(" setting", false, false);
            if (const auto tag = tagWords; tag.isNotEmpty())
            {
                const auto font = macroTagFont();
                const float room = P.room(); // WP40: the open bar's tag over the name, 14 high (the designer's)
                const juce::Rectangle<float> box { wx, y + P.tagTop, std::min(room, std::ceil(widthOf(font, tag)) + 12.0f), P.tagHeight };
                kit::noteDrawn(armed ? "tag armed" : "tag", box, tag);
                const auto inner = box.reduced(0.5f);
                if (armed)
                {
                    const auto hue = p.macro[static_cast<std::size_t>(i)];
                    g.setColour(hue);
                    g.fillRoundedRectangle(box, 3.0f);
                    g.setColour(p.light ? p.ink : hue);
                    g.drawRoundedRectangle(inner, 3.0f, 1.0f);
                    letter(g, font, p.light ? juce::Colours::white : p.desk, tag, box.getX() + 5.0f, box.getCentreY(), box.getWidth() - 10.0f);
                }
                else if (kind == coolsynth::ui::InterfaceModel::KnobKind::defaultPin)
                {
                    juce::Path edge, dashed;
                    edge.addRoundedRectangle(inner, 3.0f);
                    const float dashes[] { 3.0f, 2.0f };
                    juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
                    g.setColour(p.dim);
                    g.fillPath(dashed);
                    letter(g, font, p.dim, tag, box.getX() + 5.0f, box.getCentreY(), box.getWidth() - 10.0f);
                }
                else
                {
                    const auto hue = tagHues[static_cast<std::size_t>(i)];
                    g.setColour(p.well);
                    g.fillRoundedRectangle(box, 3.0f);
                    const auto edge = macro ? (p.labelTabs ? p.well : p.dim) : (p.labelTabs ? p.well : hue);
                    g.setColour(edge);
                    g.drawRoundedRectangle(inner, 3.0f, 1.0f);
                    const auto ink = macro ? p.wellInk : hue;
                    letter(g, font, ink, tag, box.getX() + 5.0f, box.getCentreY(), box.getWidth() - 10.0f);
                }
            }
            if (const auto& marks = marksShown[static_cast<std::size_t>(i)]; ! marks.isEmpty())
            {
                const auto o = marksOrigin(i);
                paintControllerBadges(g, skin(), o.x, o.y, marks);
            }
        }
    }
}
