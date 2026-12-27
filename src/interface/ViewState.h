#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <set>

#include <juce_data_structures/juce_data_structures.h>

/*
    What the new panel has open and folded (D375, docs/design/INTERFACE_ARCHITECTURE.md "The window"). Owned by the
    processor beside InterfaceModel. Folded rows, compact cards and (0.25.0, D604) the four views are kept per
    computer; the tab with a host's project (0.9.2), never in the app.
    Message thread.
*/
namespace coolsynth::ui
{
    /** The board's heights in design pixels, read from the approved whole-window drawing,
        docs/design/mockups/coolsynth-etched-window.html (2026-11-28, the frame's getBoundingClientRect at width 1280,
        in its states "Lid closed", "Lid open", the compact and folded one, and the Matrix as a list and as a grid).
        Measured with one CSS pixel on one device pixel: on a scaled screen the browser draws the drawing's 1 pixel
        lines thinner, and every height comes out some pixels short (the first measure, 610 for the closed lid, was
        taken that way). The fractions are the drawing's line heights; designHeight() rounds the sum. */
    namespace designHeights
    {
        // 0.10.0 (WP29 bundle 2, docs/design/mockups/coolsynth-redesign-r1.html): the top bar and the strip were 164,
        // where the top bar, the picture's strip and the knobs' strip were 324.34. 0.15.0 (WP40, the designer's board):
        // 184, the top bar 48 and the strip's plates from 58 to 184 (his 185 less one: a multiple of 4 keeps every part under it
        // on whole pixels at 125, 150 and 175 %, as 164 did); every part below 20 lower (the lid closed 559).
        inline constexpr double topStrip = 184.0, oldTop = 324.34;
        // Lid closed, keys shown (0.10.1, WP30 "The measures"): the top 164, the lanes 8 under it and 192 high (the lid's
        // and the Macros button at their open-lid places over the Chord lane), the Macros strip 72 (8 and its plate 64),
        // 8 of ground, the hint line 26, the keys 56, their margin 12 and the frame's edge 1: 539 (559 from 0.15.0). 467 with the Macros
        // strip hidden by its button, 471 with the keys folded, 399 with both.
        // 0.18.0 (WP42, the designer's closed lid): the Pinned bar right under the top (10 and 88, the open lid's), the lanes 10
        // under it and 192 high, the hint line 13 under them: 592, 494 with the Pinned bar hidden.
        inline constexpr double macroStrip = 98.0, lanesClosed = 10.0 + 192.0, groundClosed = 13.0;
        inline constexpr double lidClosed = topStrip + lanesClosed + macroStrip + groundClosed + 26.0 + 69.0;
        // Lid open on layer A or B, nothing folded or compact (WP29, M.mod and the drawing's sum): the top 164, the tab
        // row 34, the lanes 8 under it, the Sources, Filters and effects lanes 122 each and 8 apart, the modulation lane
        // 170 (its chips 48 with 4 over them, the modulator row's panel 110 with 4 over and under it) 8 under the
        // effects, the hint line 8 under it, 26, and the keys 69: 869. An unfolded card grows over the lanes below it
        // and changes nothing here.
        // WP40 (D566, the designer's board, docs/design/interface-packages/WP40-simplified-layout.md): under today's top
        // 164, the tab row 10 under it and 28 high (38), the lanes 10 under that; the Pinned bar (10 and 88) between when
        // it shows; Sources and Filters 109 each, 8 apart; the modulation lane 9 under Filters; the effects 10 under it,
        // 109; the hint line 13 under the effects, 26; the keys 69. 0.15.0: the top 184 and the modulation lane 158
        // (its tiles 44 and the settings card 96, 6 round each): 852, 950 with the Pinned bar.
        // 0.34.0 (D666): underTabs, filtersToModulation and modulationToEffects 8, effectsToHint 6 (the tightened panel)
        inline constexpr double tabRow = 38.0, underTabs = 8.0, lane = 109.0, sourcesToFilters = 8.0, filtersToModulation = 8.0,
                                modulationLane = 158.0, modulationToEffects = 8.0, effectsToHint = 6.0, pinnedBar = 98.0;
        // 0.25.1 (the designer's page): the modulation lane 10 under Filters (was 9) and the hint line 12 under the
        // effects (was 13), as the bar went 1 up (10 under the card): the lanes from the modulation lane down keep their
        // places, everything from the bar to Filters is 1 higher
        inline constexpr double laneGap = 8.0; // the closed lid's and the Matrix's notes keep it
        inline constexpr double layerOpen = topStrip + tabRow + underTabs + lane + sourcesToFilters + lane + filtersToModulation + modulationLane
                                            + modulationToEffects + lane + effectsToHint + 26.0 + 69.0;
        // Added, layer tabs only: more than 11 sources shown (WP29), a second line of tiles 50 lower (44 and 6, 0.15.0).
        inline constexpr double modulatorLine = 50.0;
        // Lid open on the Matrix, as a list and as a grid, with the drawing's 13 routings; a row of the list is 32.
        // A note of what the drawing measures only: the Matrix is as tall as the layer tab last in view (D377), and
        // nothing computes with these.
        inline constexpr double matrixList = 1028.34;
        inline constexpr double matrixGrid = 973.84;
        // Taken off, in any state: the keys folded (56 and their margin 12).
        inline constexpr double keysFolded = 68.0;
        // Taken off, layer tabs only: the settings card hidden by the Mods eye, its 96 and the 6 under it (0.29.0, the
        // designer's note of 20 December, item 11; 0.15.0 to 0.28.0 folded to its line of 24, 72).
        inline constexpr double modulatorRowFolded = 98.0; // 0.34.0 (D666): the card 94 and the 4 under it (102 before)
        // WP39 (0.12.0): compact cards went, and with them the lower Sources and Filters lanes; a lane keeps its
        // height whatever its cards' sizes (folded, normal).

