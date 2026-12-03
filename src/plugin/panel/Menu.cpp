#include "plugin/panel/Menu.h"

#include "plugin/panel/Board.h"

/*
    Measures, look B of coolsynth-etched-menus.html: the plate (.plate.menu) with its 1 px edge and 4 inside it above
    and below; a head (.mhd) 20 high with its 1 px line at its foot and 4 under it, its words (.silk) 12 in; a row (.it)
    22 high, 12 in at each side, its lens 7 across and 8 before the words (11 px, the list's lettering), the right-hand
    words (.it em, 9.5 px) at its right; a separator (.msep) 1 high with 4 above and 4 under. A plate 190 wide at least.
    Groups side by side (.menu.groups): each 150 wide at least, 4 more inside it above and below, a 1 px line at the
    left of each after the first.
*/
namespace coolsynth::panel
{
    namespace
    {
        constexpr float edge = 1.0f, pad = 4.0f, headHeight = 20.0f, headGap = 4.0f, side = 12.0f, lensSize = 7.0f, lensGap = 8.0f;
        constexpr float separatorHeight = 9.0f, minPlateWidth = 190.0f, minGroupWidth = 150.0f, rightGap = 8.0f;
        constexpr float shadowDepth = 11.0f, margin = 4.0f;

        juce::Font rowFont() { return kit::cssFont(kit::Face::labelBold, 11.0f, 0.03f); }    // .menu.b .it
        juce::Font rightFont() { return kit::cssFont(kit::Face::labelBold, 9.5f, 0.04f); }   // .menu .it em, uppercase

        float heightOf(const Menu::Item& item) { return item.kind == Menu::Item::Kind::separator ? separatorHeight : Menu::rowHeight; }
    }

    Menu::Menu(const kit::Skin& s) : skin(s)
    {
        setVisible(false);
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
    }

    Menu::~Menu() = default;

    void Menu::showFor(juce::Component& near, Spec spec, std::function<void(int)> picked)
    {
        if (auto* board = near.findParentComponentOfClass<Board>())
            board->menu().show(std::move(spec), near, std::move(picked));
    }

    void Menu::show(Spec spec, juce::Component& near, std::function<void(int)> picked)
    {
        if (isVisible())
            close(0);
        auto* parent = getParentComponent();
        if (parent == nullptr)
            return;
        shownSpec = std::move(spec);
        onPicked = std::move(picked);
        lit = -1;
        downInside = false;
        setBounds(parent->getLocalBounds());
        layOut(parent->getLocalArea(&near, near.getLocalBounds()).toFloat());
        setVisible(true);
        toFront(false);
        grabKeyboardFocus();
        repaint();
    }

    void Menu::close(int id)
    {
        if (! isVisible())
            return;
        setVisible(false);
        auto callback = std::move(onPicked);
        onPicked = nullptr;
        placed.clear();
        if (callback)
            callback(id);
    }

