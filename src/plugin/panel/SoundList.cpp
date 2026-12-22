#include "plugin/panel/SoundList.h"

#include "interface/InterfaceModel.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/TopLayout.h"

/*
    Layout (0.25.0, D604): a popup under the bar's middle plate, as wide (453), 4 under it; in the section's coordinates
    the plate starts 40 in and 32 down (its soft shadow's room). In the plate, 8 of padding: the room line (16 high), 6 under it the
    head (the search well, By room and By kind, 28 high), 4 under it the display (a well, 148 high: five rows of 28 inside
    4 of padding, the row's box 4 in; fewer rows on a short board, rowsOn), 6 under it the foot (Browse… at its right,
    28 high).
*/
namespace coolsynth::panel
{
    namespace
    {
        float laneIn(juce::Rectangle<float> plate) { return plate.getX() + SoundList::platePad; }
        float listRight(juce::Rectangle<float> plate) { return plate.getRight() - SoundList::platePad; }
        // 0.32.0 (D647): Init at the very top, under its own small heading, a hair line under it, then the banks
        float initTop(juce::Rectangle<float> plate) { return plate.getY() + SoundList::platePad + SoundList::roomLineHeight + 4.0f; }
        float roomLineTop(juce::Rectangle<float> plate) { return plate.getY() + SoundList::platePad + SoundList::initBlock; }
        float headTop(juce::Rectangle<float> plate) { return roomLineTop(plate) + SoundList::roomLineHeight + 6.0f; }
        // 0.17.0 (WP41): the search and By room and By kind the designer's control, 28 high, 4 over the list
        constexpr float headHeight = screen::control, headGap = screen::tabGap;
        /** WP30's capW: the words, 12 each side; measured in Inter since WP41. */
        float capWidth(const juce::String& text) { return screen::buttonWidth(text); }
        constexpr float rowHeight = 28.0f, listPad = 4.0f, rowInset = 4.0f;
        /** The list's well: `rows` rows of 28 inside 4 of padding, 148 with five (WP42). */
        float wellHeightFor(int rows) { return 2.0f * listPad + rowHeight * static_cast<float>(rows); }
        // WP42: the list's well 4 under the head, 148 high with five rows; D604: fewer rows on a short board (rowsOn)
        juce::Rectangle<float> listAreaOf(juce::Rectangle<float> lane, int rows)
        {
            return { laneIn(lane), headTop(lane) + headHeight + 4.0f, listRight(lane) - laneIn(lane), wellHeightFor(rows) };
        }
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        /** F.tag: the pills' 700 9px. */
        juce::Font pillFont() { return kit::cssFont(kit::Face::labelBold, 9.0f); }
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
        bool back = false, cursor = false, used = false, lastShown = false, lineAbove = false;
        bool searchRow = false; // a sound found by a search: its last pill is its room's, drawn first (WP30)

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
            const float x = nameX();
            return x + juce::jmax(0.0f, juce::jmin(widthOf(nameFont(), text), nameRoom()));
        }

        /** The pills from the right (WP30): "Not installed" rightmost, then the row's own; each the words' width and 10,
            6 apart, the last one's right 8 in. */
        [[nodiscard]] std::vector<std::pair<juce::String, juce::Rectangle<float>>> pillPlaces() const
        {
            const auto drawn = drawnPills();
            juce::StringArray all;
            for (int i = drawn.size() - 1; i >= 0; --i)
                all.add(drawn[i]);
            std::vector<std::pair<juce::String, juce::Rectangle<float>>> out;
            float px = owner.rowWidth() - 8.0f;
            for (const auto& p : all)
            {
                const float pw = std::ceil(widthOf(pillFont(), p)) + 10.0f;
                px -= pw;
                out.emplace_back(p, juce::Rectangle<float> { px, (rowHeight - 15.0f) * 0.5f, pw, 15.0f });
                px -= 6.0f;
            }
            return out;
        }

        /** The name's place: 30 in (10 for Back), up to 6 before the leftmost pill (WP30's nameW). */
        [[nodiscard]] float nameX() const { return back ? 10.0f : 30.0f; }
        [[nodiscard]] juce::Font nameFont() const { return back ? type::silk() : type::item(); }
        [[nodiscard]] float nameRoom() const
        {
            if (back)
                return 120.0f;
            const auto places = pillPlaces();
            const float right = places.empty() ? owner.rowWidth() - 8.0f : places.back().second.getX() - 6.0f;
            return right - nameX();
        }