        // 0.25.0 (D604, the designer's page "Consolidate master stuff"): no lid; four views a player shows and hides,
        // stacked under the bar (plugin/panel/TopLayout.h). The top bar and the strip to 232; the bar's 10 of ground and
        // its plates' 38 (48); then each section shown 10 under the one before: Controls (the pinned row, his card 76: 86), Play
        // (the Arp, Chord and Voices lanes, 192: 202), Editor (the lanes from the first one 10 under the bar to the
        // effects' foot, as the open lid's sum less its tab row: 10 + 109 + 8 + 109 + 9 + 158 + 10 + 109 = 522, a second
        // line of tiles 50 more, the settings card folded 72 less); the hint line 13 under the last section and 26 high;
        // the keys 69, or 1 (the frame's edge) with Keys off.
        // 0.25.1 (D619, the designer's page): the bar 47 (9 under the strip's foot, 10 under the card), the editor 523 (the
        // modulation lane 10 under Filters), the hint line 12 under the last section, the keys 68 (56 and his 12 under
        // them, no frame's edge) or, hidden, 6 of band under the line (his hint band 34 from the face's foot).
        // 0.29.0 (the designer's note of 20 December, items 12 and 13): Play in two rows of lanes 97 high, 10 apart: 204
        // 0.33.0 (D651, D656): the navigation row (48) went into the top bar; the strip's bar took 34 of it (the top card
        // to 265: 232 and 33), the rows below the other 14 with their gaps unchanged: Sources and Filters 4 each, the
        // Mods and Fx lanes 3 each; the Play view's two rows 7 each (218). The window keeps its heights.
        // 0.34.0 (D666, the drawing low-row-2-2026-12-23's tightened panel): the strip 216 (the top bar 48 and its card
        // 56 to 216, the bar in the card's low row); every row 8 from the next, the rows' extras gone; a lane 102 (its
        // cards 94, 4 over and under), the Mods lane 150 (4, the tiles 44, 4, the card 94, 4); the Layer lane (D665) the
        // editor's first, 99 (its cards 91: no Fold); the pinned row 68; the hint line 6 under the last lane (the face's
        // 8 and the hint's 6 and 10 of padding where they were 10, 8 and 12: 6 less), 26; the keys 68.
        // The fullest two-layer panel (Controls, Editor and Keys, both layers, every lane): 216 + 76 + 595 + 32 + 68 = 987.
        inline constexpr double sourcesExtra = 0.0, filtersExtra = 0.0, modulationExtra = 0.0, effectsExtra = 0.0;
        inline constexpr double stripTop = 216.0, bar = 0.0, sectionGap = 8.0, controls = 68.0, play = 216.0;
        inline constexpr double arpEnhancedExtra = 112.0; // 0.33.0 (D655): the enhanced Arp row, one row (104) and a gap more
        inline constexpr double tightLane = 102.0, layerLane = 99.0, tightModulationLane = 150.0, tightGap = 8.0;
        /** A lane's cards 4 under its top and 4 over its foot (Rack.cpp takes it from here, the facts serve it). */
        inline constexpr double laneTopPad = 4.0;
        /** The Layer lane and the gap over it: shown with the Editor's layer tabs, or with the Play view alone. */
        inline constexpr double layerRoom = tightGap + layerLane;
        inline constexpr double editorLanes = layerRoom + tightGap + tightLane + tightGap + tightLane + tightGap + tightModulationLane + tightGap + tightLane; // 595
        inline constexpr double hintLine = 26.0, keys = 68.0, keysHidden = 6.0;
        static_assert(stripTop + sectionGap + controls + editorLanes + 6.0 + hintLine + keys == 987.0, "the fullest two-layer panel");
        // 0.34.0 (the owner's correction, D665): one layer, no Layer lane; the layer's settings in the strip's 60 px low
        // row (variant K of one-layer-row-2-2026-12-23, TopLayout::stripHeightFor): the strip 248, the editor 488
        inline constexpr double stripTopOneLayer = 248.0;
        static_assert(stripTopOneLayer + sectionGap + controls + editorLanes - layerRoom + 6.0 + hintLine + keys == 912.0, "the fullest one-layer panel");
    }