    void Menu::layOut(juce::Rectangle<float> near)
    {
        auto columns = shownSpec.columns;
        const bool grouped = std::any_of(columns.begin(), columns.end(), [](const Column& c) { return c.head.isNotEmpty(); });
        const float boardHeight = static_cast<float>(getHeight()), boardWidth = static_cast<float>(getWidth());
        const float headSpace = shownSpec.head.isNotEmpty() ? headHeight + headGap : 0.0f;
        float aboveHeight = 0.0f;
        for (const auto& i : shownSpec.above)
            aboveHeight += heightOf(i);
        const float top = edge + pad + headSpace + aboveHeight + (grouped ? pad + headHeight + headGap : 0.0f);
        const float bottom = (grouped ? pad : 0.0f) + pad + edge;
        // never more than 20 rows in a column (D405): a longer one goes on in the next column beside it, under no head
        {
            std::vector<Column> limited;
            for (const auto& c : columns)
            {
                Column current { c.head, {} };
                int rows = 0;
                for (const auto& i : c.items)
                {
                    if (i.kind == Item::Kind::row && rows == maxRowsInColumn)
                    {
                        limited.push_back(std::move(current));
                        current = {};
                        rows = 0;
                    }
                    if (i.kind == Item::Kind::separator && current.items.empty())
                        continue; // no column starts with a separator
                    current.items.push_back(i);
                    rows += i.kind == Item::Kind::row ? 1 : 0;
                }
                if (! current.items.empty() || current.head.isNotEmpty())
                    limited.push_back(std::move(current));
            }
            columns = std::move(limited);
        }
        // a list too long for the window stands in columns side by side, as many rows each as fit (JUCE's menus did so)
        if (columns.size() == 1 && ! grouped)
        {
            const float room = boardHeight - 2.0f * margin - shadowDepth - top - bottom;
            const auto& items = columns.front().items;
            float total = 0.0f;
            for (const auto& i : items)
                total += heightOf(i);
            if (total > room)
            {
                std::vector<Column> split;
                Column current;
                float used = 0.0f;
                for (const auto& i : items)
                {
                    if (used + heightOf(i) > room && ! current.items.empty())
                    {
                        split.push_back(std::move(current));
                        current = {};
                        used = 0.0f;
                    }
                    if (i.kind == Item::Kind::separator && current.items.empty())
                        continue; // no column starts with a separator
                    current.items.push_back(i);
                    used += heightOf(i);
                }
                if (! current.items.empty())
                    split.push_back(std::move(current));
                columns = std::move(split);
            }
        }
        shownSpec.columns = columns;

        // the columns' widths: their words, their lenses and right-hand words, at least the drawing's
        std::vector<float> widths;
        for (const auto& c : shownSpec.columns)
        {
            float w = c.head.isNotEmpty() ? side + widthOf(type::silk(), c.head.toUpperCase()) + side : 0.0f;
            for (const auto& i : c.items)
                if (i.kind == Item::Kind::row)
                    w = juce::jmax(w, side + (shownSpec.choice || i.lens ? lensSize + lensGap : 0.0f) + widthOf(rowFont(), i.text)
                                          + (i.right.isNotEmpty() ? rightGap + widthOf(rightFont(), i.right.toUpperCase()) : 0.0f) + side);
            widths.push_back(std::ceil(juce::jmax(w, grouped || shownSpec.columns.size() > 1 ? minGroupWidth : 0.0f)));
        }
        float inner = 0.0f;
        for (auto w : widths)
            inner += w;
        if (shownSpec.head.isNotEmpty())
            inner = juce::jmax(inner, side + widthOf(type::silk(), shownSpec.head.toUpperCase()) + side);
        for (const auto& i : shownSpec.above)
            if (i.kind == Item::Kind::row)
                inner = juce::jmax(inner, std::ceil(side + (shownSpec.choice || i.lens ? lensSize + lensGap : 0.0f) + widthOf(rowFont(), i.text) + side));
        if (inner + 2.0f * edge < minPlateWidth)
        {
            widths.back() += minPlateWidth - 2.0f * edge - inner;
            inner = minPlateWidth - 2.0f * edge;
        }
        // placed in the plate's own coordinates
        placed.clear();
        columnAreas.clear();
        headLines.clear();
        // the rows above the groups, across the whole menu (widths: below, once the columns are known)
        {
            float y = edge + pad + headSpace;
            for (const auto& i : shownSpec.above)
            {
                placed.push_back({ &i, 0, { edge, y, 0.0f, heightOf(i) } });
                y += heightOf(i);
            }
            aboveBottom = shownSpec.above.empty() ? 0.0f : y;
        }
        float x = edge, tallest = 0.0f;
        for (std::size_t c = 0; c < shownSpec.columns.size(); ++c)
        {
            const auto& column = shownSpec.columns[c];
            float y = top;
            headLines.push_back(edge + pad + headSpace + aboveHeight + pad);
            for (const auto& i : column.items)
            {
                placed.push_back({ &i, static_cast<int>(c), { x, y, widths[c], heightOf(i) } });
                y += heightOf(i);
            }
            columnAreas.push_back({ x, edge, widths[c], 0.0f });
            tallest = juce::jmax(tallest, y);
            x += widths[c];
        }
        if (! columnAreas.empty() && x < edge + inner)
            columnAreas.back().setWidth(columnAreas.back().getWidth() + edge + inner - x);
        for (std::size_t n = 0; n < shownSpec.above.size(); ++n)
            placed[n].area.setWidth(inner);
        const float plateHeight = tallest + bottom;
        headBottom = edge + pad + headHeight;
        for (auto& a : columnAreas)
            a.setHeight(plateHeight - 2.0f * edge);

        // under the component it opens from, else over it, kept inside the board with its shadow
        const float w = inner + 2.0f * edge;
        float px = juce::jlimit(margin, juce::jmax(margin, boardWidth - w - margin), near.getX());
        float py = near.getBottom();
        if (py + plateHeight + shadowDepth > boardHeight - margin)
            py = near.getY() - plateHeight - shadowDepth;
        py = juce::jlimit(margin, juce::jmax(margin, boardHeight - plateHeight - shadowDepth - margin), py);
        plate = { std::round(px), std::round(py), w, plateHeight };
    }

