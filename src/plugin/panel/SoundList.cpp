#include "plugin/panel/SoundList.h"

#include "interface/InterfaceModel.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/SmallBox.h"

/*
    Layout: coolsynth-etched-window.html, state "Lid closed": the list's section is the drawing's 324.34 to 519.34,
    195 high, here at 324 (0.34 higher, see PlayStrip.cpp); in its own coordinates the search field, its two buttons
    and the list are where the drawing has them.
*/
namespace coolsynth::panel
{
    namespace
    {
        constexpr float headTop = 10.0f, headHeight = 26.0f, headGap = 8.0f, listRight = 487.0f;
        /** A cap's width as the drawing's .cap2 with a lens: its 1 px edges, 11 each side, the lens 7 and 7 after it. */
        float capWidth(const juce::String& text) { return std::ceil(2.0f + 22.0f + 14.0f + widthOf(type::cap(), text)); }
        const juce::Rectangle<float> listArea { 17.0f, 42.0f, 470.0f, 142.0f };
        constexpr float rowHeight = 28.0f;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
    }

    /** A sound row's menu in the map, "list.row.N.menu" (D443): the MCP's click opens it as a right-click on the row
        does. It takes no mouse: the row's own handling stays. */
    class SoundList::MenuSpot final : public juce::Component, public Clickable
    {
    public:
        MenuSpot(SoundList& o, int i) : owner(o), index(i)
        {
            setInterceptsMouseClicks(false, false);
            setMouseClickGrabsKeyboardFocus(false);
            setAccessible(false); // the MCP's spot only: the row's menu is Shift+F10 on the row (WP12)
        }

        void click() override { owner.openMenu(index); }

        SoundList& owner;
        const int index;
        bool sound = false; // the row is a sound's: it has a menu
    };