    /** The modulators' tiles kept per layer since the last load (WP28): a routing gone, or one "+ Add modulator"
        showed; `loads` the synth's loadsMade when they were last looked at (sources::tilesOf). One record for every
        editor, never saved. */
    struct KeptTiles
    {
        std::array<std::set<juce::String>, 2> keys;
        std::uint32_t loads = 0;
    };

    struct ViewState
    {
        // 0.25.0 (D604): the four views the bar's switch shows and hides. Controls is macrosOpen (the pinned row), Play
        // playOpen (the Arp, Chord and Voices lanes), Editor lidOpen (the layer tabs' lanes and the Matrix), Keys
        // ! keysFolded; Controls, Editor and Keys shown at first, Play hidden. All four kept per computer (a host's
        // project still sets Editor when it holds the old lid, SynthAudioProcessor).
        bool lidOpen = true;
        bool playOpen = false;
        int tab = 0;                             // 0 layer A, 1 layer B, 2 Matrix
        int lastLayerTab = 0;                     // the layer tab last in view: the Matrix takes its height (D377)
        // the effects row's fold to a line went with WP39 (the lane's strip folds its cards), its flag in 0.22.0; a
        // saved "view.effectsFolded" is not read
        bool modulatorRowFolded = false, keysFolded = false;
        // 0.33.0 (D655): the Arp card enhanced in the Play view (its row two rows and their gap high); the board copies it
        // from the sound (SynthAudioProcessor::arpCardView), never kept here
        bool arpEnhanced = false;
        // 0.34.0 (D665, the owner's correction): whether the sound has layer B: the Layer lane and the strip's 216, or
        // no lane and the strip's 248 with the layer's low row; the board copies it from the sound, never kept here
        bool twoLayers = true;
        // 0.35.0 (D665, D672): the pop-up hints at the pointer, switched by the hint line's "?"; kept per computer, on at
        // first start
        bool popupHints = true;
        juce::String selectedModulator { "env1" };
        // 0.18.1: which of a modulator's modulations its settings card's amount bar shows, by "A glfo1" (the layer and
        // the source's key) to "m3" or "e2" (a matrix row or an effect route, from 1); a view setting, never saved
        juce::StringPairArray amountBarShows;
        bool matrixAsGrid = true;                 // WP16: the knob grid first, the list a click away
        bool macrosOpen = true;                   // the Controls view: the pinned row under the bar (D604)
        // 0.25.0 (D604): the closed lid's own Macros setting went with the lid; one Controls view, whatever else shows
        /** Whether the pinned row shows: the Controls view. */
        [[nodiscard]] bool macrosShown() const noexcept { return macrosOpen; }
        // The Matrix list's connections the engine always makes, per layer: folded to one line, or open (D378). Kept
        // per computer with the other folds.
        std::array<bool, 2> fixedRowsOpen {};
        /** The modulation lane's lines of chips in the layer tab last in view, 1 or 2 (WP29: a second line past 11
            sources); the rack sets it as it shows the chips. Not kept: it follows the sound. */
        int modulatorLines = 1;

        /** The slots that hold a type, per layer, by code ("A.G1", "M.F2"); the board tells it on "look again" (WP06).
            The Amp and Notes cards are always there and count as filled without being listed. */
        std::array<std::set<juce::String>, 2> filledCards;

        /** The modulators' tiles kept since the last load, every editor's (sources::tilesOf). Not kept per computer. */
        KeptTiles keptTiles;

