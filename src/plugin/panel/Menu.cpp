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
        constexpr float shadowDepth = 32.0f, margin = 4.0f; // q12's soft shadow, 0 8px 24px, ends 32 below (0.11.0 repair)

        juce::Font rowFont() { return kit::cssFont(kit::Face::labelBold, 11.0f, 0.03f); }    // .menu.b .it
        juce::Font rightFont() { return kit::cssFont(kit::Face::labelBold, 9.5f, 0.0f); }    // .menu .it em

        float heightOf(const Menu::Item& item) { return item.kind == Menu::Item::Kind::separator ? separatorHeight : Menu::rowHeight; }
    }

    /** The menu's plate (index -1) or one of its rows: to a screen reader the popup menu and its menu items (WP12), and in
        the board's map (D443) read, clicked and pictured by the MCP. Pooled: made as needed, never deleted while the menu
        lives, so a row is never deleted inside its own click. It takes no mouse: the menu's own handling stays. */
    class Menu::Spot final : public juce::Component, public Clickable
    {
    public:
        Spot(Menu& m, int i) : owner(m), index(i)
        {
            setInterceptsMouseClicks(false, false);
            setMouseClickGrabsKeyboardFocus(false);
            if (i < 0)
                setFocusContainerType(FocusContainerType::focusContainer); // a plate holds its rows in the tree
        }

        /** The row it stands for now, or null (the plate). */
        [[nodiscard]] const Item* item() const
        {
            const auto& list = sub ? owner.subPlaced : owner.placed;
            if (index < 0 || ! juce::isPositiveAndBelow(index, static_cast<int>(list.size())))
                return nullptr;
            return list[static_cast<std::size_t>(index)].item;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            if (index < 0)
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::popupMenu);
            // a menu item: press picks it (or opens its rows); a tick or a lens checkable, checked when ticked; a row with
            // rows of its own expandable, expanded while they are open; a dim row disabled (setEnabled, in nameParts)
            const auto press = [this] { click(); };
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::menuItem,
                                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press)
                                                                                     .addAction(juce::AccessibilityActionType::showMenu, press),
                                                         [this](juce::AccessibleState s)
                                                         {
                                                             const auto* it = item();
                                                             if (it == nullptr)
                                                                 return s;
                                                             if ((sub ? owner.subChoice : owner.shownSpec.choice) || it->lens || it->ticked)
                                                                 s = s.withCheckable();
                                                             if (it->ticked)
                                                                 s = s.withChecked();
                                                             if (! sub && ! it->children.empty())
                                                                 s = owner.subOf == index ? s.withExpandable().withExpanded() : s.withExpandable().withCollapsed();
                                                             return s;
                                                         });
        }

        void click() override
        {
            // as a click on the row picks it, or opens its own rows; a dim row and the plate do nothing
            const auto& list = sub ? owner.subPlaced : owner.placed;
            if (index < 0 || ! juce::isPositiveAndBelow(index, static_cast<int>(list.size())))
                return;
            const auto* item = list[static_cast<std::size_t>(index)].item;
            if (item == nullptr || item->kind != Item::Kind::row || ! item->enabled)
                return;
            if (! sub && ! item->children.empty())
                owner.openSub(index, false);
            else
                owner.close(item->id);
        }

        Menu& owner;
        int index;
        bool sub = false; // one of the open row's own rows
    };

    Menu::Menu(const kit::Skin& s) : skin(s)
    {
        setVisible(false);
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
    }

    Menu::~Menu()
    {
        unnameParts();
    }

    void Menu::showFor(juce::Component& near, Spec spec, std::function<void(int)> picked)
    {
        if (auto* board = near.findParentComponentOfClass<Board>())
            board->menu().show(std::move(spec), near, std::move(picked));
    }

    void Menu::show(Spec spec, juce::Component& near, std::function<void(int)> picked)
    {
        open(std::move(spec), std::move(picked), [this, &near]
        {
            openedBy = &near; // WP12: the focus goes back there when it closes
            openedAt.reset();
            layOut(getParentComponent()->getLocalArea(&near, near.getLocalBounds()).toFloat());
        });
    }

    void Menu::showAt(Spec spec, juce::Point<float> at, std::function<void(int)> picked)
    {
        open(std::move(spec), std::move(picked), [this, at]
        {
            openedBy = nullptr;
            openedAt = at;
            layOut({ at.x, at.y, 0.0f, 0.0f });
        });
    }

    void Menu::open(Spec spec, std::function<void(int)> picked, const std::function<void()>& place)
    {
        if (isVisible())
            close(0);
        auto* parent = getParentComponent();
        if (parent == nullptr)
            return;
        shownSpec = std::move(spec);
        // a row with rows of its own says so at its right, as JUCE's and the drawing's "Host ›"
        for (auto& column : shownSpec.columns)
            for (auto& item : column.items)
                if (! item.children.empty() && item.right.isEmpty())
                    item.right = juce::String(juce::CharPointer_UTF8("\xe2\x80\xba"));
        onPicked = std::move(picked);
        lit = -1;
        subOf = -1;
        subLit = -1;
        subPlaced.clear();
        subPlate = {};
        downInside = false;
        typed = {};
        setBounds(parent->getLocalBounds());
        place();
        setVisible(true);
        toFront(false);
        // the keys' focus into the menu, kept to go back to on closing (WP12); opened by the keys, the current choice or the
        // first row lit at once, as the first key would
        const bool byKeys = focus::cameByKeys();
        if (auto* before = focus::current(); before != this)
            focusBefore = before;
        focus::moveTo(*this, byKeys ? focus::How::keys : focus::How::program);
        nameParts();
        if (byKeys)
            moveLight(1, false);
        else if (! rowSpots.empty() && rowSpots.front()->isVisible())
            if (auto* h = rowSpots.front()->getAccessibilityHandler())
                h->grabFocus(); // the first row to a screen reader, nothing lit
        repaint();
    }

    void Menu::nameParts()
    {
        auto* board = dynamic_cast<Board*>(getParentComponent());
        namedIn = shownSpec.mapName.isNotEmpty() && board != nullptr ? &board->map() : nullptr;
        if (plateSpot == nullptr)
        {
            plateSpot = std::make_unique<Spot>(*this, -1);
            addChildComponent(*plateSpot);
        }
        plateSpot->setBounds(plate.getSmallestIntegerContainer());
        // named by its head (WP12), else its first column's
        juce::String title = shownSpec.head;
        for (const auto& c : shownSpec.columns)
            if (title.isEmpty())
                title = c.head;
        plateSpot->setTitle(title.isNotEmpty() ? title : juce::String("Menu"));
        plateSpot->setVisible(true);
        // each column with a head a group named by it (WP12, TODO 56: "Sources", "Filters"), its rows inside it; the
        // rows above the columns and a menu without heads stay on the plate
        bool heads = false;
        for (const auto& c : shownSpec.columns)
            heads = heads || c.head.isNotEmpty();
        while (heads && columnSpots.size() < shownSpec.columns.size())
        {
            columnSpots.push_back(std::make_unique<RowGroup>());
            plateSpot->addChildComponent(*columnSpots.back());
        }
        for (std::size_t c = 0; c < columnSpots.size(); ++c)
        {
            const bool used = heads && c < shownSpec.columns.size() && c < columnAreas.size() && shownSpec.columns[c].head.isNotEmpty();
            columnSpots[c]->setVisible(used);
            if (used)
            {
                columnSpots[c]->setTitle(shownSpec.columns[c].head);
                columnSpots[c]->setBounds(columnAreas[c].getSmallestIntegerContainer());
            }
        }
        // the rows, children of the plate or of their column (the popup menu's items)
        std::size_t n = 0;
        for (std::size_t i = 0; i < placed.size(); ++i)
        {
            const auto& at = placed[i];
            if (at.item->kind != Item::Kind::row)
                continue;
            if (rowSpots.size() <= n)
                rowSpots.push_back(std::make_unique<Spot>(*this, 0));
            auto& spot = *rowSpots[n++];
            const auto c = static_cast<std::size_t>(at.column);
            juce::Component* holder = plateSpot.get();
            if (i >= shownSpec.above.size() && c < columnSpots.size() && columnSpots[c]->isVisible())
                holder = columnSpots[c].get();
            if (spot.getParentComponent() != holder)
                holder->addChildComponent(spot);
            spot.index = static_cast<int>(i);
            const auto offset = holder == plateSpot.get() ? juce::Point<int>() : holder->getPosition(); // a column's in the plate
            spot.setBounds(at.area.getSmallestIntegerContainer() - offset);
            spot.setTitle(at.item->text);
            spot.setDescription(at.item->right == juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")) ? juce::String() : at.item->right); // "Ctrl+C"
            spot.setEnabled(at.item->enabled); // read "unavailable"
            spot.setVisible(true);
        }
        for (; n < rowSpots.size(); ++n)
            rowSpots[n]->setVisible(false);
        if (namedIn == nullptr)
            return;
        namedIn->add(shownSpec.mapName, *plateSpot, [this]
        {
            juce::StringArray words;
            for (const auto& r : rows())
                words.add(r.text + (r.enabled ? juce::String() : juce::String(" (dim)")));
            return "menu, open" + (shownSpec.head.isNotEmpty() ? ", \"" + shownSpec.head + "\"" : juce::String()) + ": " + words.joinIntoString(", ")
                   + " (click " + shownSpec.mapName + ".<row> picks a row; escape closes it)";
        });
        // the columns' groups (TODO 56): <menu>.column.<head>
        for (auto& column : columnSpots)
            if (column->isVisible())
            {
                auto* c = column.get();
                namedIn->add(shownSpec.mapName + ".column." + c->getTitle(), *c, [c] { return "group, " + c->getTitle(); });
            }
        for (std::size_t k = 0; k < rowSpots.size() && rowSpots[k]->isVisible(); ++k)
        {
            auto& spot = *rowSpots[k];
            const auto& at = placed[static_cast<std::size_t>(spot.index)];
            const auto text = at.item->text;
            const bool enabled = at.item->enabled;
            const bool holds = ! at.item->children.empty();
            if (at.item->name.isNotEmpty()) // its second name (WP31): "card.A.P1.knob.2.menu.pin"
                namedIn->addAlias(shownSpec.mapName + "." + at.item->name, shownSpec.mapName + "." + text);
            namedIn->add(shownSpec.mapName + "." + text, spot, [this, text, enabled, holds]
            {
                return "menu row, " + text + (enabled ? juce::String() : juce::String(" (dim: does not apply)"))
                       + (holds ? (subOf >= 0 && openRow() == text ? juce::String(", its rows open beside it (") + shownSpec.mapName + "." + text + ".<row>)"
                                                                     : juce::String(", holds rows of its own (a click opens them)"))
                                : juce::String());
            });
        }
    }

    void Menu::unnameParts()
    {
        if (plateSpot != nullptr)
        {
            if (namedIn != nullptr)
                namedIn->remove(*plateSpot);
            plateSpot->setVisible(false);
        }
        for (auto& spot : rowSpots)
        {
            if (namedIn != nullptr)
                namedIn->remove(*spot);
            spot->setVisible(false);
        }
        for (auto& column : columnSpots)
            if (namedIn != nullptr)
                namedIn->remove(*column);
        namedIn = nullptr;
    }

    void Menu::close(int id)
    {
        if (! isVisible())
            return;
        // the keys' focus back to where it was (the opener, WP12) before the pick acts, so what the pick opens may take
        // it on; not when the window lost the keys to another (focusLost), where it would take them back
        const bool hadKeys = hasKeyboardFocus(true) || getPeer() == nullptr;
        setVisible(false);
        unnameSubParts();
        unnameParts();
        auto callback = std::move(onPicked);
        onPicked = nullptr;
        subOf = -1;
        subLit = -1;
        subPlaced.clear();
        subPlate = {};
        placed.clear();
        const auto back = focusBefore;
        focusBefore = nullptr;
        if (auto* to = back.getComponent(); to != nullptr && hadKeys)
            focus::moveTo(*to, focus::cameByKeys() ? focus::How::keys : focus::How::program);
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
            float w = c.head.isNotEmpty() ? side + widthOf(type::silk(), c.head) + side : 0.0f;
            for (const auto& i : c.items)
                if (i.kind == Item::Kind::row)
                    w = juce::jmax(w, side + (shownSpec.choice || i.lens ? lensSize + lensGap : 0.0f) + widthOf(rowFont(), i.text)
                                          + (i.right.isNotEmpty() ? rightGap + widthOf(rightFont(), i.right) : 0.0f) + side);
            widths.push_back(std::ceil(juce::jmax(w, grouped || shownSpec.columns.size() > 1 ? minGroupWidth : 0.0f)));
        }
        float inner = 0.0f;
        for (auto w : widths)
            inner += w;
        if (shownSpec.head.isNotEmpty())
            inner = juce::jmax(inner, side + widthOf(type::silk(), shownSpec.head) + side);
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
        if (openedAt.has_value())
        {
            // at a point (the row menu, coolsynth-etched-questions-7.html?q=6's placeMenu): its top there, or its bottom
            // there where the window has no room 8 above its foot
            py = near.getY();
            if (py + plateHeight > boardHeight - 8.0f)
                py = near.getY() - plateHeight;
            py = juce::jlimit(margin, juce::jmax(margin, boardHeight - plateHeight - margin), py);
            plate = { std::round(px), std::round(py), w, plateHeight };
            return;
        }
        if (py + plateHeight + shadowDepth > boardHeight - margin)
            py = near.getY() - plateHeight - shadowDepth;
        py = juce::jlimit(margin, juce::jmax(margin, boardHeight - plateHeight - shadowDepth - margin), py);
        plate = { std::round(px), std::round(py), w, plateHeight };
    }

    void Menu::paint(juce::Graphics& g)
    {
        {
            juce::Graphics::ScopedSaveState main(g);
            paintMain(g);
        }
        if (subOf < 0 || subPlate.isEmpty())
            return;
        // the open row's own rows, on a plate of their own beside it
        const auto& p = skin.colours;
        g.addTransform(juce::AffineTransform::translation(subPlate.getPosition()));
        const auto area = subPlate.withZeroOrigin();
        kit::drawFloatingBox(g, skin, area, std::nullopt, kit::BoxShadow::soft);
        juce::Graphics::ScopedSaveState inside(g);
        g.reduceClipRegion(area.reduced(edge).toNearestInt());
        for (std::size_t n = 0; n < subPlaced.size(); ++n)
        {
            const auto& at = subPlaced[n];
            const auto& item = *at.item;
            const auto r = at.area;
            if (item.kind == Item::Kind::separator)
            {
                g.setColour(p.line);
                g.fillRect(r.getX(), r.getY() + pad, r.getWidth(), 1.0f);
                continue;
            }
            if (static_cast<int>(n) == subLit) // a dim row lit by the keys too (WP12)
            {
                g.setColour(p.selection);
                g.fillRect(r);
            }
            const float middle = r.getCentreY();
            float x = r.getX() + side;
            const float alpha = item.enabled ? 1.0f : 0.55f;
            if (subChoice || item.lens)
            {
                kit::drawLens(g, skin, { x + lensSize * 0.5f, middle }, item.ticked);
                x += lensSize + lensGap;
            }
            float right = r.getRight() - side;
            if (item.right.isNotEmpty())
            {
                const auto words = item.right;
                const float rw = widthOf(rightFont(), words);
                letter(g, rightFont(), p.dim.withMultipliedAlpha(alpha), words, right - rw, middle);
                right -= rw + rightGap;
            }
            letter(g, rowFont(), (item.enabled ? p.ink : p.dim).withMultipliedAlpha(alpha), item.text, x, middle, right - x);
        }
    }

    void Menu::paintMain(juce::Graphics& g)
    {
        const auto& p = skin.colours;
        const juce::Rectangle<float> area = plate.withZeroOrigin();
        g.addTransform(juce::AffineTransform::translation(plate.getPosition()));
        kit::drawFloatingBox(g, skin, area, std::nullopt, kit::BoxShadow::soft); // D421; q12's soft shadow (0.11.0 repair)
        juce::Graphics::ScopedSaveState inside(g);
        g.reduceClipRegion(area.reduced(edge).toNearestInt());
        // the menu's head
        if (shownSpec.head.isNotEmpty())
        {
            letter(g, type::silk(), p.dim, shownSpec.head, edge + side, edge + pad + 9.5f);
            g.setColour(p.line);
            g.fillRect(edge, headBottom - 1.0f, area.getWidth() - 2.0f * edge, 1.0f);
        }
        // the rows above the groups end with a line, as a head does: the menus page's 1 px rule between groups (D402)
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
                letter(g, type::silk(), p.dim, head, col.getX() + side, headTop + 9.5f);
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
            if (static_cast<int>(n) == lit || (static_cast<int>(n) == subOf && item.enabled)) // a dim row lit by the keys too (WP12)
            {
                g.setColour(p.selection); // the list's wash; the open row's while its rows are open beside it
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
                const auto words = item.right;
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
        sayLit();
    }

    void Menu::sayLit()
    {
        Spot* spot = nullptr;
        if (subOf >= 0 && subLit >= 0)
            for (auto& s : subSpots)
                if (s->isVisible() && s->index == subLit)
                    spot = s.get();
        if (spot == nullptr && lit >= 0)
            for (auto& s : rowSpots)
                if (s->isVisible() && s->index == lit)
                    spot = s.get();
        if (spot != nullptr)
            if (auto* h = spot->getAccessibilityHandler()) // none without a window
                h->grabFocus();
    }

    bool Menu::jumpTo(juce::juce_wchar c)
    {
        const auto now = juce::Time::getMillisecondCounter();
        const bool more = typed.isNotEmpty() && now - typedAt < 500;
        typed = (more ? typed : juce::String()) + juce::String::charToString(c);
        typedAt = now;
        const bool inSub = subOf >= 0 && subLit >= 0;
        const auto& list = inSub ? subPlaced : placed;
        const int count = static_cast<int>(list.size());
        const int from = inSub ? subLit : lit;
        // the next row from the lit one starting with the letters (a search of several letters may stay on it), round
        for (int i = more ? 0 : 1; i <= count; ++i)
        {
            const int n = ((from + i) % count + count) % count;
            const auto* item = list[static_cast<std::size_t>(n)].item;
            if (item->kind == Item::Kind::row && item->text.startsWithIgnoreCase(typed))
            {
                if (inSub)
                    lightSub(n);
                else
                    light(n);
                return true;
            }
        }
        return false;
    }

    void Menu::mouseMove(const juce::MouseEvent& e)
    {
        if (const int sub = subRowAt(e.position); sub >= 0)
        {
            if (subPlaced[static_cast<std::size_t>(sub)].item->enabled)
                lightSub(sub);
            return;
        }
        const int at = rowAt(e.position);
        if (at >= 0 && placed[static_cast<std::size_t>(at)].item->enabled)
        {
            light(at);
            // pointing at a row with rows of its own opens them; at another row closes them
            openSub(placed[static_cast<std::size_t>(at)].item->children.empty() ? -1 : at, false);
        }
    }

    void Menu::mouseExit(const juce::MouseEvent&) {}

    void Menu::mouseDown(const juce::MouseEvent& e)
    {
        downInside = plate.contains(e.position) || (subOf >= 0 && subPlate.contains(e.position));
        if (! downInside)
            close(0); // a click beside it closes it, nothing picked
    }

    void Menu::mouseUp(const juce::MouseEvent& e)
    {
        if (! downInside)
            return;
        downInside = false;
        if (const int sub = subRowAt(e.position); sub >= 0)
        {
            if (subPlaced[static_cast<std::size_t>(sub)].item->enabled)
                close(subPlaced[static_cast<std::size_t>(sub)].item->id);
            return;
        }
        const int at = rowAt(e.position);
        if (at < 0 || ! placed[static_cast<std::size_t>(at)].item->enabled)
            return;
        if (! placed[static_cast<std::size_t>(at)].item->children.empty())
            openSub(at, false); // a click on it opens its rows, as pointing at it does
        else
            close(placed[static_cast<std::size_t>(at)].item->id);
    }

    void Menu::moveLight(int step, bool acrossColumns)
    {
        const int count = static_cast<int>(placed.size());
        // a dim row is reached by the keys too (WP12: it says "unavailable" and does nothing); the first key still lights
        // the current choice, else the first row that applies
        const auto isRow = [this](int n) { return placed[static_cast<std::size_t>(n)].item->kind == Item::Kind::row; };
        const auto usable = [this, &isRow](int n) { return isRow(n) && placed[static_cast<std::size_t>(n)].item->enabled; };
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
            if (isRow(n))
                return light(n);
        }
    }

    bool Menu::keyPressed(const juce::KeyPress& key)
    {
        if (! isVisible())
            return false; // closed, it takes no key (0.10.4: a closed menu kept the focus and ate Escape)
        // Tab closes it, nothing picked, the focus back to its opener (WP12, as Escape)
        if (key.getKeyCode() == juce::KeyPress::tabKey)
        {
            close(0);
            return true;
        }
        // a letter or a figure: the next row starting with it (WP12)
        if (const auto c = key.getTextCharacter(); c > ' ' && ! key.getModifiers().isCommandDown() && ! key.getModifiers().isAltDown())
        {
            (void) jumpTo(c);
            return true;
        }
        if (subOf >= 0 && subLit >= 0)
        {
            // the keys in the open row's own rows: up and down, Home and End, Left or Escape back to the row, Enter picks
            if (key == juce::KeyPress::downKey)
                moveSubLight(1);
            else if (key == juce::KeyPress::upKey)
                moveSubLight(-1);
            else if (key == juce::KeyPress::homeKey)
            {
                subLit = -1;
                moveSubLight(1);
            }
            else if (key == juce::KeyPress::endKey)
            {
                subLit = 0;
                moveSubLight(-1);
            }
            else if (key == juce::KeyPress::leftKey || key == juce::KeyPress::escapeKey)
            {
                const int back = subOf;
                openSub(-1, false);
                light(back);
            }
            else if (key == juce::KeyPress::returnKey || key.getTextCharacter() == ' ')
            {
                if (subPlaced[static_cast<std::size_t>(subLit)].item->enabled)
                    close(subPlaced[static_cast<std::size_t>(subLit)].item->id);
            }
            return true;
        }
        const bool holds = lit >= 0 && placed[static_cast<std::size_t>(lit)].item->enabled && ! placed[static_cast<std::size_t>(lit)].item->children.empty();
        if (holds && (key == juce::KeyPress::rightKey || key == juce::KeyPress::returnKey || key.getTextCharacter() == ' '))
        {
            openSub(lit, true);
            return true;
        }
        if (key == juce::KeyPress::escapeKey && subOf >= 0)
            openSub(-1, false);
        else if (key == juce::KeyPress::escapeKey)
            close(0);
        else if (key == juce::KeyPress::downKey)
            moveLight(1, false);
        else if (key == juce::KeyPress::upKey)
            moveLight(-1, false);
        else if (key == juce::KeyPress::homeKey || key == juce::KeyPress::endKey)
        {
            // the first or the last row, dim ones included (WP12)
            const int count = static_cast<int>(placed.size());
            const bool home = key == juce::KeyPress::homeKey;
            for (int i = 0; i < count; ++i)
                if (const int n = home ? i : count - 1 - i; placed[static_cast<std::size_t>(n)].item->kind == Item::Kind::row)
                {
                    light(n);
                    break;
                }
        }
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

    juce::Component* Menu::litPart() const
    {
        if (subOf >= 0 && subLit >= 0)
            for (const auto& s : subSpots)
                if (s->isVisible() && s->index == subLit)
                    return s.get();
        for (const auto& s : rowSpots)
            if (s->isVisible() && s->index == lit)
                return s.get();
        return nullptr;
    }

    juce::Component* Menu::platePart() const { return plateSpot != nullptr && plateSpot->isVisible() ? plateSpot.get() : nullptr; }

    juce::Rectangle<float> Menu::subPlateArea() const { return subOf >= 0 ? subPlate : juce::Rectangle<float>(); }

    int Menu::subRowAt(juce::Point<float> inBoard) const
    {
        if (subOf < 0)
            return -1;
        const auto at = inBoard - subPlate.getPosition();
        for (std::size_t n = 0; n < subPlaced.size(); ++n)
            if (subPlaced[n].item->kind == Item::Kind::row && subPlaced[n].area.contains(at))
                return static_cast<int>(n);
        return -1;
    }

    void Menu::lightSub(int index)
    {
        if (index == subLit)
            return;
        subLit = index;
        repaint(subPlate.getSmallestIntegerContainer());
        sayLit();
    }

    void Menu::moveSubLight(int step)
    {
        const int count = static_cast<int>(subPlaced.size());
        for (int i = 1; i <= count; ++i)
        {
            const int n = ((subLit + step * i) % count + count) % count;
            const auto* item = subPlaced[static_cast<std::size_t>(n)].item;
            if (item->kind == Item::Kind::row) // a dim row too (WP12)
                return lightSub(n);
        }
    }

    void Menu::openSub(int index, bool lightFirst)
    {
        if (index == subOf)
        {
            if (lightFirst && subLit < 0)
                moveSubLight(1);
            return;
        }
        unnameSubParts();
        if (subOf >= 0)
            repaint(kit::softShadowArea(subPlate).getSmallestIntegerContainer().expanded(2));
        subOf = -1;
        subLit = -1;
        subPlaced.clear();
        subPlate = {};
        if (! juce::isPositiveAndBelow(index, static_cast<int>(placed.size())) || placed[static_cast<std::size_t>(index)].item->children.empty())
        {
            repaint();
            return;
        }
        const auto& parent = placed[static_cast<std::size_t>(index)];
        const auto& children = parent.item->children;
        subChoice = parent.item->choice;
        // its width as a column's: the words, a lens, the right-hand words, the drawing's least
        float inner = 0.0f, height = 0.0f;
        for (const auto& i : children)
        {
            height += heightOf(i);
            if (i.kind == Item::Kind::row)
                inner = juce::jmax(inner, side + (subChoice || i.lens ? lensSize + lensGap : 0.0f) + widthOf(rowFont(), i.text)
                                              + (i.right.isNotEmpty() ? rightGap + widthOf(rightFont(), i.right) : 0.0f) + side);
        }
        inner = std::ceil(juce::jmax(inner, minGroupWidth));
        const float w = inner + 2.0f * edge, h = height + 2.0f * (edge + pad);
        float y = edge + pad;
        for (const auto& i : children)
        {
            subPlaced.push_back({ &i, 0, { edge, y, inner, heightOf(i) } });
            y += heightOf(i);
        }
        // beside the row: at the plate's right, its first row level with it; at its left where the board has no room
        const float boardWidth = static_cast<float>(getWidth()), boardHeight = static_cast<float>(getHeight());
        const auto row = parent.area + plate.getPosition();
        float x = plate.getRight() - 2.0f;
        if (x + w + margin > boardWidth)
            x = plate.getX() - w + 2.0f;
        float top = row.getY() - edge - pad;
        top = juce::jlimit(margin, juce::jmax(margin, boardHeight - h - shadowDepth - margin), top);
        subPlate = { std::round(juce::jmax(margin, x)), std::round(top), w, h };
        subOf = index;
        if (lightFirst)
            moveSubLight(1);
        nameSubParts();
        sayLit(); // the lit row of theirs, else the row they open from (WP12)
        repaint();
    }

    void Menu::nameSubParts()
    {
        if (subOf < 0)
            return;
        // their plate, a popup menu of its own named by its row (WP12), their rows its items
        if (subPlateSpot == nullptr)
        {
            subPlateSpot = std::make_unique<Spot>(*this, -1);
            subPlateSpot->sub = true;
            addChildComponent(*subPlateSpot);
        }
        subPlateSpot->setBounds(subPlate.getSmallestIntegerContainer());
        subPlateSpot->setTitle(placed[static_cast<std::size_t>(subOf)].item->text);
        subPlateSpot->setVisible(true);
        const auto base = shownSpec.mapName + "." + placed[static_cast<std::size_t>(subOf)].item->text;
        // rows that name a group (Item::group) in a group named by it, as a column's head makes one (0.9.6, TODO 57)
        std::vector<std::pair<juce::String, juce::Rectangle<float>>> groups;
        for (const auto& at : subPlaced)
            if (at.item->kind == Item::Kind::row && at.item->group.isNotEmpty())
            {
                if (groups.empty() || groups.back().first != at.item->group)
                    groups.push_back({ at.item->group, at.area });
                else
                    groups.back().second = groups.back().second.getUnion(at.area);
            }
        while (subGroupSpots.size() < groups.size())
        {
            subGroupSpots.push_back(std::make_unique<RowGroup>());
            subPlateSpot->addChildComponent(*subGroupSpots.back());
        }
        for (std::size_t g = 0; g < subGroupSpots.size(); ++g)
        {
            subGroupSpots[g]->setVisible(g < groups.size());
            if (g < groups.size())
            {
                subGroupSpots[g]->setTitle(groups[g].first);
                subGroupSpots[g]->setBounds(groups[g].second.getSmallestIntegerContainer());
            }
        }
        std::size_t n = 0;
        int group = -1;
        juce::String lastGroup;
        for (std::size_t i = 0; i < subPlaced.size(); ++i)
        {
            const auto* item = subPlaced[i].item;
            if (item->kind != Item::Kind::row)
                continue;
            if (subSpots.size() <= n)
            {
                subSpots.push_back(std::make_unique<Spot>(*this, 0));
                subSpots.back()->sub = true;
                subPlateSpot->addChildComponent(*subSpots.back());
            }
            auto& spot = *subSpots[n++];
            juce::Component* holder = subPlateSpot.get();
            if (item->group.isNotEmpty())
            {
                if (item->group != lastGroup)
                {
                    ++group;
                    lastGroup = item->group;
                }
                if (juce::isPositiveAndBelow(group, static_cast<int>(subGroupSpots.size())))
                    holder = subGroupSpots[static_cast<std::size_t>(group)].get();
            }
            if (spot.getParentComponent() != holder)
                holder->addChildComponent(spot);
            spot.index = static_cast<int>(i);
            const auto offset = holder == subPlateSpot.get() ? juce::Point<int>() : holder->getPosition(); // a group's in the plate
            spot.setBounds(subPlaced[i].area.getSmallestIntegerContainer() - offset);
            spot.setTitle(item->text);
            spot.setDescription(item->right);
            spot.setEnabled(item->enabled);
            spot.setVisible(true);
            if (namedIn == nullptr)
                continue;
            const auto text = item->text;
            const bool enabled = item->enabled, ticked = item->ticked;
            if (item->name.isNotEmpty()) // its second name (WP31): "<menu>.pin.3"
                namedIn->addAlias(base + "." + item->name, base + "." + text);
            namedIn->add(base + "." + text, spot, [text, enabled, ticked]
            {
                return "menu row, " + text + (ticked ? juce::String(" (current)") : juce::String())
                       + (enabled ? juce::String() : juce::String(" (dim: does not apply)"));
            });
        }
    }

    void Menu::unnameSubParts()
    {
        for (auto& spot : subSpots)
        {
            if (namedIn != nullptr)
                namedIn->remove(*spot);
            spot->setVisible(false);
        }
        for (auto& g : subGroupSpots)
            g->setVisible(false);
        if (subPlateSpot != nullptr)
            subPlateSpot->setVisible(false);
    }

    std::vector<Menu::Shown> Menu::subRows() const
    {
        std::vector<Shown> out;
        for (std::size_t n = 0; n < subPlaced.size(); ++n)
        {
            const auto& at = subPlaced[n];
            if (at.item->kind != Item::Kind::row)
                continue;
            out.push_back({ at.item->text, at.item->right, at.item->id, 0, at.item->enabled, at.item->ticked, static_cast<int>(n) == subLit,
                            at.area + subPlate.getPosition() });
        }
        return out;
    }

    juce::String Menu::openRow() const
    {
        return juce::isPositiveAndBelow(subOf, static_cast<int>(placed.size())) ? placed[static_cast<std::size_t>(subOf)].item->text : juce::String();
    }

    bool Menu::openRowNamed(const juce::String& text)
    {
        for (std::size_t n = 0; n < placed.size(); ++n)
            if (placed[n].item->kind == Item::Kind::row && placed[n].item->text == text && ! placed[n].item->children.empty())
            {
                openSub(static_cast<int>(n), false);
                return true;
            }
        return false;
    }
}
