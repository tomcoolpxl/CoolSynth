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
        // 0.10.0 (WP29 bundle 2, docs/design/mockups/coolsynth-redesign-r1.html): the top bar and the strip are 164
        // (the strip's plates from 52 to 164), where the top bar, the picture's strip and the knobs' strip were 324.34.
        inline constexpr double topStrip = 164.0, oldTop = 324.34;
        // Lid closed, keys shown (0.10.1, WP30 "The measures"): the top 164, the lanes 8 under it and 192 high (the lid's
        // and the Macros button at their open-lid places over the Chord lane), the Macros strip 72 (8 and its plate 64),
        // 8 of ground, the hint line 26, the keys 56, their margin 12 and the frame's edge 1: 539. 467 with the Macros
        // strip hidden by its button, 471 with the keys folded, 399 with both.
        inline constexpr double macroStrip = 72.0, lanesClosed = 8.0 + 192.0, groundClosed = 8.0;
        inline constexpr double lidClosed = topStrip + lanesClosed + macroStrip + groundClosed + 26.0 + 69.0;
        // Lid open on layer A or B, nothing folded or compact (WP29, M.mod and the drawing's sum): the top 164, the tab
        // row 34, the lanes 8 under it, the Sources, Filters and effects lanes 122 each and 8 apart, the modulation lane
        // 170 (its chips 48 with 4 over them, the modulator row's panel 110 with 4 over and under it) 8 under the
        // effects, the hint line 8 under it, 26, and the keys 69: 869. An unfolded card grows over the lanes below it
        // and changes nothing here.
        inline constexpr double tabRow = 34.0, laneGap = 8.0, lane = 122.0, modulationLane = 170.0;
        inline constexpr double layerOpen = topStrip + tabRow + laneGap + 3.0 * (lane + laneGap) + modulationLane + laneGap + 26.0 + 69.0;
        // Added, layer tabs only: more than 11 sources shown (WP29), a second line of chips 54 lower (48 and 6).
        inline constexpr double modulatorLine = 54.0;
        // Lid open on the Matrix, as a list and as a grid, with the drawing's 13 routings; a row of the list is 32.
        // A note of what the drawing measures only: the Matrix is as tall as the layer tab last in view (D377), and
        // nothing computes with these.
        inline constexpr double matrixList = 1028.34;
        inline constexpr double matrixGrid = 973.84;
        // Taken off, in any state: the keys folded (56 and their margin 12).
        inline constexpr double keysFolded = 68.0;
        // Taken off, layer tabs only: the effects row folded to its line (its lane of 122 becomes 32: the line 24 and
        // the padding).
        inline constexpr double effectsFolded = 90.0;
        // Taken off, layer tabs only: the modulator row's panel folded to its line (110 becomes 24).
        inline constexpr double modulatorRowFolded = 86.0;
        // Taken off per rack row whose cards are all compact, layer tabs only. A row 114 high becomes 54; the Sources
        // row too (D406: the drawing kept it 60.75 for its label, which left 15 under it where every other row leaves
        // 8; the upright "SOURCES" is 47 long and fits). The effects row has no compact cards: its arrow steps a card
        // down a size instead (WP06 effects row).
        inline constexpr double compactSources = 60.0;
        inline constexpr double compactFilters = 60.0;
    }

    struct ViewState
    {
        bool lidOpen = false;
        int tab = 0;                              // 0 layer A, 1 layer B, 2 Matrix
        int lastLayerTab = 0;                     // the layer tab last in view: the Matrix takes its height (D377)
        bool effectsFolded = false, modulatorRowFolded = false, keysFolded = false;
        std::set<juce::String> compactCards;      // by slot code: "A.G1", "B.P2", "M.F1"
        juce::String selectedModulator { "env1" };
        bool matrixAsGrid = true;                 // WP16: the knob grid first, the list a click away
        bool macrosOpen = false;                  // 0.10.0: the Macros strip open under the tab row (the lid open)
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

        /** The effects lane's cards (D382, D384, WP06 effects row, WP29), by code as compactCards: a card's size set by
            hand or kept (2 very narrow, 100 + n kept at n knobs; a card the rule sizes is not listed), the kept cards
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

        /** True when every filled card of the row (0 Sources, 1 Filters) of the layer is compact, and it has one: its
            empty slots lower with them, as the drawing has it (WP06). Never the effects row (2), whose cards are not
            made compact (WP06 effects row). */
        [[nodiscard]] bool rowCompact(int layer, int row) const
        {
            if (row >= 2)
                return false;
            bool any = false;
            for (const auto& card : rowCards(layer, row))
                if (filled(layer, card))
                {
                    if (compactCards.count(card) == 0)
                        return false;
                    any = true;
                }
            return any;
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
            double height = h::layerOpen - keys + (macrosOpen ? h::macroStrip : 0.0);
            if (modulatorLines >= 2)
                height += h::modulatorLine;
            if (effectsFolded)
                height -= h::effectsFolded;
            if (modulatorRowFolded)
                height -= h::modulatorRowFolded;
            if (rowCompact(layer, 0))
                height -= h::compactSources;
            if (rowCompact(layer, 1))
                height -= h::compactFilters;
            return height;
        }
    };

    /** The folded rows and compact cards, into this computer's options and back (the lid and the tab stay out). */
    inline void storeViewState(const ViewState& view, juce::PropertiesFile& options)
    {
        options.setValue("view.effectsFolded", view.effectsFolded);
        options.setValue("view.modulatorRowFolded", view.modulatorRowFolded);
        options.setValue("view.keysFolded", view.keysFolded);
        options.setValue("view.macrosOpen", view.macrosOpen);
        options.setValue("view.closedMacrosShown", view.closedMacrosShown);
        options.setValue("view.fixedRowsOpenA", view.fixedRowsOpen[0]);
        options.setValue("view.fixedRowsOpenB", view.fixedRowsOpen[1]);
        juce::StringArray cards;
        for (const auto& card : view.compactCards)
            cards.add(card);
        options.setValue("view.compactCards", cards.joinIntoString(" "));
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
        view.effectsFolded = options.getBoolValue("view.effectsFolded", false);
        view.modulatorRowFolded = options.getBoolValue("view.modulatorRowFolded", false);
        view.keysFolded = options.getBoolValue("view.keysFolded", false);
        view.macrosOpen = options.getBoolValue("view.macrosOpen", false);
        view.closedMacrosShown = options.getBoolValue("view.closedMacrosShown", true);
        view.fixedRowsOpen = { options.getBoolValue("view.fixedRowsOpenA", false), options.getBoolValue("view.fixedRowsOpenB", false) };
        view.compactCards.clear();
        for (const auto& card : juce::StringArray::fromTokens(options.getValue("view.compactCards"), " ", ""))
            if (card.isNotEmpty())
                view.compactCards.insert(card);
        view.cardSizes.clear();
        for (const auto& entry : juce::StringArray::fromTokens(options.getValue("view.effectSizes"), " ", ""))
            if (const int size = entry.fromLastOccurrenceOf(":", false, false).getIntValue(); size == 2 || (size > 100 && size <= 140)) // 0.9.8's 1 (narrow) is gone
                view.cardSizes[entry.upToLastOccurrenceOf(":", false, false)] = size;
        view.pinnedCards.clear();
        for (const auto& card : juce::StringArray::fromTokens(options.getValue("view.effectPins"), " ", ""))
            if (card.isNotEmpty())
                view.pinnedCards.insert(card);
        view.touchedCards = juce::StringArray::fromTokens(options.getValue("view.effectTouches"), " ", "");
        view.touchedCards.removeEmptyStrings();
        view.selectedModulator = options.getValue("view.selectedModulator", "env1");
    }
}
