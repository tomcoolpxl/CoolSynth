#pragma once

#include <set>

#include <juce_data_structures/juce_data_structures.h>

/*
    What the new panel has open and folded (D375, docs/design/INTERFACE_ARCHITECTURE.md "The window"). Owned by the
    processor beside InterfaceModel. Folded rows and compact cards are kept per computer; the lid and the tab are not.
    Message thread.
*/
namespace coolsynth::ui
{
    /** The board's heights in design pixels, read from docs/design/mockups/coolsynth-two-faces.html (2026-11-28,
        headless Edge, the board's offsetHeight with its 1 px border, at width 1280). The whole window in the etched
        look may change them later. */
    namespace designHeights
    {
        // Lid closed, keys shown: the top bar 44, the picture 112, the knobs 104, Home's list and Play 232, the hint
        // line 26, the keys 54 and their margin 12, the border 2.
        inline constexpr int lidClosed = 586;
        // Lid open on layer A or B, nothing folded or compact: the editor (tabs, Sources, Filters, the effects row,
        // the source strip, the modulator row) is 604 in place of Home's 232.
        inline constexpr int layerOpen = 958;
        // Lid open on the Matrix, as a list and as a grid, with the mock-up's 13 routings: the list grows with its rows.
        inline constexpr int matrixList = 868;
        inline constexpr int matrixGrid = 805;
        // Taken off, in any state: the keys folded (54 and their margin 12).
        inline constexpr int keysFolded = 66;
        // Taken off, layer tabs only: the effects row folded to its line (112 + 8 becomes 24 + 8).
        inline constexpr int effectsFolded = 88;
        // Taken off, layer tabs only: the modulator row folded to its line (112 + 8 becomes 24 + 8).
        inline constexpr int modulatorRowFolded = 88;
        // Taken off per rack row whose cards are all compact (a card 112 high becomes 52), layer tabs only; an
        // effects row that is folded is not counted again.
        inline constexpr int compactRow = 60;
    }

    struct ViewState
    {
        bool lidOpen = false;
        int tab = 0;                              // 0 layer A, 1 layer B, 2 Matrix
        bool effectsFolded = false, modulatorRowFolded = false, keysFolded = false;
        std::set<juce::String> compactCards;      // by slot code: "A.G1", "B.P2", "M.F1"
        juce::String selectedModulator { "env1" };
        bool matrixAsGrid = false;

        /** The cards of a layer's rack rows, by code. GAP (WP03): the Amp and Notes cards have no slot code in the
            package; "AMP" and "NOTES" are the mock-up's slot labels. Empty slots count as cards of their row. */
        [[nodiscard]] static juce::StringArray rowCards(int layer, int row)
        {
            const juce::String l = layer == 1 ? "B." : "A.";
            switch (row)
            {
                case 0: return { l + "G1", l + "G2", l + "G3", l + "AMP" };
                case 1: return { l + "P1", l + "P2", l + "P3", l + "NOTES" };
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

        /** True when every card of the row (0 Sources, 1 Filters, 2 the effects) of the layer is compact. */
        [[nodiscard]] bool rowCompact(int layer, int row) const
        {
            for (const auto& card : rowCards(layer, row))
                if (compactCards.count(card) == 0)
                    return false;
            return true;
        }

        /** The board's height in design pixels for this state. The numbers come from the mock-up. */
        [[nodiscard]] int designHeight() const
        {
            namespace h = designHeights;
            const int keys = keysFolded ? h::keysFolded : 0;
            if (! lidOpen)
                return h::lidClosed - keys;
            if (tab == 2)
                return (matrixAsGrid ? h::matrixGrid : h::matrixList) - keys;
            const int layer = tab == 1 ? 1 : 0;
            int height = h::layerOpen - keys;
            if (effectsFolded)
                height -= h::effectsFolded;
            else if (rowCompact(layer, 2))
                height -= h::compactRow;
            if (modulatorRowFolded)
                height -= h::modulatorRowFolded;
            for (int row = 0; row < 2; ++row)
                if (rowCompact(layer, row))
                    height -= h::compactRow;
            return height;
        }
    };

    /** The folded rows and compact cards, into this computer's options and back (the lid and the tab stay out). */
    inline void storeViewState(const ViewState& view, juce::PropertiesFile& options)
    {
        options.setValue("view.effectsFolded", view.effectsFolded);
        options.setValue("view.modulatorRowFolded", view.modulatorRowFolded);
        options.setValue("view.keysFolded", view.keysFolded);
        juce::StringArray cards;
        for (const auto& card : view.compactCards)
            cards.add(card);
        options.setValue("view.compactCards", cards.joinIntoString(" "));
    }

    inline void restoreViewState(ViewState& view, const juce::PropertiesFile& options)
    {
        view.effectsFolded = options.getBoolValue("view.effectsFolded", false);
        view.modulatorRowFolded = options.getBoolValue("view.modulatorRowFolded", false);
        view.keysFolded = options.getBoolValue("view.keysFolded", false);
        view.compactCards.clear();
        for (const auto& card : juce::StringArray::fromTokens(options.getValue("view.compactCards"), " ", ""))
            if (card.isNotEmpty())
                view.compactCards.insert(card);
    }
}