    void Menu::paint(juce::Graphics& g)
    {
        const auto& p = skin.colours;
        const juce::Rectangle<float> area = plate.withZeroOrigin();
        g.addTransform(juce::AffineTransform::translation(plate.getPosition()));
        // the kit's plate, floating with the unfolded card's shadow
        kit::drawFloatShadow(g, skin, area, 6.0f);
        g.setColour(p.plate);
        g.fillRoundedRectangle(area, 6.0f);
        g.setColour(p.plateEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), 5.5f, 1.0f);
        juce::Graphics::ScopedSaveState inside(g);
        g.reduceClipRegion(area.reduced(edge).toNearestInt());
        // the menu's head
        if (shownSpec.head.isNotEmpty())
        {
            letter(g, type::silk(), p.dim, shownSpec.head.toUpperCase(), edge + side, edge + pad + 9.5f);
            g.setColour(p.line);
            g.fillRect(edge, headBottom - 1.0f, area.getWidth() - 2.0f * edge, 1.0f);
        }
        // the rows above the groups end with a line, as a head does. GAP (D404 question): the drawing has no row above
        // groups; this is the plainest
        if (aboveBottom > 0.0f)
        {
            g.setColour(p.line);
            g.fillRect(edge, aboveBottom, area.getWidth() - 2.0f * edge, 1.0f);
        }
        // the columns: a line at the left of each after the first, a head each where they have one
        for (std::size_t c = 0; c < columnAreas.size(); ++c)
        {
            const auto& col = columnAreas[c];
            if (c > 0)
            {
                g.setColour(p.line);
                const float from = aboveBottom > 0.0f ? aboveBottom : shownSpec.head.isNotEmpty() ? headBottom : edge + pad;
                g.fillRect(col.getX(), from, 1.0f, area.getHeight() - edge - pad - from);
            }
            if (const auto& head = shownSpec.columns[c].head; head.isNotEmpty())
            {
                const float headTop = headLines[c];
                letter(g, type::silk(), p.dim, head.toUpperCase(), col.getX() + side, headTop + 9.5f);
                g.setColour(p.line);
                g.fillRect(col.getX() + (c > 0 ? 1.0f : 0.0f), headTop + headHeight - 1.0f, col.getWidth() - (c > 0 ? 1.0f : 0.0f), 1.0f);
            }
        }
        // the rows
        for (std::size_t n = 0; n < placed.size(); ++n)
        {
            const auto& at = placed[n];
            const auto& item = *at.item;
            auto r = at.area;
            if (at.column > 0)
                r.removeFromLeft(1.0f); // the column's line stays
            if (item.kind == Item::Kind::separator)
            {
                g.setColour(p.line);
                g.fillRect(r.getX(), r.getY() + pad, r.getWidth(), 1.0f);
                continue;
            }
            if (static_cast<int>(n) == lit && item.enabled)
            {
                g.setColour(p.selection); // the list's wash
                g.fillRect(r);
            }
            const float middle = r.getCentreY();
            float x = at.area.getX() + side;
            const float alpha = item.enabled ? 1.0f : 0.55f;
            if (shownSpec.choice || item.lens)
            {
                kit::drawLens(g, skin, { x + lensSize * 0.5f, middle }, item.ticked);
                x += lensSize + lensGap;
            }
            float right = at.area.getRight() - side;
            if (item.right.isNotEmpty())
            {
                const auto words = item.right.toUpperCase();
                const float rw = widthOf(rightFont(), words);
                letter(g, rightFont(), p.dim.withMultipliedAlpha(alpha), words, right - rw, middle);
                right -= rw + rightGap;
            }
            letter(g, rowFont(), (item.enabled ? p.ink : p.dim).withMultipliedAlpha(alpha), item.text, x, middle, right - x);
        }
    }

    int Menu::rowAt(juce::Point<float> inBoard) const
    {
        const auto at = inBoard - plate.getPosition();
        for (std::size_t n = 0; n < placed.size(); ++n)
            if (placed[n].item->kind == Item::Kind::row && placed[n].area.contains(at))
                return static_cast<int>(n);
        return -1;
    }

    juce::Rectangle<int> Menu::rowRepaintArea(int index) const
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(placed.size())))
            return {};
        return (placed[static_cast<std::size_t>(index)].area + plate.getPosition()).getSmallestIntegerContainer();
    }

    void Menu::light(int index)
    {
        if (index == lit)
            return;
        repaint(rowRepaintArea(lit));
        lit = index;
        repaint(rowRepaintArea(lit));
    }

    void Menu::mouseMove(const juce::MouseEvent& e)
    {
        const int at = rowAt(e.position);
        if (at >= 0 && placed[static_cast<std::size_t>(at)].item->enabled)
            light(at);
    }

    void Menu::mouseExit(const juce::MouseEvent&) {}

    void Menu::mouseDown(const juce::MouseEvent& e)
    {
        downInside = plate.contains(e.position);
        if (! downInside)
            close(0); // a click beside it closes it, nothing picked
    }

    void Menu::mouseUp(const juce::MouseEvent& e)
    {
        if (! downInside)
            return;
        downInside = false;
        const int at = rowAt(e.position);
        if (at >= 0 && placed[static_cast<std::size_t>(at)].item->enabled)
            close(placed[static_cast<std::size_t>(at)].item->id);
    }

    void Menu::moveLight(int step, bool acrossColumns)
    {
        const int count = static_cast<int>(placed.size());
        const auto usable = [this](int n) { return placed[static_cast<std::size_t>(n)].item->kind == Item::Kind::row && placed[static_cast<std::size_t>(n)].item->enabled; };
        if (count == 0)
            return;
        if (lit < 0)
        {
            // the first key lights the current choice, else the first row
            for (int n = 0; n < count; ++n)
                if (usable(n) && placed[static_cast<std::size_t>(n)].item->ticked)
                    return light(n);
            for (int n = 0; n < count; ++n)
                if (usable(n))
                    return light(n);
            return;
        }
        if (acrossColumns)
        {
            // the row of the next column nearest in height
            const auto& from = placed[static_cast<std::size_t>(lit)];
            const int column = from.column + step;
            int best = -1;
            float distance = 1.0e9f;
            for (int n = 0; n < count; ++n)
                if (usable(n) && placed[static_cast<std::size_t>(n)].column == column)
                    if (const float d = std::abs(placed[static_cast<std::size_t>(n)].area.getCentreY() - from.area.getCentreY()); d < distance)
                    {
                        distance = d;
                        best = n;
                    }
            if (best >= 0)
                light(best);
            return;
        }
        for (int i = 1; i <= count; ++i)
        {
            const int n = ((lit + step * i) % count + count) % count; // round, as JUCE's menus go
            if (usable(n))
                return light(n);
        }
    }

    bool Menu::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey)
            close(0);
        else if (key == juce::KeyPress::downKey)
            moveLight(1, false);
        else if (key == juce::KeyPress::upKey)
            moveLight(-1, false);
        else if (key == juce::KeyPress::rightKey)
            moveLight(1, true);
        else if (key == juce::KeyPress::leftKey)
            moveLight(-1, true);
        else if (key == juce::KeyPress::returnKey || key.getTextCharacter() == ' ')
        {
            if (lit >= 0 && placed[static_cast<std::size_t>(lit)].item->enabled)
                close(placed[static_cast<std::size_t>(lit)].item->id);
        }
        return true; // a menu open takes every key, as JUCE's did
    }

    void Menu::focusLost(FocusChangeType)
    {
        // the window lost the keys to another (a host's, the desktop): closed, as JUCE's menus are
        if (isVisible() && ! hasKeyboardFocus(true) && getPeer() != nullptr && ! getPeer()->isFocused())
            close(0);
    }

    std::vector<Menu::Shown> Menu::rows() const
    {
        std::vector<Shown> out;
        for (std::size_t n = 0; n < placed.size(); ++n)
        {
            const auto& at = placed[n];
            if (at.item->kind != Item::Kind::row)
                continue;
            out.push_back({ at.item->text, at.item->right, at.item->id, at.column, at.item->enabled, at.item->ticked, static_cast<int>(n) == lit,
                            at.area + plate.getPosition() });
        }
        return out;
    }

    juce::StringArray Menu::heads() const
    {
        juce::StringArray out;
        if (shownSpec.head.isNotEmpty())
            out.add(shownSpec.head);
        for (const auto& c : shownSpec.columns)
            if (c.head.isNotEmpty())
                out.add(c.head);
        return out;
    }

    juce::Rectangle<float> Menu::plateArea() const { return plate; }
}