        /** Whether its name is cut (an ellipsis): for the snapshot's list of cut names. */
        [[nodiscard]] bool nameCut() const { return widthOf(nameFont(), text) > nameRoom(); }

        /** Its pills as drawn, left to right: its own (a search's row its room first: the model lists it last), then
            "Not installed" (WP30; read_screen reads them so). */
        [[nodiscard]] juce::StringArray drawnPills() const
        {
            auto all = pills;
            if (searchRow && all.size() > 1)
                all.move(all.size() - 1, 0);
            if (notInstalled.isNotEmpty())
                all.add("Not installed");
            return all;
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
            // WP30's row in the display (a well): the cursor's row lit (the cursor loads, D389) with a bar at its left;
            // a hairline between unlit rows; the layers' marks (WP14) or a room's dot while it holds the sound playing;
            // the name; the pills at the right
            const auto& p = owner.skin().colours;
            const float w = static_cast<float>(getWidth()), middle = rowHeight * 0.5f;
            if (cursor)
            {
                g.setColour(p.well.interpolatedWith(p.wellInk, 0.16f));
                g.fillRoundedRectangle(0.0f, 0.0f, w, rowHeight, 4.0f);
                g.setColour(p.wellInk);
                g.fillRoundedRectangle(0.0f, 5.0f, 2.0f, rowHeight - 10.0f, 1.0f);
                kit::noteDrawn("lit", { 0.0f, 0.0f, w, rowHeight });
            }
            if (lineAbove)
            {
                g.setColour(p.hair.withMultipliedAlpha(0.35f));
                g.fillRect(6.0f, 0.0f, w - 12.0f, 1.0f);
            }
            if (! back)
            {
                if (marks.isNotEmpty())
                    letterCaps(g, type::silk(), p.wellInk, marks, 8.0f, middle);
                else if (used && ! menuSpot.sound)
                {
                    const juce::Rectangle<float> d { 10.0f, middle - 5.0f, 10.0f, 10.0f };
                    kit::noteDrawn("dot", d, "on");
                    g.setColour(p.wellInk);
                    g.fillEllipse(d);
                }
            }
            for (const auto& [words, pill] : pillPlaces())
            {
                const auto ink = words == "Not installed" ? p.wellInk : p.wellDim;
                g.setColour(ink);
                g.drawRoundedRectangle(pill.reduced(0.5f), 2.5f, 1.0f);
                kit::noteDrawn("pill", pill, words);
                letterCaps(g, pillFont(), ink, words, pill.getX() + 4.0f, pill.getCentreY(), pill.getWidth() - 10.0f, juce::Justification::centred);
            }
            const auto font = nameFont();
            g.setFont(font);
            kit::wordInk(g, back || notInstalled.isNotEmpty() ? p.wellDim : p.wellInk);
            const float baseline = middle + capHeightOf(font) * 0.5f;
            kit::shapedText(g, text, juce::Rectangle<float>(nameX(), baseline - font.getAscent(), nameRoom(), font.getHeight()), juce::Justification::topLeft, true);
            noteText(font, text, nameX(), nameRoom(), middle, juce::Justification::centredLeft);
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

    /** The scroll mark (WP30): 3 wide at the display's right, 6 in from its top, right and foot; the track faint, the
        part in view as long as the rows in view are of all, where they are. Shown while more than five rows are
        listed; it takes no mouse (the wheel scrolls the list). The MCP reads it as list.scroll. */
    class SoundList::ScrollMark final : public juce::Component
    {
    public:
        explicit ScrollMark(SoundList& o) : owner(o)
        {
            setInterceptsMouseClicks(false, false);
            setWantsKeyboardFocus(false);
            setAccessible(false); // the list's own count and the rows say it to a screen reader
        }

        void show(int firstRow, int count)
        {
            setVisible(count > owner.shownRows); // the rows the display holds may change with the board (D604)
            if (firstRow == first && count == n)
                return;
            first = firstRow;
            n = count;
            repaint();
        }

        /** The part in view, in its own coordinates. */
        [[nodiscard]] juce::Rectangle<float> thumb() const
        {
            const float h = static_cast<float>(getHeight());
            if (n <= 0)
                return {};
            return { 0.0f, h * static_cast<float>(first) / static_cast<float>(n), static_cast<float>(getWidth()),
                     h * static_cast<float>(juce::jmin(owner.shownRows, n)) / static_cast<float>(n) };
        }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            g.setColour(p.hair.withMultipliedAlpha(0.5f));
            g.fillRoundedRectangle(getLocalBounds().toFloat(), 1.5f);
            g.setColour(p.wellDim);
            g.fillRoundedRectangle(thumb(), 1.5f);
        }

        [[nodiscard]] juce::String says() const
        {
            if (n <= owner.shownRows)
                return "no scroll mark: all " + juce::String(n) + (n == 1 ? " row" : " rows") + " in view";
            return "scroll mark (read only), rows " + juce::String(first + 1) + " to " + juce::String(juce::jmin(n, first + owner.shownRows)) + " of "
                   + juce::String(n) + " in view";
        }

    private:
        SoundList& owner;
        int first = -1, n = -1;
    };