        /** The cards' sizes by slot code ("A.G1", "B.P2", "M.F1"; D382, D384, WP06 effects row, WP29): a card's size
            set by hand or kept (2 folded, any lane's (WP39); 100 + n an effect kept at n knobs; a card the rule sizes is
            not listed), the kept cards
            (Keep this size, the pin's heir: `pinnedCards`, its key kept), and the order of touching, the newest first.
            Kept per computer with the folds. */
        std::map<juce::String, int> cardSizes;
        std::set<juce::String> pinnedCards;
        juce::StringArray touchedCards;

        /** A card touched: first in the order of touching. True when the order changed. */
        bool touch(const juce::String& card)
        {
            if (touchedCards.indexOf(card) == 0)
                return false;
            touchedCards.removeString(card);
            touchedCards.insert(0, card);
            return true;
        }

        /** The cards of a layer's rack rows, by code. The Amp EG and EG cards are no slot: "AMP" and "EG" are their
            keys and the drawing's printed tags. Empty slots are listed too. */
        [[nodiscard]] static juce::StringArray rowCards(int layer, int row)
        {
            const juce::String l = layer == 1 ? "B." : "A.";
            switch (row)
            {
                case 0: return { l + "G1", l + "G2", l + "G3", l + "AMP" }; // AMP: the Amp EG card (WP34; its MCP name card.X.AMPEG)
                case 1: return { l + "P1", l + "P2", l + "P3", l + "EG" };
                default:
                {
                    juce::StringArray cards;
                    for (int i = 1; i <= 6; ++i)
                        cards.add(l + "I" + juce::String(i));
                    for (int i = 1; i <= 6; ++i)
                        cards.add("M.F" + juce::String(i));
                    return cards;
                }
            }
        }

        /** A tab chosen: a layer's tab is kept as the one last in view. */
        void showTab(int which)
        {
            tab = juce::jlimit(0, 2, which);
            if (tab < 2)
                lastLayerTab = tab;
        }

        /** The layer whose cards show: the layer tab in view, else the one last in view (the Matrix's); 0 or 1. */
        [[nodiscard]] int layerInView() const noexcept { return (tab == 2 ? lastLayerTab : tab) == 1 ? 1 : 0; }

        /** True when the card holds a type (the Amp EG and EG cards always do). */
        [[nodiscard]] bool filled(int layer, const juce::String& card) const
        {
            return card.endsWith(".AMP") || card.endsWith(".EG") || filledCards[layer == 1 ? 1u : 0u].count(card) > 0;
        }

        /** The board's height in design pixels for this state, a whole number: the drawing's sum, rounded. The
            numbers come from the mock-up. */
        [[nodiscard]] int designHeight() const { return juce::roundToInt(exactDesignHeight()); }

        /** The same before rounding, as the drawing has it. */
        [[nodiscard]] double exactDesignHeight() const
        {
            namespace h = designHeights;
            // 0.25.0 (D604): the stack under the bar, each section shown 10 under the one before (see designHeights)
            double height = (twoLayers ? h::stripTop : h::stripTopOneLayer) + h::bar; // 0.34.0: one layer, the low row's 32 more
            if (macrosOpen)
                height += h::sectionGap + h::controls;   // 86
            if (playOpen)
                height += h::sectionGap + h::play;       // 214 (0.29.0; 202 before)
            if (playOpen && arpEnhanced)
                height += h::arpEnhancedExtra;           // 0.33.0: the Arp row a row and a gap taller
            if (lidOpen)
            {
                // the Matrix is as tall as the layer tab last in view, so a change of tab never resizes the window (D377)
                height += h::editorLanes;                // 523: its first lane 10 under the section above
                if (! twoLayers)
                    height -= h::layerRoom;              // 0.34.0: one layer, no Layer lane
                if (modulatorLines >= 2)
                    height += h::modulatorLine;
                if (modulatorRowFolded)
                    height -= h::modulatorRowFolded;
            }
            else if (playOpen && twoLayers)
                height += h::layerRoom; // 0.34.0 (D665): the Layer lane under the Play view's lanes
            height += h::effectsToHint + h::hintLine;    // 12 and 26
            height += keysFolded ? h::keysHidden : h::keys;
            // 0.25.1: all four shown 1196; Controls, Editor and Keys (the start) 994, the designer's page; Controls and
            // Keys 471; Play alone 525; none 323 (0.25.0: 1198, 996, 474, 522, 320). 0.29.0: with Play shown 12 more
            // (all four 1208, Play alone 537)
            return height;
        }
    };

