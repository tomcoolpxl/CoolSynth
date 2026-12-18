#pragma once

#include <array>
#include <map>
#include <set>

#include <juce_data_structures/juce_data_structures.h>

/*
    What the new panel has open and folded (D375, docs/design/INTERFACE_ARCHITECTURE.md "The window"). Owned by the
    processor beside InterfaceModel. Folded rows and compact cards are kept per computer; the lid and the tab with a
    host's project (0.9.2), never in the app.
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
        inline constexpr double tabRow = 38.0, underTabs = 10.0, lane = 109.0, sourcesToFilters = 8.0, filtersToModulation = 9.0,
                                modulationLane = 158.0, modulationToEffects = 10.0, effectsToHint = 13.0, pinnedBar = 98.0;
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
        // Taken off, layer tabs only: the settings card folded to its line (96 becomes 24, 0.15.0).
        inline constexpr double modulatorRowFolded = 72.0;
        // WP39 (0.12.0): compact cards went, and with them the lower Sources and Filters lanes; a lane keeps its
        // height whatever its cards' sizes (folded, normal).
    }

    struct ViewState
    {
        bool lidOpen = false;
        int tab = 0;                              // 0 layer A, 1 layer B, 2 Matrix
        int lastLayerTab = 0;                     // the layer tab last in view: the Matrix takes its height (D377)
        // effectsFolded: the effects row folded to its line, gone with WP39 (the lane's strip folds its cards); a
        // saved one reads as open
        bool effectsFolded = false, modulatorRowFolded = false, keysFolded = false;
        juce::String selectedModulator { "env1" };
        // 0.18.1: which of a modulator's modulations its settings card's amount bar shows, by "A glfo1" (the layer and
        // the source's key) to "m3" or "e2" (a matrix row or an effect route, from 1); a view setting, never saved
        juce::StringPairArray amountBarShows;
        bool matrixAsGrid = true;                 // WP16: the knob grid first, the list a click away
        bool macrosOpen = true;                   // the Pinned bar under the tab row (the lid open); WP40: shown unless Hide pinned
        bool closedMacrosShown = true;            // 0.10.1 (WP30): the Macros strip above the hint line with the lid closed,
                                                  // shown unless its button hid it; kept apart from macrosOpen
        /** Whether the Macros strip shows in the face in view: the lid open's or the lid closed's own setting. */
        [[nodiscard]] bool macrosShown() const noexcept { return lidOpen ? macrosOpen : closedMacrosShown; }
        // The Matrix list's connections the engine always makes, per layer: folded to one line, or open (D378). Kept
        // per computer with the other folds.
        std::array<bool, 2> fixedRowsOpen {};
        /** The modulation lane's lines of chips in the layer tab last in view, 1 or 2 (WP29: a second line past 11
            sources); the rack sets it as it shows the chips. Not kept: it follows the sound. */
        int modulatorLines = 1;

        /** The slots that hold a type, per layer, by code ("A.G1", "M.F2"); the board tells it on "look again" (WP06).
            The Amp and Notes cards are always there and count as filled without being listed. */
        std::array<std::set<juce::String>, 2> filledCards;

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
            const double keys = keysFolded ? h::keysFolded : 0.0;
            if (! lidOpen)
                return h::lidClosed - keys - (closedMacrosShown ? 0.0 : h::macroStrip);
            // the Matrix is as tall as the layer tab last in view, so a change of tab never resizes the window (D377)
            const int layer = (tab == 2 ? lastLayerTab : tab) == 1 ? 1 : 0;
            double height = h::layerOpen - keys + (macrosOpen ? h::pinnedBar : 0.0);
            if (modulatorLines >= 2)
                height += h::modulatorLine;
            juce::ignoreUnused(layer);
            if (modulatorRowFolded)
                height -= h::modulatorRowFolded;
            return height;
        }
    };

    /** The folded rows and the cards' sizes, into this computer's options and back (the lid and the tab stay out). */
    inline void storeViewState(const ViewState& view, juce::PropertiesFile& options)
    {
        options.setValue("view.effectsFolded", false); // WP39: the effects row no longer folds to a line
        options.setValue("view.modulatorRowFolded", view.modulatorRowFolded);
        options.setValue("view.keysFolded", view.keysFolded);
        options.setValue("view.pinnedOpen", view.macrosOpen); // WP40: a key of its own, so every computer starts with the bar shown once
        options.setValue("view.closedMacrosShown", view.closedMacrosShown);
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
    }

    inline void restoreViewState(ViewState& view, const juce::PropertiesFile& options)
    {
        view.effectsFolded = false; // WP39: a saved effects row folded to its line reads as open
        view.modulatorRowFolded = options.getBoolValue("view.modulatorRowFolded", false);
        view.keysFolded = options.getBoolValue("view.keysFolded", false);
        view.macrosOpen = options.getBoolValue("view.pinnedOpen", true);
        view.closedMacrosShown = options.getBoolValue("view.closedMacrosShown", true);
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
    }
}