    /** The search's × (WP30): while searched, at the well's right; a click clears the search, as Escape does. */
    class SoundList::ClearCross final : public juce::Component, public Clickable
    {
    public:
        explicit ClearCross(SoundList& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false); // Escape in the field clears it; one stop of the keys stays one
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setTitle("Clear the search");
            setHelpText(juce::String(juce::CharPointer_UTF8("Clear the search \xc2\xb7 click")));
        }

        void click() override
        {
            auto& list = owner;
            list.typeSearch({});
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        void paint(juce::Graphics& g) override
        {
            // WP30: "×" in F.name, the well's dim ink, centred in 14 by 26
            const auto& p = owner.skin().colours;
            const auto font = type::item();
            g.setFont(font);
            kit::wordInk(g, p.wellDim);
            const juce::String cross(juce::CharPointer_UTF8("\xc3\x97"));
            const float baseline = static_cast<float>(getHeight()) * 0.5f + capHeightOf(font) * 0.5f;
            kit::shapedText(g, cross, juce::Rectangle<float>(0.0f, baseline - font.getAscent(), static_cast<float>(getWidth()), font.getHeight()),
                            juce::Justification::centredTop, false);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            juce::AccessibilityActions actions;
            actions.addAction(juce::AccessibilityActionType::press, [this] { click(); });
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button, std::move(actions));
        }