    /** The folded rows and the cards' sizes, into this computer's options and back (the lid and the tab stay out). */
    inline void storeViewState(const ViewState& view, juce::PropertiesFile& options)
    {
        options.removeValue("view.effectsFolded"); // WP39: the effects row no longer folds to a line
        options.setValue("view.modulatorRowFolded", view.modulatorRowFolded);
        options.setValue("view.keysFolded", view.keysFolded);
        // 0.25.0 (D604): the four views; Controls under a key of its own, the lid's two Macros keys read once
        options.setValue("view.controlsShown", view.macrosOpen);
        options.setValue("view.playShown", view.playOpen);
        options.setValue("view.editorShown", view.lidOpen);
        options.removeValue("view.pinnedOpen");
        options.removeValue("view.closedMacrosShown");
        options.setValue("view.fixedRowsOpenA", view.fixedRowsOpen[0]);
        options.setValue("view.fixedRowsOpenB", view.fixedRowsOpen[1]);
        options.setValue("view.compactCards", juce::String()); // WP39: read once as folded (restoreViewState), then empty
        juce::StringArray sizes, pins;
        for (const auto& [card, size] : view.cardSizes)
            sizes.add(card + ":" + juce::String(size));
        for (const auto& card : view.pinnedCards)
            pins.add(card);
        options.setValue("view.effectSizes", sizes.joinIntoString(" "));
        options.setValue("view.effectPins", pins.joinIntoString(" "));
        options.setValue("view.effectTouches", view.touchedCards.joinIntoString(" "));
        options.setValue("view.selectedModulator", view.selectedModulator); // WP08: the chosen source, kept as the folds are
        options.setValue("view.popupHints", view.popupHints);              // 0.35.0 (D672)
    }

    inline void restoreViewState(ViewState& view, const juce::PropertiesFile& options)
    {
        view.modulatorRowFolded = options.getBoolValue("view.modulatorRowFolded", false);
        view.keysFolded = options.getBoolValue("view.keysFolded", false);
        // 0.25.0 (D604): before the views, a pinned row hidden with the lid open or closed starts with Controls off; the
        // lid was never kept per computer (the app started it closed), so Editor starts shown; the keys' fold is Keys
        if (options.containsKey("view.controlsShown"))
            view.macrosOpen = options.getBoolValue("view.controlsShown", true);
        else
            view.macrosOpen = options.getBoolValue("view.pinnedOpen", true) && options.getBoolValue("view.closedMacrosShown", true);
        view.playOpen = options.getBoolValue("view.playShown", false);
        view.lidOpen = options.getBoolValue("view.editorShown", true);
        // 0.32.0 (D647): Play and Editor are a pair, exactly one on; a state kept with both on (or neither) opens in the
        // Editor
        if (view.playOpen == view.lidOpen)
        {
            view.lidOpen = true;
            view.playOpen = false;
        }
        view.fixedRowsOpen = { options.getBoolValue("view.fixedRowsOpenA", false), options.getBoolValue("view.fixedRowsOpenB", false) };
        view.cardSizes.clear();
        for (const auto& entry : juce::StringArray::fromTokens(options.getValue("view.effectSizes"), " ", ""))
            if (const int size = entry.fromLastOccurrenceOf(":", false, false).getIntValue(); size == 2 || (size > 100 && size <= 140)) // 0.9.8's 1 (narrow) is gone
                view.cardSizes[entry.upToLastOccurrenceOf(":", false, false)] = size;
        // WP39: a card saved compact (before 0.12.0) is read once as folded; Amp EG and EG never fold
        for (const auto& card : juce::StringArray::fromTokens(options.getValue("view.compactCards"), " ", ""))
            if (card.isNotEmpty() && ! card.endsWith(".AMP") && ! card.endsWith(".EG"))
                view.cardSizes[card] = 2;
        view.pinnedCards.clear();
        for (const auto& card : juce::StringArray::fromTokens(options.getValue("view.effectPins"), " ", ""))
            if (card.isNotEmpty())
                view.pinnedCards.insert(card);
        view.touchedCards = juce::StringArray::fromTokens(options.getValue("view.effectTouches"), " ", "");
        view.touchedCards.removeEmptyStrings();
        view.selectedModulator = options.getValue("view.selectedModulator", "env1");
        view.popupHints = options.getBoolValue("view.popupHints", true); // 0.35.0 (D672): on at first start
    }
}
