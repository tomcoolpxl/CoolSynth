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
#include "ui/kit/BarDraw.h"
#include "ui/kit/TopCard.h"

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
        // (TODO 66: sized from the lettering drawn, no longer the old lettering's measure); the title 16 to 183 (D606).
        constexpr float barTop = 10.0f, barHeight = 28.0f, barMiddle = barTop + barHeight * 0.5f, inBar = barMiddle - barTop;
        // 0.25.0 (D604, the designer's header: 10 16 of padding, 10 apart, his word mark 167 wide and 8 after it): the
        // row after the logo starts at 201; TAP (the app only), the tempo, Undo and Redo joined 1 apart (28 square
        // each), then the Arp button (the owner's pick: right of Redo). At the right the voices and CPU, Panic and the
        // gear, 28 square at 1264.
        // 0.33.0 (D653): the navigation stands there now; the row starts 10 after its last recess (PlayStrip::setNavigation)
        constexpr float tempoWidth = 85.0f, barGap = 10.0f, iconCap = 28.0f, joinGap = 1.0f;
        float capWidth(const juce::String& words, bool lens = false) { return std::ceil(widthOf(type::cap(), words) + 24.0f + (lens ? 14.0f : 0.0f)); }
        // the Arp button, its lamp in it (WP10 chunk 7; 0.25.0 the top bar's .hb with his lamp 15 in): it switches the
        // arp the Arp and Chord box edits
        float arpWidth()
        {
            static const float w = capWidth("Arp", true);
            return w;
        }
        juce::Rectangle<float> prefsArea() { return { 1264.0f - iconCap, barTop, iconCap, barHeight }; } // the gear
        // TAP (0.9.5, D474 A, WP19 Part 2): its cap the bar's gap before the tempo, in the app only; what follows it then
        // stands its room and gap further right
        float tapWidth()
        {
            static const float w = capWidth("TAP");
            return w;
        }
        juce::Rectangle<float> tapArea(float start) { return { start, barTop, tapWidth(), barHeight }; }
        juce::Rectangle<float> tempoArea(bool tap, float start) { return { tap ? tapArea(start).getRight() + barGap : start, barTop, tempoWidth, barHeight }; }
        juce::Rectangle<float> undoArea(bool tap, float start) { return { tempoArea(tap, start).getRight() + barGap, barTop, iconCap, barHeight }; }
        juce::Rectangle<float> redoArea(bool tap, float start) { return undoArea(tap, start).translated(iconCap + joinGap, 0.0f); }
        juce::Rectangle<float> arpArea(bool tap, float start) { return { redoArea(tap, start).getRight() + barGap, barTop, arpWidth(), barHeight }; }

        // Panic (D404): the top bar's button, the bar's gap before the gear. The load's room is as wide as "CPU 100%",
        // its widest, and its reading stands at the room's right, so the gap before Panic stays 10 at every reading
        // (D406). Measured at first use, when the fonts are there.
        float panicWidth()
        {
            static const float w = capWidth("Panic");
            return w;
        }
        juce::Rectangle<float> panicArea() { return { prefsArea().getX() - barGap - panicWidth(), barTop, panicWidth(), barHeight }; }
        juce::Rectangle<float> loadArea()
        {
            static const float w = std::ceil(widthOf(type::silk(), "CPU 100%")); // its lettering, Inter 500 10
            return { panicArea().getX() - barGap - w, barTop, w, barHeight };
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
        // The bar's middle and right plates (0.25.0, D604; topLayout's plates, in the board's pixels), their parts 28 high
        // 5 in. The middle: the dark group of ‹ (28), the sound's name (270) and › (28), 1 apart; 8 after it Save and
        // Revert joined, 1 apart, each its words (Inter 11 SemiBold: 26.4 and 34.9) and 12 each side. The right: his eye
        // 5 further in, 18 by 12; 8 after it Controls, Play, Editor, Keys joined, 1 apart, each its words (45.4, 22.8,
        // 31.4, 26.8) and 12 each side. topLayout's middlePlateWidth and rightPlateWidth are these sums.
        // 0.33.0 (D656, the drawing name-place-2026-12-22 part D): the sound's block under the faders' plate, its width and
        // edges; the name box its first line (the whole width); its second ‹ and › (28 each), Init, Save and Revert (their
        // words in Inter 600 11 and 12 each side), spread from end to end. All in the name box's dark face (the lead's
        // call for 0.33.0, TODO.md), light words, no edge.
        // 0.34.0 (D667, the drawing low-row-2-2026-12-23, lr2.css): the low row, 28 high. From the right: Init | Save |
        // Revert, one dark block (the unit's face, rounded outer corners only, 1 px of the card's ground between the
        // segments, Inter 600 12 in the light ink, 12 each side; Save's lamp 6 across, 6 before its word), its right edge
        // the faders' plate's; 12 before it the sound's unit, ‹ (28) | the name with its ▾ | › (28), its left edge the
        // scope's; Brightness and Space in the room left of it.
        constexpr float arrowWidth = 28.0f, hairLine = 1.0f;
        constexpr float segmentPad = 12.0f, saveLampSize = 6.0f, saveLampGap = 6.0f;
        constexpr float saveLampRoom = saveLampSize + saveLampGap;
        juce::Font rowWordFont() { return type::capBig(); }                                  // Inter 600 12
        juce::Font arrowFont() { return kit::cssFont(kit::Face::labelBold, 15.0f); }        // the unit's ‹ › (15 px)
        // the name in its box: Mono 12 from 10 in, his ▾ (18, a triangle 7.2 wide) 10 from the right, 8 after the name
        constexpr float nameInset = 10.0f, nameArrowEm = 18.0f, nameArrowGap = 8.0f;
        /** The block's three segments' widths, Init, Save (with its lamp) and Revert: their words and 12 each side. */
        const std::array<float, 3>& blockWidths()
        {
            static const std::array<float, 3> widths { std::ceil(widthOf(rowWordFont(), "Init") + 2.0f * segmentPad),
                                                       std::ceil(widthOf(rowWordFont(), "Save") + saveLampRoom + 2.0f * segmentPad),
                                                       std::ceil(widthOf(rowWordFont(), "Revert") + 2.0f * segmentPad) };
            return widths;
        }
        /** The block, its right edge the faders' plate's. */
        juce::Rectangle<float> blockArea()
        {
            const auto& w = blockWidths();
            const float width = w[0] + w[1] + w[2] + 2.0f * hairLine;
            const auto row = topLayout::soundRow();
            return { row.getRight() - width, row.getY(), width, row.getHeight() };
        }
        juce::Rectangle<float> blockSegment(int i)
        {
            const auto& w = blockWidths();
            float x = blockArea().getX();
            for (int k = 0; k < i; ++k)
                x += w[static_cast<std::size_t>(k)] + hairLine;
            return { x, topLayout::lowRowTop, w[static_cast<std::size_t>(i)], topLayout::lowRowHeight };
        }
        /** The sound's unit: from the scope's left edge to 12 before the block. */
        juce::Rectangle<float> unitArea()
        {
            const float x = topLayout::scopeLeft();
            return { x, topLayout::lowRowTop, blockArea().getX() - topLayout::lowRowGap - x, topLayout::lowRowHeight };
        }
        juce::Rectangle<float> previousArea() { return unitArea().withWidth(arrowWidth); }
        juce::Rectangle<float> nameArea() { return unitArea().withTrimmedLeft(arrowWidth + hairLine).withTrimmedRight(arrowWidth + hairLine); }
        juce::Rectangle<float> nextArea() { return unitArea().withTrimmedLeft(unitArea().getWidth() - arrowWidth); }
        juce::Rectangle<float> initArea() { return blockSegment(0); }
        juce::Rectangle<float> saveArea() { return blockSegment(1); }
        juce::Rectangle<float> revertArea() { return blockSegment(2); }
        /** The name as its box shows it, "(edited)" left off: whole, or shortened with an ellipsis so that "(edited)"
            stays after it (D656). */
        juce::String shownName(const juce::String& text, const juce::Font& font, int boxWidth)
        {
            const bool edited = text.endsWith(editedWords);
            auto plain = edited ? text.dropLastCharacters(editedWords.length()) : text;
            const float room = static_cast<float>(boxWidth) - 2.0f * nameInset - 0.4f * nameArrowEm - nameArrowGap - (edited ? widthOf(font, editedWords) : 0.0f);
            if (widthOf(font, plain) <= room)
                return plain;
            const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));
            while (plain.isNotEmpty() && widthOf(font, plain.trimEnd() + ellipsis) > room)
                plain = plain.dropLastCharacters(1);
            return plain.trimEnd() + ellipsis;
        }
        // The top card (0.25.0, D604: the designer's "Consolidate master stuff", topLayout). The chain plate (22 to 1000,
        // 64 to 191) has his padding of 10 and 12: the chain from 34, the scope 180 wide ending 12 in (808 to 988), 14
        // after the chain. The rows A and B 42 high, 10 apart, centred in the plate (80 and 132); the scope's box as high
        // as both (80 to 174, his 94). Each row: its letter in 12, 4, then each chip after a link (a chevron in 12 with
        // 4 each side; a bridge across the same room)
        const juce::Rectangle<float> chainPlate = topLayout::chainPlate(), fadersPlate = topLayout::fadersPlate();
        constexpr float rowH = 42.0f, rowGap = 10.0f;
        const float rowA = std::floor(chainPlate.getCentreY() - rowH - rowGap * 0.5f), rowB = rowA + rowH + rowGap;
        constexpr float scopeW = 180.0f, scopeBoxH = rowH * 2.0f + rowGap;
        const float scopeX = chainPlate.getRight() - 12.0f - scopeW, scopeBoxY = rowA;
        const float chainX = chainPlate.getX() + 12.0f; // the chain's left; it ends 14 before the scope
        const float chainEnd = scopeX - 14.0f;          // his rows' column ends there (his gap of 14 before the scope)
        const float letterX = chainX;
        // 0.32.0 (D647, the drawing's M.letter 26): the row's letter a button 20 wide, 6 before the first tile
        constexpr float letterW = 20.0f, linkGap = 4.0f, linkMark = 12.0f, emptyBoxW = 300.0f;
        constexpr float bracketGap = 3.0f, bracketW = 9.0f;
        // 0.32.0: at the floor the links narrow from 20 to 10; a link with a mode flag stays 16; one layer's master
        // effects follow its row after an upright mark 12 wide
        constexpr float narrowLink = 10.0f, flagLink = 16.0f, masterMarkW = 12.0f;
        const float chipsX = letterX + letterW + 6.0f; // the first chip, after the row's letter (64)
        constexpr float leastChip = 32.0f;             // a narrowed chip's least width: three letters inside its edge and padding
        constexpr float narrowChip = 70.0f;            // a chip this wide or narrower pads 3, not 8, and centres its name
        const juce::Rectangle<float> scopeBox { scopeX, scopeBoxY, scopeW, scopeBoxH };
        // the trace (his path 1.8 wide over a stretched 240 by 50): the 192 columns over the box's 176 from 2 in, 1.6 wide
        constexpr float scopeTraceWidth = 1.6f;
        // the padlock (his button): 18 square, 4 round, 4 in from the box's top left; "Locked to ..." 27 in, 18 high
        const juce::Rectangle<float> lockArea { scopeX + 4.0f, scopeBoxY + 4.0f, 18.0f, 18.0f };
        // The faders plate (his 252, padding 0 12): four columns of 48, the space between them alike; each its fader's
        // box (22 by 91, the groove 4 by 79 at 9 and 6 in it) 5 in, its meter window (11 by 91) 5 after it, the value 3
        // under them, 13 high (JetBrains Mono 10's line); the column, 107 high, centred in the plate
        constexpr float faderColumnW = 48.0f, faderBoxW = 22.0f, faderBoxH = 91.0f, meterWindowW = 11.0f, faderValueH = 13.0f;
        float faderColumnX(int i)
        {
            const float inside = topLayout::fadersWidth - 24.0f;
            return fadersPlate.getX() + 12.0f + (inside - 4.0f * faderColumnW) / 3.0f * static_cast<float>(i) + faderColumnW * static_cast<float>(i);
        }
        const float faderTop = std::round(fadersPlate.getCentreY() - (faderBoxH + 3.0f + faderValueH) * 0.5f);
        juce::Rectangle<float> meterWindowOf(int i) { return { faderColumnX(i) + 5.0f + faderBoxW + 5.0f, faderTop, meterWindowW, faderBoxH }; }
        // 0.34.0 (D667, lr2.css cs-slider.hs): Brightness and Space lying in the low row, each as wide as the other (the
        // sliders' room less their 24 between, halved): its name at its left (Inter 600 12), 8 after it the travel (22
        // high, the groove 4 at 9, 6 in from each end; a centre tick 1.5 wide from 3 to 19 in the ink at .55), its value
        // at its right (JetBrains Mono 10, 40 wide, right-aligned); one travel for both, the slider less the longer name,
        // the value and 16
        constexpr float sliderH = 22.0f, sliderNameToTravel = 8.0f, sliderValueW = 40.0f, sliderTickW = 1.5f, sliderTickInset = 3.0f;
        // 0.34.0 (one-layer-row-2-2026-12-23 variant K, olr2.css .lgrid, .ski, .skt): a grid cell 28 high; its knob the
        // panel's drawn at 22 (cs-knob.sk: the 30 knob at .73334), 6 in from the cell's left edge on the line's middle; 5
        // after it the name over the value, two lines of 12 (10 px: the knobs' name type and mono), the pair on the
        // line's middle (2 to 14, 14 to 26). More: its › 22 wide in the knob's place (600 16), "More" on the name's line
        constexpr float rowDial = 22.0f, rowKnobInset = 6.0f, rowTextGap = 5.0f, rowTextX = rowKnobInset + rowDial + rowTextGap; // 33
        constexpr float lowRowLineMiddle = 14.0f, rowWordLine = 12.0f, rowNameMiddle = lowRowLineMiddle - rowWordLine * 0.5f,      // 8
                        rowValueTop = lowRowLineMiddle;                                                                              // 14 to 26
        /** The one-layer row's settings after Brightness and Space, in the grid's order (line one: Glide to Voices; line two:
            Bend to Unison, More in the last cell): its MCP name after "row.", its name, its setting's family and field, and
            the second name the Layer lane gives it with two layers (empty: none). */
        struct RowSetting
        {
            const char* mcp;
            const char* name;
            char family; // 'v' voice, 'm' mix, 'p' play
            const char* field;
            const char* alias;
        };
        const std::array<RowSetting, PlayStrip::rowKnobCount> rowSettings {{
            { "glide", "Glide", 'v', "glide", "glide" },
            { "pan", "Pan", 'm', "pan", "" },
            { "transpose", "Transpose", 'm', "transpose", "" },
            { "fine", "Fine", 'm', "fine", "" },
            { "mode", "Mode", 'p', "mode", "closed.voices.mode" },
            { "voices", "Voices", 'p', "voices", "closed.voices.voices" },
            { "bend", "Bend", 'p', "bendRange", "closed.voices.bend" },
            { "glideMode", "Glide mode", 'v', "glideMode", "" },
            { "priority", "Priority", 'p', "priority", "" },
            { "accent", "Accent", 'v', "accent", "closed.voices.accent" },
            { "threshold", "Threshold", 'v', "accentThreshold", "closed.voices.threshold" },
            { "slide", "Slide", 'v', "slide", "closed.voices.slide" },
            { "unison", "Unison", 'p', "unison", "" },
        }};
        juce::String rowSettingId(const RowSetting& s)
        {
            namespace pv = coolsynth::parameters::v3;
            return s.family == 'v' ? pv::voiceParameterId(pv::Part::a, s.field) : s.family == 'm' ? pv::mixParameterId(pv::Part::a, s.field)
                                                                                                    : pv::playParameterId(pv::Part::a, s.field);
        }
        /** A choice's, a switch's or a whole number's stops (as the rack's knobs and the Arp's have them, WP06). */
        int rowStopsOf(const juce::RangedAudioParameter& p)
        {
            if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&p))
                return choice->choices.size();
            if (dynamic_cast<const juce::AudioParameterBool*>(&p) != nullptr)
                return 2;
            if (auto* integer = dynamic_cast<const juce::AudioParameterInt*>(&p))
                return integer->getRange().getLength() + 1;
            return 0;
        }
        /** A setting as far below 0 as above (Pan, Transpose, Fine) starts its band at its 0 (his from="middle"). */
        float rowBandFromOf(const juce::RangedAudioParameter& p)
        {
            const auto range = p.getNormalisableRange();
            const bool even = range.start < 0.0f && range.end > 0.0f && std::abs(range.start + range.end) <= 1.0e-4f * (range.end - range.start);
            return even ? range.convertTo0to1(0.0f) : 0.0f;
        }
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
        // 0.25.0 (D604, the designer's newest page, line 170 to 188): no label strip; his card alone, 10 down, on his
        // content's width (20 to 1260, 10 to 86: his .lane holds the .card with no margin, so no inset and no grained
        // plate round it), 8 round, 6 of padding round eight places 6 apart: 148 by 64 at 16, from 26 on 154.25 (his
        // 1228 of room less 7 gaps, by 8; whole pixels), each 8 round in his place colour. In a place (his padding 8 10 8
        // 12, 9 apart): the knob's ring 48 at 12 (its middle 36 in), the words from 69 to 10 from the right, their column
        // centred: the tag at 9 (14 high), the name at 28 (14), the value at 42 (13); the x 16 square 3 from the right
        // and the foot.
        struct PinPlaces
        {
            float top, height, x0, pitch, width, centreX, dial, textX, nameTop, nameHeight, valueTop, valueHeight, tagTop, tagHeight, handleTop, pickSize,
                rightPad;
            [[nodiscard]] float x(int i) const { return std::round(x0 + pitch * static_cast<float>(i)); }
            [[nodiscard]] float text(int i) const { return x(i) + textX; }
            [[nodiscard]] float room() const { return width - textX - rightPad; } // a name's or a tag's most width
        };
        constexpr PinPlaces closedPlaces { macroPlateTop, macroPlateH, macroX0, macroPlace, macroPlace - 2.0f, 24.0f, 48.0f, 52.0f, 10.0f, 14.0f, 25.0f, 13.0f, 40.0f, 15.0f, 9.0f, 32.0f, 4.0f };
        // 0.34.0 (D666, the drawing layer-lane-height-2026-12-23's cs-panel.tight): the row 68 high, 8 under the card, its
        // places 60 high 4 in (12 down), the knob's drawn parts 56 on the place's middle (2 from its top and foot); the
        // words' column 2 higher on the place's middle: the tag at 7, the name at 26, the value at 40; no word smaller
        constexpr PinPlaces openPlaces { static_cast<float>(topLayout::sectionGap) + 4.0f, static_cast<float>(topLayout::pinnedPlaceHeight), 26.0f, 154.25f,
                                         148.0f, 36.0f, 48.0f, 69.0f, 26.0f, 14.0f, 40.0f, 13.0f, 7.0f, 14.0f, 25.0f, 48.0f, 10.0f };
        constexpr float pinnedBarTop = static_cast<float>(topLayout::sectionGap), barPlateHeight = static_cast<float>(topLayout::pinnedLaneHeight);
        constexpr float placeCorner = 8.0f, crossSize = 16.0f, crossInset = 3.0f;
        const PinPlaces& placesOf(bool open) { return open ? openPlaces : closedPlaces; }
        // WP42 (0.18.0): the designer's closed lid has the open lid's Pinned bar; the strip's places are kept for the record
        constexpr bool barShown = true;

        /** A Pinned knob in its place for the face: its box the place, its dial, its name and value lines. */
        void placePinKnob(coolsynth::controls::Knob& knob, int i, bool open)
        {
            const auto& P = placesOf(open);
            knob.dial = P.dial;
            knob.setBounds(juce::Rectangle<float> { P.x(i), 0.0f, P.width, P.top + P.height }.getSmallestIntegerContainer());
            coolsynth::controls::Knob::Placement at;
            at.centre = { P.centreX, P.top + P.height * 0.5f };
            at.name = { P.textX + (open ? 0.0f : 8.0f), P.top + P.nameTop, P.width - P.textX - (open ? P.rightPad : 8.0f), P.nameHeight };
            at.number = { P.textX, P.top + P.valueTop, 60.0f, P.valueHeight }; // 0.25.0: 60, clear of the x and a macro's handle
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

        juce::Font chipFont() { return kit::cssFont(kit::Face::labelBold, 10.0f); } // 0.25.0 (D604): his Inter SemiBold 10
        juce::Font bridgeFont() { return kit::cssFont(kit::Face::labelBold, 9.0f); }    // the mode's word on a bridge
        juce::Font plusFont() { return kit::cssFont(kit::Face::labelBold, 14.0f); }     // D605: the "+" of a plain pair (sources.html, 600 14)
        juce::Font labelFont() { return kit::cssFont(kit::Face::labelBold, 10.0f); }
        juce::Font macroNameFont() { return type::capBig(); }
        juce::Font macroTagFont() { return kit::cssFont(kit::Face::labelBold, 9.0f); }
        juce::Font macroNumberFont() { return kit::cssFont(kit::Face::mono, 9.0f); }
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

        /** A chip's lettering colour (0.25.0, D604): the section's hue; the Amp's the well's ink, as his #dfe7eb. */
        juce::Colour chipHueOf(const kit::Palette& p, int family) { return family == 3 ? p.wellInk : hueOf(p, family); }

        /** The title (0.25.0, D606): the designer's own picture of the word (kit::drawTitle), at his place and size. His
            page lays it as an svg 167 by 23 at the header's padding (x 16), vertically centred in the 48 high bar (y 12.5),
            8 before the tempo, its viewBox 42 203 654 90 on a 720 wide page: 84 406 1308 180 in his 1440 by 1080 picture.
            The kept file is that picture cropped at 91 426, 1260 by 154 (the word at 99 434 to 1342 571, 8 around it), so
            drawn at 16 + 7 s, 12.5 + 20 s, 1260 s by 154 s, s = 167 / 1308 (the svg's own fit; 23 / 180 differs by 0.1 %).
            The word itself, for the drawn list and the overlap checks: 99 434, 1244 by 138 of the picture. */
        void paintTitle(juce::Graphics& g)
        {
            constexpr float s = 167.0f / 1308.0f, boxX = 16.0f, boxY = 12.5f + (23.0f - 180.0f * s) * 0.5f;
            const juce::Rectangle<float> picture(boxX + 7.0f * s, boxY + 20.0f * s, 1260.0f * s, 154.0f * s);
            kit::noteDrawn("text", { boxX + 15.0f * s, boxY + 28.0f * s, 1244.0f * s, 138.0f * s }, "COOLSYNTH");
            kit::drawTitle(g, picture);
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
        // The four faders' meters (0.25.0, D604: the designer's window, 11 by 91, its edge 1 and padding 1): two bars 3
        // wide, 1 apart, over the window's inside 87 high (-60 to 0 dB straight, about 1.45 pixels a dB), filled from the
        // foot in one colour (Volume's green, the others' grey), a 1 px peak mark each. They rise at once and fall 20 dB
        // in 1.7 s (the IEC 60268-10 Type I return, LevelBar's), the mark held 1 s.
        constexpr float meterInset = 2.0f, meterColumnW = 3.0f, meterColumnStep = 4.0f, meterTickH = 1.0f;
        constexpr float meterColumnTop = 0.0f, meterColumnH = faderBoxH - 2.0f * meterInset;
        /** A level's height up a meter, in the meter's own rows (0 the bars' top): whole pixels. */
        int meterRowOf(float db) { return juce::roundToInt(meterColumnTop + meterColumnH * (1.0f - levels::meterFraction(db))); }

        // The designer's chip (0.25.0, D604): 42 high, 6 round, a 2 px edge (in the hue when chosen, else none), padding 7
        // and 8 a side (3 a side with more than seven chips in a row); its one line of 12 (Inter SemiBold 10 in its hue)
        // at the top, the bar 4 high at the foot (29 to 33), 2 round; the peak mark 2 wide standing 1 past the bar
        constexpr float chipEdge = 2.0f, chipPadTop = 7.0f, chipLineH = 12.0f, chipBarHeight = 4.0f, tickWidth = 2.0f;
        constexpr float chipNameMiddle = chipEdge + chipPadTop + chipLineH * 0.5f;
        constexpr float chipBarTop = rowH - chipEdge - chipPadTop - chipBarHeight;
        /** A tile's bar from its own top: at its foot whatever its height (0.32.0: a one-layer tile is 94 high). */
        float chipBarTopOf(float tileHeight) { return tileHeight - chipEdge - chipPadTop - chipBarHeight; }
        // 0.32.0 (D647, the drawing's tile): from the middle step on, the lamp 6 across at 6, 9 and the name from 16; the
        // largest step's picture 26 high from 24, the value's name at 54 (Inter 9) and the value at 65 (Mono 10)
        constexpr float tileLampX = 6.0f, tileLampY = 9.0f, tileLampSize = 6.0f, tileNameX = 16.0f;
        constexpr float tilePictureTop = 24.0f, tilePictureH = 26.0f, tileValueNameY = 54.0f, tileValueY = 65.0f;
        // 0.34.0 (D666, low-row-2026-12-23 part 1): a tall tile under 76 wide: the picture from 8 (26 high, 50 with no
        // value), the name's line 38 to 50 (63 to 75 with no value: 29 or 54 under the usual 9 to 21), the lamp on the
        // name's middle (3 lower than on the usual line)
        constexpr float tallPictureTop = 8.0f, tallPictureHNoValue = 50.0f, tallNameDown = 29.0f, tallNameDownNoValue = 54.0f, tallLampDown = 3.0f;
        /** A chip's padding a side: his 8, or 3 once the chips narrow under 70 (his tight(): more than seven a row). */
        float chipPadOf(float chipWidth) { return chipWidth > narrowChip ? 8.0f : 3.0f; }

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

    /** A fader's meter (0.10.2, WP32; Volume's the "Out" meter of 0.10.0; 0.25.0, D604: in the designer's window beside
        the fader): two bars 3 wide, 1 apart, the window's inside high, -60 to 0 dB straight, each filled from its foot
        in one colour (Volume's green, the others' grey) with its peak mark held a second. The lamp is kept as before
        (Volume: a clip of the output's soft clip held 1.5 s, "Clip" in Volume's value line; the others: a level over
        0 dBFS held 1.5 s) for the hint line and read_screen; the designer's meter draws no cell for it. The window is in
        the strip's kept image; this paints the bars and the marks, only when one of them moved a pixel (WP32 "What
        redraws each frame"). */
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
                    d.tickTop[c] = std::max(0, meterRowOf(std::min(columns[c].peakDb(), levels::meterHighDb)) - 1);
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
                strip.faders[3]->setAlarmWords(lit ? juce::String(levels::clipWords) : juce::String()); // Volume's value line
            lampLit = lit;
            showHint();
            if (const auto now_ = drawnNow(); ! (now_ == drawnAs))
            {
                drawnAs = now_;
                strip.repaints().ask(*this);
            }
        }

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
            // his bars: Volume's #19d3a2, the others' #9fb0ba, 0.5 round; the peak mark 1 px in #f4f8fa
            const auto& p = strip.skin().colours;
            const auto c = kit::topCard::coloursOf(p);
            const int foot = juce::roundToInt(meterColumnTop + meterColumnH);
            for (std::size_t col = 0; col < 2; ++col)
            {
                const float x = meterColumnStep * static_cast<float>(col);
                if (const int top = drawnAs.fillTop[col]; top >= 0)
                {
                    g.setColour(volume() ? p.volumeFill : c.meterFill);
                    g.fillRoundedRectangle(x, static_cast<float>(top), meterColumnW, static_cast<float>(foot - top), 0.5f);
                    kit::noteDrawn("meter", { x, static_cast<float>(top), meterColumnW, static_cast<float>(foot - top) }, "fill");
                }
                if (const int tick = drawnAs.tickTop[col]; tick >= 0)
                {
                    g.setColour(c.meterPeak);
                    g.fillRect(x, static_cast<float>(tick), meterColumnW, meterTickH);
                    kit::noteDrawn("mark", { x, static_cast<float>(tick), meterColumnW, meterTickH }, "peak tick");
                }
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
            static const char* const faderNames[] { "Layer A", "Layer B", "FX Mix", "Volume" }; // WP37: the third a send; 0.34.0 (D664): FX Mix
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
        amber past -6 dB (0.25.0: all of it), and the peak tick. A click shows its stage on the scope and makes its card the card in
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
            const float end = levels::barFraction(bar.levelDb()) * w;
            // a muted layer's row lies under the plate's colour at 60 % in the kept image (U6): its bar's parts the same
            const bool muted = chip.row == strip.picture.muted;
            const auto ink = [&](juce::Colour c) { return muted ? c.interpolatedWith(p.strip, 0.6f) : c; };
            // 0.25.0 (D604): the designer's fill, 2 round, grey (levelFill), all of it amber past -6 dB (his 78 %)
            if (end > 0.0f)
            {
                g.setColour(ink(bar.state() == LevelBar::State::hard ? p.barAmber : p.levelFill));
                g.fillRoundedRectangle(track.getX(), track.getY(), end, h, std::min(2.0f, end * 0.5f));
            }
            // the peak held: 2 wide, standing 1 past the bar above and below, white
            if (bar.peakDb() > levels::barLowDb)
            {
                const float at = levels::barFraction(bar.peakDb()) * w;
                g.setColour(ink(p.barTick));
                g.fillRect(track.getX() + at - tickWidth * 0.5f, track.getY() - 1.0f, tickWidth, h + 2.0f);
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
            words << ", lettered " << chip.shown; // 0.25.0: one line, "Ladder · LP12", narrowed "Ldr"
            // 0.32.0 (D647): the tile's size and step, and at the largest its main value
            static const char* const steps[] { "smallest (short name, bar)", "middle (lamp, name, bar)", "largest (lamp, name, picture, main value, bar)" };
            words << ", tile " << juce::String(juce::roundToInt(chip.area.getWidth())) << " by " << juce::String(juce::roundToInt(chip.area.getHeight()))
                  << ", " << steps[juce::jlimit(0, 2, chip.step)];
            if (chip.step == 2 && b.value.isNotEmpty())
                words << ", " << b.valueName << " " << b.value;
            if (strip.rowDimmed(chip.row))
                words << ", at half strength (layer " << (strip.pickedShown == 0 ? "A" : "B") << " picked)";
            if (b.missing.isNotEmpty()) // K15; 0.25.0 (D604): the designer's red dot at the chip's top right, no word
                words << ", a red dot at its top right, " << b.missing << " (file missing)";
            if (chip.row == strip.picture.muted)
                words << ", muted (layer " << (chip.row == 0 ? "B" : "A") << " solo)";
            if (strip.chosen == chip.card)
                words << (strip.lockedScope && strip.lockedCard != chip.card ? ", chosen (the scope stays on its lock)" : ", chosen: the scope shows it");
            else if (strip.lockedScope && strip.lockedCard == chip.card)
                words << ", the scope locked to it";
            // its bar (WP32): the state, then the level and the held peak on its scale
            words << ", bar " << LevelBar::nameOf(bar.state());
            if (bar.state() == LevelBar::State::silent)
                words << " (under " << tenthDb(levels::silentDb) << (voice ? " a voice" : "") << " while notes play, the bar empty)";
            else if (bar.state() != LevelBar::State::rest)
                words << ": level " << tenthDb(bar.levelDb()) << (voice ? " a voice" : "") << ", peak " << tenthDb(bar.peakDb());
            else
                words << " (nothing playing, its track only)";
            return words + " (a click shows it on the scope, a second the output, and opens the lid on its card)";
        }

    private:
        PlayStrip& strip;
        Drawn drawnAs;
        std::array<int, 3> wordsFor {};
    };

    /** The scope (0.10.2, WP32; 0.25.0, D604: the designer's 180 by 94 box, no head and no line under it): the stage the
        strip asked the engine for, from the record's scope, over its box in the strip's kept image. The 192 columns
        spread over the box's 176 from 2 in, each from its smallest to its largest sample joined to the next, in the
        stage's colour (nothing chosen, or the output: the scope's light trace), swinging 40 either side of the middle
        at the window's peak. Nothing playing: a flat line. The note, its frequency and the stage are on the hint line
        and in read_screen. Locked (its padlock; 0.29.0, item 2), it stays on the stage it was locked to and the trace
        keeps moving, "Locked to ..." beside the padlock. It repaints only when a column moved half a pixel. A click
        while not locked shows the main output (was "→ Out" on the chain). */
    class PlayStrip::Scope final : public juce::Component, public Clickable
    {
    public:
        explicit Scope(PlayStrip& s) : strip(s)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void click() override
        {
            if (! strip.lockedScope)
                strip.chooseOutput();
        }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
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
            // the words under the box (scopeWords)
            juce::String sync;
            if (! rest)
                sync = s.hz > 0.0f ? juce::String("synced to its pitch") : juce::String("free-running");
            showDrawn(rest, lo, hi, scopeWords(s), sync);
        }

        /** Nothing to show: at rest. */
        void showRest()
        {
            showDrawn(true, {}, {}, "No note", {});
            stage = -1;
            who = 0;
            note = -1;
            hz = 0.0f;
            peak = 0.0f;
        }

        /** Its largest swing from the middle line as last drawn, over the swing. */
        [[nodiscard]] float peakDrawn() const
        {
            float largest = 0.0f;
            for (std::size_t c = 0; c < low.size(); ++c)
                largest = std::max({ largest, std::abs(low[c]), std::abs(high[c]) });
            return largest;
        }

        /** The box, in its own coordinates. */
        [[nodiscard]] juce::Rectangle<int> boxArea() const { return getLocalBounds(); }

        void paint(juce::Graphics& g) override
        {
            const auto& p = strip.skin().colours;
            const auto box = scopeBox.translated(-static_cast<float>(getX()), -static_cast<float>(getY()));
            const float middle = box.getY() + scopeBoxH * 0.5f, left = box.getX() + PlayStrip::scopeColumnsFrom;
            const float step = (scopeW - 2.0f * PlayStrip::scopeColumnsFrom) / static_cast<float>(columns);
            {
                juce::Graphics::ScopedSaveState s(g);
                juce::Path inside;
                inside.addRoundedRectangle(box, 6.0f);
                g.reduceClipRegion(inside);
                if (resting)
                {
                    // the flat line, 1.2 wide in the well's dim
                    g.setColour(p.wellDim);
                    g.fillRect(left, middle - 0.6f, step * static_cast<float>(columns), 1.2f);
                }
                else
                {
                    // each column from its top to its bottom, joined to its neighbour (its top reaches the last one's
                    // bottom and the other way): the drawing's path of uprights, square ends so a flat run shows
                    juce::Path trace;
                    const auto yOf = [&](float v) { return middle - PlayStrip::scopeSwingPixels * juce::jlimit(-1.0f, 1.0f, v); };
                    for (std::size_t c = 0; c < low.size(); ++c)
                    {
                        const float top = c > 0 ? std::max(high[c], low[c - 1]) : high[c];
                        const float bottom = c > 0 ? std::min(low[c], high[c - 1]) : low[c];
                        const float x = left + (static_cast<float>(c) + 0.5f) * step;
                        const float y0 = yOf(top) - scopeTraceWidth * 0.5f, y1 = yOf(bottom) + scopeTraceWidth * 0.5f;
                        trace.addRectangle(x - scopeTraceWidth * 0.5f, y0, std::max(scopeTraceWidth, step), y1 - y0);
                    }
                    g.setColour(strip.scopeHue());
                    g.fillPath(trace);
                }
            }
            // locked (his lockText): "Locked to A · Ladder" 27 in, on the padlock's line, Inter SemiBold 10 in the light
            // ink, cut to the box
            if (strip.lockedScope)
            {
                const auto words = "Locked to " + strip.lockedWords;
                const float room = box.getWidth() - 27.0f - 4.0f;
                letter(g, fittedTo(chipFont(), words, room), kit::topCard::coloursOf(p).lockShut, words, box.getX() + 27.0f,
                       lockArea.getCentreY() - static_cast<float>(getY()), room);
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        /** Its whole box again (the lock's words came or went). */
        void redraw() { strip.repaints().askArea(*this, boxArea()); }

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
                // the words the line under the box had (0.25.0: on the hint line only)
                noteWords = words;
                syncWords = sync;
                strip.showScopeHint();
            }
        }

        PlayStrip& strip;
    };

    /** The scope's padlock (0.25.0, D604, his lock button): 18 square, 4 round, 4 in from the box's top left; open in
        grey on the well, shut in the light ink on its own dark ground. A click locks the trace as it stands, or lets
        it go (0.29.0, item 2: it pins the module the scope shows, the trace stays live). Its picture is its own (it
        changes with its state). */
    class PlayStrip::ScopeLock final : public juce::Component, public Clickable
    {
    public:
        explicit ScopeLock(PlayStrip& s) : strip(s)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            follow();
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void click() override { strip.lockScope(! strip.lockedScope); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::toggleButton,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }
        /** Its words as the lock is (his lockTip). */
        void follow()
        {
            // 0.29.0 (item 2): the lock pins the module, the trace stays live
            const juce::String tip = strip.lockedScope ? "Unlock the scope: a chip chooses what it shows again"
                                                       : "Lock the scope to the module it shows; the trace stays live";
            setTitle(tip);
            if (const auto line = tip + dot + "click"; line != getHelpText())
                setHelpText(line);
        }
        void paint(juce::Graphics& g) override
        {
            const auto c = kit::topCard::coloursOf(strip.skin().colours);
            const auto box = getLocalBounds().toFloat();
            if (strip.lockedScope)
            {
                g.setColour(c.lockGround);
                g.fillRoundedRectangle(box, 4.0f);
            }
            kit::topCard::drawScopePadlock(g, strip.lockedScope ? c.lockShut : c.lockOpen, juce::Rectangle<float>(12.0f, 12.0f).withCentre(box.getCentre()),
                                           strip.lockedScope);
        }
        [[nodiscard]] juce::String says() const
        {
            return strip.lockedScope ? "button, the scope's padlock, locked to " + strip.lockedWords + " (stage " + strip.lockedCard
                                           + "), the trace live, Locked to " + strip.lockedWords + " beside it; a chip or a click on the scope does not move it (a click unlocks it)"
                                     : juce::String("button, the scope's padlock, open: a chip chooses the module (a click locks the scope to the module it shows)");
        }

    private:
        PlayStrip& strip;
    };

    /** The link between two sources on the chain (WP34; D605: the bridge with the mode's word, or a "+" for a plain
        pair), painted with the chain; this is its click spot and its name, chain.A.G2.join. A click goes to its block
        (D605): that layer's tab, the Editor view shown, the combine block between the two source cards in hand, as a
        chip's click takes its card. It changes nothing in the sound, switches no link and leaves the scope as it is. */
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
        juce::String words; // "link between VA 1 and VA 2: FM, a pink flag lettered FM (VA 2 FM from VA 1) ..."
        juce::String brief; // read_screen's chain line: "A: VA 1 and VA 2, FM (a pink flag lettered FM)"
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void click() override
        {
            if (card.isEmpty())
                return;
            trace("the chain's link before " + card + " clicked: its combine block");
            if (strip.actions.openCard)
                strip.actions.openCard(card.startsWith("B") ? 1 : 0, card + ".combine");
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
        `shown` (the pointer on the place, or the keys' focus on it), as a card's x (WP39); its room is always there.
        0.25.0 (D604): his newest page draws it always on a pinned place, 16 square 3 from its right and foot: `shown`
        follows its being there. */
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

    /** A layer's letter on the chain: its words on the hint line (WP11), nothing drawn (the letter is in the image).
        0.32.0 (D647): a click on it picks the layer (onClick). */
    class PlayStrip::LetterSpot final : public juce::Component, public Clickable
    {
    public:
        LetterSpot()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setAccessible(false); // its words are the hint line's (WP12)
        }
        std::function<void()> onClick;
        void click() override { if (onClick) onClick(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }
    };

    /** The lid's row (0.10.0; 0.10.1, WP30). 0.25.0 (D604): the bar's middle and right plates under the top card, the
        sound's name group with Save and Revert, the eye and the view switch (barRowBounds); the bar's left plate is the
        board's. Its buttons and the name are the strip's, their bodies in this row's kept image. 0.34.0 (D667): the low
        row's right part, the sound's unit and the Init | Save | Revert block (topLayout::soundRow). */
    class PlayStrip::LidRow final : public Section
    {
    public:
        LidRow(Context c, PlayStrip& s) : Section(std::move(c)), strip(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
            makeSeeThrough(); // 0.33.0: on the top card, whose ground the strip draws
        }

        void paintStill(juce::Graphics& g) override
        {
            strip.paintBar(g, *this);
        }

        /** Its parts where they stand on the board (the plates' places, topLayout's), whatever its own place. */
        void place()
        {
            const auto o = getPosition().toFloat();
            strip.previous.setBounds(whole(previousArea() - o));
            strip.name.setBounds(whole(nameArea() - o));
            strip.next.setBounds(whole(nextArea() - o));
            strip.initCap.setBounds(whole(initArea() - o));
            strip.saveCap.setBounds(whole(saveArea() - o));
            strip.revert.setBounds(whole(revertArea() - o));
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

    juce::Rectangle<int> PlayStrip::barRowBounds()
    {
        // 0.34.0 (D667): the low row's right part, from the scope's left edge to the faders' plate's right edge
        return topLayout::soundRow().getSmallestIntegerContainer();
    }

    juce::Rectangle<float> PlayStrip::lowRowPart(const juce::String& part)
    {
        if (part == "previous") return previousArea();
        if (part == "name") return nameArea();
        if (part == "next") return nextArea();
        if (part == "unit") return unitArea();
        if (part == "init") return initArea();
        if (part == "save") return saveArea();
        if (part == "revert") return revertArea();
        if (part == "block") return blockArea();
        return {};
    }

    PlayStrip::PlayStrip(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          previous(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9")), false),
          next(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), false),
          prefs(skin(), repaints(), "Prefs", false),
          panic(skin(), repaints(), "Panic", false),
          arp(skin(), repaints(), "Arp", false), // 0.25.0: its lamp drawn in the kept image (paintTopBar), no live lens
          tap(skin(), repaints(), "Tap", false),
          revert(skin(), repaints(), "Revert", false),
          saveCap(skin(), repaints(), "Save", false),
          initCap(skin(), repaints(), "Init", false),
          undoCap(skin(), repaints(), "Undo", false),
          redoCap(skin(), repaints(), "Redo", false),
          name(repaints(), [this] { return nameShown(); },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // An edited sound's name ends in "(edited)" in the name's own lettering (D421, way B of
                   // coolsynth-etched-questions-4.html?q=1): the name is cut to its room, and the words stay whole after
                   // it. 0.25.0 (D604): the designer's dark name button in the bar, the name in Mono 12 from 10 in, his
                   // ▾ (18 px, #9fb0ba) at the right, 10 in, 8 after the name's room.
                   const auto font = type::wellName();
                   // 0.33.0 (D656): the box is the block's width; a name too long, with "(edited)" after it, is shortened
                   // with an ellipsis and "(edited)" stays
                   const auto plain = shownName(text, font, name.getWidth());
                   const bool edited = text.endsWith(editedWords);
                   letterCaps(g, font, skin().colours.topInk, plain, nameInset, inBar);
                   if (edited)
                       letterCaps(g, font, skin().colours.topInk, editedWords, nameInset + widthOf(font, plain), inBar);
                   const float boxWidth = static_cast<float>(name.getWidth());
                   triangle(g, skin().colours.topDim, { boxWidth - nameInset - 0.2f * nameArrowEm, inBar }, nameArrowEm, true);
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
        previous.square = next.square = prefs.square = true;
        // the top bar sits on the dark frame in both looks (WP29); ‹ and › are the designer's dark buttons in the bar too
        for (auto* b : { &previous, &next, &prefs, &panic, &arp, &tap, &undoCap, &redoCap })
            b->onTop = true;
        // The buttons step to the sound before or after the playing sound in its room (D377), loaded as a click on its
        // row would
        previous.onClick = [this] { model.stepSound(-1); if (actions.changed) actions.changed(); };
        next.onClick = [this] { model.stepSound(1); if (actions.changed) actions.changed(); };
        prefs.onClick = [this] { if (actions.showPrefs) actions.showPrefs(); };
        panic.onClick = [this] { synth.requestPanic(); }; // every sound ends at once, its tails too (D404)
        previous.setHelpText("Previous sound" + dot + "click");
        next.setHelpText("Next sound" + dot + "click");
        prefs.setHelpText("Preferences" + dot + "click");
        prefs.speakAs("Preferences"); // 0.25.0: the designer's gear in place of the word
        panic.setHelpText("Panic: all sound off" + dot + "click");
        name.setHint([this] { return "Sound: " + nameShown() + dot + "click: browser"; }); // WP11's packages 9 and 10
        // a click on the sound's name opens the sound browser (D427, WP10 chunk 8)
        name.setOnClick([this] { if (actions.openBrowser) actions.openBrowser(); });
        voices.setHint([this] { return "Voices: " + juce::String(synth.voicesPlaying()) + "/" + juce::String(synth.voiceLimit()); });
        load.setHint([this]
        {
            if (const auto problem = synth.soundOutputProblem ? synth.soundOutputProblem() : juce::String(); problem.isNotEmpty())
                return problem + dot + "click: Preferences"; // U2: why, and where it is put right
            return "CPU load: " + juce::String(juce::roundToInt(synth.cpuLoad().percent[0])) + " %" + dot + "click: Preferences";
        });
        // a click on the load opens Preferences, as the old screen's did (D191, D399)
        load.setOnClick([this] { if (actions.showPrefs) actions.showPrefs(); });
        // the Arp cap (WP10 chunk 7, D415): lit while the arp plays (0.29.0: one arp for the sound); a click switches
        // it, one undo step
        arp.lit = [this] { return arpIsOn(synth); };
        arp.onClick = [this]
        {
            toggleArp(synth);
            if (actions.changed)
                actions.changed();
        };
        arp.setHelpText(arpSwitchWords(synth));
        // to a screen reader (WP12): the glyphs named, the lid a fold, the Arp a switch
        previous.speakAs("Previous sound");
        next.speakAs("Next sound");
        arp.kind = CapButton::Kind::toggle;
        // 0.32.0 (D647): the view switch went to the navigation row (Editor.h)
        for (auto* b : { &prefs, &panic, &arp })
            addAndMakeVisible(*b);
        for (auto* b : { &previous, &next })
            lidRowSection->addAndMakeVisible(*b);
        // TAP (0.9.5): two taps set the app's tempo, then the average of the last four; a 2 s pause starts again
        tap.onClick = [this]
        {
            const double now = tapClockForTesting ? tapClockForTesting() : juce::Time::getMillisecondCounterHiRes();
            if (const auto bpm = taps.tap(now); bpm.has_value() && appOwnsTempo && appOwnsTempo())
                synth.chooseAppTempo(*bpm);
            tempo.refresh();
        };
        tap.setHelpText("Tap: tap along, two taps or more set the tempo" + dot + "click");
        tap.setBounds(whole(tapArea(rowStartNow)));
        addChildComponent(tap);
        // 0.34.0 (D662, TODO 64): the logo a button over the title's picture (in the kept image): its click opens the About
        // box under it and closes it again; the pointer a hand, as on the bar's other buttons
        about = std::make_unique<AboutBox>(skin(), repaints(), map);
        addChildComponent(*about);
        logoSpot = std::make_unique<Readout>(repaints(), [] { return juce::String("CoolSynth"); }, nullptr);
        logoSpot->titleOf = [](const juce::String&) { return juce::String("About CoolSynth"); };
        logoSpot->setHint([] { return juce::String("About CoolSynth"); });
        logoSpot->setOnClick([this]
        {
            if (about->showing())
                about->hide();
            else
                about->show({ logoArea().getX(), topLayout::topBarHeight - 4.0f });
        });
        logoSpot->setBounds(whole(logoArea()));
        addAndMakeVisible(*logoSpot);
        about->except = logoSpot.get();
        logoSpot->refresh();
        map.add("logo", *logoSpot, [this]
        {
            return "button, the logo (CoolSynth): a click " + juce::String(about->showing() ? "closes the About box (about.box)" : "opens the About box (about.box) with the version");
        });
        addChildComponent(openingLine);
        addAndMakeVisible(tempo);
        for (auto* r : { &voices, &load })
            addAndMakeVisible(*r);
        lidRowSection->addAndMakeVisible(name);
        prefs.setBounds(whole(prefsArea()));
        tempo.setBounds(whole(tempoArea(tapShown, rowStartNow)));
        load.setBounds(whole(loadArea()));
        placeVoices();
        panic.setBounds(whole(panicArea()));
        arp.setBounds(whole(arpArea(tapShown, rowStartNow)));
        // Revert (WP10 chunk 6, D430, questions-8.html?q=2 way B): a click loads the sound again as it was loaded and
        // asks nothing; the list's Undo takes it back. 0.25.0 (D604): always in the bar, joined after Save; while the
        // sound is not edited its words are grey and a click does nothing
        revert.onClick = [this]
        {
            if (! synth.dirtyInWork())
                return;
            model.revertSound();
            if (actions.changed)
                actions.changed();
        };
        // Save (K12, 0.9.5): opens Save sound, as Prefs' row and Ctrl+S in the app do; 0.25.0: only while edited
        saveCap.onClick = [this]
        {
            if (synth.dirtyInWork() && onSave)
                onSave();
        };
        // Init (0.33.0, D656): the plain starting sound, the word the sound list uses, one undo step
        initCap.onClick = [this]
        {
            synth.loadInit();
            if (actions.changed)
                actions.changed();
        };
        initCap.setHelpText("Init: load the plain starting sound" + dot + "click");
        for (auto* b : { &initCap, &saveCap, &revert })
        {
            b->centred = true;
            lidRowSection->addAndMakeVisible(*b);
        }
        followEdited();
        lidRowSection->place();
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
        undoCap.setBounds(whole(undoArea(tapShown, rowStartNow)));
        redoCap.setBounds(whole(redoArea(tapShown, rowStartNow)));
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
            placePinKnob(*knob, i, barShown);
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
                // 0.25.0 (D604): his .x, 16 square, Inter 14 in #3f4d57 (Fresh the dim ink)
                kit::wordInk(g, kit::bar::colour::crossInk(skin().colours));
                g.setFont(kit::cssFont(kit::Face::label, 14.0f));
                kit::shapedText(g, juce::String(juce::CharPointer_UTF8("\xc3\x97")), juce::Rectangle<float> { 0.0f, 0.0f, crossSize, crossSize },
                                juce::Justification::centred, false);
            };
            macroPlate->addChildComponent(*cross);
            unpinCrosses[static_cast<std::size_t>(i)] = std::move(cross);
        }
        // 0.25.0 (D604): the top card's sliders, each a fader lying down: its drag left and right, Shift fine, a
        // double-click its reset, the wheel, typing, its menu with MIDI learn. 0.34.0 (D666, D667): Brightness and Space
        // alone, in the low row (Balance, Layer Detune, Layer Spread and Glide went to the Layer lane); both have a middle
        // (his centred ones). Laid out by placeSliders (their names' widths)
        static const char* const sliderNames[] { "Brightness", "Space" };
        for (int j = 0; j < static_cast<int>(sliders.size()); ++j)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), 44.0f, false);
            knob->showsIdle = true; // D404
            knob->fader = true;
            knob->name = sliderNames[j];
            knob->bandFrom = 0.5f;
            knob->printShort = [](const juce::String& text) // "40 %", "B 20 %", as the panel writes them (WP11)
            { return text.endsWith("%") && ! text.endsWith(" %") ? text.dropLastCharacters(1) + " %" : text; };
            // the hint line and read_screen write the value as printed, with its space ("Spread: 0 %")
            knob->describe = [k = knob.get()] { return k->name + ": " + k->shownValue(); };
            // the knob menu (WP11): each learns its setting, as knobs 6 to 8 follow the card (D448)
            knob->onMenu = [this, j]
            {
                auto& k = *sliders[static_cast<std::size_t>(j)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), k.name, k);
            };
            addAndMakeVisible(*knob);
            sliders[static_cast<std::size_t>(j)] = std::move(knob);
        }
        // 0.34.0 (the owner's pick, one-layer-row-2-2026-12-23 variant K): with one layer the low row's grid, the layer's
        // settings as the panel's knobs drawn at 22: a drag, Ctrl fine, a double-click its reset, the wheel, typing, the
        // knob menu (its MIDI learn); a choice's stops with its name as the value. Bound in bindKnobs to layer A's
        for (int i = 0; i < rowKnobCount; ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), 44.0f, false);
            knob->showsIdle = true; // D404: Unison pale unless Mode is Unison, Threshold with no Accent, Glide mode with no Glide
            knob->name = rowSettings[static_cast<std::size_t>(i)].name;
            knob->dial = rowDial;
            knob->onMenu = [this, i]
            {
                auto& k = *rowKnobs[static_cast<std::size_t>(i)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), k.name, k);
            };
            addChildComponent(*knob);
            rowKnobs[static_cast<std::size_t>(i)] = std::move(knob);
        }
        // "› More" (the drawing's .gmore, no face): the layer's big screen, the board's
        rowMore = std::make_unique<Readout>(repaints(), [] { return juce::String("More"); }, [this](juce::Graphics& g, const juce::String& t)
        {
            const auto& p = skin().colours;
            letter(g, kit::cssFont(kit::Face::labelBold, 16.0f), p.ink, juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), rowKnobInset, lowRowLineMiddle, rowDial,
                   juce::Justification::centred);
            letter(g, Knob::nameFont(), p.ink, t, rowTextX, rowNameMiddle, static_cast<float>(rowMore->getWidth()) - rowTextX);
        });
        rowMore->titleOf = [](const juce::String&) { return juce::String("More: the layer's big screen"); };
        rowMore->setHint([] { return "More: the layer's big screen" + dot + "click"; });
        rowMore->setOnClick([this] { if (onLayerMore) onLayerMore(); });
        addChildComponent(*rowMore);
        rowMore->refresh();
        // The four faders (WP29): Layer A, Layer B, Effects, the three volumes a controller's faders 1 to 3 move, and
        // Volume, the Master fader with its boost above 0 dB; each turns as a knob does (Knob::fader), up and down
        // WP37: the third sets the share of each layer sent into the master effects (volumeFx scales PartMix::fx, the
        // rest joining after them), not the effects' return level; 0.34.0 (D664): "FX Mix" (it was "FX send"). Layer A
        // and Layer B are the layers' own volumes since 0.34.0 (pA.mix.level, pB.mix.level): a move edits the sound
        static const char* const faderNames[] { "Layer A", "Layer B", "FX Mix", "Volume" };
        // 0.25.0 (D604): no names under the faders; each cap lettered as the designer's: A, B, Fx, Vol
        static const char* const faderLetters[] { "A", "B", "Fx", "Vol" };
        // the old panel's places their MIDI learn takes: the faders 1 to 3 (10 to 12), the Master fader (9)
        static constexpr int learnPlaces[] { 10, 11, 12, 9 };
        for (int j = 0; j < 4; ++j)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), 44.0f, false);
            knob->showsIdle = true; // FX Mix with no master effect on: the designer's .38
            knob->fader = true;
            knob->name = faderNames[j];
            knob->lettered = faderLetters[j];
            // the column (48 wide, from the fader's box to its value's foot); the groove at 9 and 6 in the box, 5 in
            const float x = faderColumnX(j);
            knob->setBounds(whole({ x, faderTop, faderColumnW, faderBoxH + 3.0f + faderValueH }));
            Knob::Placement at;
            at.track = { 5.0f + 9.0f, 6.0f, 4.0f, faderBoxH - 12.0f };
            at.centre = at.track.getCentre();
            at.name = {}; // none drawn
            at.number = { 0.0f, faderBoxH + 3.0f, faderColumnW, faderValueH };
            at.hit = { 0.0f, 0.0f, faderColumnW, faderBoxH + 3.0f + faderValueH };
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
        formTwo = ! model.layerEmpty(1); // 0.34.0: one layer's two-line low row, or two layers' one line
        bindKnobs();
        placeSliders();

        map.add("playStrip", *this);
        // 0.34.0 (D667): the low row's sound unit (‹, the name with its ▾, ›) and the Init | Save | Revert block after it
        map.add("sound.previous", previous, [] { return juce::String("button, the sound before (the low row's sound unit, ‹ at its left)"); });
        map.add("sound.name", name, [this]
        {
            // with "(edited)" (D443, WP10 chunk 6); 0.25.0: the bar's name button, its room in the sound list's popup
            return "button, " + name.text() + ", the low row's name box with its drop-down mark; a click opens or closes the sound list's popup (sound.list; "
                   "its Browse button list.browse opens the browser; the room: " + roomWords() + ")";
        });
        // 0.25.0 (D604): Save and Revert always in the bar, idle while the sound is not edited; their new names
        // sound.save and sound.revert, the old ones kept. 0.34.0 (D667): one dark block with Init, light words, dim ones
        // with nothing to save; the pointer's segment a step lighter
        const auto pointed = [this](int segment) { return segmentLit == segment ? juce::String(", pointed at: a step lighter") : juce::String(); };
        map.add("play.revert", revert, [this, pointed]
        {
            return "button, Revert, the block's third segment: the sound back to " + synth.loadedName() + " as loaded, both layers, the faders as they are "
                   "(Ctrl+Z takes it back)" + (editedShown ? juce::String(", words light") : juce::String(", words dim: nothing to revert, a click does nothing"))
                   + pointed(2);
        });
        map.addAlias("sound.revert", "play.revert");
        map.add("sound.init", initCap, [pointed]
        { return "button, Init, the low row's block's first segment: loads the plain starting sound, one undo step" + pointed(0); });
        map.add("sound.next", next, [] { return juce::String("button, the sound after (the low row's sound unit, › at its right)"); });
        map.add("play.save", saveCap, [this, pointed]
        {
            return "button, Save, the block's second segment: opens Save sound (saveSound.*)" + juce::String(tapShown ? ", as Ctrl+S does" : "")
                   + (editedShown ? juce::String(", its lamp lit (cyan-white), words light") : juce::String(", its lamp dark, words dim: nothing to save, a click does nothing"))
                   + pointed(1);
        });
        map.addAlias("sound.save", "play.save");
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
        map.add("prefs", prefs, [] { return juce::String("button, the gear, opens Preferences"); });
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
            return juce::String("button, Arp") + (arp.isLit() ? " on, lit (a click switches it off)" : " off, unlit (a click switches it on)")
                   + ", the sound's arp" + (arpLampShown ? ", its lamp pink" : ", its lamp grey");
        });
        map.addAlias("top.arp", "play.arp"); // 0.25.0 (D604)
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
                       + (letteredTag(i, tag).isNotEmpty() && letteredTag(i, tag) != tag ? " (lettered " + letteredTag(i, tag) + ")" : juce::String())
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
                const bool macro = kindsShown[static_cast<std::size_t>(i)] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::macro);
                return x.isVisible() ? "button, x at the place's top right: " + juce::String(macro ? "Clear " : "Unpin ") + model.knobName(i + 1) + " (knob "
                                           + juce::String(i + 1) + " turns free, one undo step)"
                                     : juce::String("no x (knob ") + juce::String(i + 1) + " is free)";
            });
            map.addAlias("macro." + juce::String(i + 1) + ".x", "macro." + juce::String(i + 1) + ".unpin"); // 0.29.0: a macro's x too
        }
        // the sliders (0.25.0, D604) under the names the Always knobs had; 0.34.0 (D667): Brightness and Space alone, in
        // the low row (tab.balance, tab.detune, tab.spread and glide left the strip)
        static const char* const sliderIds[] { "brightness", "space" };
        for (int j = 0; j < static_cast<int>(sliders.size()); ++j)
        {
            auto& k = *sliders[static_cast<std::size_t>(j)];
            map.add(sliderIds[j], k, [this, &k]
            {
                return "knob, " + k.name + " = " + k.shownValue()
                       + (formTwo ? juce::String(" (a slider in the top card's low row, its name at its left, its value at its right)")
                                  : juce::String(" (a small knob in the one-layer row's grid, line one; its name over its value)"))
                       + (k.locked() ? juce::String(", locked (a padlock on its handle)") : juce::String())
                       + (k.idle() ? ", idle: " + k.idleWords() : juce::String());
            });
        }
        // the faders (0.10.0): their new names, their old ones kept as second names (volumeFx, volume; 0.34.0: volumeA and
        // volumeB went with their settings, the layers' volumes are pA.mix.level and pB.mix.level)
        static const char* const faderIds[] { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" };
        static const char* const faderOldIds[] { "", "", "volumeFx", "volume" };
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
            if (juce::String(faderOldIds[j]).isNotEmpty())
                map.addAlias(faderOldIds[j], faderIds[j]);
        }

        name.titleOf = [](const juce::String& shown) // WP12, before the first poll: "Sound: Supersaw", "Sound: Supersaw, edited"
        { return "Sound: " + (shown.endsWith(" (edited)") ? shown.dropLastCharacters(9) + ", edited" : shown); };
        poll();

        // a meter beside each fader (0.10.2, WP32; Volume's the "Out" meter of 0.10.0; 0.25.0: its two bars inside the
        // designer's window, 5 right of the fader's box); read_screen gives each with its fader's line, Volume's also as
        // meter.out
        for (int j = 0; j < 4; ++j)
        {
            auto& meter = meters[static_cast<std::size_t>(j)];
            meter = std::make_unique<Meter>(*this, j);
            addAndMakeVisible(*meter);
            meter->setBounds(whole(meterWindowOf(j).reduced(meterInset)));
            meter->setTitle(meter->nameWords());
        }
        map.add("meter.out", *meters[3], [this] { return meterSays(); });

        // the chain's chips (WP29): a view for each chip it can show, hidden until a picture shows it
        for (int i = 0; i < chainChips; ++i)
        {
            chipViews.push_back(std::make_unique<ChipView>(*this));
            addChildComponent(*chipViews.back());
        }
        // the scope (WP32; 0.25.0, D604: the box alone): its well is in the kept image, the trace its own; a click
        // (not locked) shows the main output, as "→ Out" on the chain did
        scope = std::make_unique<Scope>(*this);
        addAndMakeVisible(*scope);
        scope->setBounds(whole(scopeBox));
        scope->setTitle("Scope");
        showScopeHint();
        map.add("scope", *scope, [this] { return scopeSays(); });
        // its padlock (0.25.0, D604): locks the trace as it stands
        scopeLock = std::make_unique<ScopeLock>(*this);
        addAndMakeVisible(*scopeLock);
        scopeLock->setBounds(whole(lockArea));
        map.add("scope.lock", *scopeLock, [this] { return scopeLock->says(); });
        for (std::size_t r = 0; r < letters.size(); ++r)
        {
            letters[r] = std::make_unique<LetterSpot>();
            letters[r]->onClick = [this, r] { if (actions.pickLayer) actions.pickLayer(static_cast<int>(r)); };
            addAndMakeVisible(*letters[r]);
            // picture.A, picture.B (U6, D443): the layer's sound and whether it is muted or solo; the chips are chain.*
            auto& spot = *letters[r];
            // 0.32.0 (D647): the letter is the row's button: a click picks the layer (lit while picked)
            map.add(r == 0 ? "picture.A" : "picture.B", spot, [this, &spot, r]
            {
                const auto& view = synth.getViewState();
                const int picked = view.tab < 2 ? view.tab : view.lastLayerTab;
                return "button, " + spot.getHelpText() + (picked == static_cast<int>(r) ? juce::String(" (lit: the layer picked)") : juce::String(" (a click picks this layer)"));
            });
            map.addAlias(r == 0 ? "strip.layerA" : "strip.layerB", r == 0 ? "picture.A" : "picture.B");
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
        if (scopeLock != nullptr)
            map.remove(*scopeLock);
        for (auto& v : chipViews)
            map.remove(*v);
        for (auto& v : joinViews)
            map.remove(*v);
        for (auto& l : letters)
            if (l != nullptr)
                map.remove(*l);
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
        if (logoSpot != nullptr)
            map.remove(*logoSpot);
        for (auto& k : rowKnobs)
            if (k != nullptr)
                map.remove(*k);
        if (rowMore != nullptr)
            map.remove(*rowMore);
    }

    juce::Component& PlayStrip::logo() noexcept { return *logoSpot; }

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

    juce::Rectangle<float> PlayStrip::barTrackArea(juce::Rectangle<float> area, bool)
    {
        // 0.25.0 (D604): inside the 2 px edge and the padding (8, or 3 on narrowed chips), at the chip's foot
        const float inset = chipEdge + chipPadOf(area.getWidth());
        return { area.getX() + inset, area.getY() + chipBarTopOf(area.getHeight()), area.getWidth() - 2.0f * inset, chipBarHeight };
    }

    juce::Rectangle<int> PlayStrip::barStripOf(juce::Rectangle<float> area, bool)
    {
        // the track's width and a pixel more each side (the tick stands a pixel past a full bar's end and its ends)
        const float inset = chipEdge + chipPadOf(area.getWidth());
        return juce::Rectangle<float>(inset - 2.0f, chipBarTopOf(area.getHeight()) - 2.0f, area.getWidth() - 2.0f * inset + 4.0f, chipBarHeight + 4.0f)
            .getSmallestIntegerContainer();
    }

    bool PlayStrip::bendsWhatItIsGiven(const juce::String& type)
    {
        // WP32's clipping map, the stages that bend by design: the Ladder's and the SVF's drive (tanh), the Drive
        // processor and the Drive effect, the feedback of the Delay, the Pitch effect and the Comb, the Flanger's line
        static const juce::StringArray bending { "Ladder", "SVF", "Diode", "Drive", "Delay", "Pitch", "Flanger", "Comb" };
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

    void PlayStrip::lockScope(bool locked)
    {
        if (locked == lockedScope)
            return;
        // the words of what it shows now ("A · Ladder", "Output"): the head without its "Scope · "
        if (locked)
        {
            lockedWords = scopeHead();
            if (lockedWords.startsWith("Scope" + dot))
                lockedWords = lockedWords.substring(("Scope" + dot).length());
            // 0.29.0 (item 2): the lock pins the module: nothing chosen (the layer in view's Amp) pins that layer's Amp,
            // the tail on the output (D563) the output
            lockedCard = chosen;
            if (lockedCard.isEmpty())
                lockedCard = defaultOnTail() ? outputCard : juce::String(layerInView() == 1 ? "B" : "A") + ".AMP";
        }
        lockedScope = locked;
        followScopeAsk(); // unlocked: the chosen chip again
        if (scopeLock != nullptr)
        {
            scopeLock->follow();
            scopeLock->repaint();
        }
        if (scope != nullptr)
            scope->redraw();
        showScopeHint();
    }

    void PlayStrip::showScopeHint()
    {
        if (scope == nullptr)
            return;
        // the words the scope's head and the line under it had (0.25.0: gone from the drawing)
        auto line = scopeHead() + dot + scopeWhoWords();
        if (scope->noteWords.isNotEmpty())
            line << dot << scope->noteWords;
        if (scope->syncWords.isNotEmpty())
            line << ", " << scope->syncWords;
        line << (lockedScope ? dot + "locked to " + lockedWords : dot + "a chip chooses the stage, a click here the output");
        if (line != scope->getHelpText())
            scope->setHelpText(line);
    }

    juce::String PlayStrip::hzWords(float hz)
    {
        return juce::String(hz, 1) + " Hz";
    }

    juce::String PlayStrip::scopeWords(const coolsynth::synth::v3::LiveScope& s)
    {
        if (s.who == 0 || s.note < 0)
            return "No note"; // no voice, or a trace with no note
        return (s.who == 2 ? juce::String("on ") : juce::String()) + juce::MidiMessage::getMidiNoteName(s.note, true, true, 4) + dot
               + (s.hz > 0.0f ? hzWords(s.hz) : juce::String("no pitch"));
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
        // "clipped: Clip in its value line"; levels as its hint says them (0.9.6), "-inf dB" for silence. 0.25.0 (D604):
        // the designer's meter has no lamp cell; the lamp is said, not drawn
        const auto& m = *meters[static_cast<std::size_t>(juce::jlimit(0, 3, fader))];
        const auto words = "meter left " + tenthDb(m.columns[0].levelDb()) + ", right " + tenthDb(m.columns[1].levelDb()) + ", peak "
                           + tenthDb(m.columns[0].peakDb()) + " and " + tenthDb(m.columns[1].peakDb());
        if (m.volume())
            return words + (m.lampLit ? ", clipped: Clip in its value line" : ", no clip");
        return words + (m.lampLit ? ", over 0 dBFS (held 1.5 s)" : ", not over");
    }

    juce::String PlayStrip::meterSays() const
    {
        return "meter, Out (on Volume's fader): " + faderMeterSays(3).fromFirstOccurrenceOf("meter ", false, false);
    }

    void PlayStrip::followEdited()
    {
        // 0.25.0 (D604): Save and Revert in the ink while the sound is edited, grey and idle while not, the designer's tips
        // Revert's words name what it brings back, each layer as last loaded (WP14), which a Copy or Swap since may have
        // made another name than the bar's; Save's name Ctrl+S in the app (a host saves its project)
        const bool edited = synth.dirtyInWork();
        const auto saveWords = edited ? "Save sound" + dot + (tapShown ? "click or Ctrl+S" : "click") : juce::String("Nothing to save: no edits yet");
        const auto revertWords = edited ? "Revert: back to " + synth.loadedName() + " as loaded" + dot + "click" : juce::String("Nothing to revert: no edits yet");
        if (saveWords != saveCap.getHelpText())
            saveCap.setHelpText(saveWords);
        if (revertWords != revert.getHelpText())
            revert.setHelpText(revertWords);
        if (edited == editedShown)
            return;
        editedShown = edited;
        if (lidRowSection != nullptr)
            lidRowSection->remake();
    }

    std::vector<Knob*> PlayStrip::knobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : macros)
            all.push_back(k.get());
        for (const auto& k : sliders)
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
        for (const auto* lead : { "Amp Env ", "Filter Env ", "Env 3 ", "Voice LFO 1 ", "Voice LFO 2 " }) // its slot is in its place, as knobName (0.34.0: the envelopes' names)
            if (name.startsWith(lead) && name != pv::envAmountName) // Env Amount is the setting's whole name
            {
                name = name.substring(static_cast<int>(std::strlen(lead)));
                break;
            }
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
            const auto& P = placesOf(barShown);
            return barShown ? juce::Point<float> { P.text(knob) + 40.0f, P.top + P.valueTop } // clear of a macro's handle (WP40)
                                : juce::Point<float> { macroPlaceX(knob) + 116.0f, macroPlateTop + 26.0f };
        }
        // 0.34.0 (D667): a slider's over its travel's left end, at the low row's top (the groove 12 under it); a fader's
        // under its value, 2 in from its column
        const int firstFader = 8 + static_cast<int>(sliders.size());
        if (knob < firstFader)
        {
            const auto& s = *sliders[static_cast<std::size_t>(knob - 8)];
            // one layer (0.34.0): at the small knob's cell's top left
            const float travelX = formTwo && s.placement.has_value() ? s.placement->track.getX() - 6.0f : 0.0f;
            return { static_cast<float>(s.getX()) + travelX, static_cast<float>(s.getY()) };
        }
        // 0.35.1 (the owner): inside the plate, 2 right of the meter window at its top, clear of the value, the low row
        // and the next fader's box; several marks stacked down (paintStripMarks)
        return { meterWindowOf(knob - firstFader).getRight() + 2.0f, faderTop };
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
        // 0.34.0 (D666, D667): Brightness and Space; the layers' faders on their own volumes (pA.mix.level, pB.mix.level)
        sliders[0]->bind(state.getParameter(coolsynth::parameters::ids::brightness));
        sliders[1]->bind(state.getParameter(coolsynth::parameters::ids::space));
        faders[0]->bind(state.getParameter(coolsynth::parameters::ids::layerVolumeA));
        faders[1]->bind(state.getParameter(coolsynth::parameters::ids::layerVolumeB));
        faders[2]->bind(state.getParameter(coolsynth::parameters::ids::volumeFx));
        faders[3]->bind(state.getParameter(coolsynth::parameters::ids::volumeMaster));
        for (auto& k : sliders)
            k->band = skin().colours.ink; // WP29: the Always knobs' band in ink, the sliders' since 0.25.0
        for (auto& k : faders)
            k->band = skin().colours.ink;
        // 0.34.0 (variant K): the one-layer row's knobs on layer A's settings (the only layer while they show); a choice's
        // stops with its name as the value (Mode, Glide mode, Priority), a whole number's too (Voices, Bend, Unison)
        for (int i = 0; i < rowKnobCount; ++i)
        {
            auto& k = *rowKnobs[static_cast<std::size_t>(i)];
            auto* p = state.getParameter(rowSettingId(rowSettings[static_cast<std::size_t>(i)]));
            if (p != k.parameter())
            {
                k.steps = p != nullptr ? rowStopsOf(*p) : 0;
                k.bandFrom = p != nullptr ? rowBandFromOf(*p) : 0.0f;
                k.bind(p);
            }
            k.band = skin().colours.ink;
            k.describe = [kp = &k] { return kp->name + ": " + kp->shownValue(); };
            k.setTitle(k.name);
            k.setHelpText(k.hint());
        }
        for (auto* k : knobs())
        {
            k->setTitle(k->name);
            k->setHelpText(k->hint());
        }
    }

    void PlayStrip::placeSliders()
    {
        // 0.34.0 (D667, lr2.js layout): the sliders' room shared by the two, 24 between them; each its name at its left,
        // 8 after it the travel, its value at its right in 40; one travel for both, the slider less the longer name, the
        // value and 16, on a whole pixel (the low row: 359 each, the travel 359 less Brightness's name and 56)
        if (! formTwo)
        {
            // one layer (variant K): Brightness and Space the grid's first two cells of line one, small knobs
            for (std::size_t j = 0; j < sliders.size(); ++j)
            {
                auto& k = *sliders[j];
                k.fader = false;
                placeInCell(k, topLayout::gridCell(0, static_cast<int>(j)));
            }
            placeRow();
            return;
        }
        for (const auto& k : sliders)
        {
            k->fader = true;
            k->dial = 0.0f;
        }
        placeRow();
        const auto room = topLayout::slidersRoom();
        const float n = static_cast<float>(sliders.size());
        const float each = std::floor((room.getWidth() - (n - 1.0f) * topLayout::slidersGap) / n);
        float longest = 0.0f;
        for (const auto& k : sliders)
            longest = std::max(longest, std::ceil(widthOf(macroNameFont(), k->name)));
        const float travel = std::floor(each - (longest + sliderValueW + 2.0f * sliderNameToTravel));
        const float y = room.getY(), h = room.getHeight();
        for (std::size_t j = 0; j < sliders.size(); ++j)
        {
            auto& k = *sliders[j];
            const float x = std::round(room.getX() + static_cast<float>(j) * (each + topLayout::slidersGap));
            k.setBounds(whole({ x, y, each, h }));
            const float nameW = std::ceil(widthOf(macroNameFont(), k.name));
            const float travelX = nameW + sliderNameToTravel, travelY = (h - sliderH) * 0.5f;
            Knob::Placement at;
            at.track = { travelX + 6.0f, travelY + 9.0f, travel - 12.0f, 4.0f }; // the groove 6 in from each end, 4 high at 9
            at.centre = at.track.getCentre();
            at.name = { 0.0f, 0.0f, nameW, h };
            at.number = { each - sliderValueW, (h - 12.0f) * 0.5f, sliderValueW, 12.0f };
            at.numberJustification = juce::Justification::centredRight;
            at.hit = { 0.0f, 0.0f, each, h };
            k.placement = at;
        }
    }

    void PlayStrip::placeInCell(Knob& k, juce::Rectangle<float> cell)
    {
        // olr2.css .gc and .ski: the knob 6 in from the cell's left edge on the line's middle; 5 after it the name over
        // the value, each line 12, the pair on the line's middle (the name's 2 to 14, the value's 14 to 26); the knob
        // takes the cell (its hit the whole cell, as the slider's took its room)
        k.dial = rowDial;
        k.setBounds(whole(cell));
        const float w = cell.getWidth(), h = cell.getHeight();
        const float nameW = std::min(std::ceil(widthOf(Knob::nameFont(), k.name)), w - rowTextX);
        Knob::Placement at;
        at.centre = { rowKnobInset + rowDial * 0.5f, h * 0.5f };
        at.name = { rowTextX, rowNameMiddle - rowWordLine * 0.5f, nameW, rowWordLine };
        at.number = { rowTextX, rowValueTop, w - rowTextX, rowWordLine };
        at.numberJustification = juce::Justification::centredLeft;
        at.hit = { 0.0f, 0.0f, w, h };
        k.placement = at;
    }

    const juce::StringArray& PlayStrip::rowNames()
    {
        static const juce::StringArray all = []
        {
            juce::StringArray out { "row.brightness", "row.space" };
            for (const auto& s : rowSettings)
                out.add("row." + juce::String(s.mcp)); // line one's eight, then line two's
            out.add("row.more");
            return out;
        }();
        return all;
    }

    void PlayStrip::placeRow()
    {
        // the grid's cells after Brightness and Space: line one's 2 to 7 (Glide to Voices), line two's 0 to 6 (Bend to
        // Unison), More in line two's last
        const bool shown = ! formTwo;
        for (int i = 0; i < rowKnobCount; ++i)
        {
            auto& k = *rowKnobs[static_cast<std::size_t>(i)];
            const int cell = i + 2;
            placeInCell(k, topLayout::gridCell(cell / topLayout::gridColumns, cell % topLayout::gridColumns));
            k.setVisible(shown);
        }
        rowMore->setBounds(whole(topLayout::gridCell(1, topLayout::gridColumns - 1)));
        rowMore->setVisible(shown);
        nameRow(shown);
    }

    void PlayStrip::nameRow(bool shown)
    {
        // MCP (0.34.0): row.<setting> for each of the grid's controls while it is shown; Brightness and Space keep their
        // own names too. With one layer the names the Layer lane gives with two (glide, closed.voices.*) lead here.
        const auto rowLine = [](Knob& k)
        {
            return [&k]
            {
                return "knob, " + k.name + " = " + k.shownValue() + " (a small knob in the one-layer row's grid, its name over its value)"
                       + (k.locked() ? juce::String(", locked") : juce::String()) + (k.idle() ? ", idle: " + k.idleWords() : juce::String())
                       + (k.restDot().has_value() ? juce::String(", modulated (a dot under its ring)") : juce::String());
            };
        };
        if (! shown)
        {
            for (const auto& k : rowKnobs)
                map.remove(*k);
            map.remove(*rowMore);
            map.removeAlias("row.brightness");
            map.removeAlias("row.space");
            return;
        }
        map.addAlias("row.brightness", "brightness");
        map.addAlias("row.space", "space");
        for (int i = 0; i < rowKnobCount; ++i)
        {
            const auto& s = rowSettings[static_cast<std::size_t>(i)];
            auto& k = *rowKnobs[static_cast<std::size_t>(i)];
            const juce::String own = "row." + juce::String(s.mcp);
            map.add(own, k, rowLine(k));
            if (juce::String(s.alias).isNotEmpty())
                map.addAlias(s.alias, own);
        }
        map.addAlias("closed.voices.glide", "row.glide"); // Glide's second Layer lane name (Rack::nameLayerAliases), as glide
        map.add("row.more", *rowMore, [] { return juce::String(juce::CharPointer_UTF8("button, \xe2\x80\xba More: the layer's big screen (the one-layer row's last cell)")); });
    }

    void PlayStrip::followLayers()
    {
        // one layer or two (layer B empty or not): the low row's form; a switch lays the strip out again and tells the
        // board its height; no value changes
        const bool two = ! model.layerEmpty(1);
        if (two == formTwo)
            return;
        formTwo = two;
        placeSliders();
        remake();
        if (onFormChanged)
            onFormChanged();
    }

    void PlayStrip::followRowModulation()
    {
        // WP36 at 22: no rings drawn; the rest dot under the ring when a routing moves the setting (several sources: the
        // light one), its reach on demand (hover). Each its own source in the Modulation lane's blue
        if (formTwo)
            return;
        auto& routings = synth.getModRoutings();
        for (auto& k : rowKnobs)
        {
            std::vector<kit::Ring> rings;
            if (auto* p = k->parameter())
            {
                const float v = k->value();
                for (const auto& row : routings.movers(p->getParameterID()))
                    if (! row.stale && ! row.bypassed && std::abs(row.amount) > 1.0e-6f)
                        rings.push_back({ skin().colours.laneModulationHue, v, juce::jlimit(0.0f, 1.0f, v + row.amount), row.source + 1, true });
            }
            const bool same = rings.size() == k->rings.size()
                              && std::equal(rings.begin(), rings.end(), k->rings.begin(), [](const kit::Ring& a, const kit::Ring& b)
                                            { return a.source == b.source && a.to - a.from == b.to - b.from; });
            if (! same)
            {
                k->rings = std::move(rings);
                k->repaint();
            }
        }
    }

    juce::Rectangle<float> PlayStrip::gripArea(int macro) const
    {
        // q14 A's handle: 15 square at (wx, y + 9), where the drawing's grip was
        const auto& P = placesOf(barShown);
        // the lid open (WP40): at the place's right end; 0.25.0 (D604): in the place's lower right corner where a pin's x
        // stands (a macro has no x), 3 from its right and foot, clear of the name and the value
        if (barShown)
            return { P.x(juce::jlimit(0, 7, macro)) + P.width - crossInset - handleSize, P.top + P.height - crossInset - handleSize, handleSize, handleSize };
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
        const auto& P = placesOf(barShown);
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
        const auto& P = placesOf(barShown);
        const float wx = P.text(juce::jlimit(0, 7, macro));
        // WP31: only a macro has its handle; the lid open (WP40) it sits on the value's line, not before the name
        const float grip = hasGrip(macro) && ! barShown ? handleSize + handleToName : 0.0f;
        const float w = std::min(P.room() + P.rightPad - grip, std::ceil(widthOf(macroNameFont(), k.lettered.isNotEmpty() ? k.lettered : k.name)));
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
            const auto& P = placesOf(barShown); // WP40: the open bar's dotted ring, 48
            pick.setBounds(whole(juce::Rectangle<float>(P.pickSize, P.pickSize).withCentre({ P.x(i) + P.centreX, P.top + P.height * 0.5f })));
            pick.setVisible(kindsShown[static_cast<std::size_t>(i)] == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::free));
            // 0.16.1: a pinned place's x in the open bar. 0.25.0 (D604): his .x, 16 square, 3 from the place's right and
            // foot, always drawn on a pinned place. 0.29.0 (the designer's note of 20 December, item 5): at the top right,
            // 3 from the right and the top, on a macro's place too (its click the menu's Clear, one undo step); a macro's
            // handle stays at the foot
            if (auto& cross = unpinCrosses[static_cast<std::size_t>(i)]; cross != nullptr)
            {
                const auto kind = kindsShown[static_cast<std::size_t>(i)];
                const bool pinned = kind == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::pin);
                const bool macro = kind == static_cast<int>(coolsynth::ui::InterfaceModel::KnobKind::macro);
                cross->setBounds(whole(placeCrossArea(P.x(i) + P.width, P.top)));
                cross->setVisible(barShown && (pinned || macro));
                cross->setTitle((macro ? "Clear " : "Unpin ") + model.knobName(i + 1));
                cross->setHelpText(macro ? "Clear " + model.knobName(i + 1) + ": knob " + juce::String(i + 1) + " turns free" + dot + "click"
                                         : "Unpin " + model.knobName(i + 1) + " from knob " + juce::String(i + 1) + dot + "click");
                if (cross->shown != cross->isVisible())
                {
                    cross->shown = cross->isVisible();
                    repaints().ask(*cross);
                }
            }
        }
    }

    void PlayStrip::pointerOn(const juce::Component* c)
    {
        // 0.16.1: as a card's x (WP39), drawn only while the pointer or the keys were on its place. 0.25.0 (D604): the
        // designer's page draws it always on a pinned place, so the pointer changes nothing; kept for the board's call.
        // 0.34.0 (D667): the low row's block, the pointer's segment a step lighter
        pointSegment(c == &initCap ? 0 : c == &saveCap ? 1 : c == &revert ? 2 : -1);
        for (int i = 0; i < 8; ++i)
        {
            auto& cross = unpinCrosses[static_cast<std::size_t>(i)];
            if (cross == nullptr)
                continue;
            const bool shown = cross->isVisible();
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

    juce::String PlayStrip::roomWords() const
    {
        // 0.25.0 (D604): no longer lettered on the main screen; the sound list's popup and the MCP's sound.name read it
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

    PlayStrip::Picture PlayStrip::pictureNow() const { return pictureOf(synth, model); }

    PlayStrip::Picture PlayStrip::pictureOf(SynthAudioProcessor& synth, coolsynth::ui::InterfaceModel& model)
    {
        // Every block that sounds, in order (D412): a layer's sources, its filters and shapers, the Amp, its own effects
        // I1 to I6; then the master effects F1 to F6. A filled slot switched off is left out (D417); the others keep
        // their codes. Each block's trace is its slot's in the record (LiveTap.h).
        namespace sv3 = coolsynth::synth::v3;
        Picture now;
        const auto plays = [&synth](const auto& slot)
        {
            const auto* on = synth.getValueTreeState().getRawParameterValue(slot.typeId.upToLastOccurrenceOf(".", false, false) + ".on");
            return on == nullptr || on->load() >= 0.5f;
        };
        // 0.11.0 (WP34 bundle 3): a slot's place in words, "A · VA 2", "Master · Reverb 2"; its type as shown
        namespace names = coolsynth::ui::names;
        const auto placeOfSlot = [&synth](const auto& slot)
        { return names::placeOf(synth.getValueTreeState(), slot.typeId.upToLastOccurrenceOf(".", false, false)); };
        // 0.32.0 (D647): the main value of a tile at its largest, read only while the tiles can be that large: with one
        // layer, the only full-height row (the picture compares it, so a turned knob draws the strip again then only)
        const bool valuesShown = model.layerEmpty(1);
        const auto valueOf = [&synth](Block& b, const juce::String& id, const char* name)
        {
            if (auto* parameter = synth.getValueTreeState().getParameter(id))
            {
                b.valueName = name;
                b.value = parameter->getCurrentValueAsText();
            }
        };
        const auto mainValue = [&](Block& b, const auto& slot, int section)
        {
            if (! valuesShown)
                return;
            const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
            if (section == 0)
            {
                valueOf(b, prefix + ".level", "Level");
                return;
            }
            const auto kind = section == 1 ? mainKnobs::Kind::filter : mainKnobs::Kind::effect;
            const auto settings = mainKnobs::settingsOf(synth.getValueTreeState(), kind, prefix, slot.typeName);
            const juce::String wanted = section == 1 ? "Cutoff" : "Mix";
            for (const auto& s : settings.main)
                if (s.name == wanted)
                    return valueOf(b, s.id, section == 1 ? "Cutoff" : "Mix");
            for (const auto& s : settings.rest)
                if (s.name == wanted)
                    return valueOf(b, s.id, section == 1 ? "Cutoff" : "Mix");
        };
        const auto named = [&](Block& b, const auto& slot, int section)
        {
            b.word = names::shownType(section, slot.typeName);
            b.place = placeOfSlot(slot);
            mainValue(b, slot, section);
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
                        if (section == 0) // 0.25.0 (D604): the designer's source chip, "VA 1", "VA 2"
                            row.back().numbered = names::nameOf(synth.getValueTreeState(), names::prefixOf(layer, slot.code)); // sourceNameOf's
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
            if (valuesShown)
                valueOf(row.back(), pv::mixParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "level"), "Level");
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
        now.opening = synth.openingShows() && model.layerEmpty(1);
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

    juce::String PlayStrip::bridgeWordOf(const juce::String& mode)
    {
        // the designer's bridge words: Sync and Ring shortened to three letters, FM, AM and Live whole
        if (mode == "Sync")
            return "Syn";
        if (mode == "Ring")
            return "Rng";
        return mode;
    }

    juce::String PlayStrip::chipWordOf(const Block& b)
    {
        const auto name = b.code.isEmpty() ? juce::String("Amp") : b.word.isNotEmpty() ? b.word : b.name;
        return name == "Lo-Fi" ? juce::String("LoFi") : name;
    }

    juce::String PlayStrip::chipModeOf(const Block& b)
    {
        return b.missing.isEmpty() && ! (b.colour == 0 && b.numbered.isNotEmpty()) ? b.mode : juce::String();
    }

    juce::String PlayStrip::chipCardOf(int row, const Block& b)
    {
        return juce::String(row == 0 ? "A" : row == 1 ? "B" : "M") + "." + (b.code.isEmpty() ? juce::String("AMP") : b.code);
    }

    juce::String PlayStrip::joinBefore(const std::vector<Block>& line, std::size_t i)
    {
        if (i == 0 || i >= line.size() || line[i].colour != 0 || line[i - 1].colour != 0)
            return {};
        return line[i].join.isNotEmpty() ? line[i].join : juce::String("+");
    }

    juce::String PlayStrip::stageWordsOf(int row, const Block& b)
    {
        return (row == 2 ? juce::String("Master") : row == 1 ? juce::String("B") : juce::String("A")) + dot
               + (b.code.isEmpty() ? juce::String("Amp") : b.word.isNotEmpty() ? b.word : b.name);
    }

    juce::String PlayStrip::sourceNameOf(int layer, const juce::String& code) const
    {
        // WP34's words: the type, numbered in slot order when the layer's sources hold two or more of it ("VA 2"); the
        // shared rule's numbering since 0.11.0 (WP34 bundle 3, names::nameOf)
        return coolsynth::ui::names::nameOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(layer, code));
    }

    PlayStrip::Chain PlayStrip::layOutChain(const Picture& drawn)
    {
        // 0.25.0 (D604, the designer's chain and picks-2026-12-19/master.html): the rows A and B from 50, after their
        // letters; between two chips a link (4, a 12 wide chevron, 4), or the bridge of a combined source with its mode's
        // word, or (D605) a "+" between two sources simply mixed, each in the same room. After the longer row, 3 on, the
        // bracket (9) joins both rows; a link; the master effects in columns of two (a down chevron between a column's
        // chips, a link between columns); a link into the scope. No master effects: no
        // bracket and nothing after the rows. Every chip is one width (D604, the designer's flex: each chip with its link
        // "flex: 1" in his rows' column, which ends 14 before the scope): the chips share that room evenly, the bracket
        // and the master columns counted, up to his width, five a row filling it (chipFullWidth). Where the share is at
        // the narrow padding (70 or less), the links tighten from 4 to 1 a side; a chip never under 32 (three letters
        // inside its edge and padding): at the engine's limit the chain takes the 14 before the scope.
        // a chip's word: its type as shown, "Saturator", "Distortion" (0.11.0, WP34 bundle 3); Lo-Fi as the designer
        // letters it, "LoFi" (display only)
        const auto nameOf = [](const Block& b) { return chipWordOf(b); };
        const auto cardOf = [](int row, const Block& b) { return chipCardOf(row, b); };

        Chain out;
        out.empty = { drawn.layers[0].empty(), drawn.layers[1].empty() };
        // 0.32.0 (D647): one layer (layer B empty): its row the plate's full height (both rows' 94), the master effects
        // after it in the same row, after an upright mark; two layers: the rows A and B, the master effects in columns
        // of two after the bracket
        out.single = out.empty[1];
        // (while the opening's words show in layer B's place, the one row stays 42 high above them)
        const float fullH = drawn.opening ? rowH : rowB + rowH - rowA;
        const std::array<float, 2> rowsY { rowA, rowB };
        const std::array<float, 2> rowsH { out.single ? fullH : rowH, rowH };
        const int masters = static_cast<int>(std::min<std::size_t>(drawn.effects.size(), 6));
        // with one layer the master effects stand in its row while every tile keeps 34; else in columns of two
        bool mastersInRow = out.single;
        int columns = mastersInRow ? 0 : (masters + 1) / 2;
        const auto bridgesIn = [](const std::vector<Block>& line)
        {
            int n = 0;
            for (std::size_t i = 1; i < line.size(); ++i)
                n += line[i].colour == 0 && line[i - 1].colour == 0 && line[i].join.isNotEmpty() ? 1 : 0;
            return n;
        };
        // a row's tiles and its fixed room for links of `link`: its links (a flag's at least 16), and with one layer the
        // mark and the master effects' links; with two the bracket and the columns' links
        const auto shareFor = [&](float limit, float link)
        {
            float share = tileLargest;
            for (int r = 0; r < 2; ++r)
            {
                const auto& line = drawn.layers[static_cast<std::size_t>(r)];
                if (line.empty())
                    continue;
                float tiles = static_cast<float>(line.size());
                float fixed = static_cast<float>(line.size() - 1) * link + static_cast<float>(bridgesIn(line)) * std::max(0.0f, flagLink - link);
                if (mastersInRow && masters > 0)
                {
                    tiles += static_cast<float>(masters);
                    fixed += link + masterMarkW + link + static_cast<float>(masters - 1) * link + link;
                }
                else if (columns > 0)
                {
                    tiles += static_cast<float>(columns);
                    fixed += bracketGap + bracketW + link + static_cast<float>(columns - 1) * link + link;
                }
                share = std::min(share, std::floor((limit - chipsX - fixed) / tiles));
            }
            if (drawn.layers[0].empty() && drawn.layers[1].empty() && masters > 0)
                share = std::min(share, std::floor((limit - chipsX - static_cast<float>(masters) * link) / static_cast<float>(masters)));
            return share;
        };
        // the tiles share the room evenly up to 140; at the floor's need (a share under 70, the old narrow padding) the
        // links narrow from 20 to 10; never under 34: at the engine's limit the chain takes the 14 before the scope
        float link = 2.0f * linkGap + linkMark, chip = shareFor(chainEnd, link);
        if (chip <= narrowChip)
        {
            link = narrowLink;
            chip = shareFor(chainEnd, link);
        }
        if (mastersInRow && masters > 0 && chip < tileFloor)
        {
            // one layer too full for its master effects in its row: in columns of two after the bracket, as with two
            mastersInRow = false;
            columns = (masters + 1) / 2;
            link = 2.0f * linkGap + linkMark;
            chip = shareFor(chainEnd, link);
            if (chip <= narrowChip)
            {
                link = narrowLink;
                chip = shareFor(chainEnd, link);
            }
        }
        if (chip < tileFloor)
            chip = std::max(shareFor(scopeX, link), std::min(tileFloor, chip));
        chip = juce::jlimit(1.0f, tileLargest, chip);
        out.chipWidth = chip;
        out.link = link;
        out.crowded = chip <= narrowChip;
        const std::size_t longest = std::max(drawn.layers[0].size(), drawn.layers[1].size());
        const auto rowsEndFor = [&](float c, float l)
        {
            float end = chipsX;
            for (const auto& line : drawn.layers)
                if (! line.empty())
                    end = std::max(end, chipsX + static_cast<float>(line.size()) * c + static_cast<float>(line.size() - 1) * l
                                            + static_cast<float>(bridgesIn(line)) * std::max(0.0f, flagLink - l));
            return longest > 0 ? end : chipsX;
        };

        // a chip's one line: its name and mode ("Ladder · LP12") where they fit, else its name, else its short name
        // (the approved list), else its first three letters; one type reads alike on the chain (D524)
        // 0.32.0 (D647): from the middle step on, the lamp's room (6 in, 6 across, 4 after) before the name
        const float inner = chip >= tileMiddle ? chip - tileNameX - chipEdge - chipPadOf(chip) : chip - 2.0f * chipEdge - 2.0f * chipPadOf(chip);
        // 0.25.0 (D604, the designer's chain): a source's chip its numbered name alone ("VA 1", no shape); narrowed, its
        // short name with the number, else its first three letters. A short name too wide at the engine's limit ("Comp"
        // in a 32 chip) is cut to three letters ("Com"), never fewer
        const auto labelOf = [&](const Block& b)
        {
            const auto fits = [&](const juce::String& s) { return widthOf(chipFont(), s) <= inner; };
            if (chip < tileMiddle)
            {
                // 0.32.0 (D647): the smallest step's short name from the designer's list, centred
                const auto brief = designerShort(b.colour == 0 && b.numbered.isNotEmpty() ? b.numbered : nameOf(b));
                if (fits(brief))
                    return brief;
                // never under three letters: "V Cho" too wide reads "VCho", else "VCh"
                const auto bare = brief.upToFirstOccurrenceOf(" ", false, false);
                if (bare.length() >= 3)
                    return fits(bare) ? bare : bare.substring(0, 3);
                const auto joined = brief.removeCharacters(" ");
                return fits(joined) ? joined : joined.substring(0, 3);
            }
            if (b.colour == 0 && b.numbered.isNotEmpty())
            {
                // one type reads alike on the chain (D524): a form is taken only when every source of the type fits it
                // ("VA 1" may fit where "VA 2" does not)
                const auto type = nameOf(b);
                const auto numberOf = [](const juce::String& numbered)
                { return numbered.substring(numbered.length() - 2).startsWithChar(' ') ? numbered.getLastCharacters(2) : juce::String(); };
                const auto allFit = [&](bool brief)
                {
                    for (const auto& layer : drawn.layers)
                        for (const auto& other : layer)
                            if (other.colour == 0 && other.numbered.isNotEmpty() && nameOf(other) == type)
                                if (! fits(brief ? shortNameOf(type) + numberOf(other.numbered) : other.numbered))
                                    return false;
                    return true;
                };
                if (allFit(false))
                    return b.numbered;
                if (allFit(true))
                    return shortNameOf(type) + numberOf(b.numbered);
                return (shortNameOf(type) != type ? shortNameOf(type) : type).substring(0, 3);
            }
            const auto name = nameOf(b);
            if (const auto mode = chipModeOf(b); mode.isNotEmpty())
                if (const auto both = name + dot + mode; fits(both))
                    return both;
            if (fits(name) || b.code.isEmpty())
                return name;
            const auto brief = shortNameOf(name);
            if (brief != name && fits(brief))
                return brief;
            return (brief != name ? brief : name).substring(0, 3);
        };
        const auto place = [&](const Block& b, int row, juce::Rectangle<float> area)
        {
            Chip c;
            c.block = b;
            c.row = row;
            c.area = area;
            c.shown = labelOf(b);
            // 0.25.0 (D604): a source's chip shows no shape, so it says none
            c.detail = b.missing.isNotEmpty() ? missingWords : b.colour == 0 && b.numbered.isNotEmpty() ? juce::String() : b.mode;
            c.card = cardOf(row, b);
            c.step = tileStep(area);
            out.chips.push_back(c);
        };

        for (int r = 0; r < 2; ++r)
        {
            const auto& line = drawn.layers[static_cast<std::size_t>(r)];
            const float y = rowsY[static_cast<std::size_t>(r)], h = rowsH[static_cast<std::size_t>(r)];
            float x = chipsX;
            for (std::size_t i = 0; i < line.size(); ++i)
            {
                if (i > 0)
                {
                    // before a source: its bridge when it acts on the one before (its mode's word), else (D605,
                    // picks-2026-12-19/sources.html) a "+" in the same room, the two simply mixed; both name the pair
                    // (chain.A.G2.join). Before the rest, from the last source on, a chevron
                    const auto join = joinBefore(line, i);
                    const bool source = join.isNotEmpty();
                    const bool bridge = source && join != "+";
                    const float room = bridge ? std::max(link, flagLink) : link;
                    out.joins.push_back({ { x, y, room, h }, bridge ? bridgeWordOf(line[i].join) : source ? juce::String("+") : juce::String(),
                                          bridge ? 0 : source ? 2 : 1, false, source ? cardOf(r, line[i]) : juce::String() });
                    x += room;
                }
                place(line[i], r, { x, y, chip, h });
                x += chip;
            }
            out.ends[static_cast<std::size_t>(r)] = line.empty() ? -1.0f : x;
            if (! line.empty())
                out.rows[static_cast<std::size_t>(r)] = { letterX, y, x - letterX, h };
        }
        out.right = rowsEndFor(chip, link);
        if (mastersInRow && masters > 0)
        {
            // one layer (0.32.0): a link, the upright mark, a link, then the master effects in the same row, a link
            // between each and into the scope
            const float y = rowA, h = fullH;
            float x = out.right;
            if (! drawn.layers[0].empty())
            {
                out.joins.push_back({ { x, y, link, h }, {}, 1, false });
                x += link;
                out.masterMark = x + masterMarkW * 0.5f;
                x += masterMarkW;
            }
            for (int i = 0; i < masters; ++i)
            {
                out.joins.push_back({ { x, y, link, h }, {}, 1, false });
                x += link;
                place(drawn.effects[static_cast<std::size_t>(i)], 2, { x, y, chip, h });
                x += chip;
            }
            out.joins.push_back({ { x, y, std::max(link, scopeX - x), h }, {}, 1, false });
            out.right = std::max(scopeX, x + link);
        }
        else if (columns > 0)
        {
            // the bracket's upright line in the middle of its 9; its stub out to the link
            const float b0 = out.right + bracketGap;
            out.bracketX = b0 + bracketW * 0.5f;
            const float bothTop = rowA, bothH = rowB + rowH - rowA;
            float x = b0 + bracketW;
            for (int col = 0; col < columns; ++col)
            {
                out.joins.push_back({ { x, bothTop, link, bothH }, {}, 1, false });
                x += link;
                const std::size_t first = static_cast<std::size_t>(col) * 2;
                const bool pair = first + 1 < drawn.effects.size() && first + 1 < 6;
                if (pair)
                {
                    place(drawn.effects[first], 2, { x, rowA, chip, rowH });
                    out.joins.push_back({ { x, rowA + rowH, chip, rowB - rowA - rowH }, {}, 4, false });
                    place(drawn.effects[first + 1], 2, { x, rowB, chip, rowH });
                }
                else
                    place(drawn.effects[first], 2, { x, bothTop + (bothH - rowH) * 0.5f, chip, rowH });
                x += chip;
            }
            // into the scope: the last link reaches the scope's edge
            out.joins.push_back({ { x, bothTop, std::max(link, scopeX - x), bothH }, {}, 1, false });
            out.right = std::max(scopeX, x + link);
        }
        // 0.34.0 (D666, low-row-2026-12-23 part 1): a full-height tile narrower than 76 shows the picture too, on top, the
        // name under it, and the main value where every such tile holds it (the value's name too where every one holds
        // both); alike over the strip
        bool allBoth = true, allValue = true, anyTall = false;
        for (auto& c : out.chips)
        {
            c.tall = c.area.getHeight() >= tileLargeHeight && c.step != 2;
            if (! c.tall)
                continue;
            anyTall = true;
            const float room = c.area.getWidth() - 2.0f * (chipEdge + chipPadOf(c.area.getWidth()));
            const bool value = c.block.value.isNotEmpty() && widthOf(kit::cssFont(kit::Face::mono, 10.0f), c.block.value) <= room;
            const bool name = value && widthOf(kit::cssFont(kit::Face::label, 9.0f), c.block.valueName) <= room;
            allValue = allValue && value;
            allBoth = allBoth && name;
        }
        if (anyTall)
            for (auto& c : out.chips)
                if (c.tall)
                    c.tallValue = allBoth ? 2 : allValue ? 1 : 0;
        return out;
    }

    juce::String PlayStrip::shortNameOf(const juce::String& type)
    {
        // The approved list (WP10 chunk 2, D412, D413; coolsynth-etched-live-picture.html's SHORT, ?q=6), in this one
        // place: every type not in it stays whole
        static const std::pair<const char*, const char*> list[] {
            { "Wavetable", "WT" }, { "String", "Str" }, { "Sample", "Smp" },
            { "Ladder", "Ldr" }, { "Formant", "Form" }, { "Crusher", "Crush" }, { "Folder", "Fold" },
            { "Phaser", "Pha" }, { "Flanger", "Flng" }, { "Chorus", "Cho" }, { "Delay", "Dly" }, { "Reverb", "Rev" },
            { "Compressor", "Comp" }, { "Stutter", "Stut" }, { "Vintage Chorus", "VCho" }, // 0.26.0: the Chorus's with a V
            { "Tremolo", "Trem" }, // 0.33.0
            { "Saturator", "Sat" }, { "Distortion", "Dist" } // the two Drives as shown (0.11.0, WP34 bundle 3)
        };
        for (const auto& [name, brief] : list)
            if (type == name)
                return brief;
        return type;
    }

    juce::String PlayStrip::designerShort(const juce::String& name)
    {
        // the designer's list (his note of 20 December, "Short names for tags"); unchanged: VA, Noise, FM2, FM4, Modal,
        // Grain, Chip, SVF, Comb, Diode, Amp, LoFi, EQ, Pump, Room, Pitch, Macro and Default
        static const std::pair<const char*, const char*> list[] {
            { "Wavetable", "Wave" }, { "String", "Str" }, { "Sample", "Smpl" }, { "Ladder", "Ldr" }, { "Crusher", "Crush" },
            { "Folder", "Fold" }, { "Saturator", "Sat" }, { "Formant", "Form" }, { "Distortion", "Dist" }, { "Phaser", "Phsr" },
            { "Flanger", "Flngr" }, { "Chorus", "Cho" }, { "Vintage Chorus", "V Cho" }, { "Delay", "Dly" }, { "Reverb", "Rev" },
            { "Compressor", "Comp" }, { "Stutter", "Stut" }, { "Tremolo", "Trem" }, { "Source", "Src" }
        };
        // a slot's number after the type ("Ladder 2", "Source 3")
        auto type = name, number = juce::String();
        if (const int space = name.lastIndexOfChar(' '); space > 0 && name.substring(space + 1).containsOnly("0123456789"))
        {
            type = name.substring(0, space);
            number = name.substring(space);
        }
        for (const auto& [full, brief] : list)
            if (type == full)
                return brief + number;
        return name;
    }

    juce::String PlayStrip::pinTagShort(const juce::String& tag)
    {
        const auto head = tag.upToFirstOccurrenceOf(dot, true, false);
        if (head == tag)
            return tag;
        return head + designerShort(tag.substring(head.length()));
    }

    juce::Rectangle<float> PlayStrip::placeCrossArea(float placeRight, float placeTop)
    {
        // his .x, 16 square, 3 from the place's right and top: the distances the x had at the foot (D604; his page's 7
        // from the right and 4 from the top to its glyph)
        return { placeRight - crossInset - crossSize, placeTop + crossInset, crossSize, crossSize };
    }

    float PlayStrip::tagRightMost(float placeRight)
    {
        // the x's glyph (Inter 14, centred in its square): its distance from the place's right; a tag keeps 1.5 times that
        // before the glyph
        const float advance = kit::shapedWidth(kit::cssFont(kit::Face::label, 14.0f), juce::String(juce::CharPointer_UTF8("\xc3\x97")));
        const float edge = crossInset + (crossSize - advance) * 0.5f;
        return placeRight - edge - advance - 1.5f * edge;
    }

    float PlayStrip::crossGlyphLeft(float placeRight)
    {
        const float advance = kit::shapedWidth(kit::cssFont(kit::Face::label, 14.0f), juce::String(juce::CharPointer_UTF8("\xc3\x97")));
        return placeRight - crossInset - (crossSize + advance) * 0.5f;
    }

    void PlayStrip::followPicked()
    {
        for (std::size_t i = 0; i < chipViews.size() && i < laid.chips.size(); ++i)
            if (const float alpha = rowDimmed(laid.chips[i].row) ? 0.5f : 1.0f; ! juce::approximatelyEqual(chipViews[i]->getAlpha(), alpha))
                chipViews[i]->setAlpha(alpha);
    }

    void PlayStrip::showPicture(Picture now)
    {
        picture = std::move(now);
        laid = layOutChain(picture);
        // the chosen stage goes with its chip; the output stays chosen (0.25.0: the scope's click, always there)
        if (chosen != outputCard && chosen.isNotEmpty()
            && std::none_of(laid.chips.begin(), laid.chips.end(), [this](const Chip& c) { return c.card == chosen; }))
            chosen.clear();
        // 0.29.0 (item 2): the module the lock pins removed: the lock stays, on the output
        if (lockedScope && lockedCard != outputCard
            && std::none_of(laid.chips.begin(), laid.chips.end(), [this](const Chip& c) { return c.card == lockedCard; }))
        {
            lockedCard = outputCard;
            lockedWords = "Output";
            if (scopeLock != nullptr)
                scopeLock->repaint();
            if (scope != nullptr)
                scope->redraw();
        }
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
        followPicked();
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
            // 0.32.0 (D647): the row's letter a button 20 by the row's height; a click picks the layer. With one layer
            // nothing to pick: layer B's has no row
            const float y = r == 0 ? rowA : rowB;
            const float h = laid.single && r == 0 && ! picture.opening ? rowB + rowH - rowA : rowH;
            letters[r]->setBounds(whole({ letterX, y, letterW, h }));
            letters[r]->setVisible(! (laid.single && r == 1));
        }
        placeOpening();
        showLetterHints();
        watchModes();
        followScopeAsk();
        remake();
        showSilent(silent);
    }

    void PlayStrip::showJoins()
    {
        // WP34, D605: each link between two sources its spot and name, "chain.A.G2.join": "link between VA 1 and VA 2:
        // Sync, a pink flag lettered Syn (VA 2 synced to VA 1); ..."; a plain pair "...: mixed, a plus (VA 2 mixed with VA 1)"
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
            // D605: a combined pair's pink flag with its word ("Sync" lettered "Syn"), a plain pair's "+"; a click goes to
            // the combine block between the two source cards
            const auto kind = mode.isEmpty() ? juce::String("mixed") : mode;
            const auto drawn = mode.isEmpty() ? juce::String("a plus") : "a pink flag lettered " + j.text;
            const auto between = "between " + other + " and " + self;
            v.words = "link " + between + ": " + kind + ", " + drawn + " (" + how + "); a click goes to its block, card." + j.card + ".combine";
            v.brief = owner + ": " + other + " and " + self + " " + kind + " (" + drawn + ")";
            v.setBounds(whole(j.area));
            v.setTitle(owner + dot + "Link " + between + ": " + kind);
            // the hint line: "Link between VA 1 and VA 2: FM · click: go to its block"
            if (const auto hint = "Link " + between + ": " + kind + dot + "click: go to its block"; hint != v.getHelpText())
                v.setHelpText(hint);
            v.setVisible(true);
            map.add("chain." + owner + "." + after->block.code + ".join", v, [&v] { return v.words; });
        }
        for (; used < joinViews.size(); ++used)
            joinViews[used]->setVisible(false);
    }

    void PlayStrip::placeOpening()
    {
        if (openingLineShown)
            openingLine.setBounds(whole({ chipsX, rowB + rowH * 0.5f - 8.0f, scopeX - 14.0f - chipsX, 16.0f }));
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
        // 0.29.0 (item 2): a second click on the chosen chip shows the output again; locked, the scope stays on its lock
        // (scopeTarget), the chip still chosen and its card taken
        chosen = chosen == c.card ? outputCard : c.card;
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
        // WP32 fork 2 A: the main output on the scope, all voices, framed on the newest voice's pitch; 0.25.0 (D604): a
        // click on the scope, "→ Out" gone from the chain
        chosen = outputCard;
        trace("the scope clicked: the output");
        followScopeAsk();
        remake();
    }

    const PlayStrip::Chip* PlayStrip::chosenChip() const
    {
        const auto& target = chosenStage(); // 0.29.0: locked, the lock's stage
        if (target.isEmpty() || target == outputCard)
            return nullptr;
        for (const auto& c : laid.chips)
            if (c.card == target)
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
        if (chosenStage() == outputCard)
            return coolsynth::synth::v3::liveScopeOutput;
        if (const auto* c = chosenChip(); c != nullptr && c->block.wave >= 0)
            return scopeCodeOf(c->row, c->block);
        return -1;
    }

    int PlayStrip::scopeCodeOf(int row, const Block& b)
    {
        if (b.wave < 0)
            return -1;
        return row < 2 ? row * 16 + b.wave : coolsynth::synth::v3::liveScopeMaster + b.wave;
    }

    void PlayStrip::followScopeAsk()
    {
        const int code = scopeCodeNow(), layer = layerInView();
        if (code == askedCode && layer == askedLayer)
            return;
        askedCode = code;
        askedLayer = layer;
        synth.getLiveState().askScope(code, layer);
        showScopeHint();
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
        // meters' (the OUT meter's fill, WP32's mFill); 0.25.0 (D604): the output and nothing chosen take the designer's
        // light trace (scopeTrace #f4f8fa)
        const auto& p = skin().colours;
        if (chosenStage() == outputCard || defaultOnTail())
            return p.scopeTrace;
        if (const auto* c = chosenChip())
            return chipHueOf(p, c->block.colour);
        return p.scopeTrace;
    }

    juce::String PlayStrip::scopeHead() const
    {
        // "Scope · A · Ladder", "Scope · Master · Delay", "Scope · Output"; nothing chosen "Scope · A · Amp", the layer in
        // view's
        if (chosenStage() == outputCard)
            return "Scope" + dot + "Output";
        if (const auto* c = chosenChip())
            return "Scope" + dot + stageWordsOf(c->row, c->block);
        if (defaultOnTail())
            return "Scope" + dot + "Output";
        return "Scope" + dot + (layerInView() == 1 ? juce::String("B") : juce::String("A")) + dot + "Amp";
    }

    juce::String PlayStrip::scopeSays() const
    {
        // "scope, Scope · A · Ladder, Newest voice (the stage A.P1, chosen), E4 at 329.6 Hz, synced to its pitch, its trace
        // moving, peak -12.0 dB; on the hint line: E4 · 329.6 Hz, synced to its pitch"
        const int code = scopeCodeNow();
        auto words = "scope, " + scopeHead() + ", " + scopeWhoWords();
        if (lockedScope)
            words << ", locked: Locked to " << lockedWords << " beside the padlock, the module pinned, the trace live";
        else
            words << ", not locked";
        if (lockedScope)
            words << " (the stage " << lockedCard << ", locked; the chip chosen " << (chosen.isEmpty() ? juce::String("none") : chosen) << ")";
        else if (chosen == outputCard)
            words << " (the main output, chosen by a click on the scope)";
        else if (chosen.isNotEmpty())
            words << " (the stage " << chosen << ", chosen)";
        else
            words << " (nothing chosen: the newest voice after its Amp in layer " << (layerInView() == 1 ? "B" : "A") << ")";
        words << ", asked code " << code << " in layer " << (layerInView() == 1 ? "B" : "A");
        if (scope->resting)
            words << ", nothing playing: a flat line, No note on the hint line";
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
            words << "; on the hint line: " << scope->noteWords << (scope->syncWords.isNotEmpty() ? ", " + scope->syncWords : juce::String());
        }
        return words + " (a chip's click chooses the stage; a click on the scope, not locked, the main output)";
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
        return name.text() + dot + tempo.text() + " BPM" + dot + voices.text() + dot + loadText + band; // 0.25.0: the room is the sound list's
    }

    juce::String PlayStrip::pictureSays() const
    {
        // "A: VA (Saw) + Noise → SVF (LP12) → Amp → Chorus; B: empty; the master: Delay; off, left out: none; chips
        // full width", each chip with what it shows where that is not its whole name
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
                // WP32: a stage quiet while notes play, its name dimmed (0.25.0: one line, no "Silent" word)
                const bool silent = i < 64 && (silentShown >> i & 1u) != 0u;
                if (c.block.missing.isNotEmpty())
                    s << " (a red dot, " << c.block.missing << " (file missing))"; // K15
                else if (c.detail.isNotEmpty())
                    s << " (" << c.detail << ")";
                if (silent)
                    s << " (silent: dimmed)";
                if (const auto whole = c.block.code.isEmpty() ? juce::String("Amp") : c.block.word.isNotEmpty() ? c.block.word : c.block.name;
                    c.shown != whole && c.shown != whole + dot + c.block.mode && c.shown != c.block.numbered)
                    s << " (shown " << c.shown << ")";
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
        lines.add("the master: " + (effects.isEmpty() ? juce::String("no effects") : effects + " (after the bracket, in columns of two, into the scope)"));
        // D605: each link between two sources, its kind and how it is drawn ("A: VA 1 and VA 2 FM (a pink flag lettered
        // FM)", "A: VA 2 and VA 3 mixed (a plus)"); a click on one goes to its block
        juce::StringArray links;
        for (const auto& v : joinViews)
            if (v->isVisible())
                links.add(v->brief);
        lines.add("links: " + (links.isEmpty() ? juce::String("none") : links.joinIntoString(", ") + " (a click on one goes to its combine block)"));
        lines.add("off, left out: " + (picture.off.isEmpty() ? juce::String("none") : picture.off.joinIntoString(", ")));
        lines.add(laid.crowded ? "narrowed: chips " + juce::String(juce::roundToInt(laid.chipWidth)) + " wide, links " + juce::String(juce::roundToInt(laid.link))
                               : "chips full width, " + juce::String(juce::roundToInt(laid.chipWidth)) + " wide");
        if (chosen.isNotEmpty())
            lines.add("chosen " + chosen);
        return lines.joinIntoString("; ");
    }

    void PlayStrip::lookAgain()
    {
        // "Look again" (WP03's structure epoch): rebinds the knobs (another layer, another sound's macro names) and
        // makes the kept images again only when what is printed changed
        followLayers(); // 0.34.0: layer B added or taken out switches the low row's form
        bindKnobs();
        followRowModulation();
        auto now = pictureNow();
        std::array<juce::String, 8> names;
        for (int i = 0; i < 8; ++i)
            names[static_cast<std::size_t>(i)] = macros[static_cast<std::size_t>(i)]->name + "\x02" + macros[static_cast<std::size_t>(i)]->lettered + (macros[static_cast<std::size_t>(i)]->hasSetting() ? "" : "\x01");
        showLetterHints(); // another sound in a layer
        const bool tagsMoved = followTags();
        if (now != picture)
            showPicture(std::move(now));
        if (names != shownNames || tagsMoved)
        {
            shownNames = names;
            macroPlate->remake();
        }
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
        for (auto& k : rowKnobs) // 0.34.0: the one-layer row's (Unison pale unless Mode is Unison)
        {
            if (k->refresh())
                k->setHelpText(k->hint());
            if (k->takeIdleChange())
                idleMoved = true;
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

    void PlayStrip::setNavigation(const std::vector<juce::Rectangle<float>>& recesses, const std::vector<juce::Rectangle<float>>& buttonAreas)
    {
        if (recesses == navRecesses && buttonAreas == navButtons)
            return;
        navRecesses = recesses;
        navButtons = buttonAreas;
        // 0.33.0 (D653): the bar's row after the navigation, 10 after its last recess
        rowStartNow = recesses.empty() ? topLayout::navLeft : std::round(recesses.back().getRight() + barGap);
        tap.setBounds(whole(tapArea(rowStartNow)));
        tempo.setBounds(whole(tempoArea(tapShown, rowStartNow)));
        undoCap.setBounds(whole(undoArea(tapShown, rowStartNow)));
        redoCap.setBounds(whole(redoArea(tapShown, rowStartNow)));
        arp.setBounds(whole(arpArea(tapShown, rowStartNow)));
        remake();
    }

    void PlayStrip::showTap(bool shown)
    {
        if (shown == tapShown)
            return;
        tapShown = shown;
        tap.setVisible(shown);
        // 0.25.0: TAP before the tempo; the tempo, Undo, Redo and Arp after it move by its room and gap
        tempo.setBounds(whole(tempoArea(tapShown, rowStartNow)));
        undoCap.setBounds(whole(undoArea(tapShown, rowStartNow)));
        redoCap.setBounds(whole(redoArea(tapShown, rowStartNow)));
        arp.setBounds(whole(arpArea(tapShown, rowStartNow)));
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
        // 0.32.0 (D647): the picked layer (the Matrix's tab keeps the layer last picked) has its row's plate and lit letter
        if (const int picked = view.tab < 2 ? view.tab : juce::jlimit(0, 1, view.lastLayerTab); picked != pickedShown)
        {
            pickedShown = picked;
            followPicked();
            remake();
        }
        if (view.tab != tabShown) // the chain's letter of the layer in view in ink; the scope's default head and ask follow
        {
            tabShown = view.tab;
            if (scope != nullptr)
                followScopeAsk();
            remake();
        }
        if (followController()) // K10, K11: the marks and the tags are in the kept images
            remakeAll();
        // Save and Revert dark while the sound reads "(edited)" (WP10 chunk 6, D430; 0.25.0 grey and idle while not)
        followEdited();
        // the Arp button's lamp and words follow the arp in view (WP11); the lamp is in the kept image (0.25.0)
        if (arp.refresh() || arp.isLit() != arpLampShown)
        {
            arpLampShown = arp.isLit();
            remake();
        }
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
                // 0.25.0 (D604): the designer's groove under a fader or a slider (a track wider than tall)
                if (k.placement.has_value())
                {
                    const auto track = k.placement->track + origin;
                    if (track.getWidth() > track.getHeight())
                        kit::topCard::drawSliderGroove(g, skin(), track);
                    else
                        kit::topCard::drawFaderGroove(g, skin(), track);
                }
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
        if (nameToo) // 0.31.0: an idle knob's name pale with it (the designer's point 4)
            letter(g, Knob::nameFont(), k.hasSetting() && ! free && k.idle() ? Knob::paleInk(p.ink) : dimName ? p.dim : p.ink, k.name, name.getX(),
                   name.getCentreY(), name.getWidth(), juce::Justification::centred);
    }

    void PlayStrip::paintChip(juce::Graphics& g, const Chip& c, bool silent) const
    {
        // 0.25.0 (D604, the designer's chip): the well, 6 round; chosen, a 2 px edge in its section's colour on the same
        // ground (no fill). Its one line (Inter SemiBold 10) in its section's colour, narrowed chips' centred, fitted to
        // the room; silent (notes playing, the stage quiet), in the well's dim. The level bar's track along its foot (the
        // fill and the peak are the ChipView's). A missing file: a red dot at its top right.
        const auto& p = skin().colours;
        const auto hue = chipHueOf(p, c.block.colour);
        const bool isChosen = chosen == c.card;
        const auto a = c.area;
        kit::noteDrawn("chip", a, c.shown);
        g.setColour(kit::topCard::coloursOf(p).wellGround);
        g.fillRoundedRectangle(a, 6.0f);
        if (isChosen)
        {
            g.setColour(hue);
            g.drawRoundedRectangle(a.reduced(chipEdge * 0.5f), 6.0f - chipEdge * 0.5f, chipEdge);
        }
        const auto ink = silent ? p.wellDim : hue;
        const auto track = barTrackArea(a, laid.crowded);
        kit::noteDrawn("bar", track, c.card);
        g.setColour(p.barTrack);
        g.fillRoundedRectangle(track, 2.0f);
        const float pad = chipEdge + chipPadOf(a.getWidth());
        // 0.34.0 (D666): a tall tile under 76 wide (Chip::tall): the picture on top, 8 to 34 (8 to 58 with no value), its
        // name and lamp 30 lower (55 with no value), the value's lines as the largest tile's
        const float nameDown = c.tall ? (c.tallValue > 0 ? tallNameDown : tallNameDownNoValue) : 0.0f;
        if (c.tall)
        {
            const float pictureH = c.tallValue > 0 ? tilePictureH : tallPictureHNoValue;
            const auto pictureArea = juce::Rectangle<float>(a.getX() + pad, a.getY() + tallPictureTop, a.getWidth() - 2.0f * pad, pictureH);
            drawTilePicture(g, c.block, pictureArea, silent ? p.wellDim : (c.block.colour == 3 ? p.wellInk : hue));
            kit::noteDrawn("picture", pictureArea, c.card);
            const float room = a.getWidth() - 2.0f * pad;
            if (c.tallValue == 2)
                letter(g, kit::cssFont(kit::Face::label, 9.0f), p.wellDim, c.block.valueName, a.getX() + pad, a.getY() + tileValueNameY + 5.5f, room);
            if (c.tallValue >= 1)
            {
                letter(g, kit::cssFont(kit::Face::mono, 10.0f), p.wellInk, c.block.value, a.getX() + pad, a.getY() + tileValueY + 6.0f, room);
                kit::noteDrawn("value", { a.getX() + pad, a.getY() + (c.tallValue == 2 ? tileValueNameY : tileValueY), room, c.tallValue == 2 ? 23.0f : 12.0f },
                               c.block.value);
            }
        }
        if (c.step == 0)
        {
            // 0.32.0 (D647): the smallest step, the short name centred; 0.34.0: a tall one's name whole, in the tile less
            // its edge and 1 where the padding leaves too little
            float room = a.getWidth() - 2.0f * pad, x = a.getX() + pad;
            if (c.tall && widthOf(chipFont(), c.shown) > room)
            {
                room = a.getWidth() - 2.0f * (chipEdge + 1.0f);
                x = a.getX() + chipEdge + 1.0f;
            }
            letter(g, fittedTo(chipFont(), c.shown, room), ink, c.shown, x, a.getY() + chipNameMiddle + nameDown, room, juce::Justification::centred);
        }
        else
        {
            // the middle and largest steps: the on/off lamp (every tile on the strip sounds: lit), then the name
            const juce::Rectangle<float> lamp { a.getX() + tileLampX, a.getY() + tileLampY + nameDown + (c.tall ? tallLampDown : 0.0f), tileLampSize, tileLampSize };
            g.setColour(kit::bar::colour::lamp(true));
            g.fillEllipse(lamp);
            kit::noteDrawn("lamp", lamp, c.card);
            const float room = a.getWidth() - tileNameX - pad;
            letter(g, fittedTo(chipFont(), c.shown, room), ink, c.shown, a.getX() + tileNameX, a.getY() + chipNameMiddle + nameDown, room, juce::Justification::centredLeft);
        }
        if (c.step == 2)
        {
            // the largest step: the small picture 26 high, the main value's name and the value
            const auto pictureArea = juce::Rectangle<float>(a.getX() + pad, a.getY() + tilePictureTop, a.getWidth() - 2.0f * pad, tilePictureH);
            drawTilePicture(g, c.block, pictureArea, silent ? p.wellDim : (c.block.colour == 3 ? p.wellInk : hue));
            kit::noteDrawn("picture", pictureArea, c.card);
            if (c.block.value.isNotEmpty())
            {
                const float room = a.getWidth() - 2.0f * pad;
                letter(g, fittedTo(kit::cssFont(kit::Face::label, 9.0f), c.block.valueName, room), p.wellDim, c.block.valueName, a.getX() + pad,
                       a.getY() + tileValueNameY + 5.5f, room);
                letter(g, fittedTo(kit::cssFont(kit::Face::mono, 10.0f), c.block.value, room), p.wellInk, c.block.value, a.getX() + pad,
                       a.getY() + tileValueY + 6.0f, room);
                kit::noteDrawn("value", { a.getX() + pad, a.getY() + tileValueNameY, room, 23.0f }, c.block.value);
            }
        }
        if (c.block.missing.isNotEmpty())
        {
            const juce::Rectangle<float> spot { a.getRight() - 7.0f, a.getY() + 3.0f, 4.0f, 4.0f };
            g.setColour(p.alarmOnDark);
            g.fillEllipse(spot);
            kit::noteDrawn("mark", spot, "missing");
        }
    }

    void PlayStrip::drawTilePicture(juce::Graphics& g, const Block& b, juce::Rectangle<float> area, juce::Colour ink)
    {
        // the drawing's picture kinds by type (page.js PIC): a source's wave (Noise its noise), a filter's low-pass (the
        // Comb its teeth), the Amp's envelope, an effect's own sign; drawn 1.5 wide in the tile's hue
        const auto name = b.name;
        const float x0 = area.getX(), w = area.getWidth(), top = area.getY() + 2.0f, h = area.getHeight() - 4.0f, mid = top + h * 0.5f;
        juce::Path path;
        const auto wave = [&](float cycles, float phase, float amp)
        {
            for (int i = 0; i <= 48; ++i)
            {
                const float t = static_cast<float>(i) / 48.0f;
                const float y = mid - amp * h * 0.5f * std::sin(juce::MathConstants<float>::twoPi * (cycles * t + phase));
                i == 0 ? path.startNewSubPath(x0 + t * w, y) : path.lineTo(x0 + t * w, y);
            }
        };
        if (b.colour == 3)
        {
            // the envelope: attack, decay to the sustain, held, release
            path.startNewSubPath(x0, top + h);
            path.lineTo(x0 + w * 0.15f, top);
            path.lineTo(x0 + w * 0.35f, top + h * 0.4f);
            path.lineTo(x0 + w * 0.7f, top + h * 0.4f);
            path.lineTo(x0 + w, top + h);
        }
        else if (b.colour == 0)
        {
            if (name.startsWith("Noise"))
            {
                juce::Random random(7);
                for (int i = 0; i <= 32; ++i)
                {
                    const float y = mid + (random.nextFloat() - 0.5f) * h;
                    i == 0 ? path.startNewSubPath(x0, y) : path.lineTo(x0 + w * static_cast<float>(i) / 32.0f, y);
                }
            }
            else
                wave(2.0f, 0.0f, 1.0f);
        }
        else if (b.colour == 1)
        {
            if (name.startsWith("Comb"))
            {
                for (int i = 0; i < 6; ++i)
                {
                    const float x = x0 + w * (static_cast<float>(i) + 0.5f) / 6.0f;
                    path.startNewSubPath(x, top + h);
                    path.lineTo(x, top + h * 0.2f);
                }
            }
            else
            {
                // a low-pass: flat, a small bump at the corner, down to the floor
                path.startNewSubPath(x0, mid);
                path.lineTo(x0 + w * 0.5f, mid);
                path.quadraticTo(x0 + w * 0.62f, top, x0 + w * 0.7f, mid);
                path.quadraticTo(x0 + w * 0.8f, top + h, x0 + w, top + h);
            }
        }
        else if (name.contains("Delay") || name.contains("Echo"))
        {
            for (int i = 0; i < 5; ++i)
            {
                const float x = x0 + w * (static_cast<float>(i) + 0.5f) / 5.0f, lift = h * (1.0f - 0.18f * static_cast<float>(i));
                path.startNewSubPath(x, top + h);
                path.lineTo(x, top + h - lift);
            }
        }
        else if (name.contains("Reverb"))
        {
            path.startNewSubPath(x0, top + h);
            path.lineTo(x0 + w * 0.08f, top);
            path.quadraticTo(x0 + w * 0.3f, top + h * 0.9f, x0 + w, top + h);
        }
        else if (name.contains("Chorus") || name.contains("Phaser") || name.contains("Flanger") || name.contains("Ensemble"))
        {
            wave(1.5f, 0.0f, 0.8f);
            wave(1.5f, 0.12f, 0.8f);
        }
        else if (name.contains("Tremolo"))
        {
            // 0.33.0: a wave whose level swells and falls twice across
            for (int i = 0; i <= 96; ++i)
            {
                const float t = static_cast<float>(i) / 96.0f;
                const float level = 0.55f + 0.45f * std::cos(juce::MathConstants<float>::twoPi * 2.0f * t);
                const float y = mid - level * h * 0.5f * std::sin(juce::MathConstants<float>::twoPi * 8.0f * t);
                i == 0 ? path.startNewSubPath(x0, y) : path.lineTo(x0 + t * w, y);
            }
        }
        else if (name.contains("Compressor") || name.contains("Limiter") || name.contains("Pump"))
        {
            path.startNewSubPath(x0, top + h);
            path.lineTo(x0 + w * 0.55f, top + h * 0.35f);
            path.lineTo(x0 + w, top + h * 0.2f);
        }
        else if (name.contains("EQ"))
        {
            path.startNewSubPath(x0, mid);
            path.lineTo(x0 + w * 0.3f, mid);
            path.quadraticTo(x0 + w * 0.5f, top - h * 0.4f, x0 + w * 0.7f, mid);
            path.lineTo(x0 + w, mid);
        }
        else if (name.contains("Crush") || name.contains("LoFi") || name.contains("Lo-Fi"))
        {
            for (int i = 0; i <= 8; ++i)
            {
                const float t = static_cast<float>(i) / 8.0f;
                const float y = mid - h * 0.45f * std::sin(juce::MathConstants<float>::twoPi * t);
                if (i == 0)
                    path.startNewSubPath(x0, y);
                else
                {
                    path.lineTo(x0 + t * w, path.getCurrentPosition().y); // a step: held, then the new level
                    path.lineTo(x0 + t * w, y);
                }
            }
        }
        else
        {
            // a shaper's bend: a wave clipped flat at its tops
            for (int i = 0; i <= 48; ++i)
            {
                const float t = static_cast<float>(i) / 48.0f;
                const float s = juce::jlimit(-0.6f, 0.6f, std::sin(juce::MathConstants<float>::twoPi * 2.0f * t));
                const float y = mid - s / 0.6f * h * 0.5f;
                i == 0 ? path.startNewSubPath(x0 + t * w, y) : path.lineTo(x0 + t * w, y);
            }
        }
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(area.toNearestIntEdges());
        g.setColour(ink);
        g.strokePath(path, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void PlayStrip::paintJoin(juce::Graphics& g, const Join& j) const
    {
        // 0.25.0 (D604): a chevron (6 by 10, 1.5 round, the ink) in the middle of the link; down between a master
        // column's chips; a combined source's bridge (his M0 0 H12 L20 12 L12 24 H0 Z) across the link, 24 high, in the
        // sources' colour, its mode's word upright on its body (Inter SemiBold 9 in the well's dark), read from the foot
        const auto& p = skin().colours;
        const auto c = kit::topCard::coloursOf(p);
        if (j.kind == 0)
        {
            const auto bridge = j.area.withSizeKeepingCentre(j.area.getWidth(), 24.0f);
            kit::topCard::drawBridge(g, p.source, bridge);
            const float point = std::min(8.0f, bridge.getWidth() * 0.5f);
            const auto body = bridge.withWidth(bridge.getWidth() - point);
            juce::Graphics::ScopedSaveState s(g);
            const auto centre = body.getCentre();
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, centre.x, centre.y));
            const auto font = fittedTo(bridgeFont(), j.text, bridge.getHeight() - 2.0f);
            letter(g, font, c.wellGround, j.text, centre.x - bridge.getHeight() * 0.5f, centre.y, bridge.getHeight(), juce::Justification::centred);
        }
        else if (j.kind == 2)
        {
            // D605 (picks-2026-12-19/sources.html): a plain pair's "+", Inter SemiBold 14 in the dim ink, in the middle of
            // the link, no wider than a chevron's 12
            letter(g, fittedTo(plusFont(), j.text, linkMark), p.dim, j.text, j.area.getX(), j.area.getCentreY(), j.area.getWidth(), juce::Justification::centred);
        }
        else
            kit::topCard::drawChevron(g, c.chevron, j.area.getCentre(), j.kind == 4);
    }

    void PlayStrip::paintChain(juce::Graphics& g) const
    {
        const auto& p = skin().colours;
        // 0.32.0 (D647): two layers: the picked row on a pale plate from the look's accent, the other row's letter and
        // tiles at half strength; one layer: its letter plain, no plate (nothing to pick). 0.33.0 (the owner, TODO.md):
        // plain letters, no lamp and no box; the picked row's in full ink on its plate
        const int picked = pickedShown < 0 ? 0 : pickedShown;
        for (int r = 0; r < 2; ++r)
        {
            const auto row = laid.rows[static_cast<std::size_t>(r)];
            const float y = r == 0 ? rowA : rowB;
            const float h = row.isEmpty() ? rowH : row.getHeight();
            if (laid.single && r == 1)
                continue;
            const juce::Rectangle<float> button { letterX, y, letterW, h };
            if (! laid.single && r == picked && ! row.isEmpty())
            {
                const auto plate = juce::Rectangle<float>(row.getX() - 4.0f, y - 4.0f, row.getWidth() + 8.0f, h + 8.0f);
                g.setColour(p.picked);
                g.fillRoundedRectangle(plate, 8.0f);
                kit::noteDrawn("plate", plate, "picked");
                letter(g, rowLetterFont(), kit::bar::colour::pickedInk(p).withAlpha(1.0f), r == 0 ? "A" : "B", letterX, y + h * 0.5f, letterW, juce::Justification::centred);
                kit::noteDrawn("letter", button, r == 0 ? "A picked" : "B picked");
                continue;
            }
            const auto ink = rowDimmed(r) ? p.dim.withMultipliedAlpha(0.5f) : laid.single ? p.ink : p.dim;
            letter(g, rowLetterFont(), ink, r == 0 ? "A" : "B", letterX, y + h * 0.5f, letterW, juce::Justification::centred);
            kit::noteDrawn("letter", button, r == 0 ? "A" : "B");
        }
        // an empty layer: the dashed box with its words (layer A only: layer B has no row while it is empty); layer B's
        // place holds the opening's words while they show (0.9.5)
        const float room = scopeX - 14.0f - chipsX;
        for (int r = 0; r < 2; ++r)
        {
            if (! laid.empty[static_cast<std::size_t>(r)])
                continue;
            const float y = r == 0 ? rowA : rowB;
            const float h = rowH;
            if (r == 1 && ! openingLineShown)
                continue;
            if (r == 1 && openingLineShown)
            {
                // its amber lead, then 6 after it the rest in ink, in the chip's lettering, the small words if too long
                const auto lead = openingLead(), rest = openingRest();
                auto font = chipFont();
                if (widthOf(font, lead) + 6.0f + widthOf(font, rest) > room)
                    font = type::silk();
                letter(g, font, p.amber, lead, chipsX, y + h * 0.5f);
                letter(g, font, p.ink, rest, chipsX + widthOf(font, lead) + 6.0f, y + h * 0.5f, room - widthOf(font, lead) - 6.0f);
                continue;
            }
            const juce::Rectangle<float> box { chipsX, y, emptyBoxW, h };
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
        // 0.32.0 (D647): what stands in a row at half strength is drawn at half strength (its joins and its tiles)
        const auto rowOfArea = [this](juce::Rectangle<float> a)
        {
            if (laid.single)
                return 0;
            if (juce::approximatelyEqual(a.getY(), rowA) && a.getHeight() <= rowH + 0.5f)
                return 0;
            if (juce::approximatelyEqual(a.getY(), rowB) && a.getHeight() <= rowH + 0.5f)
                return 1;
            return 2;
        };
        for (const auto& j : laid.joins)
        {
            const bool dimmed = j.kind != 4 && rowDimmed(rowOfArea(j.area));
            if (dimmed)
                g.beginTransparencyLayer(0.5f);
            paintJoin(g, j);
            if (dimmed)
                g.endTransparencyLayer();
        }
        // one layer (0.32.0): the upright mark before the master effects, as high as the bracket's upright would stand
        if (laid.masterMark >= 0.0f)
        {
            const auto rowArea = laid.rows[0];
            const float top = rowArea.getY() + 6.0f, bottom = rowArea.getBottom() - 6.0f;
            g.setColour(kit::topCard::coloursOf(p).chevron);
            g.drawLine(laid.masterMark, top, laid.masterMark, bottom, 1.5f);
            kit::noteDrawn("mark", { laid.masterMark - 0.75f, top, 1.5f, bottom - top }, "upright");
        }
        // the bracket (0.25.0, picks-2026-12-19/master.html): an arm from each row's last chip at its middle to the
        // upright line, the line between them, and from its middle (the columns' middle) out to the link
        if (laid.bracketX >= 0.0f)
        {
            const float x = laid.bracketX, both = rowA + (rowB + rowH - rowA) * 0.5f;
            float top = both, bottom = both;
            juce::Path bracket;
            for (int r = 0; r < 2; ++r)
                if (const float end = laid.ends[static_cast<std::size_t>(r)]; end >= 0.0f)
                {
                    const float y = (r == 0 ? rowA : rowB) + rowH * 0.5f;
                    bracket.startNewSubPath(end, y);
                    bracket.lineTo(x, y);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            bracket.startNewSubPath(x, top);
            bracket.lineTo(x, bottom);
            bracket.startNewSubPath(x, both);
            bracket.lineTo(x + bracketW * 0.5f, both);
            g.setColour(kit::topCard::coloursOf(p).chevron);
            g.strokePath(bracket, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            kit::noteDrawn("mark", bracket.getBounds().expanded(0.75f), "bracket");
        }
        for (std::size_t i = 0; i < laid.chips.size(); ++i)
        {
            const bool dimmed = rowDimmed(laid.chips[i].row);
            if (dimmed)
                g.beginTransparencyLayer(0.5f);
            paintChip(g, laid.chips[i], i < 64 && (silentShown >> i & 1u) != 0u);
            if (dimmed)
                g.endTransparencyLayer();
        }
        // a muted layer (U6): its row under the plate's own colour at 60 %, "Muted" under its letter, dim
        if (picture.muted == 0 || picture.muted == 1)
        {
            const auto m = static_cast<std::size_t>(picture.muted);
            const float y = m == 0 ? rowA : rowB;
            const float h = rowH;
            if (laid.ends[m] >= 0.0f)
            {
                g.setColour(p.strip.withAlpha(0.6f));
                g.fillRect(juce::Rectangle<float>(chainX - 2.0f, y - 1.0f, laid.ends[m] - chainX + 4.0f, h + 2.0f));
            }
            const auto font = kit::cssFont(kit::Face::labelBold, 8.0f);
            const float w = widthOf(font, "Muted");
            letter(g, font, p.dim, "Muted", std::max(chainPlate.getX() + 3.0f, letterX + letterW * 0.5f - w * 0.5f), y + h * 0.5f + 13.0f);
        }
    }

    void PlayStrip::paintTopBar(juce::Graphics& g) const
    {
        // 0.25.0 (D604, the designer's header): the logo; TAP in the app; the tempo in its dark well; Undo and Redo his
        // joined pair of icons, each at .4 with nothing to take; the Arp button with its lamp; at the right Panic and the
        // gear. The voices and the CPU reading are live (Readouts).
        const auto& p = skin().colours;
        paintTitle(g);
        // 0.33.0 (D653): the navigation's recesses, and under each of its buttons its shadow (the buttons are the Editor's)
        for (const auto& recess : navRecesses)
            kit::bar::navRecess(g, skin(), recess);
        for (std::size_t i = 0; i < navButtons.size(); ++i)
        {
            // a joined group's inner corners square: the layers (0, 1) and Play | Synth | Matrix (3, 4, 2; 0.35.1),
            // the buttons listed in Editor::Button's order
            const bool squareLeft = i == 1 || i == 4 || i == 2, squareRight = i == 0 || i == 3 || i == 4;
            kit::bar::navShadow(g, navButtons[i], ! squareLeft, ! squareRight);
        }
        if (tapShown)
            tap.paintStill(g, tapArea(rowStartNow));
        kit::drawWell(g, skin(), tempoArea(tapShown, rowStartNow), 4.0f, p.nameWell);
        for (const auto* b : { &undoCap, &redoCap })
        {
            const bool isRedo = b == &redoCap;
            const auto area = isRedo ? redoArea(tapShown, rowStartNow) : undoArea(tapShown, rowStartNow);
            kit::noteDrawn("cap", area, isRedo ? "redo" : "undo");
            g.setColour(p.topButton);
            g.fillPath(kit::bar::part(area, ! isRedo, isRedo));
            kit::bar::undoIcon(g, p.topInk.withMultipliedAlpha(b->isEnabled() ? 1.0f : 0.4f), area, isRedo);
        }
        {
            // his .hb with the lamp 12 in (7 across) and the word 7 after it
            const auto area = arpArea(tapShown, rowStartNow);
            kit::drawTopCap(g, skin(), area);
            kit::bar::navLamp(g, { area.getX() + 12.0f + 3.5f, area.getCentreY() }, arp.isLit()); // 0.33.0: the navigation's lamp
            letterCaps(g, type::cap(), p.topInk, "Arp", area.getX() + 26.0f, area.getCentreY());
        }
        panic.paintStill(g, panicArea());
        kit::drawTopCap(g, skin(), prefsArea());
        kit::bar::gearIcon(g, p.topInk, prefsArea());
    }

    void PlayStrip::paintBar(juce::Graphics& g, const Section& row) const
    {
        // 0.34.0 (D667, the drawing low-row-2-2026-12-23, lr2.css): on the card's ground, two dark units in the same form,
        // the top bar's dark face, 6 round at their outer corners only, the card's ground showing 1 px between the
        // segments (the thin light lines), no recess, no edge. The sound's: ‹ | the name with its ▾ (the Readout's) | ›.
        // Init | Save | Revert: Inter 600 12 in the light ink; Save's lamp 6 across, the title bar's soft cyan-white with
        // its glow while the sound is edited; with nothing to save Save and Revert in the dim ink (topDim) and a click
        // does nothing. The pointer's segment a step lighter (86 % of the face, 14 % of the ink), not a dim one.
        const auto& p = skin().colours;
        const auto o = row.getPosition().toFloat();
        const auto segment = [&](juce::Rectangle<float> area, bool first, bool last, bool lit)
        {
            g.setColour(lit ? p.topButton.interpolatedWith(p.topInk, 0.14f) : p.topButton);
            g.fillPath(kit::bar::part(area, first, last));
        };
        // the sound's unit
        kit::noteDrawn("unit", unitArea() - o, "sound");
        kit::noteDrawn("cap", previousArea() - o, previous.text());
        segment(previousArea() - o, true, false, false);
        letterCaps(g, arrowFont(), p.topInk, previous.text(), previousArea().getX() - o.x, previousArea().getCentreY() - o.y, arrowWidth, juce::Justification::centred);
        kit::noteDrawn("cap", nameArea() - o, "sound name");
        segment(nameArea() - o, false, false, false);
        kit::noteDrawn("cap", nextArea() - o, next.text());
        segment(nextArea() - o, false, true, false);
        letterCaps(g, arrowFont(), p.topInk, next.text(), nextArea().getX() - o.x, nextArea().getCentreY() - o.y, arrowWidth, juce::Justification::centred);
        // the block
        kit::noteDrawn("unit", blockArea() - o, "block");
        const std::array<const CapButton*, 3> parts { &initCap, &saveCap, &revert };
        for (int i = 0; i < 3; ++i)
        {
            const auto area = blockSegment(i) - o;
            const bool acts = i == 0 || editedShown;
            kit::noteDrawn(segmentLit == i && acts ? "cap lit" : "cap", area, parts[static_cast<std::size_t>(i)]->text());
            segment(area, i == 0, i == 2, segmentLit == i && acts);
            const auto ink = acts ? p.topInk : p.topDim;
            float x = area.getX() + segmentPad;
            if (i == 1)
            {
                const auto dot = juce::Rectangle<float>(saveLampSize, saveLampSize).withCentre({ x + saveLampSize * 0.5f, area.getCentreY() });
                if (editedShown)
                {
                    juce::Path round;
                    round.addEllipse(dot);
                    kit::drawPathShadow(g, kit::bar::colour::navLamp(true).withAlpha(0.7f), 5, round);
                }
                g.setColour(editedShown ? kit::bar::colour::navLamp(true) : p.topButton.interpolatedWith(p.topInk, 0.3f));
                g.fillEllipse(dot);
                kit::noteDrawn("lamp", dot, editedShown ? "on" : "off");
                x += saveLampRoom;
            }
            letterCaps(g, rowWordFont(), ink, parts[static_cast<std::size_t>(i)]->text(), x, area.getCentreY());
        }
    }

    void PlayStrip::pointSegment(int segment)
    {
        const int now = juce::isPositiveAndBelow(segment, 3) ? segment : -1;
        if (now == segmentLit)
            return;
        segmentLit = now;
        if (lidRowSection != nullptr)
            lidRowSection->remake();
    }

    void PlayStrip::paintStill(juce::Graphics& g)
    {
        paintPanel(g);
        // the top bar (STRIP-MAIN's part, 0.25.0): the logo, the buttons, the tempo's glass
        paintTopBar(g);
        // 0.25.1: no rule at 47 under the top bar, as the designer's page has none (0.15.0 drew one there)
        // the top card from here (STRIP-CARD's part, 0.25.0)
        paintCard(g);
    }

    void PlayStrip::paintCard(juce::Graphics& g) const
    {
        // 0.25.0 (D604): the designer's card, its chain plate and faders plate, the sliders along its foot
        const auto& p = skin().colours;
        kit::topCard::drawCard(g, skin(), topLayout::cardFor(formTwo)); // 0.34.0: one layer's 32 taller (the row's two lines)
        kit::topCard::drawPlate(g, skin(), chainPlate);
        kit::topCard::drawPlate(g, skin(), fadersPlate);
        paintChain(g);

        // the scope's well (the trace, the padlock and its words are the Scope's and the ScopeLock's)
        kit::noteDrawn("screen", scopeBox, "scope");
        g.setColour(kit::topCard::coloursOf(p).wellGround);
        g.fillRoundedRectangle(scopeBox, 6.0f);

        // the faders: each its groove (paintKnobStill), its meter window; no names (the caps are lettered)
        for (int j = 0; j < 4; ++j)
            kit::topCard::drawMeterWindow(g, skin(), meterWindowOf(j));
        for (const auto& k : faders)
            paintKnobStill(g, *k, k->getPosition().toFloat(), false, false, false);

        // the sliders (0.34.0, D667, lr2.css cs-slider.hs): each its name at its left in the pinned row's name type, pale
        // with the slider while idle; its groove; its centre tick (0 %), 1.5 wide, 3 in from the travel's top and foot,
        // in the ink at .55, under the thumb
        // 0.34.0 (variant K): with one layer the grid's small knobs, Brightness and Space with them: each knob's still part,
        // its name over its value (the knob draws the value), left-aligned, pale with an idle knob (olr2.css .ski.idle)
        if (! formTwo)
        {
            const auto small = [this, &g, &p](const Knob& k)
            {
                const auto at = k.getPosition().toFloat();
                paintKnobStill(g, k, at, false, false, false);
                const auto name = k.nameArea() + at;
                letter(g, Knob::nameFont(), k.idle() ? Knob::paleInk(p.ink) : p.ink, k.name, name.getX(), name.getCentreY(), name.getWidth() + 2.0f);
            };
            for (const auto& k : sliders)
                small(*k);
            for (const auto& k : rowKnobs)
                small(*k);
        }
        for (const auto& k : sliders)
        {
            if (! formTwo)
                break;
            const auto at = k->getPosition().toFloat();
            paintKnobStill(g, *k, at, false, false, false);
            const auto name = k->nameArea() + at;
            letter(g, macroNameFont(), k->idle() ? Knob::paleInk(p.ink) : p.ink, k->name, name.getX(), name.getCentreY(), name.getWidth() + 2.0f);
            if (k->placement.has_value())
            {
                const auto track = k->placement->track + at;
                const float travelTop = track.getCentreY() - sliderH * 0.5f;
                const juce::Rectangle<float> tick { track.getCentreX() - sliderTickW * 0.5f, travelTop + sliderTickInset, sliderTickW, sliderH - 2.0f * sliderTickInset };
                g.setColour(p.ink.withMultipliedAlpha(0.55f));
                g.fillRect(tick);
                kit::noteDrawn("tick", tick, k->name);
            }
        }

        // K11 (D467 B): the controller's marks beside the sliders, and beside the faders' meters (0.35.1: stacked, 13 apart)
        const int firstFader = 8 + static_cast<int>(sliders.size());
        for (int i = 8; i < static_cast<int>(marksShown.size()); ++i)
            if (const auto& marks = marksShown[static_cast<std::size_t>(i)]; ! marks.isEmpty())
            {
                const auto o = marksOrigin(i);
                if (i < firstFader)
                    paintControllerBadges(g, skin(), o.x, o.y, marks);
                else
                    for (int m = 0; m < marks.size(); ++m)
                        (void) paintControllerBadge(g, skin(), o.x, o.y + 13.0f * static_cast<float>(m), marks[m]);
            }
    }

    juce::Rectangle<float> PlayStrip::placeArea(int knob) const
    {
        // q1's lit place: the knob's x - 4, the plate's top + 3, 148 by 58, in the Macros strip
        if (knob < 1 || knob > 8 || macros[static_cast<std::size_t>(knob - 1)] == nullptr)
            return {};
        const auto at = macros[static_cast<std::size_t>(knob - 1)]->getPosition().toFloat();
        if (barShown) // WP40: the open bar's place, its own plate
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
        // the designer's Pinned bar, 88 high 10 down, each place its own plate. 0.25.0 (D604): his pinned row, no
        // label, his card alone on the content's width round the places (no grained plate, no inset)
        const auto& p = skin().colours;
        const bool bar = barShown;
        const auto& P = placesOf(bar);
        const float y = P.top;
        const juce::Rectangle<float> plate = bar ? juce::Rectangle<float> { topLayout::left, pinnedBarTop, topLayout::right - topLayout::left, barPlateHeight }
                                                 : juce::Rectangle<float> { topLayout::left, y, topLayout::right - topLayout::left, macroPlateH };
        kit::noteDrawn("strip", plate); // the open bar's too (WP40)
        if (bar)
        {
            // 0.25.0 (D604): no label strip; his card, 8 round, the card's shadow and light line, the row's whole box
            kit::drawPlate(g, skin(), plate, false, false, std::nullopt, 8.0f);
            kit::noteDrawn("pinned box", plate);
        }
        else
        {
            // 0.13.0 (D560): the designer's grain on the Pinned strip, and its plain tag as Always's
            kit::drawLaneGround(g, skin(), plate, 8.0f, p.strip, section.boardOrigin());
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
            if (bar) // WP40: each place its own plate; 0.25.0 (D604): his place colour, 8 round
            {
                const juce::Rectangle<float> place { px, y, P.width, P.height };
                g.setColour(p.pinnedPlace);
                g.fillRoundedRectangle(place, placeCorner);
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
                g.fillRoundedRectangle(place, placeCorner);
                g.setColour(hue);
                g.drawRoundedRectangle(place.reduced(0.75f), placeCorner - 0.75f, 1.5f);
                kit::noteDrawn("macro selected", place, juce::String(i + 1));
            }
            if (lit)
            {
                // 0.29.0 (the designer's note of 20 December, item 3): a pinned knob or a macro under the pointer keeps the
                // outline only, its place its own fill; a free place (pick mode, its "+" pointed at) keeps the ink's wash
                const auto place = placeArea(i + 1);
                if (free)
                {
                    g.setColour(p.ink.withAlpha(p.light ? 0.14f : 0.10f));
                    g.fillRoundedRectangle(place, placeCorner);
                }
                g.setColour(p.ink);
                g.drawRoundedRectangle(place.reduced(0.75f), placeCorner - 0.75f, 1.5f);
                kit::noteDrawn("pick place", place, juce::String(i + 1));
            }
            // the place's number: the lid closed at its top left; open (WP40), the designer's badge on the knob's middle,
            // 18 across in the chosen tab's colours, the digit in JetBrains Mono Medium 10 (0.25.0: his white digit, badgeInk)
            const auto badge = [&]
            {
                const auto centre = k.getPosition().toFloat() + k.centre();
                const auto disc = juce::Rectangle<float>(18.0f, 18.0f).withCentre(centre);
                g.setColour(p.tabOn); // 0.29.0 (item 3): lit, it does not invert
                g.fillEllipse(disc);
                letter(g, kit::cssFont(kit::Face::monoBold, 10.0f), p.badgeInk, juce::String(i + 1), disc.getX(), disc.getCentreY(),
                       disc.getWidth(), juce::Justification::centred);
                kit::noteDrawn("number", disc, juce::String(i + 1));
            };
            if (! bar)
                letter(g, macroNumberFont(), lit ? p.ink : p.dim, juce::String(i + 1), px + 2.0f, y + 6.0f + 6.0f, 10.0f);
            if (free && bar)
            {
                // WP40 (D566): an empty place, the designer's dotted ring 48 round the knob's middle, 2 wide in the dim
                // ink, and its number; lit, the ring whole in the ink. No name, no "Free". 0.25.0 (D604): the ring
                // filled in his empty colour, its dots his #7f909b
                const auto centre = k.getPosition().toFloat() + k.centre();
                const auto ring = juce::Rectangle<float>(48.0f, 48.0f).withCentre(centre).reduced(1.0f);
                kit::noteDrawn("free ring", ring);
                g.setColour(p.pinnedEmptyFill);
                g.fillEllipse(ring.expanded(1.0f));
                g.setColour(lit ? p.ink : p.pinnedEmptyDots);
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
            letter(g, macroNameFont(), dimName ? Knob::paleInk(p.ink) : p.ink, k.lettered.isNotEmpty() ? k.lettered : k.name, nx, y + P.nameTop + P.nameHeight * 0.5f,
                   P.room() - (nx - wx)); // WP37: "Oct", "Res" on a pin under its setting's name
            // its tag at y 40, 15 high, at most 94 wide, words 5 in (WP31 "The tags"): a pin's words in its section's
            // colour on the well, Fresh with an edge in it; a macro's in the well's ink, a neutral edge; a default's
            // "Default" in the dim ink on no fill, a dashed edge
            // armed (WP35): "Armed" in its place, on the macro's colour, lettered as the handle's arrows, Ice's edge the ink
            const bool armed = macro && armedPlace == i + 1;
            auto tagWords = armed ? juce::String("Armed") : macroTags[static_cast<std::size_t>(i)];
            // WP40: the open bar's place has 72 for the words; a macro's "Macro · 3 settings" is "Macro · 3" there
            // 0.25.0 (D604): his tag's padding 1 4, the words 4 in each side; "Macro · 3 settings" is cut likewise
            const float tagPad = bar ? 4.0f : 5.0f;
            // 0.29.0 (the designer's note of 20 December, item 5): the x at the place's top right, on the tag's line: the
            // tag ends 1.5 times the x's distance from the right before it, its module by his short name (the owner's
            // pick: always short); a tag that still does not fit comes nearer, never past 3 before the x's glyph
            const bool crossed = bar && (macro || kind == coolsynth::ui::InterfaceModel::KnobKind::pin);
            const float tagRoom = crossed ? tagRightMost(px + P.width) - wx : P.room();
            if (bar && ! armed)
                tagWords = pinTagShort(tagWords);
            if (bar && macro && ! armed && std::ceil(widthOf(macroTagFont(), tagWords)) + 2.0f * tagPad > tagRoom)
                tagWords = tagWords.upToLastOccurrenceOf(" setting", false, false);
            tagsLettered[static_cast<std::size_t>(i)] = tagWords;
            if (const auto tag = tagWords; tag.isNotEmpty())
            {
                const auto font = macroTagFont();
                const float room = crossed ? std::max(tagRoom, std::min(std::ceil(widthOf(font, tag)) + 2.0f * tagPad, crossGlyphLeft(px + P.width) - 3.0f - wx))
                                           : P.room(); // WP40: the open bar's tag over the name, 14 high (the designer's)
                const juce::Rectangle<float> box { wx, y + P.tagTop, std::min(room, std::ceil(widthOf(font, tag)) + 2.0f * tagPad), P.tagHeight };
                kit::noteDrawn(armed ? "tag armed" : "tag", box, tag);
                const auto inner = box.reduced(0.5f);
                if (armed)
                {
                    const auto hue = p.macro[static_cast<std::size_t>(i)];
                    g.setColour(hue);
                    g.fillRoundedRectangle(box, 3.0f);
                    g.setColour(p.light ? p.ink : hue);
                    g.drawRoundedRectangle(inner, 3.0f, 1.0f);
                    letter(g, font, p.light ? juce::Colours::white : p.desk, tag, box.getX() + tagPad, box.getCentreY(), box.getWidth() - 2.0f * tagPad);
                }
                else if (bar && kind != coolsynth::ui::InterfaceModel::KnobKind::defaultPin)
                {
                    // 0.25.0 (D604): his tag, #141b20 in both looks, 3 round, no edge, the words in the target's hue (a
                    // macro's in its own colour)
                    g.setColour(kit::bar::colour::tagGround());
                    g.fillRoundedRectangle(box, 3.0f);
                    const auto ink = macro ? p.macro[static_cast<std::size_t>(i)] : tagHues[static_cast<std::size_t>(i)];
                    letter(g, font, ink, tag, box.getX() + tagPad, box.getCentreY(), box.getWidth() - 2.0f * tagPad);
                }
                else if (kind == coolsynth::ui::InterfaceModel::KnobKind::defaultPin)
                {
                    juce::Path edge, dashed;
                    edge.addRoundedRectangle(inner, 3.0f);
                    const float dashes[] { 3.0f, 2.0f };
                    juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
                    g.setColour(p.dim);
                    g.fillPath(dashed);
                    letter(g, font, p.dim, tag, box.getX() + tagPad, box.getCentreY(), box.getWidth() - 2.0f * tagPad);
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
                    letter(g, font, ink, tag, box.getX() + tagPad, box.getCentreY(), box.getWidth() - 2.0f * tagPad);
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