    /** The rows' parent (WP12): a list to a screen reader, named with its count ("Main Stage, 14 sounds"), the rows its
        direct children as UI Automation's selection wants. It takes no clicks of its own: the list's ground stays the
        list's (a right click goes back a level). */
    class SoundList::RowsBox final : public juce::Component
    {
    public:
        RowsBox()
        {
            setInterceptsMouseClicks(false, true);
            setFocusContainerType(FocusContainerType::focusContainer);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::list);
        }
    };

    /** One row of the list (.it): the cursor's row lit (.it.is), a lens for what plays or is in use, the name, and
        what makes the sound in small boxes at its right (.eng). */
    class SoundList::Row final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        Row(SoundList& o, int i) : owner(o), index(i), menuSpot(o, i)
        {
            setMouseClickGrabsKeyboardFocus(false); // not to the search field: see Board::mouseDown
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            addAndMakeVisible(menuSpot);
        }

        juce::String text;
        juce::StringArray pills;
        juce::String marks; // a sound's row: the layers that have it loaded, "A", "B", "AB" (WP14)
        juce::String notInstalled; // the library instrument it plays that is not here: greyed, as the browser's (0.9.6)
        bool back = false, cursor = false, used = false, lastShown = false;

        void resized() override { menuSpot.setBounds(getLocalBounds()); }

        void click() override
        {
            // the list made anew after the click deletes this row: nothing of it is touched after the model's call
            auto& list = owner;
            const int row = index;
            list.model.clickBrowserRow(row);
            if (list.changed)
                list.changed();
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                auto& list = owner; // this row may go with the list it leaves: nothing of it is touched after
                const int row = index;
                // a sound's row opens its menu (WP10 chunk 6, D402); a room's or kind's row, Back and the rows above the
                // rooms go back one level, as on the old screen (D181, D429)
                if (list.model.browserRowSound(row) >= 0)
                {
                    list.openMenu(row);
                    return;
                }
                list.model.browserBack();
                if (list.changed)
                    list.changed();
            }
        }

        /** Where the name's lettering ends, in the row (the menu opens 16 after it). */
        [[nodiscard]] float nameEnd() const
        {
            const float w = static_cast<float>(getWidth());
            const float x = 12.0f + (back ? 0.0f : 7.0f + 10.0f);
            float right = w - 12.0f;
            const auto engine = type::engine();
            for (int i = pills.size() - 1; i >= 0; --i)
                right -= widthOf(engine, pills[i]) + 10.0f + 10.0f;
            return x + juce::jmax(0.0f, juce::jmin(widthOf(type::item(), text), right - x));
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            // one click does it (WP14's click rule); a double-click's second click lands on whatever row the first one
            // brought under the pointer, a room's sound (F7), and does nothing
            if (! e.mods.isPopupMenu() && e.getNumberOfClicks() < 2 && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** The list's keys on the focused row (WP12): it may be made anew by them, so nothing of it is touched after. */
        bool keyPressed(const juce::KeyPress& key) override { return owner.rowKey(key); }

        /** Its outline for the keys' mark: the row inside the plate, the next row touching it (the mark inside). */
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override { return { getLocalBounds().toFloat(), 0.0f, true }; }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const float w = static_cast<float>(getWidth()), middle = 13.5f;
            // the drawing marks one row, which both plays and has the cursor: the cursor loads (D389), so the cursor's
            // row is lit (.it.is) and the lens marks the sound playing or the type in use
            if (cursor)
            {
                g.setColour(p.selection);
                g.fillRect(0.0f, 0.0f, w, rowHeight);
            }
            if (! lastShown)
            {
                g.setColour(p.line);
                g.fillRect(0.0f, rowHeight - 1.0f, w, 1.0f);
            }
            float x = 12.0f;
            if (! back)
            {
                // a loaded sound's layers where the lens is (WP14); a room's lens lit while it holds the sound playing
                if (marks.isNotEmpty())
                    letterLayerMarks(g, owner.skin(), marks, x, middle);
                else
                    kit::drawLens(g, owner.skin(), { x + 3.5f, middle }, used && ! menuSpot.sound);
                x += 7.0f + 10.0f;
            }
            float right = w - 12.0f;
            const auto engine = type::engine();
            for (int i = pills.size() - 1; i >= 0; --i)
            {
                const float bw = widthOf(engine, pills[i]) + 10.0f;
                const juce::Rectangle<float> pill { right - bw, 6.0f, bw, 15.0f };
                g.setColour(p.dash);
                g.drawRoundedRectangle(pill.reduced(0.5f), 1.5f, 1.0f);
                letter(g, engine, p.dim, pills[i], pill.getX() + 5.0f, pill.getCentreY());
                right = pill.getX() - 10.0f;
            }
            letter(g, type::item(), back || notInstalled.isNotEmpty() ? p.dim : p.ink, text, x, middle, right - x);
        }

        /** A list item to a screen reader (WP12): selected on the cursor; press as Return; a sound's row its menu by showMenu;
            its description what makes it and "Playing". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            juce::AccessibilityActions actions;
            actions.addAction(juce::AccessibilityActionType::press, [this] { click(); });
            if (menuSpot.sound)
                actions.addAction(juce::AccessibilityActionType::showMenu, [this] { owner.openMenu(index); });
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::listItem, std::move(actions),
                                                         [this](juce::AccessibleState s) { s = s.withSelectable(); return cursor ? s.withSelected() : s; });
        }

        void describe()
        {
            auto words = pills.joinIntoString(", ");
            const auto add = [&words](const juce::String& w) { words = words.isEmpty() ? w : words + ", " + w; };
            if (notInstalled.isNotEmpty()) // greyed, and why (as the browser's row)
                add(notInstalled + " is not installed");
            if (marks.isNotEmpty()) // WP14: which layers have it, as its mark shows
                add(marks.length() == 2 ? juce::String("Loaded in A and B") : "Loaded in " + marks);
            else if (used && ! menuSpot.sound)
                add("Playing");
            if (words != getDescription())
                setDescription(words);
        }

        SoundList& owner;
        const int index;
        MenuSpot menuSpot; // "list.row.N.menu" for a sound's row (D443)
    };

    /** The search field (.well): a real text field, so a DAW leaves the typed letters to it (D373). Up and down move
        the list's cursor, Enter loads its row, Escape ends the search. */
    class SoundList::SearchField final : public juce::TextEditor
    {
    public:
        explicit SearchField(SoundList& o) : owner(o) {}

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
            {
                owner.model.cursorBrowser(key == juce::KeyPress::upKey ? -1 : 1); // the cursor loads (D389)
                if (owner.changed)
                    owner.changed();
                return true;
            }
            return juce::TextEditor::keyPressed(key);
        }

        SoundList& owner;
    };

    SoundList::SoundList(Context c, coolsynth::ui::InterfaceModel& m, UiMap& names, std::function<void()> onChange)
        : Section(std::move(c)), model(m), map(names), changed(std::move(onChange)),
          byRoom(skin(), repaints(), "By room", true), byKind(skin(), repaints(), "By kind", true)
    {
        search = std::make_unique<SearchField>(*this);
        auto& field = *search;
        const auto& p = skin().colours;
        field.setFont(type::wellNumber());
        field.setIndents(10, 0);
        field.setBorder({});
        field.setJustification(juce::Justification::centredLeft);
        field.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        field.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        field.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        field.setColour(juce::TextEditor::textColourId, p.wellInk);
        field.setColour(juce::CaretComponent::caretColourId, p.wellInk);
        field.setTextToShowWhenEmpty("Search sounds", p.wellHint); // the words list's wording (D414)
        field.setSelectAllWhenFocused(true);
        field.setTitle("Search every sound");
        field.setHelpText("Search sounds" + dot + "Ctrl+F");
        field.onTextChange = [this]
        {
            model.setSearch(search->getText());
            if (changed)
                changed();
            sayCountLater();
        };
        field.onReturnKey = [this]
        {
            model.pressBrowser();
            if (changed)
                changed();
        };
        field.onEscapeKey = [this]
        {
            model.setSearch({});
            search->setText({}, false);
            if (auto* parent = getParentComponent())
                parent->grabKeyboardFocus();
            if (changed)
                changed();
        };
        layOutHead();
        field.setBounds(searchArea.reduced(1.0f).getSmallestIntegerContainer());
        addAndMakeVisible(field);

        byRoom.lit = [this] { return ! model.listedByKind(); };
        byKind.lit = [this] { return model.listedByKind(); };
        byRoom.onClick = [this] { chooseKinds(false); };
        byKind.onClick = [this] { chooseKinds(true); };
        byRoom.setHelpText("Sort by room" + dot + "click");
        byKind.setHelpText("Sort by kind" + dot + "click");
        byRoom.setBounds(byRoomArea.getSmallestIntegerContainer());
        byKind.setBounds(byKindArea.getSmallestIntegerContainer());
        addAndMakeVisible(byRoom);
        addAndMakeVisible(byKind);
        // no Into here (WP14): a click loads the whole sound; a layer is the row menu's "Load into layer A / B" or the
        // browser's Load into

        // WP12: the rows in a list of their own; Sort as choices (radio buttons) to a screen reader
        box = std::make_unique<RowsBox>();
        box->setBounds(listArea.reduced(1.0f).getSmallestIntegerContainer());
        addAndMakeVisible(*box);
        for (auto* b : { &byRoom, &byKind })
            b->kind = CapButton::Kind::radio;

        map.add("soundList", *this);
        map.add("search", field, [this] { return "text field, " + (search->isEmpty() ? juce::String("empty") : "\"" + search->getText() + "\""); });
        map.add("list.byRoom", byRoom, [this] { return juce::String("button, ") + (byRoom.isLit() ? "lit" : "unlit"); });
        map.add("list.byKind", byKind, [this] { return juce::String("button, ") + (byKind.isLit() ? "lit" : "unlit"); });
        lookAgain();
    }

    SoundList::~SoundList()
    {
        for (auto& r : rows)
        {
            map.remove(*r);
            map.remove(r->menuSpot);
        }
    }

    juce::Rectangle<float> SoundList::listOnBoard() const { return listArea + getPosition().toFloat(); }

    void SoundList::nameOpeners()
    {
        for (auto& row : rows)
        {
            auto& spot = row->menuSpot;
            if (! spot.sound)
                continue;
            auto& r = *row;
            map.add("list.row." + juce::String(r.index + 1) + ".menu", spot, [&r]
            {
                return "row menu of \"" + r.text + "\", closed (a click opens it, as a right-click on row." + juce::String(r.index + 1) + " does)";
            });
        }
    }

    void SoundList::openMenu(int index)
    {
        const int sound = model.browserRowSound(index);
        auto* board = findParentComponentOfClass<Board>();
        if (sound < 0 || board == nullptr || ! juce::isPositiveAndBelow(index, static_cast<int>(rows.size())))
            return;
        const auto& row = *rows[static_cast<std::size_t>(index)];
        const bool mine = coolsynth::ui::InterfaceModel::soundIsMine(sound), both = model.soundFillsBothLayers(sound);
        const auto name = model.soundNameOf(sound);
        // look B (D402), questions-7.html?q=6 way A: the sound's name as head; a row that does not apply dim (D415, the
        // lead's answer: Rename, Delete and Show in folder dim on a factory sound)
        const auto item = [](const juce::String& text, int id, bool enabled)
        {
            Menu::Item i;
            i.text = text;
            i.id = id;
            i.enabled = enabled;
            return i;
        };
        Menu::Item rule;
        rule.kind = Menu::Item::Kind::separator;
        Menu::Spec spec;
        spec.head = name;
        spec.mapName = "list.row." + juce::String(index + 1) + ".menu";
        Menu::Column column;
        const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        column.items = { item("Load into layer A", 1, ! both), item("Load into layer B", 2, ! both), rule,
                         item("Rename" + dots, 3, mine), item("Delete" + dots, 4, mine), item("Show in folder", 5, mine), rule,
                         item("Back", 6, true) };
        spec.columns.push_back(std::move(column));
        // at the click on the row, 16 after its name's end, the menu's top on the row's middle; upward where there is no
        // room below (questions-7.html?q=6's placeMenu)
        const auto at = board->getLocalPoint(&row, juce::Point<float>(row.nameEnd() + 16.0f, static_cast<float>(row.getHeight()) * 0.5f));
        juce::Component::SafePointer<SoundList> self(this);
        board->menu().showAt(std::move(spec), { std::round(at.x), std::round(at.y) }, [self, sound, name](int id)
        {
            if (self == nullptr)
                return;
            auto& list = *self;
            list.nameOpeners(); // the open menu had the name
            auto* b = list.findParentComponentOfClass<Board>();
            switch (id)
            {
                case 1: list.model.loadSoundInto(sound, 0); break;
                case 2: list.model.loadSoundInto(sound, 1); break;
                case 3:
                    if (b != nullptr)
                    {
                        auto& model = list.model;
                        b->smallBox().showRename(name, list.listOnBoard(),
                                                 { [&model, sound](const juce::String& n) { return model.nameTakenFor(sound, n); },
                                                   [&model, sound](const juce::String& n, bool replace)
                                                   { return model.renameSound(sound, n, replace) == coolsynth::ui::InterfaceModel::FileResult::done; } });
                    }
                    break;
                case 4:
                    if (b != nullptr)
                    {
                        auto& model = list.model;
                        b->smallBox().showDelete(name, list.listOnBoard(), [&model, sound] { model.deleteSound(sound); });
                    }
                    break;
                case 5: list.model.showSoundInFolder(sound); break;
                case 6: list.model.browserBack(); break; // "Back": up one level, as the right-click did (D402)
                default: return; // closed, nothing picked
            }
            if (list.changed)
                list.changed();
        });
    }

    juce::TextEditor& SoundList::searchField() noexcept { return *search; }

    void SoundList::layOutHead()
    {
        // from the list's right edge leftward, every edge on a whole pixel (D406): By kind ends with the list
        byKindArea = { listRight - capWidth("By kind"), headTop, capWidth("By kind"), headHeight };
        byRoomArea = { byKindArea.getX() - headGap - capWidth("By room"), headTop, capWidth("By room"), headHeight };
        searchArea = { 17.0f, headTop, byRoomArea.getX() - headGap - 17.0f, headHeight };
    }

    void SoundList::chooseKinds(bool kinds)
    {
        // The switch between rooms and kinds is the list's own row above the rooms (D373): go there and click it
        if (model.listedByKind() == kinds)
            return;
        if (model.searchText().isNotEmpty())
            typeSearch({});
        if (model.inCategory())
            model.browserBack();
        const auto list = model.browserList();
        const int row = list.rows.indexOf(kinds ? "Show by kind" : "Show by room");
        if (row >= 0)
            model.clickBrowserRow(row);
        if (changed)
            changed();
    }

    void SoundList::typeSearch(const juce::String& text)
    {
        search->setText(text, false);
        model.setSearch(text);
        if (changed)
            changed();
        sayCountLater();
    }

    void SoundList::sayCountLater()
    {
        // the count said 600 ms after the last key (WP12): "12 sounds", "No sounds found"
        if (auto* board = findParentComponentOfClass<Board>())
            board->sayLater("search", [this]
            {
                if (search->isEmpty() || ! isVisible())
                    return juce::String();
                const auto list = model.browserList();
                int n = 0;
                for (int i = 0; i < list.rows.size(); ++i)
                    n += model.browserRowSound(i) >= 0 ? 1 : 0;
                return n == 0 ? juce::String("No sounds found") : juce::String(n) + (n == 1 ? " sound" : " sounds");
            }, 600);
    }

    void SoundList::focusSearch() { search->grabKeyboardFocus(); }

    juce::String SoundList::rowHint(const coolsynth::ui::ListView& list, int i) const
    {
        const auto& text = list.rows[i];
        if (list.firstRowIsBack && i == 0)
            return "Back" + dot + "click";
        if (model.inCategory())
            return text + dot + "click: load" + dot + "right-click: menu"; // WP11 (D429), the row menu (WP10 chunk 6)
        if (text.startsWith("Undo: back to ") || text.startsWith("Clear layer ") || text.startsWith("Show by "))
            return text + dot + "click"; // the rows above the rooms: their words and their hint the same (D403)
        return text + dot + "click: open";
    }

    void SoundList::rebuildRows(const coolsynth::ui::ListView& list)
    {
        for (auto& r : rows)
        {
            map.remove(*r);
            map.remove(r->menuSpot);
            box->removeChildComponent(r.get());
        }
        rows.clear();
        for (int i = 0; i < list.rows.size(); ++i)
        {
            auto row = std::make_unique<Row>(*this, i);
            row->text = list.rows[i];
            if (static_cast<std::size_t>(i) < list.pills.size())
                row->pills = list.pills[static_cast<std::size_t>(i)];
            row->back = list.firstRowIsBack && i == 0;
            row->marks = model.layerMarksOf(model.browserRowSound(i));
            row->notInstalled = model.soundNotInstalled(model.browserRowSound(i));
            row->menuSpot.sound = model.browserRowSound(i) >= 0;
            row->setTitle(row->text);
            row->setHelpText(rowHint(list, i));
            row->describe();
            box->addChildComponent(*row);
            auto& r = *row;
            // WP10's name, list.row.N; row.N, the name it was built with, stays as a second (TODO 51)
            map.add("list.row." + juce::String(i + 1), r, [&r]
            {
                return "row, " + r.text + (r.pills.isEmpty() ? juce::String() : " [" + r.pills.joinIntoString(", ") + "]")
                       + (r.marks.isNotEmpty() ? " [loaded in " + (r.marks.length() == 2 ? juce::String("A and B") : r.marks) + "]" : juce::String())
                       + (r.notInstalled.isNotEmpty() ? " (greyed: " + r.notInstalled + " is not installed)" : juce::String())
                       + (r.used ? " (playing or in use)" : "") + (r.cursor ? " (the cursor)" : "") + (r.isVisible() ? "" : " (scrolled out of view)");
            });
            map.addAlias("row." + juce::String(i + 1), "list.row." + juce::String(i + 1));
            r.menuSpot.sound = model.browserRowSound(i) >= 0; // a sound's row has its menu (WP10 chunk 6)
            rows.push_back(std::move(row));
        }
        nameOpeners();
        // the list's name with its count (WP12): "Main Stage, 14 sounds"; rows that are not sounds counted as rows
        int sounds = 0;
        for (int i = 0; i < list.rows.size(); ++i)
            sounds += model.browserRowSound(i) >= 0 ? 1 : 0;
        const auto count = sounds > 0 ? juce::String(sounds) + (sounds == 1 ? " sound" : " sounds")
                                      : juce::String(list.rows.size()) + (list.rows.size() == 1 ? " row" : " rows");
        box->setTitle(list.title.isNotEmpty() ? list.title + ", " + count : count);
        if (auto* h = box->getAccessibilityHandler())
            h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
    }

    int SoundList::firstShown() const
    {
        // As many rows as the plate holds, around the cursor, as the old screen scrolled its list; where the wheel
        // scrolled them, from there (WP27 pick 1 A)
        const int n = static_cast<int>(rows.size());
        return juce::jlimit(0, juce::jmax(0, n - visibleRows), scrolledTo >= 0 ? scrolledTo : shownCursor - visibleRows / 2);
    }

    void SoundList::placeRows()
    {
        const int n = static_cast<int>(rows.size());
        const int first = firstShown();
        for (int i = 0; i < n; ++i)
        {
            auto& row = *rows[static_cast<std::size_t>(i)];
            const bool shown = i >= first && i < first + visibleRows;
            const bool last = i == juce::jmin(n, first + visibleRows) - 1;
            if (shown) // in the rows' box, which starts 1 inside the plate
                row.setBounds(juce::Rectangle<float>(0.0f, rowHeight * static_cast<float>(i - first), listArea.getWidth() - 2.0f, rowHeight)
                                  .getSmallestIntegerContainer());
            if (row.isVisible() != shown || row.lastShown != last)
            {
                row.lastShown = last;
                row.setVisible(shown);
                if (shown)
                    repaints().ask(row);
            }
        }
    }

    void SoundList::lookAgain()
    {
        // Look again: the rows are made anew only when the list's rows changed; the cursor and what plays only
        // move the lit row and the lens
        const auto list = model.browserList();
        const bool focusHere = focusInRows(); // WP12: the keys' focus follows the cursor, as the rows are made anew too
        bool same = static_cast<int>(rows.size()) == list.rows.size() && shownTitle == list.title;
        for (int i = 0; same && i < list.rows.size(); ++i)
        {
            const auto& r = *rows[static_cast<std::size_t>(i)];
            same = r.text == list.rows[i] && r.back == (list.firstRowIsBack && i == 0)
                   && r.pills == (static_cast<std::size_t>(i) < list.pills.size() ? list.pills[static_cast<std::size_t>(i)] : juce::StringArray());
        }
        if (! same)
        {
            shownTitle = list.title;
            rebuildRows(list);
            shownCursor = shownUsed = -2;
        }
        if (! same || list.cursor != shownCursor || list.used != shownUsed)
        {
            if (! same || list.cursor != shownCursor)
                scrolledTo = -1; // the arrows, a click, a load or the browse knob: back around the cursor
            shownCursor = list.cursor;
            shownUsed = list.used;
            for (int i = 0; i < static_cast<int>(rows.size()); ++i)
            {
                auto& row = *rows[static_cast<std::size_t>(i)];
                const bool onCursor = i == list.cursor, playing = i == list.used;
                if (row.cursor != onCursor || row.used != playing)
                {
                    row.cursor = onCursor;
                    row.used = playing;
                    row.describe();
                    if (row.isVisible())
                        repaints().ask(row);
                }
            }
            placeRows();
            rove();
            if (focusHere && juce::isPositiveAndBelow(list.cursor, static_cast<int>(rows.size())))
                focus::moveTo(*rows[static_cast<std::size_t>(list.cursor)], focus::cameByKeys() ? focus::How::keys : focus::How::program);
        }
        // the layers' marks follow every load, into either layer (WP14)
        for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        {
            auto& row = *rows[static_cast<std::size_t>(i)];
            if (const auto marks = model.layerMarksOf(model.browserRowSound(i)); marks != row.marks)
            {
                row.marks = marks;
                row.describe();
                if (row.isVisible())
                    repaints().ask(row);
            }
        }
        // the field follows the model: emptied when the search ended some other way (Home, back from the list)
        if (search->getText().trim() != model.searchText() && (model.searchText().isEmpty() || ! search->hasKeyboardFocus(true)))
            search->setText(model.searchText(), false);
        poll();
    }

    bool SoundList::focusInRows() const
    {
        auto* f = focus::current();
        for (const auto& r : rows)
            if (r.get() == f)
                return true;
        return false;
    }

    void SoundList::rove()
    {
        // one stop of the keys: the cursor's row, else the first row shown
        Row* stop = nullptr;
        for (auto& r : rows)
            if (r->cursor && r->isVisible())
                stop = r.get();
        for (auto& r : rows)
            if (stop == nullptr && r->isVisible())
                stop = r.get();
        for (auto& r : rows)
            r->setWantsKeyboardFocus(r.get() == stop);
    }

    bool SoundList::rowKey(const juce::KeyPress& key)
    {
        // the keys of "Keys, by kind" for a list (WP12): Up and Down a row, Page Up and Down the rows in view, Home and
        // End the ends, Return presses the row, Backspace up a level, a letter to the next row starting with it; the cursor
        // loads where it lands, as built (D389)
        const auto mods = key.getModifiers();
        if (mods.isCommandDown() || mods.isAltDown())
            return false;
        const int code = key.getKeyCode();
        int steps = 0;
        if (code == juce::KeyPress::upKey) steps = -1;
        else if (code == juce::KeyPress::downKey) steps = 1;
        else if (code == juce::KeyPress::pageUpKey) steps = -visibleRows;
        else if (code == juce::KeyPress::pageDownKey) steps = visibleRows;
        else if (code == juce::KeyPress::homeKey) steps = -10000;
        else if (code == juce::KeyPress::endKey) steps = 10000;
        if (steps != 0)
            model.cursorBrowser(steps);
        else if (code == juce::KeyPress::returnKey)
            model.pressBrowser();
        else if (code == juce::KeyPress::backspaceKey)
            model.browserBack();
        else if (const auto c = key.getTextCharacter(); c > ' ' && ! playedByComputerKeys(*this, key))
        {
            const auto now = juce::Time::getMillisecondCounter();
            const bool more = typed.isNotEmpty() && now - typedAt < 500;
            typed = (more ? typed : juce::String()) + juce::String::charToString(c);
            typedAt = now;
            const auto list = model.browserList();
            const int n = list.rows.size();
            for (int i = more ? 0 : 1; i <= n && n > 0; ++i)
            {
                const int at = ((list.cursor + i) % n + n) % n;
                if (! (list.firstRowIsBack && at == 0) && list.rows[at].startsWithIgnoreCase(typed))
                {
                    if (at != list.cursor)
                        model.cursorBrowser(at - list.cursor);
                    break;
                }
            }
        }
        else
            return false;
        if (changed)
            changed();
        return true;
    }

    void SoundList::poll()
    {
        byRoom.refresh();
        byKind.refresh();
    }

    juce::String SoundList::says() const
    {
        juce::StringArray out;
        out.add("the list " + shownTitle + (model.searchText().isNotEmpty() ? ", searched for \"" + model.searchText() + "\"" : juce::String())
                + (model.listedByKind() ? ", by kind" : ", by room")
                + (rows.empty() ? juce::String() : ", rows " + juce::String(firstShown() + 1) + " to "
                                                   + juce::String(juce::jmin(static_cast<int>(rows.size()), firstShown() + visibleRows)) + " in view")
                + (scrolledTo >= 0 ? juce::String(" (scrolled by the wheel)") : juce::String()) + ":");
        for (const auto& r : rows)
            out.add("  " + juce::String(r->cursor ? "> " : "  ") + r->text + (r->marks.isNotEmpty() ? "   [loaded in " + r->marks + "]" : juce::String())
                    + (r->used ? "   (playing or in use)" : "")
                    + (r->notInstalled.isNotEmpty() ? "   (greyed: " + r->notInstalled + " is not installed)" : juce::String()));
        return out.joinIntoString("\n");
    }

    void SoundList::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        // The wheel scrolls the list, as every Windows list and the browser's do (WP27 pick 1 A; before, it moved the
        // cursor, D181): the lit row stays on the sound playing. Down goes down the list; a click, Return or the arrow
        // keys load; the arrows and a controller's browse knob bring the rows back around the cursor.
        if (wheel.isSmooth)
            wheelSum += wheel.deltaY * 8.5f;
        else
        {
           #if JUCE_WINDOWS
            wheelSum += wheel.deltaY / 0.234375f;
           #else
            wheelSum += wheel.deltaY > 0.0f ? 1.0f : (wheel.deltaY < 0.0f ? -1.0f : 0.0f);
           #endif
        }
        const int steps = static_cast<int>(wheelSum);
        wheelSum -= static_cast<float>(steps);
        if (steps == 0)
            return;
        const int n = static_cast<int>(rows.size());
        const int first = firstShown();
        scrolledTo = juce::jlimit(0, juce::jmax(0, n - visibleRows), first - steps);
        if (scrolledTo == first)
            return; // at an end
        placeRows();
        rove();
        if (changed)
            changed();
    }

    void SoundList::mouseDown(const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) // the list's ground: back one level, as built (D429)
        {
            model.browserBack();
            if (changed)
                changed();
        }
    }

    void SoundList::paintStill(juce::Graphics& g)
    {
        paintPanel(g);
        kit::drawWell(g, skin(), searchArea);
        byRoom.paintStill(g, byRoomArea);
        byKind.paintStill(g, byKindArea);
        kit::drawPlate(g, skin(), listArea, false);
        paintRule(g, static_cast<float>(getHeight()) - 1.0f); // 0.10.0: the section to the hint line (Board::layOut)
    }
}