    private:
        SoundList& owner;
    };

    /** "No sounds found" (WP30): a search with no hit, in the display's second row's place, under ‹ Back. */
    class SoundList::NoHit final : public juce::Component
    {
    public:
        explicit NoHit(SoundList& o) : owner(o)
        {
            setInterceptsMouseClicks(false, false);
            setAccessible(false); // the search's count says it (WP12)
        }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const auto font = type::silk();
            g.setFont(font);
            kit::wordInk(g, p.wellDim);
            const juce::String words("No sounds found");
            const float w = static_cast<float>(getWidth()), middle = static_cast<float>(getHeight()) * 0.5f;
            const float baseline = middle + capHeightOf(font) * 0.5f;
            kit::shapedText(g, words, juce::Rectangle<float>(0.0f, baseline - font.getAscent(), w, font.getHeight()), juce::Justification::centredTop, false);
            noteText(font, words, 0.0f, w, middle, juce::Justification::centred);
        }

    private:
        SoundList& owner;
    };

    SoundList::SoundList(Context c, coolsynth::ui::InterfaceModel& m, UiMap& names, std::function<void()> onChange)
        : Section(std::move(c)), model(m), map(names), changed(std::move(onChange)),
          byRoom(skin(), repaints(), "By room", false), byKind(skin(), repaints(), "By kind", false),
          browse(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Browse\xe2\x80\xa6")), false),
          initRow(skin(), repaints(), "Init", false)
    {
        // 0.32.0 (D647): Init, every setting at its default, at the very top
        initRow.onClick = [this] { if (onInit) onInit(); };
        initRow.setHelpText("Init: every setting at its default, one VA" + dot + "click: load");
        addAndMakeVisible(initRow);
        map.add("list.init", initRow, [] { return juce::String("button, Init (loads the Init sound: every setting at its default, one undo step)"); });
        // D604: a popup with a soft shadow round its plate, which lies over the sections under it
        makeSeeThrough();
        search = std::make_unique<SearchField>(*this);
        auto& field = *search;
        const auto& p = skin().colours;
        field.setFont(kit::cssFont(kit::Face::mono, 11.0f)); // WP30's F.mono11
        field.setIndents(10, 0);
        field.setBorder({});
        field.setJustification(juce::Justification::centredLeft);
        field.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        field.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        field.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        field.setColour(juce::TextEditor::textColourId, p.wellInk);
        field.setColour(juce::CaretComponent::caretColourId, p.wellInk);
        field.setTextToShowWhenEmpty("Search sounds", p.wellDim); // the words list's wording (D414); WP30's wellDim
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
            // D604: Escape in an empty search closes the popup; in a searched one it clears the search first
            if (search->isEmpty())
            {
                if (onClose)
                    onClose();
                return;
            }
            model.setSearch({});
            search->setText({}, false);
            if (changed)
                changed();
        };
        field.setBorder({}); // WP30: the typed words end 30 before the well's right, clear of the × (0.18.1: set while it shows)
        addAndMakeVisible(field);
        clearCross = std::make_unique<ClearCross>(*this);
        addChildComponent(*clearCross);

        byRoom.lit = [this] { return ! model.listedByKind(); };
        byKind.lit = [this] { return model.listedByKind(); };
        byRoom.onClick = [this] { chooseKinds(false); };
        byKind.onClick = [this] { chooseKinds(true); };
        byRoom.setHelpText("Sort by room" + dot + "click");
        byKind.setHelpText("Sort by kind" + dot + "click");
        addAndMakeVisible(byRoom);
        addAndMakeVisible(byKind);
        // no Into here (WP14): a click loads the whole sound; a layer is the row menu's "Load into layer A / B" or the
        // browser's Load into
        // D604: Browse… in the foot, the full browser (the old click on the sound's name)
        browse.onClick = [this] { if (onBrowse) onBrowse(); };
        browse.setHelpText("Browse every sound, with filters and the sound's details" + dot + "click");
        addAndMakeVisible(browse);
        map.add("list.browse", browse, [] { return juce::String(juce::CharPointer_UTF8("button, Browse\xe2\x80\xa6 (the full browser; the list closes)")); });

        // WP12: the rows in a list of their own; Sort as choices (radio buttons) to a screen reader
        box = std::make_unique<RowsBox>();
        addAndMakeVisible(*box);
        noHit = std::make_unique<NoHit>(*this);
        addChildComponent(*noHit);
        scrollMark = std::make_unique<ScrollMark>(*this);
        addChildComponent(*scrollMark);
        placeLane();
        map.add("list.scroll", *scrollMark, [this] { return scrollMark->says(); });
        for (auto* b : { &byRoom, &byKind })
        {
            b->kind = CapButton::Kind::radio;
            b->fillWhenLit = true; // WP30: the chosen one in the tab's ink, no lens
        }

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
        map.remove(browse);
        map.remove(*scrollMark);
    }

    float SoundList::rowWidth() const
    {
        return listArea().getWidth() - 2.0f * rowInset - (static_cast<int>(rows.size()) > shownRows ? 6.0f : 0.0f);
    }

    juce::Rectangle<float> SoundList::plateArea() const
    {
        return { shadowLeft, shadowTop, topLayout::middlePlateWidth, plateHeightFor(shownRows) };
    }

    juce::Rectangle<float> SoundList::listArea() const { return listAreaOf(plateArea(), shownRows); }

    float SoundList::plateHeightFor(int rows)
    {
        return platePad + initBlock + roomLineHeight + 6.0f + headHeight + 4.0f + wellHeightFor(rows) + 6.0f + footHeight + platePad;
    }

    int SoundList::rowsOn(int boardHeight)
    {
        // D604: the popup never runs past the window's foot and never grows it; its display holds fewer rows, which
        // scroll, where the board is short (486 with Controls and Keys: three rows under the name)
        const float foot = static_cast<float>(boardHeight) - 4.0f;
        const float under = foot - (topLayout::middlePlate().getBottom() + 4.0f);
        for (int r = visibleRows; r >= fewestRowsUnder; --r)
            if (plateHeightFor(r) <= under)
                return r;
        const float over = foot - topLayout::topBarHeight; // not even three under the name: over the bar
        for (int r = visibleRows; r > 1; --r)
            if (plateHeightFor(r) <= over)
                return r;
        return 1;
    }

    juce::Rectangle<int> SoundList::boundsOn(int boardHeight)
    {
        // D604: 4 under the middle plate, as many rows as fit there (rowsOn); on a board too short for three (the views
        // mostly hidden), moved up to end 4 over the board's foot, never above the top bar's foot. The shadow's room
        // under the plate is cut at the board's foot, where the board clips it anyway: the whole popup inside the board.
        const auto middle = topLayout::middlePlate();
        const float height = plateHeightFor(rowsOn(boardHeight));
        float top = middle.getBottom() + 4.0f;
        top = juce::jmax(topLayout::topBarHeight, juce::jmin(top, static_cast<float>(boardHeight) - 4.0f - height));
        const juce::Rectangle<float> plate { middle.getX(), top, topLayout::middlePlateWidth, height };
        const auto bounds = kit::softShadowArea(plate).getSmallestIntegerContainer();
        return bounds.withBottom(juce::jmax(bounds.getY(), juce::jmin(bounds.getBottom(), boardHeight)));
    }

    void SoundList::fitTo(int boardHeight)
    {
        const int now = rowsOn(boardHeight);
        const bool changedRows = now != shownRows;
        shownRows = now;
        setBounds(boundsOn(boardHeight));
        if (changedRows)
        {
            placeLane(); // the display, the scroll mark and Browse… for the rows it holds now
            placeRows();
            remake();
        }
    }

    void SoundList::placeLane()
    {
        // the head, the search's ×, the rows' box (inside the display's 4 of padding, the rows 4 in from its sides, WP30),
        // "No sounds found", the scroll mark and the foot's Browse…
        layOutHead();
        search->setBounds(searchArea.reduced(1.0f).getSmallestIntegerContainer());
        clearCross->setBounds(juce::Rectangle<float>(searchArea.getRight() - 22.0f, searchArea.getY(), 14.0f, headHeight).getSmallestIntegerContainer());
        byRoom.setBounds(byRoomArea.getSmallestIntegerContainer());
        byKind.setBounds(byKindArea.getSmallestIntegerContainer());
        const auto list = listArea();
        box->setBounds(list.reduced(rowInset, listPad).getSmallestIntegerContainer());
        noHit->setBounds(juce::Rectangle<float>(list.getX(), list.getY() + listPad + rowHeight, list.getWidth(), rowHeight).getSmallestIntegerContainer());
        scrollMark->setBounds(juce::Rectangle<float>(list.getRight() - 6.0f, list.getY() + 6.0f, 3.0f, list.getHeight() - 12.0f).getSmallestIntegerContainer());
        const auto plate = plateArea();
        initArea = { laneIn(plate), initTop(plate), listRight(plate) - laneIn(plate), rowHeight };
        initRow.setBounds(initArea.getSmallestIntegerContainer());
        const float browseWidth = capWidth(browse.text());
        browseArea = { listRight(plateArea()) - browseWidth, list.getBottom() + 6.0f, browseWidth, footHeight };
        browse.setBounds(browseArea.getSmallestIntegerContainer());
    }

    juce::StringArray SoundList::cutNames() const
    {
        juce::StringArray out;
        for (const auto& r : rows)
            if (! r->back && r->nameCut())
                out.add(r->text + (r->drawnPills().isEmpty() ? juce::String() : " [" + r->drawnPills().joinIntoString(", ") + "]"));
        return out;
    }

    bool SoundList::foundNothing() const
    {
        if (model.searchText().isEmpty())
            return false;
        for (int i = 0; i < static_cast<int>(rows.size()); ++i)
            if (model.browserRowSound(i) >= 0)
                return false;
        return true;
    }

    void SoundList::placeExtras()
    {
        scrollMark->show(firstShown(), static_cast<int>(rows.size()));
        const bool none = foundNothing();
        if (noHit->isVisible() != none)
            noHit->setVisible(none);
        const bool searched = model.searchText().isNotEmpty();
        if (clearCross->isVisible() != searched)
        {
            clearCross->setVisible(searched);
            // 0.18.1: the 30 kept clear of the × only while the × shows, so the empty field's "Search sounds" has the
            // whole well
            search->setBorder(juce::BorderSize<int>(0, 0, 0, searched ? 29 : 0));
        }
        if (searched != shownSearched)
        {
            shownSearched = searched;
            remake(); // the well's ring while searched
        }
    }

    juce::Rectangle<float> SoundList::listOnBoard() const { return listArea() + getPosition().toFloat(); }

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
        const auto lane = plateArea();
        // 0.18.1: in a narrow lane the search read "Se…": where it would not hold "Search sounds", By room
        // and By kind keep 5 each side of their words and 4 between (the designer's 12 and 8), the search the rest
        const float wanted = std::ceil(widthOf(kit::cssFont(kit::Face::mono, 11.0f), "Search sounds")) + 10.0f + 8.0f;
        const auto tight = [](const juce::String& words) { return std::ceil(widthOf(type::cap(), words) + 10.0f); };
        const bool narrow = listRight(lane) - laneIn(lane) - capWidth("By kind") - capWidth("By room") - 2.0f * headGap < wanted;
        const float kindW = narrow ? tight("By kind") : capWidth("By kind"), roomW = narrow ? tight("By room") : capWidth("By room");
        const float gap = narrow ? 4.0f : headGap;
        byKindArea = { listRight(lane) - kindW, headTop(lane), kindW, headHeight };
        byRoomArea = { byKindArea.getX() - gap - roomW, headTop(lane), roomW, headHeight };
        searchArea = { laneIn(lane), headTop(lane), byRoomArea.getX() - gap - laneIn(lane), headHeight };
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
            row->searchRow = model.searchText().isNotEmpty() && model.browserRowSound(i) >= 0;
            row->menuSpot.sound = model.browserRowSound(i) >= 0;
            row->setTitle(row->text);
            row->setHelpText(rowHint(list, i));
            row->describe();
            box->addChildComponent(*row);
            auto& r = *row;
            // WP10's name, list.row.N; row.N, the name it was built with, stays as a second (TODO 51)
            map.add("list.row." + juce::String(i + 1), r, [&r]
            {
                return "row, " + r.text + (r.drawnPills().isEmpty() ? juce::String() : " [" + r.drawnPills().joinIntoString(", ") + "]")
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

    void SoundList::showRow(int row)
    {
        const int n = static_cast<int>(rows.size());
        if (row < 0 || row >= n)
            return;
        const int first = firstShown();
        if (row >= first && row < first + shownRows)
            return; // already in view
        scrolledTo = juce::jlimit(0, juce::jmax(0, n - shownRows), row < first ? row : row - shownRows + 1);
        placeRows();
        rove();
        if (changed)
            changed();
    }

    int SoundList::firstShown() const
    {
        // As many rows as the plate holds, around the cursor, as the old screen scrolled its list; where the wheel
        // scrolled them, from there (WP27 pick 1 A)
        const int n = static_cast<int>(rows.size());
        return juce::jlimit(0, juce::jmax(0, n - shownRows), scrolledTo >= 0 ? scrolledTo : shownCursor - shownRows / 2);
    }

    void SoundList::placeRows()
    {
        const int n = static_cast<int>(rows.size());
        const int first = firstShown();
        for (int i = 0; i < n; ++i)
        {
            auto& row = *rows[static_cast<std::size_t>(i)];
            const bool shown = i >= first && i < first + shownRows;
            const bool last = i == juce::jmin(n, first + shownRows) - 1;
            if (shown) // in the rows' box, 4 in from the display's sides; 6 narrower with the scroll mark beside them
                row.setBounds(juce::Rectangle<float>(0.0f, rowHeight * static_cast<float>(i - first),
                                                     rowWidth(), rowHeight)
                                  .getSmallestIntegerContainer());
            // a hairline above a row, not the first in view, where neither it nor the row above is lit (WP30)
            const bool line = shown && i > first && ! row.cursor && ! rows[static_cast<std::size_t>(i - 1)]->cursor;
            if (row.isVisible() != shown || row.lastShown != last || row.lineAbove != line)
            {
                row.lastShown = last;
                row.lineAbove = line;
                row.setVisible(shown);
                if (shown)
                    repaints().ask(row);
            }
        }
        placeExtras();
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
        else if (code == juce::KeyPress::pageUpKey) steps = -shownRows;
        else if (code == juce::KeyPress::pageDownKey) steps = shownRows;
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
        // the chosen one filled in the kept image (WP30)
        const bool room = byRoom.refresh();
        bool again = byKind.refresh() || room;
        // D604: the room line follows the sound playing, read while the popup shows
        if (isVisible())
            if (auto now = roomLine ? roomLine() : juce::String(); now != shownRoom)
            {
                shownRoom = std::move(now);
                again = true;
            }
        if (again)
            remake();
        placeExtras();
    }

    bool SoundList::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey && onClose)
        {
            onClose();
            return true;
        }
        return false;
    }

    juce::String SoundList::says() const
    {
        juce::StringArray out;
        out.add(juce::String(isVisible() ? "open under the sound's name" : "closed (a click on the sound's name opens it)") + "; room line \""
                + shownRoom + "\"");
        out.add("the list " + shownTitle + (model.searchText().isNotEmpty() ? ", searched for \"" + model.searchText() + "\"" : juce::String())
                + (model.listedByKind() ? ", by kind" : ", by room")
                + (rows.empty() ? juce::String() : ", rows " + juce::String(firstShown() + 1) + " to "
                                                   + juce::String(juce::jmin(static_cast<int>(rows.size()), firstShown() + shownRows)) + " in view")
                + (scrolledTo >= 0 ? juce::String(" (scrolled by the wheel)") : juce::String()) + ":");
        for (const auto& r : rows)
            out.add("  " + juce::String(r->cursor ? "> " : "  ") + r->text + (r->marks.isNotEmpty() ? "   [loaded in " + r->marks + "]" : juce::String())
                    + (r->drawnPills().isEmpty() ? juce::String() : "   [" + r->drawnPills().joinIntoString(", ") + "]")
                    + (r->used ? "   (playing or in use)" : "")
                    + (r->notInstalled.isNotEmpty() ? "   (greyed: " + r->notInstalled + " is not installed)" : juce::String()));
        if (foundNothing())
            out.add("    No sounds found");
        out.add("  " + scrollMark->says());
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
        scrolledTo = juce::jlimit(0, juce::jmax(0, n - shownRows), first - steps);
        if (scrolledTo == first)
            return; // at an end
        placeRows();
        rove();
        if (changed)
            changed();
    }

    bool SoundList::hitTest(int x, int y) { return plateArea().contains(static_cast<float>(x), static_cast<float>(y)); }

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
        // D604: a popup as the panel's menus are: their soft shadow, ground and raised edge (kit::drawFloatingBox); the room
        // line, the search well, the two caps, the display (a well) and Browse…
        const auto& p = skin().colours;
        const auto plate = plateArea();
        kit::drawFloatingBox(g, skin(), plate, {}, kit::BoxShadow::soft, 8.0f);
        // 0.32.0 (D647): Init's heading and its row, a hair line under them
        letterCaps(g, type::silk(), p.dim, "Init", laneIn(plate), plate.getY() + platePad + roomLineHeight * 0.5f, listRight(plate) - laneIn(plate));
        initRow.paintStill(g, initArea);
        g.setColour(p.hair);
        g.fillRect(laneIn(plate), roomLineTop(plate) - 6.0f, listRight(plate) - laneIn(plate), 1.0f);
        kit::noteDrawn("rule", { laneIn(plate), roomLineTop(plate) - 6.0f, listRight(plate) - laneIn(plate), 1.0f });
        letterCaps(g, type::silk(), p.dim, shownRoom, laneIn(plate), roomLineTop(plate) + roomLineHeight * 0.5f, listRight(plate) - laneIn(plate));
        g.setColour(p.well);
        g.fillRoundedRectangle(searchArea, 6.0f);
        kit::noteDrawn("well", searchArea);
        if (shownSearched) // WP30: while searched, a 1.5 ring inside the well in its dim ink
        {
            g.setColour(p.wellDim);
            g.drawRoundedRectangle(searchArea.reduced(0.75f), 5.25f, 1.5f);
        }
        byRoom.paintStill(g, byRoomArea);
        byKind.paintStill(g, byKindArea);
        g.setColour(p.well);
        g.fillRoundedRectangle(listArea(), 6.0f);
        kit::noteDrawn("screen", listArea());
        browse.paintStill(g, browseArea);
    }
}
