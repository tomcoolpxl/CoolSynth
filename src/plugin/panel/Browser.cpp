#include "plugin/panel/Browser.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <tuple>

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/SmallBox.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"

/*
    Layout: the browser of coolsynth-etched-browser.html as a dialog (coolsynth-etched-questions-8.html ?q=1 way B),
    measured in that page at one CSS pixel on one design pixel. The dialog 16 in from the window's 1 px frame (17 to
    1263 across, D414), its 1 px edge, corners of 6. Inside: the head 50 high with its rule (.bh: padding 0 16, gaps 8,
    the caps 26 high on its middle); the body (.bb: padding 12 16, columns 168 wide, 10 apart): a column's label (.lab:
    10 high, 6 under it) and its list (.lst: 1 px edge, corners 6, --card, the plates' shadow); the table's list the
    rest of the width, its head row 24 high, then rows 28 high (.bt: padding 0 12, gaps 10; lens 14, play 26, Name the
    rest, Kind 110, Room 110, Made with 120, Rating 80); then the hint line (26 high, a rule above it, its words 16 in,
    D430); then the foot 50 high (.bf: padding 0 16, gaps 8, no rule of its own under the hint line).

    Every edge on a whole pixel (D406): the head's caps at 13 (the page's 12.5); a row's play button 20 high at 4 in
    its row (the page's 3.5). The filter lists start where the table's rows do, so their rows lie on the table's row
    lines (D406's line wins over the page, where they start 24 higher, at the table's head).

    The glyphs the kit's faces lack (▶ ■ ★) are drawn as shapes the size of the drawing's fallback face's, measured in
    the page at 400 px: ▶ ink 0.065 to 0.81 em across, 0.835 em high, advance 0.861 em; ■ 0.46 em square, advance
    0.604 em; ★ ink 0.005 to 0.8275 em across, 0.785 em high (a regular five-pointed star), advance 0.833 em. A row's
    stars are 11 px with 1 px between, the foot's 13 px with 2; the play button's glyph 8 px, the foot's 10 px. Each
    on its row's middle (D406).
*/
namespace coolsynth::panel
{
    using coolsynth::presets::Ratings;
    using Model = coolsynth::ui::InterfaceModel;

    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        /** What a greyed sound's hint tells the player to do (WP14): the installer's tick list on Windows and the Mac,
            the downloader command on Linux (D565). */
        juce::String installHowWords()
        {
           #if JUCE_LINUX
            return "run coolsynth-instruments to download it";
           #else
            return "run the installer again and select it";
           #endif
        }
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));

        // the dialog
        // 0.17.0 (WP41): the head's and foot's buttons and the search the designer's control, 28 high, on the 50 high head
        // and foot; the tabs and Load into's switches 8 apart (his tab row)
        constexpr float edge = 1.0f, headHeight = 50.0f, padX = 16.0f, padY = 12.0f, footHeight = 50.0f, hintHeight = 26.0f;
        constexpr float headCapTop = 11.0f, capHeight = screen::control, gap = screen::tabGap, intoGap = screen::tabGap, wellWidth = 360.0f;
        constexpr float columnWidth = 168.0f, columnGap = 10.0f, labelHeight = 10.0f, labelGap = 6.0f, tableHeadHeight = 24.0f;
        constexpr float footCapTop = 11.0f;
        // the head's two lines naming the layers (WP14): each half the caps' height, the sound 16 after the layer's letter
        constexpr float layerLineHeight = 14.0f, layerTextX = 16.0f, layerLinesGap = 24.0f;
        // the scroll thumbs (WP41, the designer's list): 3 wide, 6 in from the right and the ends
        constexpr float thumbWidth = 3.0f, thumbIn = 6.0f;
        // a row
        constexpr float rowPad = 12.0f, cellGap = 10.0f, lensWidth = 14.0f, playWidth = 26.0f;
        constexpr float kindWidth = 110.0f, roomWidth = 110.0f, madeWidth = 120.0f, ratingWidth = 80.0f;
        constexpr float styleWidth = 110.0f, familyWidth = 130.0f; // the Samples tab's (questions-10.html's CELL)
        constexpr float playCapTop = 4.0f, playCapHeight = 20.0f, rowMiddle = 13.5f, pillTop = 5.0f, pillHeight = 17.0f, pillGap = 4.0f;
        // the glyphs, in em of their font size
        constexpr float playInkLeft = 0.065f, playInkWidth = 0.745f, playInkHeight = 0.835f, playAdvance = 0.861f;
        constexpr float stopInk = 0.46f, stopAdvance = 0.604f;
        constexpr float starInkLeft = 0.005f, starInkWidth = 0.8225f, starAdvance = 0.833f;
        constexpr float rowStarEm = 11.0f, rowStarSpacing = 1.0f, footStarEm = 13.0f, footStarSpacing = 2.0f;
        constexpr float rowPlayEm = 8.0f, rowPlayPad = 6.0f, footPlayEm = 10.0f, footPlayPad = 8.0f;
        // the empty My sounds (the browser page's .empty: the big line, the silk line, the cap, 10 apart)
        constexpr float emptyBig = 13.0f, emptySilk = 9.5f, emptyGap = 10.0f;

        constexpr int kinds = 1, rooms = 0, made = 2, sources = 3, families = 4; // the filter columns; the last two the Samples tab's
        constexpr int filterColumns = 5;
        constexpr int sampleBase = 1 << 28; // a sample's id on the Samples tab: past any sound's (InterfaceModel's mySoundBase is 1000000)

        juce::Font bigFont() { return kit::cssFont(kit::Face::labelBold, 13.0f, 0.06f); } // .empty .big

        /** A button's width from Inter (WP41): the words and 12 each side; a switch (Load into's) the words and 34. */
        float capWidth(const juce::String& text, bool lens)
        {
            return lens ? screen::switchWidth(text) : screen::buttonWidth(text);
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** The stars' colour: the sources' on Fresh, the amber on Ice (WP29: 5.65 to 1 on a card). */
        juce::Colour starColour(const kit::Skin& skin) { return skin.colours.light ? skin.colours.amber : skin.colours.source; }

        juce::String starWords(int n) { return n <= 0 ? juce::String("none") : n == 1 ? juce::String("1 star") : juce::String(n) + " stars"; }

        /** ★ with its ink's box centred on `centre`, `em` its font size. */
        void drawStar(juce::Graphics& g, juce::Colour colour, juce::Point<float> centre, float em)
        {
            const float inkWidth = starInkWidth * em;
            const float outer = inkWidth / (2.0f * std::sin(juce::MathConstants<float>::pi * 0.4f)); // a star's width: 2 R sin 72°
            juce::Path star;
            star.addStar({ 0.0f, 0.0f }, 5, outer * 0.381966f, outer, 0.0f);
            const auto b = star.getBounds();
            star.applyTransform(juce::AffineTransform::translation(centre.x - b.getCentreX(), centre.y - b.getCentreY()));
            g.setColour(colour);
            g.fillPath(star);
        }

        /** ▶ or ■ from a glyph's origin `x`, its ink on `middle`. */
        void drawPlayGlyph(juce::Graphics& g, juce::Colour colour, float x, float middle, float em, bool stop)
        {
            g.setColour(colour);
            if (stop)
            {
                const float s = stopInk * em;
                g.fillRect(juce::Rectangle<float>(x, middle - s * 0.5f, s, s));
                return;
            }
            const float left = x + playInkLeft * em, w = playInkWidth * em, h = playInkHeight * em;
            juce::Path p;
            p.addTriangle(left, middle - h * 0.5f, left, middle + h * 0.5f, left + w, middle);
            g.fillPath(p);
        }

        /** A sound as the browser lists it, or a sample on the Samples tab (WP10 chunk 11). */
        struct Sound
        {
            int id = -1; // as InterfaceModel's: a factory sound's index, a saved one's from mySoundBase; a sample's from sampleBase
            juce::String name, room, kind;
            juce::StringArray pills;
            juce::File file; // a saved sound's
            std::vector<std::pair<int, int>> instruments; // a saved sound's library instruments, read with its file (TODO 60)
            bool sample = false;
            coolsynth::samples::Choice choice; // a sample's: its Name, Style and Family columns, its key

            [[nodiscard]] bool mine() const { return file != juce::File(); }
            [[nodiscard]] juce::String ratingKey() const
            {
                return sample ? choice.key() : mine() ? Ratings::mineKey(name) : Ratings::factoryKey(room, name);
            }
            /** As its hint line names it: "Supersaw", "Vibraphone, Soft". */
            [[nodiscard]] juce::String title() const { return sample ? choice.title() : name; }
        };

        /** The factory's sounds in the order shown, the Atelier's first (D469), made once; each keeps its bank index as
            its id (K17). */
        const std::vector<Sound>& factorySounds()
        {
            static const std::vector<Sound> all = []
            {
                std::vector<Sound> out;
                for (int i : coolsynth::presets::factoryShownOrder())
                {
                    const auto& p = coolsynth::presets::getFactoryPreset(i);
                    Sound s;
                    s.id = i;
                    s.name = p.name;
                    s.room = p.category;
                    s.kind = p.kind;
                    s.pills = coolsynth::ui::enginePills(i);
                    if (SynthAudioProcessor::isCombination(i))
                        s.pills.insert(0, "A+B"); // a sound of both layers (D194), as the list shows it
                    out.push_back(std::move(s));
                }
                return out;
            }();
            return all;
        }

        /** The bank's rooms in the order shown (15 since Atelier came, D428; the Atelier first, D469). */
        juce::StringArray factoryRooms()
        {
            juce::StringArray out;
            for (const auto& s : factorySounds())
                out.addIfNotAlreadyThere(s.room);
            return out;
        }

        /** Made with: the engines as the pills name them (InterfaceModel's enginePillsOf), in the page's order, and
            "Filter" for a sound that is a filter ringing on its own (Siren), which the page's list predates. */
        const juce::StringArray& madeWithNames()
        {
            static const juce::StringArray names { "VA", "FM", "WT", "Sample", "Grain", "Physical", "Chip", "Noise", "Filter" };
            return names;
        }

        /** A row's columns, from its left (.bt's grid): Room only on Sounds; Style and Family, not Kind and Made with, on
            Samples. -1: not shown. */
        struct Columns
        {
            float lens = 0.0f, play = 0.0f, name = 0.0f, nameWidth = 0.0f, kind = 0.0f, room = -1.0f, made = 0.0f, rating = 0.0f;
            float style = -1.0f, family = -1.0f;
        };

        Columns columnsFor(float width, bool withRoom)
        {
            Columns c;
            c.lens = rowPad;
            c.play = c.lens + lensWidth + cellGap;
            c.name = c.play + playWidth + cellGap;
            c.rating = width - rowPad - ratingWidth;
            c.made = c.rating - cellGap - madeWidth;
            if (withRoom)
            {
                c.room = c.made - cellGap - roomWidth;
                c.kind = c.room - cellGap - kindWidth;
            }
            else
                c.kind = c.made - cellGap - kindWidth;
            c.nameWidth = c.kind - cellGap - c.name;
            return c;
        }

        /** The Samples tab's (questions-10.html: lens 14, play 26, Name the rest, Style 110, Family 130, Rating 80). */
        Columns sampleColumnsFor(float width)
        {
            Columns c;
            c.lens = rowPad;
            c.play = c.lens + lensWidth + cellGap;
            c.name = c.play + playWidth + cellGap;
            c.rating = width - rowPad - ratingWidth;
            c.family = c.rating - cellGap - familyWidth;
            c.style = c.family - cellGap - styleWidth;
            c.kind = c.made = -1.0f;
            c.nameWidth = c.style - cellGap - c.name;
            return c;
        }

        /** The pills in Made with's 120 (.made: gaps 4; .eng: PlexMono 9, padding 2 4, its 1 px edge, 17 high): those that
            do not fit fold into "+N", as the page's settle() does. */
        std::vector<std::pair<juce::String, juce::Rectangle<float>>> placePills(const juce::StringArray& pills, float x)
        {
            const auto widthOfPill = [](const juce::String& t) { return std::ceil(widthOf(type::engine(), t) + 8.0f + 2.0f); };
            const auto total = [&](const juce::StringArray& ps)
            {
                float w = 0.0f;
                for (const auto& p : ps)
                    w += widthOfPill(p);
                return w + pillGap * static_cast<float>(juce::jmax(0, ps.size() - 1));
            };
            auto shown = pills;
            int folded = 0;
            while (total(shown) > madeWidth + 0.5f && shown.size() > 1)
            {
                if (folded > 0)
                    shown.remove(shown.size() - 1); // the "+N" before it
                shown.remove(shown.size() - 1);
                ++folded;
                shown.add("+" + juce::String(folded));
            }
            std::vector<std::pair<juce::String, juce::Rectangle<float>>> out;
            for (const auto& p : shown)
            {
                const float w = widthOfPill(p);
                out.push_back({ p, { x, pillTop, w, pillHeight } });
                x += w + pillGap;
            }
            return out;
        }

        /** A part of the browser the mouse and the MCP click (a row's play button and stars, the foot's), its words on
            the hint line; it paints nothing, its row or the foot paints it. A right-click goes to its row. */
        class Spot final : public juce::Component, public Clickable
        {
        public:
            explicit Spot(bool takesMouse = true)
            {
                setInterceptsMouseClicks(takesMouse, false);
                setMouseClickGrabsKeyboardFocus(false);
                if (takesMouse)
                    setMouseCursor(juce::MouseCursor::PointingHandCursor);
            }

            std::function<void()> onClick;

            void click() override
            {
                if (onClick)
                    onClick();
            }

            /** WP12: the foot's spots are buttons on the keys; a row's play and stars are reached by the screen reader's
                scan mode, not by Tab (they want no keys). */
            bool keyPressed(const juce::KeyPress& key) override
            {
                if (! getWantsKeyboardFocus() || onClick == nullptr || ! focus::isPressKey(key))
                    return false;
                click();
                return true;
            }

            void mouseDown(const juce::MouseEvent& e) override
            {
                if (e.mods.isPopupMenu())
                    if (auto* parent = getParentComponent())
                        parent->mouseDown(e.getEventRelativeTo(parent));
            }

            void mouseUp(const juce::MouseEvent& e) override
            {
                if (onClick && ! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                    click();
            }

            /** A spot that only shows words (the foot's sound name, "For A · G1 Sample"): static text to a screen reader. */
            bool text = false;

            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                if (text)
                    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                    juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
            }
        };

        /** "Lead, Main Stage, VA and Wavetable, 3 stars": a row's description to a screen reader (WP12). */
        juce::String heardWords(juce::StringArray parts, const juce::StringArray& pills, int rating)
        {
            if (pills.size() > 0)
            {
                auto joined = pills.size() == 1 ? pills[0] : pills.joinIntoString(", ", 0, pills.size() - 1) + " and " + pills[pills.size() - 1];
                parts.add(joined);
            }
            if (rating > 0)
                parts.add(starWords(rating));
            parts.removeEmptyStrings();
            return parts.joinIntoString(", ");
        }

        /** "Rate 3 stars", "Rate 1 star": a star's name to a screen reader (WP12). */
        juce::String rateWords(int k) { return "Rate " + starWords(k); }

        /** Typing to jump in a list (WP12, the APG's listbox): letters typed within 500 ms make one search. */
        struct TypeAhead
        {
            juce::String typed;
            juce::uint32 at = 0;

            /** The words to look for after `key`, or empty when it is no printable character. */
            juce::String add(const juce::KeyPress& key)
            {
                const auto c = key.getTextCharacter();
                if (c < ' ' || key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
                    return {};
                const auto now = juce::Time::getMillisecondCounter();
                if (now - at > 500)
                    typed.clear();
                at = now;
                typed += juce::String::charToString(c);
                return typed;
            }

            /** The next of `count` rows from `from` (wrapping, `from` itself last unless the search grew) whose words
                start with what was typed; -1 for none. */
            int find(int count, int from, const std::function<juce::String(int)>& wordsOf) const
            {
                if (count <= 0 || typed.isEmpty())
                    return -1;
                const int start = typed.length() > 1 ? from : from + 1; // a longer search may stay on its row
                for (int n = 0; n < count; ++n)
                {
                    const int i = ((start + n) % count + count) % count;
                    if (wordsOf(i).startsWithIgnoreCase(typed))
                        return i;
                }
                return -1;
            }
        };
    }

    // ---- The parts, declared; what they do with the plate is written after it -----------------------------------

    /** The search (.well, 360 wide): a real text field. Up and down move the browser's cursor, Enter closes it with
        the cursor's sound loaded, Escape closes it. */
    class Browser::SearchField final : public juce::TextEditor
    {
    public:
        explicit SearchField(Plate& p) : plate(p) {}
        bool keyPressed(const juce::KeyPress& key) override;
        Plate& plate;
    };

    /** A filter column's row (.it): its lens and wash while chosen, a line under all but the list's last. */
    class Browser::FilterRow final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        FilterRow(FilterColumn& c, juce::String words, juce::String v) : column(c), text(std::move(words)), value(std::move(v))
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setTitle(text);
            setHelpText(text + dot + (value.isEmpty() ? "click: clear filter" : "click: filter"));
        }

        void click() override;
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }
        void paint(juce::Graphics&) override;
        /** The column's keys on its chosen row (WP12): moving chooses, the focus follows. */
        bool keyPressed(const juce::KeyPress& key) override;
        /** Its outline for the keys' mark: the row, the next touching it (the mark inside). */
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override { return { getLocalBounds().toFloat(), 0.0f, true }; }

        /** A list item to a screen reader (WP12): selected while chosen; press chooses it. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::listItem,
                                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }),
                                                         [this](juce::AccessibleState s) { s = s.withSelectable(); return chosen ? s.withSelected() : s; });
        }

        FilterColumn& column;
        const juce::String text, value; // value: empty for the "All" row
        bool chosen = false, last = false;
    };

    /** A filter column's list inside its edge: its rows, scrolled by whole rows when it holds more than it shows (the
        page: "its filter columns scroll inside the body as its rows do"), with the table's scroll thumb then. */
    class Browser::FilterColumn final : public juce::Component
    {
    public:
        FilterColumn(Plate& p, int which, const juce::String& all, const juce::StringArray& values) : plate(p), index(which)
        {
            setMouseClickGrabsKeyboardFocus(false);
            if (all.isNotEmpty()) // Source has no "All" row (questions-10.html)
                rows.push_back(std::make_unique<FilterRow>(*this, all, juce::String()));
            for (const auto& v : values)
                rows.push_back(std::make_unique<FilterRow>(*this, v, v));
            rows.back()->last = true;
            for (auto& r : rows)
                addChildComponent(*r);
            // WP12: a list to a screen reader, named by its head; its chosen row the one Tab stop
            static const juce::StringArray heads { "Room", "Kind", "Made with", "Source", "Family" };
            setTitle(heads[which]);
            setFocusContainerType(FocusContainerType::focusContainer);
            rows.front()->setWantsKeyboardFocus(true);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::list);
        }

        /** The chosen row's place, or 0. */
        [[nodiscard]] int chosenIndex() const
        {
            for (int i = 0; i < static_cast<int>(rows.size()); ++i)
                if (rows[static_cast<std::size_t>(i)]->chosen)
                    return i;
            return 0;
        }

        /** The keys on its chosen row (WP12, the APG's listbox): Up, Down, Page keys, Home, End and a typed letter choose
            another row, which takes the focus and comes into view. */
        bool key(const juce::KeyPress& k);

        [[nodiscard]] int wholeRows() const { return juce::jmax(1, static_cast<int>(static_cast<float>(getHeight()) / rowHeight)); }
        [[nodiscard]] int maxFirst() const { return juce::jmax(0, static_cast<int>(rows.size()) - wholeRows()); }

        void place()
        {
            first = juce::jlimit(0, maxFirst(), first);
            for (int i = 0; i < static_cast<int>(rows.size()); ++i)
            {
                auto& r = *rows[static_cast<std::size_t>(i)];
                const float y = rowHeight * static_cast<float>(i - first);
                const bool shown = y < static_cast<float>(getHeight()) && y + rowHeight > 0.0f;
                if (shown)
                    r.setBounds(0, static_cast<int>(y), getWidth(), static_cast<int>(rowHeight));
                r.setVisible(shown);
            }
            repaint();
        }

        void choose(const juce::String& value)
        {
            bool any = false;
            for (auto& r : rows)
            {
                if (r->chosen != (r->value == value))
                {
                    r->chosen = r->value == value;
                    r->repaint();
                }
                r->setWantsKeyboardFocus(r->chosen); // WP12: the chosen row is the column's Tab stop
                any = any || r->chosen;
            }
            if (! any)
                rows.front()->setWantsKeyboardFocus(true);
        }

        /** Row `i` in view, scrolled only as far as needed. */
        void keepInView(int i)
        {
            const int whole = wholeRows();
            if (i < first)
                first = i;
            else if (i >= first + whole)
                first = i - whole + 1;
            place();
        }

        TypeAhead typing;

        void resized() override { place(); }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            const int steps = wheelSteps(wheel);
            if (steps != 0)
            {
                first -= steps;
                place();
            }
        }

        int wheelSteps(const juce::MouseWheelDetails& wheel)
        {
            // as the sound list's wheel: a notch a row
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
            return steps;
        }

        void paintOverChildren(juce::Graphics&) override;

        Plate& plate;
        const int index; // rooms, kinds, made, sources or families
        std::vector<std::unique_ptr<FilterRow>> rows;
        int first = 0;
        float wheelSum = 0.0f;
    };

    /** A row of the table (.bt): the cursor's row lit (.bt.is) with its lens; the play button, lit while its phrase
        plays (D412); the name, kind, room, pills and stars. Pooled: a row in view shows whichever sound the scroll puts
        there, and is never deleted. */
    class Browser::TableRow final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        TableRow(Plate& p, int s) : plate(p), slot(s), menuSpot(false)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            menuSpot.setAccessible(false); // the MCP's spot only: the row's menu is Shift+F10 on the row (WP12)
            addAndMakeVisible(menuSpot); // first, under the rest: it takes no mouse
            addAndMakeVisible(play);
            for (auto& s2 : starSpots)
            {
                s2 = std::make_unique<Spot>();
                addAndMakeVisible(*s2);
            }
        }

        void setSound(const Sound* s, int listIndex);
        void updateWords();
        void click() override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;
        void resized() override;
        void paint(juce::Graphics&) override;

        /** Where the name's lettering ends, in the row (the menu opens 16 after it, as the list's). */
        [[nodiscard]] float nameEnd() const;
        [[nodiscard]] juce::String describe() const;
        /** What a screen reader hears after its name (WP12): "Lead, Main Stage, VA and Wavetable, 3 stars, Playing". */
        [[nodiscard]] juce::String heard() const;

        /** The list's keys on the cursor's row (WP12): the plate's, which may rebind this row to another sound. */
        bool keyPressed(const juce::KeyPress& key) override;
        /** Its outline for the keys' mark: the row, the next touching it (the mark inside). */
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override { return { getLocalBounds().toFloat(), 0.0f, true }; }
        /** A list item to a screen reader (WP12): selected on the cursor; press loads it as a click; a sound's row its menu
            by showMenu. Pooled as JUCE's own ListBox rows: the rows in view only. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        Plate& plate;
        const int slot;
        const Sound* sound = nullptr;
        int at = -1; // its place in the list
        int rating = 0;
        bool cursor = false, lit = false, last = false;
        bool auditioned = false; // its ▶ audition runs (WP14): the ▶ shows a stop
        juce::String marks;      // the layers that have its sound loaded: "A", "B", "AB" (WP14)
        juce::String missing;    // the library instrument its sound plays that is not installed, greyed (WP14)
        Spot play, menuSpot;
        std::array<std::unique_ptr<Spot>, Ratings::maxStars> starSpots;
    };

    /** The table's rows inside its list's edge, under its head row. */
    class Browser::Table final : public juce::Component
    {
    public:
        explicit Table(Plate& p) : plate(p)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setFocusContainerType(FocusContainerType::focusContainer); // WP12: its rows' list to a screen reader
        }

        /** A list to a screen reader (WP12), named with its count ("214 sounds"); the rows in view its direct children, as
            UI Automation's selection wants. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::list);
        }

        /** The row showing the cursor's sound, or none (scrolled out, or no sound of the list loaded). */
        [[nodiscard]] TableRow* cursorRow() const;

        [[nodiscard]] int wholeRows() const { return juce::jmax(1, static_cast<int>(static_cast<float>(getHeight()) / rowHeight)); }
        void place();
        void resized() override { place(); }
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void paintOverChildren(juce::Graphics&) override;

        Plate& plate;
        std::vector<std::unique_ptr<TableRow>> rows;
        int first = 0, shownFirst = -1;
        float wheelSum = 0.0f;
    };

    /** The foot's left part (D412, D417): the loaded sound's name in the small lettering, its play or stop button, its
        stars. Undo and Clear are the plate's caps beside it. */
    class Browser::Foot final : public juce::Component
    {
    public:
        explicit Foot(Plate& p) : plate(p), nameSpot(true)
        {
            setInterceptsMouseClicks(false, true);
            setMouseClickGrabsKeyboardFocus(false);
            nameSpot.text = true; // WP12: the loaded sound's name, static text to a screen reader
            nameSpot.setMouseCursor(juce::MouseCursor::NormalCursor);
            addChildComponent(nameSpot);
            addChildComponent(stop);
            stop.setWantsKeyboardFocus(true); // WP12: the foot's play and stars on the keys
            for (auto& s : stars)
            {
                s = std::make_unique<Spot>();
                s->setWantsKeyboardFocus(true);
                addChildComponent(*s);
            }
        }

        void update();
        void paint(juce::Graphics&) override;

        Plate& plate;
        Spot nameSpot, stop;
        std::array<std::unique_ptr<Spot>, Ratings::maxStars> stars;
        juce::String name;   // the loaded sound's, or on Samples from a card the slot's sample's; empty: none
        juce::String key;    // its rating's key; empty: no stars to give
        int sound = -1, rating = 0;
        bool lit = false, sampleShown = false;
        float capX = 0.0f, capW = 0.0f, starsX = 0.0f;
    };

    /** The pointer over the browser: the hint line follows it (D430), and a preview ends when it leaves its row. */
    class Browser::HoverWatch final : public juce::MouseListener
    {
    public:
        explicit HoverWatch(Browser& b) : owner(b) {}
        void mouseEnter(const juce::MouseEvent& e) override { owner.pointTo(e.eventComponent); }
        void mouseMove(const juce::MouseEvent& e) override { owner.pointTo(e.eventComponent); }
        void mouseExit(const juce::MouseEvent& e) override;
        Browser& owner;
    };

    // ---- The plate ---------------------------------------------------------------------------------------------------

    class Browser::Plate final : public Section
    {
    public:
        Plate(Context c, Browser& o)
            : Section(std::move(c)), owner(o), synth(o.synth), model(o.model), map(o.map),
              tabSounds(skin(), repaints(), "Sounds", false), tabMine(skin(), repaints(), "My sounds", false),
              tabSamples(skin(), repaints(), "Samples", false), intoWhole(skin(), repaints(), "Whole", false), intoA(skin(), repaints(), "A", false), intoB(skin(), repaints(), "B", false),
              close(skin(), repaints(), "Close", false), undo(skin(), repaints(), "Undo", false), clear(skin(), repaints(), "Clear layer A", false),
              showFolder(skin(), repaints(), "Show folder", false), addFilesButton(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Add files\xe2\x80\xa6")), false), forSpot(true),
              hintLine(repaints(), [this] { return hint; }, [this](juce::Graphics& g, const juce::String& t)
              {
                  // the panel's hint line's look (D430): the hint lettering in the dim ink, on its own middle
                  const auto font = type::hint();
                  letter(g, font, skin().colours.dim, HintLine::fitted(t, font, static_cast<float>(hintLine.getWidth())), 0.0f,
                         static_cast<float>(hintLine.getHeight()) * 0.5f, static_cast<float>(hintLine.getWidth()));
              }),
              lineA(repaints(), [this] { return layerLine(0); }, [this](juce::Graphics& g, const juce::String& t) { paintLayerLine(g, lineA, t); }),
              lineB(repaints(), [this] { return layerLine(1); }, [this](juce::Graphics& g, const juce::String& t) { paintLayerLine(g, lineB, t); }),
              locksLine(repaints(), [this] { return lockWords(); }, [this](juce::Graphics& g, const juce::String& t)
              {
                  // the silk lettering in the dim ink, on the foot caps' middle, cut to its room
                  const auto font = type::silk();
                  const float w = static_cast<float>(locksLine.getWidth());
                  letterCaps(g, font, skin().colours.dim, HintLine::fitted(t, font, w), 0.0f, static_cast<float>(locksLine.getHeight()) * 0.5f);
              })
        {
            makeSeeThrough();
            const auto& p = skin().colours;
            search = std::make_unique<SearchField>(*this);
            auto& field = *search;
            field.setFont(type::wellNumber());
            field.setIndents(10, 0);
            field.setBorder({});
            field.setJustification(juce::Justification::centredLeft);
            field.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
            field.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            field.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            field.setColour(juce::TextEditor::textColourId, p.wellInk);
            field.setColour(juce::CaretComponent::caretColourId, p.wellInk);
            field.setTextToShowWhenEmpty("Search by name", p.wellHint); // the page's words, in its grey
            field.setTitle("Search by name");
            field.setHelpText("Search by name" + dot + "Ctrl+F");
            field.onTextChange = [this] { setSearch(search->getText()); };
            field.onReturnKey = [this] { pressEnter(); };
            field.onEscapeKey = [this] { owner.escape(); };

            tabSounds.onClick = [this] { chooseTab(Tab::sounds); };
            tabMine.onClick = [this] { chooseTab(Tab::mine); };
            tabSamples.onClick = [this] { chooseTab(Tab::samples); };
            tabSounds.setHelpText("Sounds" + dot + "click");
            tabMine.setHelpText("My sounds" + dot + "click");
            tabSamples.setHelpText("Samples" + dot + "click");
            // Load into (WP14): the whole sound by default, back to it when the browser closes; on Samples the layer
            // whose slot a sample goes into, A for Whole
            intoWhole.switchDot = intoA.switchDot = intoB.switchDot = true; // WP41: the designer's switches, the chosen one on
            close.centred = true;
            intoWhole.lit = [this] { return model.loadTarget() < 0; };
            intoA.lit = [this] { return model.loadTarget() == 0 || (tab == Tab::samples && model.loadTarget() < 0); };
            intoB.lit = [this] { return model.loadTarget() == 1; };
            intoWhole.onClick = [this] { setInto(-1); };
            intoA.onClick = [this] { setInto(0); };
            intoB.onClick = [this] { setInto(1); };
            intoWhole.setHelpText("Load into the whole sound, both layers" + dot + "click");
            intoA.setHelpText("Load into layer A, layer B kept" + dot + "click");
            intoB.setHelpText("Load into layer B, layer A kept" + dot + "click");
            close.onClick = [this] { owner.hide(); };
            close.setHelpText("Close" + dot + "click" + dot + "Esc");
            undo.onClick = [this]
            {
                // an audition of an edited sound kept that edit as Undo's: the audition's end is that Undo, and the
                // edit kept before the audition stays kept, not loaded too
                const bool auditionOfEdit = previewing >= 0 && synth.previewKeeps() && synth.dirtyInWork();
                endPreview();
                if (auditionOfEdit && ! forCard.has_value())
                {
                    changed();
                    return;
                }
                if (forCard.has_value())
                {
                    // opened from a card: the slot's sample as it was when the browser became the card's (D442)
                    const auto target = coolsynth::samples::targetOfCard(synth, *forCard);
                    if (target.has_value() && cardBefore.has_value())
                        (void) coolsynth::samples::apply(synth, *target, *cardBefore, false);
                }
                else
                    synth.restoreEditRecall(); // the edit back, as the list's Undo row (D225)
                changed();
            };
            clear.onClick = [this]
            {
                endPreview();
                model.clearLayer(clearLayerNow()); // as the list's "Clear layer" row (D194, WP14)
                changed();
            };
            showFolder.onClick = [this] { if (owner.actions.showFolder) owner.actions.showFolder(); };
            showFolder.setHelpText("Show folder" + dot + "click");
            // 0.26.0: Your files' Add files: copies the chosen files into your files; nothing is loaded, a click tries one
            addFilesButton.onClick = [this] { if (owner.actions.addFiles) owner.actions.addFiles(); };
            addFilesButton.setHelpText("Add files" + dot + "copy WAV, AIFF or FLAC files into your files (Documents, CoolSynth, My Samples)" + dot + "click");

            filters[rooms] = std::make_unique<FilterColumn>(*this, rooms, "All rooms", factoryRooms());
            filters[kinds] = std::make_unique<FilterColumn>(*this, kinds, "All kinds", coolsynth::presets::soundKinds());
            filters[made] = std::make_unique<FilterColumn>(*this, made, "Anything", madeWithNames());
            // the Samples tab's (questions-10.html): Source without an "All" row, Instruments chosen; Family's seven,
            // those with an installed instrument only (D446)
            filters[sources] = std::make_unique<FilterColumn>(*this, sources, juce::String(), coolsynth::samples::sources);
            filters[families] = std::make_unique<FilterColumn>(*this, families, "All families", coolsynth::samples::installedFamilies());
            filter[sources] = coolsynth::samples::sources[0];
            // each column's choice lit from the start, its "All" row while nothing is chosen (the drawing's 'All kinds'),
            // and so the selected list item a screen reader hears (WP12)
            for (std::size_t column = 0; column < filters.size(); ++column)
                filters[column]->choose(filter[column]);
            table = std::make_unique<Table>(*this);
            foot = std::make_unique<Foot>(*this);
            // opened from a card (D442): "For A · G1 Sample" after the tabs, in the silk lettering, only read
            forSpot.setMouseCursor(juce::MouseCursor::NormalCursor);
            forSpot.text = true; // WP12: static text to a screen reader
            // WP12: Show (the tabs) and Into as choices, radio buttons, as the sound list's
            for (auto* b : { &tabSounds, &tabMine, &tabSamples, &intoWhole, &intoA, &intoB })
                b->kind = CapButton::Kind::radio;
            tabSounds.lit = [this] { return tab == Tab::sounds; };
            tabMine.lit = [this] { return tab == Tab::mine; };
            tabSamples.lit = [this] { return tab == Tab::samples; };
            intoWhole.speakAs("Load into the whole sound");
            intoA.speakAs("Load into layer A");
            intoB.speakAs("Load into layer B");

            for (auto* b : { &tabSounds, &tabMine, &tabSamples, &intoWhole, &intoA, &intoB, &close })
                addAndMakeVisible(*b);
            addChildComponent(forSpot);
            addAndMakeVisible(field);
            for (auto& f : filters)
                addChildComponent(*f);
            addAndMakeVisible(*table);
            addAndMakeVisible(*foot);
            addChildComponent(undo);
            addAndMakeVisible(clear);
            addChildComponent(showFolder);
            addChildComponent(addFilesButton);
            addAndMakeVisible(hintLine);
            // the head's lines naming both layers (WP14): read by a screen reader as text, their words on the hint line
            for (auto* line : { &lineA, &lineB })
            {
                line->setHint([line] { return "Layer " + line->text().substring(0, 1) + ": " + line->text().substring(1).trim(); });
                addAndMakeVisible(*line);
            }
            // the locks (WP14): read as text, their whole list and what they do on the hint line
            locksLine.setHint([this] { return locksLine.text() + dot + "a load keeps their values"; });
            addChildComponent(locksLine);
        }

        // ---- What it lists ----

        /** The saved sounds read again when the folder changed; their ids are InterfaceModel's, so it reads them too.
            True when they changed. */
        bool readMine()
        {
            const auto files = coolsynth::presets::MySounds::list();
            if (files == mineFiles)
                return false;
            mineFiles = files;
            model.refreshMySounds(); // the model's ids for them: the same folder, the same order (A to Z)
            mine.clear();
            for (int k = 0; k < files.size(); ++k)
            {
                Sound s;
                s.id = Model::mySoundBase + k;
                s.file = files[k];
                s.name = files[k].getFileNameWithoutExtension();
                if (const auto root = juce::parseXML(files[k]))
                {
                    s.kind = root->getStringAttribute("kind"); // chunk 1's "kind", empty for a sound saved before kinds
                    s.pills = juce::StringArray::fromTokens(root->getStringAttribute("pills"), ",", "");
                    s.instruments = SynthAudioProcessor::instrumentsIn(*root); // greyed when one is not installed (TODO 60)
                }
                if (model.soundFillsBothLayers(s.id))
                    s.pills.insert(0, "A+B"); // as the page draws a saved sound of both layers
                mine.push_back(std::move(s));
            }
            return true;
        }

        [[nodiscard]] const std::vector<Sound>& source() const
        {
            return tab == Tab::samples ? sampleRows : tab == Tab::mine ? mine : factorySounds();
        }

        // ---- The Samples tab (WP10 chunk 11; D390, D442) ----

        /** A sample's id from its key: the same for as long as the browser lives, whatever the list's order. */
        [[nodiscard]] int sampleId(const juce::String& key) const
        {
            const auto found = sampleIds.find(key);
            if (found != sampleIds.end())
                return found->second;
            const int id = sampleBase + static_cast<int>(sampleIds.size());
            sampleIds.emplace(key, id);
            return id;
        }

        /** The layer the foot and the cursor follow: the card's while the browser is a card's, else Load into's layer, A
            for the whole sound. */
        [[nodiscard]] int shownLayer() const { return forCard.has_value() ? forCard->layer : model.loadTarget() == 1 ? 1 : 0; }

        /** The layer Clear layer clears: Load into's, or on Whole B while it has a sound, else A (WP14); on Samples, where
            A stands for Whole, the lit layer. */
        [[nodiscard]] int clearLayerNow() const
        {
            if (model.loadTarget() >= 0)
                return model.loadTarget();
            return tab == Tab::samples ? 0 : model.clearTarget();
        }

        /** Whether a click on sound `id`'s row would load what is loaded already, so it does nothing (WP14): into a layer,
            that layer has it; whole, layer A has it and layer B has it too (a sound of both layers) or is empty. */
        [[nodiscard]] bool loadsNothingNew(int id) const
        {
            if (model.loadTarget() >= 0)
                return id == idOf(synth.soundInWork(model.loadTarget()));
            if (id != idOf(synth.soundInWork(0)))
                return false;
            return model.soundFillsBothLayers(id) ? id == idOf(synth.soundInWork(1)) : model.layerEmpty(1);
        }

        /** Where a click on a sample goes: the card's slot from a card, else the Into layer's first Sample or Grain
            card, else its first empty slot (D442); none, and the click changes nothing. */
        [[nodiscard]] std::optional<coolsynth::samples::Target> sampleTarget() const
        {
            return forCard.has_value() ? coolsynth::samples::targetOfCard(synth, *forCard) : coolsynth::samples::targetFor(synth, shownLayer());
        }

        /** The card whose samples the tab lists: the card's, or the one a click would fill, else a Sample card's. */
        [[nodiscard]] coolsynth::samples::Card listedCard() const
        {
            if (const auto target = sampleTarget())
                return target->card;
            return coolsynth::samples::Card::sample;
        }

        /** What the card's slot plays now, while the browser is a card's. */
        [[nodiscard]] std::optional<coolsynth::samples::Choice> cardPlays() const
        {
            return forCard.has_value() ? coolsynth::samples::playing(synth, *forCard) : std::nullopt;
        }

        /** "A · Sample": the card the browser is for, by its name (0.11.0, WP34 bundle 3). */
        [[nodiscard]] juce::String cardName() const
        {
            if (! forCard.has_value())
                return {};
            return coolsynth::ui::names::placeOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(forCard->layer, "G" + juce::String(forCard->slot)));
        }

        /** The Samples tab's rows read again: Source's list for the card, every row its id. */
        void readSamples()
        {
            namespace s = coolsynth::samples;
            const auto card = listedCard();
            std::vector<s::Choice> choices;
            if (filter[sources] == s::sources[1])
                choices = s::userFiles(card);
            else if (filter[sources] == s::sources[2])
                choices = s::recentFor(card);
            else
                for (auto& c : s::choicesFor(card))
                    if (c.source == s::sources[0])
                        choices.push_back(std::move(c));
            sampleRows.clear();
            sampleRows.reserve(choices.size());
            for (auto& c : choices)
            {
                Sound row;
                row.sample = true;
                row.id = sampleId(c.key());
                row.name = c.name;
                row.choice = std::move(c);
                sampleRows.push_back(std::move(row));
            }
        }

        /** The browser becomes the card's (D442): "For A · G1 Sample" in the head, no Into, its own Undo in the foot,
            back to what the slot played then (none when it was empty). */
        void becomeCards(coolsynth::samples::SlotRef slot)
        {
            forCard = slot;
            cardBefore = coolsynth::samples::isEmptySlot(synth, slot) ? std::nullopt : coolsynth::samples::playing(synth, slot);
            lastCardKey = "?";
        }

        /** The browser is the sound's again (Into, Undo, Clear). */
        void leaveCard()
        {
            forCard.reset();
            cardBefore.reset();
            lastCardKey.clear();
        }

        [[nodiscard]] const Sound* soundById(int id) const
        {
            if (id < 0)
                return nullptr;
            if (id >= sampleBase)
            {
                for (const auto& s : sampleRows)
                    if (s.id == id)
                        return &s;
                return nullptr;
            }
            if (Model::soundIsMine(id))
            {
                for (const auto& s : mine)
                    if (s.id == id)
                        return &s;
                return nullptr;
            }
            for (const auto& s : factorySounds()) // listed in the order shown, not by id
                if (s.id == id)
                    return &s;
            return nullptr;
        }

        /** The sound the Into layer plays (InterfaceModel's id), -1 for none or one the bank does not have. On Samples,
            the sample the card's slot plays, from a card; none from the sound's name. */
        [[nodiscard]] int loadedSound() const
        {
            if (tab == Tab::samples)
            {
                const auto plays = cardPlays();
                return plays.has_value() ? sampleId(plays->key()) : -1;
            }
            return soundLoaded();
        }

        /** The sound the shown layer has loaded, on any tab (the foot's). A ▶ audition leaves it as it was (WP14). */
        [[nodiscard]] int soundLoaded() const { return idOf(synth.soundInWork(shownLayer())); }

        /** A layer's sound as the browser's ids have it, -1 for none or one the bank does not have. */
        [[nodiscard]] int idOf(const SynthAudioProcessor::LayerSound& s) const
        {
            if (s.mySound != juce::File())
            {
                for (const auto& m : mine)
                    if (m.file == s.mySound)
                        return m.id;
                return -1;
            }
            return s.program;
        }

        /** The layers that have sound `id` loaded, as its row's mark says (WP14): "A", "B", "AB" or empty. */
        [[nodiscard]] juce::String marksOf(int id) const
        {
            if (id < 0 || id >= sampleBase)
                return {};
            juce::String marks;
            for (int layer = 0; layer < 2; ++layer)
                if (idOf(synth.soundInWork(layer)) == id)
                    marks << (layer == 1 ? "B" : "A");
            return marks;
        }

        /** The head's line for a layer (WP14): "A  Reese · Main Stage", "(edited)" after an edited layer's, "B  empty". */
        [[nodiscard]] juce::String layerLine(int layer) const
        {
            const auto& s = synth.soundInWork(layer);
            const juce::String letter = layer == 1 ? "B" : "A";
            if (s.name.isEmpty())
                return letter + "  empty";
            const auto room = s.mySound != juce::File() ? juce::String("My Sounds") : SynthAudioProcessor::roomOf(s.program);
            return letter + "  " + s.name + (room.isNotEmpty() ? dot + room : juce::String())
                   + (synth.layerEditedInWork(layer) ? " (edited)" : "");
        }

        [[nodiscard]] bool passes(const Sound& s) const
        {
            if (s.sample)
            {
                if (filter[families].isNotEmpty() && s.choice.family != filter[families])
                    return false;
                return searchText.isEmpty() || s.choice.title().containsIgnoreCase(searchText);
            }
            if (tab == Tab::sounds && filter[rooms].isNotEmpty() && s.room != filter[rooms])
                return false;
            if (filter[kinds].isNotEmpty() && s.kind != filter[kinds])
                return false;
            if (filter[made].isNotEmpty() && ! s.pills.contains(filter[made]))
                return false;
            // the search: Sounds the factory's, My sounds its own (the lead's answer)
            return searchText.isEmpty() || s.name.containsIgnoreCase(searchText);
        }

        /** The list made again from the tab, the filters and the search. */
        void relist()
        {
            listed.clear();
            if (tab == Tab::samples)
                readSamples(); // the player's files and Recent may have changed
            for (const auto& s : source())
                if (passes(s))
                    listed.push_back(&s);
            const bool empty = tab == Tab::mine && mine.empty();
            if (empty != emptyShown)
            {
                emptyShown = empty;
                layOut();
            }
            table->place();
            // the list's name with its count (WP12): "214 sounds", "No samples found"
            const int n = static_cast<int>(listed.size());
            const juce::String what = tab == Tab::samples ? "sample" : "sound";
            const auto title = n == 0 ? "No " + what + "s found" : juce::String(n) + " " + what + (n == 1 ? "" : "s");
            if (title != table->getTitle())
            {
                table->setTitle(title);
                if (auto* h = table->getAccessibilityHandler())
                    h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
            }
            namePartsIfShown();
        }

        [[nodiscard]] int cursorRow() const
        {
            const int id = loadedSound();
            for (int i = 0; i < static_cast<int>(listed.size()); ++i)
                if (listed[static_cast<std::size_t>(i)]->id == id)
                    return i;
            return -1;
        }

        /** The row `row` in view: scrolled only as far as needed. */
        void keepInView(int row)
        {
            if (row < 0)
                return;
            const int whole = table->wholeRows();
            if (row < table->first)
                table->first = row;
            else if (row >= table->first + whole)
                table->first = row - whole + 1;
            table->place();
        }

        // ---- What it does ----

        void changed()
        {
            if (owner.actions.changed)
                owner.actions.changed();
            owner.lookAgain();
        }

        /** A preview's sound in work back (D390), its phrase stopped; nothing when none runs. */
        void endPreview()
        {
            if (previewing < 0)
                return;
            previewing = -1;
            phraseOf = -1;
            if (owner.actions.endPreview)
                owner.actions.endPreview();
            owner.lookAgain();
        }

        /** A click on a row, the arrow keys: the sound into the Into layer, as in the list (D389, D415). From a card, a
            sound goes into the card's layer and the browser is the sound's again (D442). A sample: chooseSample. */
        void load(int id)
        {
            if (id >= sampleBase)
            {
                chooseSample(id);
                return;
            }
            endPreview(); // the sound in work back first, so the load keeps it for Undo as any load does (D225)
            if (forCard.has_value())
            {
                // into the card's layer (D442); the browser is the sound's again, Load into on that layer
                const int layer = forCard->layer;
                model.setLoadTarget(layer);
                leaveCard();
                layOut();
                model.loadSoundInto(id, layer);
                changed();
                namePartsIfShown();
                return;
            }
            if (loadsNothingNew(id))
            {
                // the loaded sound's row: nothing, as in the closed list, so a click never drops an edit (WP14)
                changed();
                return;
            }
            model.loadSoundTargeted(id); // whole, or into Load into's layer (WP14)
            changed();
            namePartsIfShown(); // Into, Undo and Clear named again
        }

        /** A sample's row clicked (D390, D442): into the card's slot, one undo step; from the sound's name, into the Into
            layer's first Sample or Grain card, else its first empty slot made a Sample, and the browser becomes that
            card's; with neither, nothing changes. */
        void chooseSample(int id)
        {
            const auto* row = soundById(id);
            if (row == nullptr)
                return;
            const auto choice = row->choice; // the rows are read again on the change
            endPreview();
            const auto target = sampleTarget();
            if (! target.has_value())
                return;
            if (! forCard.has_value())
            {
                becomeCards(target->slot);
                layOut();
            }
            (void) coolsynth::samples::apply(synth, *target, choice);
            changed();
            namePartsIfShown();
        }

        void pressEnter()
        {
            if (previewing >= 0)
                load(previewing); // the row the preview loaded: Enter keeps it (D415)
            owner.hide();
        }

        void moveCursor(int step)
        {
            if (listed.empty())
                return;
            const int now = cursorRow();
            const int to = now < 0 ? (step > 0 ? 0 : static_cast<int>(listed.size()) - 1)
                                   : juce::jlimit(0, static_cast<int>(listed.size()) - 1, now + step);
            moveCursorTo(to);
        }

        /** The cursor to row `to` of the list: its sound loaded (D389), in view, the focus following. */
        void moveCursorTo(int to)
        {
            if (! juce::isPositiveAndBelow(to, static_cast<int>(listed.size())) || to == cursorRow())
                return;
            load(listed[static_cast<std::size_t>(to)]->id);
            keepInView(to);
            followCursor();
        }

        /** The keys' focus onto the cursor's row when it was on the list or the browser itself (WP12: the focus follows
            the cursor); from the search field it stays there. */
        void followCursor()
        {
            auto* f = focus::current();
            if (f != &owner && (f == nullptr || f->getParentComponent() != table.get()))
                return;
            if (auto* row = table->cursorRow())
                focus::moveTo(*row, focus::cameByKeys() ? focus::How::keys : focus::How::program);
        }

        /** The list's keys (WP12, the APG's listbox): Up and Down a row, Page keys the rows in view, Home and End the
            ends, a typed letter the next row starting with it; each loads as the arrows do (D389). Return closes. */
        bool listKey(const juce::KeyPress& key)
        {
            const int n = static_cast<int>(listed.size());
            const int whole = juce::jmax(1, juce::jmin(table->wholeRows(), n));
            if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
                moveCursor(key == juce::KeyPress::upKey ? -1 : 1);
            else if (key == juce::KeyPress::pageUpKey || key == juce::KeyPress::pageDownKey)
                moveCursor(key == juce::KeyPress::pageUpKey ? -whole : whole);
            else if (key == juce::KeyPress::homeKey || key == juce::KeyPress::endKey)
                moveCursor(key == juce::KeyPress::homeKey ? -n : n);
            else if (key == juce::KeyPress::returnKey)
                pressEnter();
            else if (typing.add(key).isNotEmpty())
            {
                const int at = typing.find(n, cursorRow(), [this](int i) { return listed[static_cast<std::size_t>(i)]->title(); });
                moveCursorTo(at);
            }
            else
                return false;
            return true;
        }

        TypeAhead typing;

        /** A row's play button (D390, D412): an audition (WP14), the sound put in for the moment with its kind's phrase;
            the name, the foot and the loaded marks stay on the sound loaded. The audition runs until a second ▶ on its
            row, another ▶, Escape, a click on a row (which loads) or the browser closing; not when the pointer leaves.
            On the sound the layer has loaded, the phrase alone; while that plays, a stop. */
        void playRow(const Sound& s)
        {
            if (s.sample)
            {
                playSample(s.id, s.choice);
                return;
            }
            if (s.id == previewing)
            {
                endPreview(); // the second ▶: the audition ends, the sound loaded plays again
                return;
            }
            if (playing == s.id)
            {
                if (owner.actions.stopPhrase)
                    owner.actions.stopPhrase();
                return;
            }
            if (s.id == loadedSound())
            {
                endPreview(); // another row's audition ends first: the phrase plays on the sound loaded, as it is
                if (owner.actions.playPhrase)
                    owner.actions.playPhrase(s.kind);
            }
            else if (owner.actions.preview)
            {
                owner.actions.preview(s.id, s.kind); // the processor keeps the sound in work once and puts this one in
                previewing = s.id;
            }
            phraseOf = s.id;
            owner.lookAgain();
        }

        /** A sample's play button (D390, D442; WP10 chunk 11): the sample put in the slot a click would fill, for a
            preview with no undo step left behind, and C3 played for a second through the slot as it sounds in the layer;
            on the sample the slot plays already, the note alone; while it sounds, a stop. With no slot to fill, nothing. */
        void playSample(int id, coolsynth::samples::Choice choice)
        {
            if (id == previewing)
            {
                endPreview(); // the second ▶: the slot's own sample back (WP14, as a sound's audition)
                return;
            }
            if (playing == id)
            {
                if (owner.actions.stopPhrase)
                    owner.actions.stopPhrase();
                return;
            }
            const auto target = sampleTarget();
            if (! target.has_value())
                return;
            if (previewing < 0 && id == loadedSound())
            {
                if (owner.actions.playSampleNote)
                    owner.actions.playSampleNote();
            }
            else if (owner.actions.previewSample)
            {
                owner.actions.previewSample(*target, choice); // the processor keeps the sound in work once and puts this one in
                previewing = id;
            }
            phraseOf = id;
            owner.lookAgain();
        }

        /** The foot's button: the loaded sound's phrase, or a stop while it plays; on Samples from a card, the slot's
            sample's note. */
        void playLoaded()
        {
            const int id = foot->sound;
            if (playing != -1 && playing == id)
            {
                if (owner.actions.stopPhrase)
                    owner.actions.stopPhrase();
                return;
            }
            endPreview(); // the foot's sound is the one loaded: an audition ends first (WP14)
            if (foot->sampleShown)
            {
                if (owner.actions.playSampleNote)
                    owner.actions.playSampleNote();
            }
            else if (owner.actions.playPhrase)
                owner.actions.playPhrase(synth.soundKind());
            phraseOf = id;
        }

        /** A click on star `k` (1 to 5) of a sound or a sample: those stars, or none on the stars it has (D412, D415). */
        void rate(const juce::String& key, int k)
        {
            if (key.isEmpty())
                return;
            (void) Ratings::setStars(key, Ratings::afterClick(Ratings::stars(key), k));
            table->place();
            foot->update();
        }

        void setInto(int layer)
        {
            endPreview();
            model.setLoadTarget(layer);
            layOut(); // the Samples tab's words name the slot a click fills
            changed();
        }

        void setSearch(const juce::String& text)
        {
            const auto wanted = text.trim();
            if (wanted == searchText)
                return;
            endPreview();
            searchText = wanted;
            table->first = 0;
            relist();
            // the count said 600 ms after the last key (WP12), as the list's name reads then
            if (auto* board = findParentComponentOfClass<Board>())
            {
                juce::Component::SafePointer<Browser> browser(&owner);
                juce::Component::SafePointer<Table> list(table.get());
                board->sayLater("search", [browser, list] { return browser != nullptr && browser->isVisible() && list != nullptr ? list->getTitle() : juce::String(); }, 600);
            }
        }

        void chooseFilter(int column, const juce::String& value)
        {
            if (column == sources && ! coolsynth::samples::sources.contains(value))
                return; // Source has no "All" row
            endPreview();
            filter[column] = value;
            auto& f = *filters[static_cast<std::size_t>(column)];
            f.choose(value);
            // D604: the chosen row in its column's view, scrolled only as far as needed: a row chosen while scrolled out
            // (the MCP's click by name, the window's 486 with the Editor hidden holding nine of Room's sixteen) shows
            f.keepInView(f.chosenIndex());
            table->first = 0;
            if (column == sources)
            {
                layOut(); // Your files has Add files under its list (0.26.0)
                namePartsIfShown();
            }
            relist();
            keepInView(cursorRow());
        }

        void chooseTab(Tab t)
        {
            if (t == tab)
                return;
            endPreview();
            tab = t;
            table->first = 0;
            showSearchWords();
            layOut();
            relist();
            keepInView(cursorRow());
            foot->update();
            namePartsIfShown();
        }

        /** The search's grey words and hint: "Search samples" on Samples (WP11). */
        void showSearchWords()
        {
            const juce::String words = tab == Tab::samples ? "Search samples" : "Search by name";
            search->setTextToShowWhenEmpty(words, skin().colours.wellHint);
            search->setTitle(words);
            search->setHelpText(words + dot + "Ctrl+F");
        }

        /** The list's row menu (chunk 6) on a row, without "Back" (D415): opened 16 after the name's end, on the row's
            middle, as the list's. */
        void openMenu(TableRow& row)
        {
            if (row.sound == nullptr || row.sound->sample)
                return; // no menu on a sample's row (questions-10.html)
            auto* board = findParentComponentOfClass<Board>();
            if (board == nullptr)
                return;
            const int sound = row.sound->id;
            const bool saved = Model::soundIsMine(sound), both = model.soundFillsBothLayers(sound);
            const auto name = row.sound->name;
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
            spec.mapName = "browser.row." + juce::String(row.slot + 1) + ".menu";
            Menu::Column column;
            // 0.22.0 (D596): a saved sound's kind set here as well as in Save sound; a choice of the bank's kinds and None
            auto kindRow = item("Kind", 0, saved);
            kindRow.choice = true;
            kindRow.name = "kind";
            {
                const auto& kinds = coolsynth::presets::soundKinds();
                const auto now = saved ? model.kindOfSound(sound) : juce::String();
                for (int k = 0; k < kinds.size(); ++k)
                {
                    auto one = item(kinds[k], 100 + k, true);
                    one.ticked = kinds[k] == now;
                    kindRow.children.push_back(one);
                }
                auto none = item("None", 99, true);
                none.ticked = now.isEmpty();
                kindRow.children.push_back(none);
            }
            column.items = { item("Load into layer A", 1, ! both), item("Load into layer B", 2, ! both), rule,
                             item("Rename" + ellipsis, 3, saved), kindRow, item("Delete" + ellipsis, 4, saved), item("Show in folder", 5, saved) };
            spec.columns.push_back(std::move(column));
            const auto at = board->getLocalPoint(&row, juce::Point<float>(row.nameEnd() + 16.0f, static_cast<float>(row.getHeight()) * 0.5f));
            // the Rename box under its row, its left 13 before the name, 4 below the row (questions-3.html ?q=7)
            const auto renameAt = board->getLocalPoint(&row, juce::Point<float>(columnsFor(static_cast<float>(row.getWidth()), tab == Tab::sounds).name - 13.0f,
                                                                                 static_cast<float>(row.getHeight()) + 4.0f));
            juce::Component::SafePointer<Browser> self(&owner);
            board->menu().showAt(std::move(spec), { std::round(at.x), std::round(at.y) }, [self, sound, name, renameAt](int id)
            {
                if (self == nullptr)
                    return;
                auto& plate = *self->plate;
                plate.namePartsIfShown(); // the open menu had the row's name
                auto* b = plate.findParentComponentOfClass<Board>();
                auto& model = plate.model;
                switch (id)
                {
                    case 1:
                    case 2:
                        plate.endPreview();
                        model.loadSoundInto(sound, id - 1);
                        break;
                    case 3:
                        if (b != nullptr)
                            b->smallBox().showRenameAt(name, { std::round(renameAt.x), std::round(renameAt.y) },
                                                       { [&model, sound](const juce::String& n) { return model.nameTakenFor(sound, n); },
                                                         [&model, sound](const juce::String& n, bool replace)
                                                         { return model.renameSound(sound, n, replace) == Model::FileResult::done; } });
                        break;
                    case 4:
                        if (b != nullptr)
                        {
                            plate.endPreview();
                            b->smallBox().showDelete(name, self->plateArea(), [&model, sound] { model.deleteSound(sound); }); // in the browser's middle
                        }
                        break;
                    case 5: model.showSoundInFolder(sound); break;
                    default:
                        if (id == 99 || juce::isPositiveAndBelow(id - 100, coolsynth::presets::soundKinds().size()))
                        {
                            // 0.22.0 (D596): Kind ›, written into the file; the list reads its saved sounds again
                            (void) model.setSoundKind(sound, id == 99 ? juce::String() : coolsynth::presets::soundKinds()[id - 100]);
                            plate.mineFiles.clear();
                            break;
                        }
                        return; // closed, nothing picked
                }
                plate.changed();
            });
        }

        // ---- The layout ----

        [[nodiscard]] std::vector<int> shownColumns() const
        {
            if (tab == Tab::samples)
                return { sources, families };
            return tab == Tab::sounds ? std::vector<int> { rooms, kinds, made } : std::vector<int> { kinds, made };
        }

        [[nodiscard]] Columns columnsOf(float width) const
        {
            return tab == Tab::samples ? sampleColumnsFor(width) : columnsFor(width, tab == Tab::sounds);
        }

        /** The For label's words as drawn (sentence case, WP29): the card's; on the Samples tab from the
            sound's name, the slot a click fills, so the tab reads as an edit of the sound and not a load (WP14). */
        [[nodiscard]] juce::String forWords() const { return forTitle(); }

        /** The For label's words as a screen reader hears them: "For A · G1 Sample", "No Sample slot free in A". */
        [[nodiscard]] juce::String forTitle() const
        {
            if (forCard.has_value())
                return "For " + cardName();
            if (tab != Tab::samples)
                return {};
            const juce::String layer = shownLayer() == 1 ? "B" : "A";
            const auto target = sampleTarget();
            if (! target.has_value())
                return "No Sample slot free in " + layer;
            // the slot by its name, "For A · Sample", "For A · Source 3 (empty)" (0.11.0, WP34 bundle 3)
            return "For " + coolsynth::ui::names::placeOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(shownLayer(), "G" + juce::String(target->slot.slot)))
                   + (target->becomesSample ? juce::String(" (empty)") : juce::String());
        }

        /** The Samples tab's own words (WP14): what a click there does, on the For label and the hint line. */
        [[nodiscard]] juce::String samplesWords() const
        {
            const auto target = sampleTarget();
            const juce::String layer = shownLayer() == 1 ? "B" : "A";
            if (! target.has_value())
                return "Layer " + layer + " has no Sample or Grain card and no empty slot: a click changes nothing";
            // the slot by its name, "into A · Source 3, made a Sample" (0.11.0, WP34 bundle 3)
            return "A click puts the sample into "
                   + coolsynth::ui::names::placeOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(shownLayer(), "G" + juce::String(target->slot.slot)))
                   + (target->becomesSample ? ", made a Sample" : juce::String()) + ": an edit of the sound, Revert takes it out";
        }

        /** Load into's label: "Load into" before Whole, A and B; on the Samples tab "Into" before A and B (WP14). */
        [[nodiscard]] juce::String intoWords() const { return tab == Tab::samples ? "Into" : "Load into"; }

        /** Whether the For label shows: from a card, and on the Samples tab. */
        [[nodiscard]] bool forShown() const { return forCard.has_value() || tab == Tab::samples; }

        /** Its hint (WP11): "For A · G1 Sample: Steinway Grand, Grand". */
        void updateForHint()
        {
            const auto plays = cardPlays();
            if (! forCard.has_value())
            {
                forSpot.setTitle(forShown() ? forTitle() : juce::String());
                forSpot.setHelpText(forShown() ? samplesWords() : juce::String());
                return;
            }
            forSpot.setTitle("For " + cardName());
            forSpot.setHelpText("For " + cardName() + ": " + (plays.has_value() ? plays->title() : juce::String()));
        }

        void layOut()
        {
            const float w = static_cast<float>(getWidth()), h = height;
            // the head: the tabs, the search, then at the right "Load into" Whole A B and Close; from a card, "For A · G1
            // Sample" after the tabs and no Load into (questions-10.html's cardSamples and cardOn); on Samples from the
            // sound's name, "For A · G1 Sample" too and "Into" A B, no Whole (WP14)
            float x = edge + padX;
            for (auto* b : { &tabSounds, &tabMine, &tabSamples })
            {
                const float cw = capWidth(b->text(), false);
                capAreas[b] = { x, headCapTop, cw, capHeight };
                x += cw + gap;
            }
            forArea = {};
            if (forShown())
            {
                forArea = { x, headCapTop, std::ceil(widthOf(type::silk(), forWords())), capHeight };
                x = forArea.getRight() + gap;
            }
            forSpot.setBounds(whole(forArea));
            forSpot.setVisible(forShown());
            updateForHint();
            intoA.setVisible(! forCard.has_value());
            intoB.setVisible(! forCard.has_value());
            intoWhole.setVisible(! forCard.has_value() && tab != Tab::samples);
            wellArea = { x, headCapTop, wellWidth, capHeight };
            const float closeWidth = capWidth(close.text(), false);
            capAreas[&close] = { w - edge - padX - closeWidth, headCapTop, closeWidth, capHeight };
            capAreas[&intoB] = { capAreas[&close].getX() - gap - capWidth("B", true), headCapTop, capWidth("B", true), capHeight };
            capAreas[&intoA] = { capAreas[&intoB].getX() - intoGap - capWidth("A", true), headCapTop, capWidth("A", true), capHeight };
            capAreas[&intoWhole] = { capAreas[&intoA].getX() - intoGap - capWidth("Whole", true), headCapTop, capWidth("Whole", true), capHeight };
            intoX = (intoWhole.isVisible() ? capAreas[&intoWhole] : capAreas[&intoA]).getX() - intoGap - widthOf(type::silk(), intoWords());
            // the layers' names between the search and Into (from a card, and Close), on the caps' height (WP14)
            {
                const float left = wellArea.getRight() + layerLinesGap;
                const float right = (forCard.has_value() ? capAreas[&close].getX() : intoX) - layerLinesGap;
                const float width = juce::jmax(0.0f, std::floor(right - left));
                lineA.setBounds(whole({ left, headCapTop, width, layerLineHeight }));
                lineB.setBounds(whole({ left, headCapTop + layerLineHeight, width, layerLineHeight }));
            }

            // the body
            const float contentTop = edge + headHeight + padY;
            hintTop = h - edge - footHeight - hintHeight;
            const float contentBottom = hintTop - padY;
            labelMiddle = contentTop + labelHeight * 0.5f;
            const float listTop = contentTop + labelHeight + labelGap;
            x = edge + padX;
            filterAreas.clear();
            for (auto& f : filters)
                f->setVisible(false);
            const float rowsTop = listTop + edge + tableHeadHeight; // the table's first row; the filters' rows start there too (D406)
            for (int c : shownColumns())
            {
                auto& f = *filters[static_cast<std::size_t>(c)];
                const float full = rowHeight * static_cast<float>(f.rows.size());
                const float listHeight = juce::jmin(full + 2.0f * edge, contentBottom - (rowsTop - edge));
                const juce::Rectangle<float> area { x, rowsTop - edge, columnWidth, listHeight };
                filterAreas.push_back({ c, area, x });
                f.setBounds(whole(area.reduced(edge)));
                f.setVisible(true);
                f.place();
                x += columnWidth + columnGap;
            }
            // 0.26.0: Your files has Add files under its list
            addFilesShown = tab == Tab::samples && filter[sources] == coolsynth::samples::sources[1];
            const float addRoom = addFilesShown ? capHeight + padY : 0.0f;
            tableArea = { x, listTop, w - edge - padX - x, contentBottom - listTop - addRoom };
            if (addFilesShown)
                capAreas[&addFilesButton] = { tableArea.getX(), tableArea.getBottom() + padY, capWidth(addFilesButton.text(), false), capHeight };
            addFilesButton.setVisible(addFilesShown);
            table->setBounds(whole({ tableArea.getX() + edge, rowsTop, tableArea.getWidth() - 2.0f * edge, tableArea.getBottom() - edge - rowsTop }));
            table->setVisible(! emptyShown);

            // My sounds empty: its three lines in the table's middle
            if (emptyShown)
            {
                const float rowsHeight = tableArea.getBottom() - edge - rowsTop;
                const float block = emptyBig + emptyGap + emptySilk + emptyGap + capHeight;
                emptyTop = rowsTop + std::round((rowsHeight - block) * 0.5f);
                const float cw = capWidth(showFolder.text(), false);
                capAreas[&showFolder] = { std::round(tableArea.getCentreX() - cw * 0.5f), emptyTop + std::round(emptyBig + emptyGap + emptySilk + emptyGap), cw, capHeight };
            }
            showFolder.setVisible(emptyShown);

            // the hint line, the foot
            hintLine.setBounds(whole({ edge + padX, hintTop + edge, w - 2.0f * (edge + padX), hintHeight - edge }));
            const float footTop = h - edge - footHeight;
            foot->setBounds(whole({ 0.0f, footTop, w, footHeight }));
            layOutFoot();

            for (auto* b : { &tabSounds, &tabMine, &tabSamples, &intoWhole, &intoA, &intoB, &close, &showFolder, &addFilesButton })
                b->setBounds(whole(capAreas[b]));
            search->setBounds(whole(wellArea.reduced(edge)));
            remake();
        }

        /** What Undo says now: the kept edit's (D225), or from a card the slot's sample before (D442); empty: hidden. */
        [[nodiscard]] juce::String undoWords() const
        {
            if (forCard.has_value())
            {
                // hidden when the slot was empty; shown from the opening on, as questions-7.html?q=5 draws it (a click
                // while the slot plays that sample again does nothing)
                if (! cardBefore.has_value())
                    return {};
                return "Undo: back to " + cardBefore->title();
            }
            return synth.hasEditRecall() ? "Undo: back to " + synth.editRecallName() + " (edited)" : juce::String();
        }

        /** Clear's words; empty from a card, which has none (questions-10.html). */
        [[nodiscard]] juce::String clearWords() const
        {
            return forCard.has_value() ? juce::String() : "Clear layer " + juce::String(clearLayerNow() == 1 ? "B" : "A");
        }

        /** Undo and Clear at the foot's right, Clear last (D417); Undo only while an edit is kept (D225). From a card,
            only its Undo, at the right. */
        void layOutFoot()
        {
            const float w = static_cast<float>(getWidth());
            const float top = height - edge - footHeight + footCapTop;
            const auto undoNow = undoWords(), clearNow = clearWords();
            undoShown = undoNow.isNotEmpty();
            clearShown = clearNow.isNotEmpty();
            if (undoShown)
                undo.setText(undoNow);
            if (clearShown)
                clear.setText(clearNow);
            undo.setHelpText(undo.text() + dot + "click");
            clear.setHelpText(clear.text() + dot + "click");
            const float clearWidth = capWidth(clear.text(), false), undoWidth = capWidth(undo.text(), false);
            capAreas[&clear] = { w - edge - padX - clearWidth, top, clearWidth, capHeight };
            const float undoRight = clearShown ? capAreas[&clear].getX() - gap : w - edge - padX;
            capAreas[&undo] = { undoRight - undoWidth, top, undoWidth, capHeight };
            clear.setBounds(whole(capAreas[&clear]));
            undo.setBounds(whole(capAreas[&undo]));
            undo.setVisible(undoShown);
            clear.setVisible(clearShown);
            shownUndo = undoNow;
            shownClear = clearNow;
            placeLocks();
        }

        // ---- Painting ----

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            const float w = static_cast<float>(getWidth()), h = height;
            // the dialog on the browser's own ground (--bg), the dialogs' edge (D421)
            kit::drawFloatingBox(g, skin(), { 0.0f, 0.0f, w, h }, p.panel, kit::BoxShadow::bands, kit::dialogCorner); // WP41's 10 corners
            // the head
            const float headMiddle = headCapTop + capHeight * 0.5f;
            for (auto* b : { &tabSounds, &tabMine, &tabSamples })
            {
                const bool hot = (b == &tabSounds && tab == Tab::sounds) || (b == &tabMine && tab == Tab::mine) || (b == &tabSamples && tab == Tab::samples);
                const auto area = capAreas[b];
                if (hot) // .cap2.hot: the chosen tab, orange
                {
                    kit::drawCap(g, skin(), area, true);
                    letterCaps(g, type::cap(), p.hotInk, b->text(), area.getX() + edge + 11.0f, area.getCentreY());
                }
                else
                    b->paintStill(g, area);
            }
            if (forShown()) // silk(…, 1): the silk lettering in the ink, on the caps' middle
                letterCaps(g, type::silk(), p.ink, forWords(), forArea.getX(), headMiddle);
            kit::drawWell(g, skin(), wellArea, screen::wellCorner);
            if (! forCard.has_value())
            {
                letterCaps(g, type::silk(), p.dim, intoWords(), intoX, headMiddle);
                for (auto* b : { &intoWhole, &intoA, &intoB })
                    if (b->isVisible())
                        b->paintStill(g, capAreas[b]);
            }
            close.paintStill(g, capAreas[&close]);
            g.setColour(p.line);
            g.fillRect(edge, edge + headHeight - 1.0f, w - 2.0f * edge, 1.0f); // .bh's rule

            // the filter columns: their labels and lists
            static const juce::StringArray labels { "Room", "Kind", "Made with", "Source", "Family" };
            for (const auto& f : filterAreas)
            {
                letterCaps(g, type::silk(), p.dim, labels[f.column], f.labelX, labelMiddle);
                kit::drawPlate(g, skin(), f.area, false, false, std::nullopt, screen::listCorner);
            }
            // the table: its label, its list, its head row
            letterCaps(g, type::silk(), p.dim, tab == Tab::samples ? "Samples" : "Sounds", tableArea.getX(), labelMiddle);
            kit::drawPlate(g, skin(), tableArea, false, false, std::nullopt, screen::listCorner);
            const float rowWidth = tableArea.getWidth() - 2.0f * edge, left = tableArea.getX() + edge;
            const float headTop = tableArea.getY() + edge;
            const auto c = columnsOf(rowWidth);
            const float headMiddleRow = headTop + (tableHeadHeight - 1.0f) * 0.5f;
            letterCaps(g, type::silk(), p.dim, "Name", left + c.name, headMiddleRow);
            if (c.kind >= 0.0f)
                letterCaps(g, type::silk(), p.dim, "Kind", left + c.kind, headMiddleRow);
            if (c.room >= 0.0f)
                letterCaps(g, type::silk(), p.dim, "Room", left + c.room, headMiddleRow);
            if (c.made >= 0.0f)
                letterCaps(g, type::silk(), p.dim, "Made with", left + c.made, headMiddleRow);
            if (c.style >= 0.0f)
                letterCaps(g, type::silk(), p.dim, "Style", left + c.style, headMiddleRow);
            if (c.family >= 0.0f)
                letterCaps(g, type::silk(), p.dim, "Family", left + c.family, headMiddleRow);
            letterCaps(g, type::silk(), p.dim, "Rating", left + c.rating, headMiddleRow);
            g.setColour(p.line);
            g.fillRect(left, headTop + tableHeadHeight - 1.0f, rowWidth, 1.0f);
            if (emptyShown)
            {
                // the browser page's My sounds empty
                letterCaps(g, bigFont(), p.ink, "No saved sounds yet", tableArea.getX(), emptyTop + emptyBig * 0.5f, tableArea.getWidth(),
                           juce::Justification::horizontallyCentred);
                letterCaps(g, type::silk(), p.dim, juce::String(juce::CharPointer_UTF8("Save sounds with Prefs \xe2\x80\xba Save sound\xe2\x80\xa6")),
                           tableArea.getX(), emptyTop + emptyBig + emptyGap + emptySilk * 0.5f, tableArea.getWidth(), juce::Justification::horizontallyCentred);
                showFolder.paintStill(g, capAreas[&showFolder]);
            }
            if (addFilesShown)
                addFilesButton.paintStill(g, capAreas[&addFilesButton]);
            // the hint line's rule (D430); the foot has none of its own under it
            g.setColour(p.line);
            g.fillRect(edge, hintTop, w - 2.0f * edge, 1.0f);
            if (undoShown)
                undo.paintStill(g, capAreas[&undo]);
            if (clearShown)
                clear.paintStill(g, capAreas[&clear]);
        }

        // ---- On a frame ----

        void poll() override
        {
            // the switches' states are in the kept image (WP41): made again when one moved
            bool moved = intoWhole.refresh();
            moved = intoA.refresh() || moved;
            moved = intoB.refresh() || moved;
            if (moved)
                remake();
            if (forCard.has_value())
            {
                // the card's slot changed from outside (an undo, the card's own list): the cursor, the foot and its Undo
                // follow; a slot that is no longer a Sample or Grain card leaves the browser the sound's
                if (! coolsynth::samples::cardOf(synth, *forCard).has_value())
                {
                    leaveCard();
                    layOut();
                    owner.lookAgain();
                    namePartsIfShown();
                }
                else if (const auto plays = cardPlays(); (plays.has_value() ? plays->key() : juce::String()) != lastCardKey)
                {
                    lastCardKey = plays.has_value() ? plays->key() : juce::String();
                    owner.lookAgain();
                }
            }
            const int now = owner.actions.phrasePlaying && owner.actions.phrasePlaying() ? phraseOf : -1;
            if (now != playing)
            {
                playing = now;
                table->place();
                foot->update();
            }
            (void) lineA.refresh();
            (void) lineB.refresh();
            if (locksLine.refresh())
                placeLocks();
            if (notice.isNotEmpty())
                hint = notice; // the panel's notice, which the browser would cover (WP14 F8), over the hover's words
            else if (hovered != nullptr)
                hint = helpTextOf(hovered.getComponent());
            (void) hintLine.refresh();
        }

        [[nodiscard]] juce::String helpTextOf(juce::Component* c) const
        {
            for (auto* x = c; x != nullptr && x != this; x = x->getParentComponent())
                if (const auto t = x->getHelpText(); t.isNotEmpty())
                    return t;
            return {};
        }

        // ---- The map (D443) ----

        void namePartsIfShown()
        {
            if (owner.isVisible())
                nameParts();
        }

        void nameParts()
        {
            unnameParts();
            const auto add = [this](const juce::String& name, juce::Component& c, std::function<juce::String()> value)
            {
                map.add(name, c, std::move(value));
                named.push_back(&c);
            };
            add("browser", *this, [this] { return owner.says(); });
            add("browser.close", close, [] { return juce::String("button, closes the browser"); });
            add("browser.tab.sounds", tabSounds, [this] { return juce::String("tab, Sounds") + (tab == Tab::sounds ? " (shown)" : ""); });
            add("browser.tab.mine", tabMine, [this] { return juce::String("tab, My sounds") + (tab == Tab::mine ? " (shown)" : ""); });
            add("browser.tab.samples", tabSamples, [this] { return juce::String("tab, Samples") + (tab == Tab::samples ? " (shown)" : ""); });
            add("browser.search", *search, [this] { return "text field, " + (search->isEmpty() ? juce::String("empty") : "\"" + search->getText() + "\""); });
            // the head's names of both layers with their rooms (WP14)
            add("browser.layerA", lineA, [this] { return "display, " + layerLine(0); });
            add("browser.layerB", lineB, [this] { return "display, " + layerLine(1); });
            add("browser.locks", locksLine, [this]
            {
                return "display, " + (locksLine.text().isEmpty() ? juce::String("nothing locked (hidden)") : locksLine.text() + " (a load keeps them)");
            });
            if (forCard.has_value())
                add("browser.for", forSpot, [this]
                {
                    const auto plays = cardPlays();
                    return "label, For " + cardName() + ": " + (plays.has_value() ? plays->title() : juce::String("nothing"))
                           + " (opened from the card; a click on a row of Sounds or My sounds loads into its layer)";
                });
            else
            {
                // Load into (WP14): Whole by default and again after closing; on Samples the layer a sample goes into
                if (intoWhole.isVisible())
                    add("browser.intoWhole", intoWhole, [this] { return juce::String("button, a click on a sound loads the whole sound, both layers: ") + (intoWhole.isLit() ? "lit" : "unlit"); });
                add("browser.intoA", intoA, [this] { return juce::String("button, a click on a sound loads it into layer A, B kept: ") + (intoA.isLit() ? "lit" : "unlit"); });
                add("browser.intoB", intoB, [this] { return juce::String("button, a click on a sound loads it into layer B, A kept: ") + (intoB.isLit() ? "lit" : "unlit"); });
                if (tab == Tab::samples)
                    add("browser.for", forSpot, [this] { return "label, " + forTitle() + " (" + samplesWords() + ")"; });
            }
            static const juce::StringArray prefixes { "browser.room.", "browser.kind.", "browser.madeWith.", "browser.source.", "browser.family." };
            for (int c : shownColumns())
                for (auto& r : filters[static_cast<std::size_t>(c)]->rows)
                {
                    auto* row = r.get();
                    add(prefixes[c] + row->text, *row, [row]
                    {
                        return "filter row, " + row->text + (row->chosen ? " (chosen)" : "") + (row->isVisible() ? "" : " (scrolled out of view)");
                    });
                }
            // the rows' list as a screen reader names it (WP12): its count
            add("browser.list", *table, [this] { return "list, " + table->getTitle(); });
            for (auto& r : table->rows)
            {
                auto* row = r.get();
                const auto base = "browser.row." + juce::String(row->slot + 1);
                add(base, *row, [row] { return row->describe(); });
                add(base + ".play", row->play, [row]
                {
                    if (row->sound == nullptr)
                        return juce::String("no row");
                    return "button, " + juce::String(row->lit || row->auditioned ? "stop (lit): " : "play: ") + "Preview: " + row->sound->title()
                           + (row->sound->sample ? " (C3 for a second through the slot)" : "");
                });
                for (int k = 0; k < Ratings::maxStars; ++k)
                    add(base + ".star." + juce::String(k + 1), *row->starSpots[static_cast<std::size_t>(k)], [row, k]
                    {
                        return row->sound == nullptr ? juce::String("no row")
                                                     : "star " + juce::String(k + 1) + (k < row->rating ? ", lit" : ", unlit") + " (Rating: " + starWords(row->rating) + ")";
                    });
                add(base + ".menu", row->menuSpot, [row]
                {
                    if (row->sound == nullptr)
                        return juce::String("no row");
                    if (row->sound->sample)
                        return juce::String("no menu on a sample's row");
                    return "row menu of \"" + row->sound->name + "\", closed (a click opens it, as a right-click on the row does)";
                });
            }
            add("browser.foot.stop", foot->stop, [this]
            {
                return foot->name.isEmpty() ? juce::String(foot->sampleShown ? "no sample in the slot" : "no sound loaded")
                                            : "button, " + juce::String(foot->lit ? "stop (lit): " : "play: ") + "Preview: " + foot->name;
            });
            for (int k = 0; k < Ratings::maxStars; ++k)
                add("browser.foot.star." + juce::String(k + 1), *foot->stars[static_cast<std::size_t>(k)], [this, k]
                {
                    return "star " + juce::String(k + 1) + (k < foot->rating ? ", lit" : ", unlit") + " (Rating: " + starWords(foot->rating) + ")";
                });
            if (undoShown)
                add("browser.undo", undo, [this] { return "button, " + undo.text(); });
            if (clearShown)
                add("browser.clear", clear, [this] { return "button, " + clear.text(); });
            add("browser.hint", hintLine, [this] { return "hint line, " + (hint.isEmpty() ? juce::String("empty") : "\"" + hint + "\""); });
            if (emptyShown)
                add("browser.showFolder", showFolder, [] { return juce::String("button, Show folder"); });
            if (addFilesShown)
                add("browser.addFiles", addFilesButton, [] { return juce::String("button, Add files (a click opens the system's file window; the MCP's add_files copies without it)"); });
        }

        void unnameParts()
        {
            for (auto* c : named)
                map.remove(*c);
            named.clear();
        }

        Browser& owner;
        SynthAudioProcessor& synth;
        Model& model;
        UiMap& map;
        CapButton tabSounds, tabMine, tabSamples, intoWhole, intoA, intoB, close, undo, clear, showFolder, addFilesButton;
        bool addFilesShown = false; // 0.26.0: Your files on the Samples tab
        Spot forSpot; // "For A · G1 Sample", from a card: only read
        std::unique_ptr<SearchField> search;
        std::array<std::unique_ptr<FilterColumn>, filterColumns> filters;
        std::unique_ptr<Table> table;
        std::unique_ptr<Foot> foot;
        Readout hintLine;
        Readout lineA, lineB; // the head's names of both layers with their rooms (WP14)
        Readout locksLine;    // the locked settings, which a load keeps (WP14), in the foot before Undo and Clear

        /** "Locked: Cutoff, Glide", empty with nothing locked (WP14: locks shown in the browser). */
        [[nodiscard]] juce::String lockWords() const
        {
            juce::StringArray names;
            for (const auto& id : synth.lockedSettings())
                if (const auto name = synth.getInterfaceModel().lockedName(id); name.isNotEmpty())
                    names.add(name); // "Cutoff (Ladder)" while the slot holds another type (WP15 E7)
            return names.isEmpty() ? juce::String() : "Locked: " + names.joinIntoString(", ");
        }

        /** The locks' line at the foot's right, before Undo or Clear, not over the foot's name, play and stars. */
        void placeLocks()
        {
            if (foot == nullptr)
                return;
            const auto words = locksLine.text();
            const float w = static_cast<float>(getWidth());
            const float right = (undoShown ? capAreas[&undo].getX() : clearShown ? capAreas[&clear].getX() : w - edge - padX) - 3.0f * gap;
            const float left = foot->starsX + (starAdvance * footStarEm + footStarSpacing) * static_cast<float>(Ratings::maxStars) + 3.0f * gap;
            const float width = juce::jmin(std::ceil(widthOf(type::silk(), words)), juce::jmax(0.0f, std::floor(right - left)));
            locksLine.setBounds(whole({ std::round(right - width), height - edge - footHeight + footCapTop, width, capHeight }));
            locksLine.setVisible(words.isNotEmpty() && width > 0.0f);
        }

        /** A layer's line in the head: its letter in the marks' amber, then its sound in the silk lettering, cut to fit. */
        void paintLayerLine(juce::Graphics& g, const Readout& line, const juce::String& text)
        {
            if (text.isEmpty())
                return;
            const auto font = type::silk();
            const auto& p = skin().colours;
            const float middle = static_cast<float>(line.getHeight()) * 0.5f, w = static_cast<float>(line.getWidth());
            letterLayerMarks(g, skin(), text.substring(0, 1), 0.0f, middle);
            const auto rest = text.substring(1).trim();
            const bool empty = rest == "empty";
            letterCaps(g, font, empty ? p.dim : p.ink, HintLine::fitted(empty ? juce::String("Empty") : rest, font, w - layerTextX), layerTextX, middle);
        }

        Tab tab = Tab::sounds;
        std::array<juce::String, filterColumns> filter; // the chosen rows' words; empty: the "All" row (Source has none)
        juce::String searchText;
        std::vector<Sound> mine;
        std::vector<Sound> sampleRows;                   // the Samples tab's, read again with the list
        mutable std::map<juce::String, int> sampleIds;   // a sample's key to its id
        std::optional<coolsynth::samples::SlotRef> forCard;   // opened from a card, or become one's (D442)
        std::optional<coolsynth::samples::Choice> cardBefore; // what the card's slot played then; none: it was empty
        juce::String lastCardKey;                             // what the card's slot played at the last poll
        juce::Array<juce::File> mineFiles { juce::File("?") }; // never a real list: the first read reads
        std::vector<const Sound*> listed;
        int previewing = -1; // the sound a preview loaded
        int phraseOf = -1;   // the sound whose phrase was asked for last
        int playing = -1;    // the sound whose phrase plays now, as last polled
        juce::Component::SafePointer<juce::Component> hovered;
        juce::String hint;
        juce::String notice; // the panel's notice or "Loading …" while it stands (WP14 F8)
        std::vector<juce::Component*> named;

        struct FilterArea
        {
            int column;
            juce::Rectangle<float> area;
            float labelX;
        };
        std::vector<FilterArea> filterAreas;
        std::map<const CapButton*, juce::Rectangle<float>> capAreas;
        juce::Rectangle<float> wellArea, tableArea, forArea;
        float height = 580.0f, intoX = 0.0f, hintTop = 0.0f, labelMiddle = 0.0f, emptyTop = 0.0f;
        bool undoShown = false, clearShown = true, emptyShown = false;
        juce::String shownUndo, shownClear;
    };

    // ---- The parts' work ---------------------------------------------------------------------------------------------

    bool Browser::SearchField::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
        {
            plate.moveCursor(key == juce::KeyPress::upKey ? -1 : 1);
            // WP12: the focus stays in the field, so the row is said; a sound's name the board says as it loads
            if (plate.tab == Tab::samples)
                if (auto* row = plate.table->cursorRow(); row != nullptr && row->sound != nullptr)
                    if (auto* board = findParentComponentOfClass<Board>())
                        board->announcer().say(row->sound->title());
            return true;
        }
        return juce::TextEditor::keyPressed(key);
    }

    void Browser::FilterRow::click() { column.plate.chooseFilter(column.index, value); }

    bool Browser::FilterRow::keyPressed(const juce::KeyPress& key) { return column.key(key); }

    bool Browser::FilterColumn::key(const juce::KeyPress& k)
    {
        const int n = static_cast<int>(rows.size());
        const int now = chosenIndex();
        int to = -1;
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
            to = now + (k == juce::KeyPress::upKey ? -1 : 1);
        else if (k == juce::KeyPress::pageUpKey || k == juce::KeyPress::pageDownKey)
            to = now + (k == juce::KeyPress::pageUpKey ? -wholeRows() : wholeRows());
        else if (k == juce::KeyPress::homeKey || k == juce::KeyPress::endKey)
            to = k == juce::KeyPress::homeKey ? 0 : n - 1;
        else if (focus::isPressKey(k))
            return true; // the chosen row is chosen already
        else if (typing.add(k).isNotEmpty())
        {
            to = typing.find(n, now, [this](int i) { return rows[static_cast<std::size_t>(i)]->text; });
            if (to < 0)
                return true; // no row starts so
        }
        else
            return false;
        to = juce::jlimit(0, n - 1, to);
        if (to == now)
            return true;
        auto* row = rows[static_cast<std::size_t>(to)].get();
        plate.chooseFilter(index, row->value); // moving chooses (the APG's single-select listbox)
        keepInView(to);
        focus::moveTo(*row, focus::How::keys);
        return true;
    }

    void Browser::FilterRow::paint(juce::Graphics& g)
    {
        const auto& skin = column.plate.skin();
        const auto& p = skin.colours;
        const float w = static_cast<float>(getWidth());
        if (chosen) // WP41: the designer's list wash, 4 round, inside the plate's corners
        {
            g.setColour(p.selection);
            g.fillRoundedRectangle(2.0f, 1.0f, w - 4.0f, rowHeight - 2.0f, 4.0f);
        }
        if (! last)
        {
            g.setColour(p.line);
            g.fillRect(0.0f, rowHeight - 1.0f, w, 1.0f);
        }
        kit::drawLens(g, skin, { rowPad + 3.5f, rowMiddle }, chosen);
        const float x = rowPad + 7.0f + cellGap;
        letterCaps(g, type::item(), p.ink, text, x, rowMiddle, w - rowPad - x);
    }

    void Browser::FilterColumn::paintOverChildren(juce::Graphics& g)
    {
        // the thumb (WP41, the designer's list: 3 wide, 6 in from the right and the ends, at least 20 long, --dash)
        const float h = static_cast<float>(getHeight()), total = rowHeight * static_cast<float>(rows.size());
        if (total <= h + 1.0f)
            return;
        const float top = thumbIn + (h - 2.0f * thumbIn) * rowHeight * static_cast<float>(first) / total;
        const float length = juce::jmax(20.0f, (h - 2.0f * thumbIn) * h / total);
        g.setColour(plate.skin().colours.dash);
        g.fillRoundedRectangle(static_cast<float>(getWidth()) - thumbIn - thumbWidth, top, thumbWidth, length, thumbWidth * 0.5f);
    }

    // a table row

    void Browser::TableRow::setSound(const Sound* s, int listIndex)
    {
        sound = s;
        at = listIndex;
        setVisible(s != nullptr);
        if (s == nullptr)
            return;
        rating = Ratings::stars(s->ratingKey());
        cursor = s->id == plate.loadedSound();
        lit = s->id == plate.playing;
        auditioned = s->id == plate.previewing;
        marks = s->sample ? juce::String() : plate.marksOf(s->id);
        missing = s->sample ? juce::String()
                : s->mine() ? SynthAudioProcessor::firstNotInstalled(s->instruments) // as a factory sound (TODO 60)
                            : SynthAudioProcessor::missingInstrumentOf(s->id);
        last = listIndex == static_cast<int>(plate.listed.size()) - 1;
        // WP12: the cursor's row is the list's Tab stop (with no cursor in the list, its first row); a pooled row rebound
        // to another sound under the focus says its new name
        setWantsKeyboardFocus(cursor || (plate.cursorRow() < 0 && listIndex == plate.table->first));
        if (s->title() != getTitle())
        {
            setTitle(s->title());
            if (auto* h = getAccessibilityHandler())
                h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
        }
        if (const auto words = heard(); words != getDescription())
            setDescription(words);
        updateWords();
        resized();
        repaint();
    }

    void Browser::TableRow::updateWords()
    {
        if (sound == nullptr)
            return;
        const auto n = sound->title();
        // a row keeps its own tab's line in either browser (D442): a sound's, a sample's (WP11)
        if (sound->sample)
            setHelpText(n + dot + "click: choose" + dot + "double-click: choose and close");
        else if (missing.isNotEmpty()) // greyed (WP14): why it would play nothing, and what to do
            setHelpText(n + ": " + missing + " is not installed" + dot + installHowWords());
        else
            setHelpText(n + dot + "click: load" + dot + "double-click: load and close" + dot + "right-click: menu");
        play.setHelpText("Preview: " + n + dot + (lit || auditioned ? "click: stop" : "click: play"));
        play.setTitle(lit || auditioned ? "Stop preview" : "Preview"); // WP12: the row's buttons named, reached by scan mode
        for (int k = 0; k < Ratings::maxStars; ++k)
        {
            starSpots[static_cast<std::size_t>(k)]->setHelpText(n + dot + "Rating: " + starWords(rating) + dot + "click: "
                                                                + (k + 1 == rating ? juce::String("clear") : starWords(k + 1)));
            starSpots[static_cast<std::size_t>(k)]->setTitle(rateWords(k + 1));
        }
        const auto* s = sound;
        auto& p = plate;
        play.onClick = [&p, s] { p.playRow(*s); };
        const auto key = s->ratingKey();
        for (int k = 0; k < Ratings::maxStars; ++k)
            starSpots[static_cast<std::size_t>(k)]->onClick = [&p, key, k] { p.rate(key, k + 1); };
        if (s->sample)
            menuSpot.onClick = nullptr; // no menu on a sample's row
        else
            menuSpot.onClick = [this] { plate.openMenu(*this); };
    }

    juce::String Browser::TableRow::heard() const
    {
        if (sound == nullptr)
            return {};
        auto words = sound->sample ? heardWords({ sound->choice.styleName, sound->choice.family, sound->choice.source }, {}, rating)
                                   : heardWords({ sound->kind, sound->mine() ? juce::String() : sound->room }, sound->pills, rating);
        const auto add = [&words](const juce::String& w) { words = words.isEmpty() ? w : words + ", " + w; };
        if (marks.isNotEmpty()) // WP14: which layers have it, as its mark shows
            add(marks.length() == 2 ? juce::String("Loaded in A and B") : "Loaded in " + marks);
        if (missing.isNotEmpty())
            add("Not installed: " + missing);
        if (auditioned)
            add("Auditioning");
        else if (lit)
            add("Playing");
        return words;
    }

    bool Browser::TableRow::keyPressed(const juce::KeyPress& key) { return plate.listKey(key); }

    std::unique_ptr<juce::AccessibilityHandler> Browser::TableRow::createAccessibilityHandler()
    {
        juce::AccessibilityActions offered;
        offered.addAction(juce::AccessibilityActionType::press, [this] { click(); });
        // pooled, so always offered: a sample's row has no menu and openMenu does nothing there
        offered.addAction(juce::AccessibilityActionType::showMenu, [this] { plate.openMenu(*this); });
        return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::listItem, std::move(offered),
                                                     [this](juce::AccessibleState s) { s = s.withSelectable(); return cursor ? s.withSelected() : s; });
    }

    Browser::TableRow* Browser::Table::cursorRow() const
    {
        for (const auto& r : rows)
            if (r->isVisible() && r->sound != nullptr && r->cursor)
                return r.get();
        return nullptr;
    }

    void Browser::TableRow::click()
    {
        if (sound == nullptr || ! plate.owner.isVisible())
            return;
        plate.load(sound->id); // the row stays: it is pooled, only its sound may change
    }

    void Browser::TableRow::mouseDown(const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
            plate.openMenu(*this);
    }

    void Browser::TableRow::mouseUp(const juce::MouseEvent& e)
    {
        // a double-click's second click closes in mouseDoubleClick; it loads nothing again
        if (! e.mods.isPopupMenu() && e.getNumberOfClicks() < 2 && getLocalBounds().contains(e.getPosition()))
            click();
    }

    void Browser::TableRow::mouseDoubleClick(const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu() || sound == nullptr)
            return;
        if (! sound->sample || sound->id != plate.loadedSound() || plate.previewing >= 0)
            plate.load(sound->id); // a sound: load() leaves the loaded one as it is (WP14)
        plate.owner.hide(); // load and close (D415)
    }

    void Browser::TableRow::resized()
    {
        const auto c = plate.columnsOf(static_cast<float>(getWidth()));
        menuSpot.setBounds(getLocalBounds());
        play.setBounds(whole({ c.play, playCapTop, playWidth, playCapHeight }));
        const float pitch = starAdvance * rowStarEm + rowStarSpacing;
        for (int k = 0; k < Ratings::maxStars; ++k)
        {
            const float x0 = std::round(c.rating + pitch * static_cast<float>(k)), x1 = std::round(c.rating + pitch * static_cast<float>(k + 1));
            starSpots[static_cast<std::size_t>(k)]->setBounds(static_cast<int>(x0), 0, static_cast<int>(x1 - x0), static_cast<int>(rowHeight) - 1);
        }
    }

    float Browser::TableRow::nameEnd() const
    {
        const auto c = plate.columnsOf(static_cast<float>(getWidth()));
        return c.name + (sound == nullptr ? 0.0f : juce::jmin(widthOf(type::item(), sound->name), c.nameWidth));
    }

    juce::String Browser::TableRow::describe() const
    {
        if (sound == nullptr)
            return "no row";
        if (sound->sample)
        {
            const auto& choice = sound->choice;
            juce::String s = "row, " + choice.title() + ", " + (choice.family.isEmpty() ? juce::String("no family") : choice.family) + ", "
                             + choice.source + ", Rating: " + starWords(rating);
            if (cursor)
                s << " (the cursor, the card's slot plays it)";
            if (sound->id == plate.previewing)
                s << " (in the slot for a preview)";
            if (lit)
                s << " (its note playing)";
            return s;
        }
        juce::String s = "row, " + sound->name + ", " + (sound->kind.isEmpty() ? juce::String("no kind") : sound->kind);
        if (! sound->mine())
            s << ", " << sound->room;
        s << ", [" << sound->pills.joinIntoString(", ") << "], Rating: " << starWords(rating);
        if (marks.isNotEmpty())
            s << " [loaded in " << (marks.length() == 2 ? juce::String("A and B") : marks) << "]";
        if (missing.isNotEmpty())
            s << " (greyed: " << missing << " is not installed)";
        if (cursor)
            s << " (the cursor)";
        if (auditioned)
            s << " (auditioning: in for the moment, the sound loaded comes back on Escape or a second play)";
        if (lit)
            s << " (its phrase playing)";
        return s;
    }

    void Browser::TableRow::paint(juce::Graphics& g)
    {
        if (sound == nullptr)
            return;
        const auto& skin = plate.skin();
        const auto& p = skin.colours;
        const float w = static_cast<float>(getWidth());
        const auto c = plate.columnsOf(w);
        if (cursor) // .bt.is; WP41: the designer's list wash, 4 round, inside the plate's corners
        {
            g.setColour(p.selection);
            g.fillRoundedRectangle(2.0f, 1.0f, w - 4.0f, rowHeight - 2.0f, 4.0f);
        }
        if (! last) // .bt's line, none under the list's last
        {
            g.setColour(p.line);
            g.fillRect(0.0f, rowHeight - 1.0f, w, 1.0f);
        }
        // a loaded sound's layers where its lens is (WP14), else the unlit lens
        if (marks.isNotEmpty())
            letterLayerMarks(g, skin, marks, c.lens, rowMiddle);
        else
            kit::drawLens(g, skin, { c.lens + 3.5f, rowMiddle }, false);
        // the play button (.cap2.sq.play: 20 high, padding 0 6, 8 px), lit while its phrase plays or its audition runs
        const juce::Rectangle<float> cap { c.play, playCapTop, playWidth, playCapHeight };
        const bool hot = lit || auditioned;
        kit::drawCap(g, skin, cap, hot, true); // WP41: the designer's small button's fill in a row
        drawPlayGlyph(g, hot ? p.hotInk : p.capInk, cap.getX() + edge + rowPlayPad, cap.getCentreY(), rowPlayEm, hot);
        {
            juce::Graphics::ScopedSaveState keep(g);
            g.reduceClipRegion(whole({ c.name, 0.0f, c.nameWidth, rowHeight }));
            letterCaps(g, type::item(), missing.isNotEmpty() ? p.dim : p.ink, sound->name, c.name, rowMiddle); // greyed: not installed (WP14)
        }
        if (sound->sample)
        {
            // Style and Family as Kind and Room are drawn (<em>), each clipped to its column
            for (const auto& [text, x, width] : { std::tuple<juce::String, float, float> { sound->choice.styleName, c.style, styleWidth },
                                                  std::tuple<juce::String, float, float> { sound->choice.family, c.family, familyWidth } })
            {
                juce::Graphics::ScopedSaveState keep(g);
                g.reduceClipRegion(whole({ x, 0.0f, width, rowHeight }));
                letterCaps(g, type::itemKind(), p.dim, text, x, rowMiddle);
            }
        }
        else
        {
            letterCaps(g, type::itemKind(), p.dim, sound->kind, c.kind, rowMiddle);
            if (c.room >= 0.0f)
                letterCaps(g, type::itemKind(), p.dim, sound->room, c.room, rowMiddle);
            for (const auto& [text, box] : placePills(sound->pills, c.made))
            {
                g.setColour(p.dash);
                g.drawRoundedRectangle(box.reduced(0.5f), 1.5f, 1.0f);
                letterCaps(g, type::engine(), p.dim, text, box.getX() + edge + 4.0f, box.getCentreY());
            }
        }
        const float pitch = starAdvance * rowStarEm + rowStarSpacing;
        for (int k = 0; k < Ratings::maxStars; ++k)
            drawStar(g, k < rating ? starColour(skin) : p.ink.withAlpha(0.25f),
                     { c.rating + pitch * static_cast<float>(k) + (starInkLeft + starInkWidth * 0.5f) * rowStarEm, rowMiddle }, rowStarEm);
    }

    // the table

    void Browser::Table::place()
    {
        const int whole = wholeRows();
        const int n = static_cast<int>(plate.listed.size());
        const int firstBefore = first;
        first = juce::jlimit(0, juce::jmax(0, n - whole), first);
        // scrolled: the rows in view are others now, as JUCE's ListBox tells a screen reader (juce_ListBox.cpp)
        if (first != firstBefore || first != shownFirst)
        {
            shownFirst = first;
            if (auto* h = getAccessibilityHandler())
                h->notifyAccessibilityEvent(juce::AccessibilityEvent::structureChanged);
        }
        // as many rows as show, the last cut by the list's edge; made as needed and kept
        const int needed = static_cast<int>(std::ceil(static_cast<float>(getHeight()) / rowHeight));
        while (static_cast<int>(rows.size()) < needed)
        {
            rows.push_back(std::make_unique<TableRow>(plate, static_cast<int>(rows.size())));
            addChildComponent(*rows.back());
            plate.namePartsIfShown();
        }
        for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        {
            auto& row = *rows[static_cast<std::size_t>(i)];
            const int at = first + i;
            const bool shown = i < needed && at < n;
            row.setBounds(0, static_cast<int>(rowHeight) * i, getWidth(), static_cast<int>(rowHeight));
            row.setSound(shown ? plate.listed[static_cast<std::size_t>(at)] : nullptr, shown ? at : -1);
        }
        repaint();
    }

    void Browser::Table::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        // the wheel scrolls the rows, a notch a row, as the sound list's wheel counts them; it loads nothing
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
        first -= steps;
        place();
        plate.owner.pointTo(plate.hovered.getComponent()); // another sound under the pointer: the hint line follows
    }

    void Browser::Table::paintOverChildren(juce::Graphics& g)
    {
        // the thumb (WP41, the designer's list: 3 wide, 6 in from the right, from 6 under the head to 6 above the end, at
        // least 20 long, --dash)
        const float h = static_cast<float>(getHeight()), total = rowHeight * static_cast<float>(plate.listed.size());
        if (total <= h + 1.0f)
            return;
        const float top = thumbIn + (h - 2.0f * thumbIn) * rowHeight * static_cast<float>(first) / total;
        const float length = juce::jmax(20.0f, (h - 2.0f * thumbIn) * h / total);
        g.setColour(plate.skin().colours.dash);
        g.fillRoundedRectangle(static_cast<float>(getWidth()) - thumbIn - thumbWidth, top, thumbWidth, length, thumbWidth * 0.5f);
    }

    // the foot

    void Browser::Foot::update()
    {
        // on Samples from a card, the slot's sample (questions-10.html's cardSamples); else the loaded sound
        const bool sampleNow = plate.tab == Tab::samples && plate.forCard.has_value();
        int id = -1;
        juce::String newName, newKey;
        if (sampleNow)
        {
            if (const auto plays = plate.cardPlays())
            {
                id = plate.sampleId(plays->key());
                newName = plays->title();
                newKey = plays->key();
            }
        }
        else
        {
            id = plate.soundLoaded();
            newName = plate.synth.soundInWork(plate.shownLayer()).name; // an audition leaves it on the sound loaded (WP14)
            if (const auto* s = plate.soundById(id))
                newKey = s->ratingKey();
        }
        const int newRating = newKey.isNotEmpty() ? Ratings::stars(newKey) : 0;
        const bool newLit = plate.playing != -1 && plate.playing == id;
        if (newName == name && id == sound && newKey == key && newRating == rating && newLit == lit && sampleNow == sampleShown)
            return;
        name = newName;
        sound = id;
        key = newKey;
        rating = newRating;
        lit = newLit;
        sampleShown = sampleNow;
        const float middle = footHeight * 0.5f, x = edge + padX;
        const float nameWidth = name.isEmpty() ? 0.0f : widthOf(type::silk(), name);
        capX = std::ceil(x + nameWidth + gap);
        capW = std::ceil(2.0f * edge + 2.0f * footPlayPad + (lit ? stopAdvance : playAdvance) * footPlayEm + 1.0f); // .cap2.sq, 0.1 em spacing
        starsX = capX + capW + gap;
        const bool shown = name.isNotEmpty();
        nameSpot.setVisible(shown);
        stop.setVisible(shown);
        nameSpot.setBounds(whole({ x, 0.0f, nameWidth, footHeight }));
        stop.setBounds(whole({ capX, footCapTop, capW, capHeight }));
        const float pitch = starAdvance * footStarEm + footStarSpacing;
        for (int k = 0; k < Ratings::maxStars; ++k)
        {
            auto& spot = *stars[static_cast<std::size_t>(k)];
            spot.setVisible(shown && key.isNotEmpty());
            spot.setBounds(whole({ starsX + pitch * static_cast<float>(k), middle - 10.0f, pitch, 20.0f }));
        }
        if (sampleShown) // as a card's approved list setting (WP11)
            nameSpot.setHelpText(plate.cardName() + dot + "Sample: " + name);
        else // as the top bar's name (D412: the foot holds the loaded sound in full)
            nameSpot.setHelpText("Sound: " + plate.synth.nameInWork() + (plate.synth.dirtyInWork() ? " (edited)" : ""));
        stop.setHelpText("Preview: " + name + dot + (lit ? "click: stop" : "click: play"));
        stop.onClick = [this] { plate.playLoaded(); };
        // WP12: named for a screen reader
        nameSpot.setTitle(name);
        stop.setTitle(lit ? "Stop preview" : "Preview");
        for (int k = 0; k < Ratings::maxStars; ++k)
            stars[static_cast<std::size_t>(k)]->setTitle(rateWords(k + 1));
        for (int k = 0; k < Ratings::maxStars; ++k)
        {
            stars[static_cast<std::size_t>(k)]->setHelpText(name + dot + "Rating: " + starWords(rating) + dot + "click: "
                                                            + (k + 1 == rating ? juce::String("clear") : starWords(k + 1)));
            stars[static_cast<std::size_t>(k)]->onClick = [this, k] { plate.rate(key, k + 1); };
        }
        plate.placeLocks(); // the locks' line starts after the stars
        repaint();
    }

    void Browser::Foot::paint(juce::Graphics& g)
    {
        if (name.isEmpty())
            return;
        const auto& skin = plate.skin();
        const auto& p = skin.colours;
        const float middle = footHeight * 0.5f;
        letterCaps(g, type::silk(), p.ink, name, edge + padX, middle); // .silk.ink
        const juce::Rectangle<float> cap { capX, footCapTop, capW, capHeight };
        kit::drawCap(g, skin, cap, lit);
        drawPlayGlyph(g, lit ? p.hotInk : p.capInk, cap.getX() + edge + footPlayPad, cap.getCentreY(), footPlayEm, lit);
        if (key.isEmpty())
            return; // a sound the bank and My Sounds do not have: no stars to give
        const float pitch = starAdvance * footStarEm + footStarSpacing;
        for (int k = 0; k < Ratings::maxStars; ++k)
            drawStar(g, k < rating ? starColour(skin) : p.ink.withAlpha(0.25f),
                     { starsX + pitch * static_cast<float>(k) + (starInkLeft + starInkWidth * 0.5f) * footStarEm, middle }, footStarEm);
    }

    void Browser::HoverWatch::mouseExit(const juce::MouseEvent& e)
    {
        // out of the dialog altogether: nothing under the pointer (inside it, the next part's enter follows)
        if (! owner.plate->getScreenBounds().contains(e.getScreenPosition()))
            owner.pointTo(nullptr);
    }

    // ---- The browser -------------------------------------------------------------------------------------------------

    Browser::Browser(Section::Context context, SynthAudioProcessor& s, UiMap& names)
        : synth(s), model(s.getInterfaceModel()), map(names)
    {
        setVisible(false);
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
        plate = std::make_unique<Plate>(std::move(context), *this);
        addChildComponent(*plate);
        hoverWatch = std::make_unique<HoverWatch>(*this);
        plate->addMouseListener(hoverWatch.get(), true);
    }

    Browser::~Browser()
    {
        plate->removeMouseListener(hoverWatch.get());
        plate->unnameParts();
    }

    Section& Browser::plateSection() noexcept { return *plate; }

    void Browser::show()
    {
        // from the sound's name (D427): the sound's browser, on the tab it had
        plate->leaveCard();
        setTitle("Sound browser"); // WP12: the dialog's name
        open();
    }

    void Browser::showForCard(int layer, int slot)
    {
        // from a Sample or Grain card's sample (D442): the card's browser, on Samples
        plate->becomeCards({ juce::jlimit(0, 1, layer), juce::jlimit(1, coolsynth::parameters::v3::partGeneratorSlots, slot) });
        if (plate->tab != Tab::samples)
        {
            plate->tab = Tab::samples;
            plate->table->first = 0;
        }
        // WP12: the dialog's name, the card's place as package 11's heads have it
        setTitle("Samples for " + juce::String(layer == 1 ? "B" : "A") + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 G")) + juce::String(slot));
        open();
    }

    void Browser::open()
    {
        plate->showSearchWords();
        plate->readMine();
        setVisible(true);
        plate->setVisible(true);
        resized();
        toFront(false);
        plate->relist();
        // the loaded sound's row in view, three rows from the top as the page scrolls it
        if (const int row = plate->cursorRow(); row >= 0)
            scrollTo(row - 3);
        plate->foot->update();
        plate->poll();
        plate->nameParts();
        // WP12: the focus on the list's cursor row (the APG's listbox: Narrator reads the sound at once)
        focus::moveTo(focusTarget(), focus::cameByKeys() ? focus::How::keys : focus::How::program);
        repaint();
    }

    void Browser::hide()
    {
        if (! isVisible())
            return;
        // the sound in work back from a preview (D390), and the phrase stopped: closing ends the preview (D425)
        plate->endPreview();
        if (actions.stopPhrase && actions.phrasePlaying && actions.phrasePlaying())
            actions.stopPhrase();
        plate->phraseOf = -1;
        model.setLoadTarget(-1); // Load into goes back to Whole (WP14): a layer target never outlives the browser
        const bool hadKeys = hasKeyboardFocus(true);
        setVisible(false);
        plate->setVisible(false);
        plate->hovered = nullptr;
        plate->hint = {};
        plate->unnameParts();
        if (hadKeys && actions.takeKeys)
            actions.takeKeys();
    }

    void Browser::resized()
    {
        // 16 in from the window's frame (questions-8.html's asDialog), at whatever height the window has (D417); the
        // plate's component 12 taller for its shadow
        const float x = inset + edge, y = inset + edge;
        const float w = static_cast<float>(getWidth()) - 2.0f * x, h = static_cast<float>(getHeight()) - 2.0f * y;
        if (w <= 0.0f || h <= 0.0f)
            return;
        plate->height = h;
        plate->setBounds(whole({ x, y, w, h + 12.0f }));
        // 0.34.0: a load that changes the layers changes the window's height, and lays the foot out here; Undo or Clear
        // shown or hidden by it is named again, or poll() finds nothing changed and the map keeps a hidden Undo
        const bool undoWas = plate->undoShown, clearWas = plate->clearShown;
        plate->layOut();
        if (plate->undoShown != undoWas || plate->clearShown != clearWas)
            plate->namePartsIfShown();
    }

    void Browser::poll()
    {
        if (isVisible())
            plate->poll();
    }

    void Browser::lookAgain()
    {
        if (! isVisible())
            return;
        if (plate->readMine() || plate->tab == Tab::samples)
            plate->relist(); // on Samples: the player's files and Recent may have changed
        else
            plate->table->place(); // the cursor, a rating, a lit play button
        plate->foot->update();
        plate->updateForHint();
        // Undo and Clear follow the kept edit and the Into layer; from a card, its Undo the slot's sample
        const auto undoNow = plate->undoWords();
        const auto clearNow = plate->clearWords();
        if (undoNow != plate->shownUndo || clearNow != plate->shownClear)
        {
            plate->layOutFoot();
            plate->remake();
            plate->namePartsIfShown();
        }
    }

    void Browser::remake() { plate->remake(); }

    void Browser::paint(juce::Graphics& g)
    {
        g.fillAll(juce::Colours::black.withAlpha(0.5f)); // the panel behind, dimmed, as for Preferences (D417)
    }

    void Browser::mouseDown(const juce::MouseEvent& e)
    {
        if (! plateArea().contains(e.position + getPosition().toFloat()))
            hide(); // a click on the dimmed panel closes it, the sound in work back from a preview (D425)
    }

    bool Browser::keyPressed(const juce::KeyPress& key)
    {
        if (! isVisible())
            return false;
        if (key == juce::KeyPress::escapeKey)
        {
            escape();
            return true;
        }
        if (key == juce::KeyPress::returnKey)
        {
            plate->pressEnter(); // the cursor's sound is loaded already: Enter closes (D415)
            return true;
        }
        if (key == juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0) || key == juce::KeyPress('F', juce::ModifierKeys::commandModifier, 0))
        {
            focusSearch(); // Ctrl+F reaches the browser's search while it is open (D429)
            return true;
        }
        // the list's keys with the browser's own focus (WP12): the focus then goes onto the cursor's row
        return plate->listKey(key);
    }

    juce::Component& Browser::focusTarget()
    {
        if (auto* row = plate->table->cursorRow())
            return *row;
        for (auto& r : plate->table->rows)
            if (r->isVisible() && r->getWantsKeyboardFocus())
                return *r;
        return *this;
    }

    void Browser::focusSearch() { plate->search->grabKeyboardFocus(); }

    Browser::Tab Browser::tab() const noexcept { return plate->tab; }
    void Browser::chooseTab(Tab t) { plate->chooseTab(t); }

    void Browser::typeSearch(const juce::String& text)
    {
        plate->search->setText(text, false);
        plate->setSearch(text);
    }

    void Browser::chooseFilter(int column, const juce::String& value)
    {
        if (juce::isPositiveAndBelow(column, filterColumns))
            plate->chooseFilter(column, value);
    }

    juce::String Browser::hintText() const { return plate->hint; }

    void Browser::pointTo(juce::Component* c)
    {
        auto& p = *plate;
        p.hovered = c;
        p.hint = p.notice.isNotEmpty() ? p.notice : p.helpTextOf(c);
        (void) p.hintLine.refresh();
        // an audition goes on when the pointer leaves its row (WP14: a player reaches for the keys after ▶)
    }

    juce::String Browser::layerLineText(int layer) const { return plate->layerLine(layer); }

    void Browser::setNotice(const juce::String& text)
    {
        auto& p = *plate;
        if (text == p.notice)
            return;
        p.notice = text;
        p.hint = text.isNotEmpty() ? text : p.helpTextOf(p.hovered.getComponent());
        (void) p.hintLine.refresh();
    }

    void Browser::escape()
    {
        // Escape ends a ▶ audition first (WP14), then closes
        if (plate->previewing >= 0)
            plate->endPreview();
        else
            hide();
    }

    int Browser::rowsInView() const { return juce::jmin(plate->table->wholeRows(), static_cast<int>(plate->listed.size())); }

    juce::StringArray Browser::namesShown() const
    {
        juce::StringArray out;
        for (const auto& r : plate->table->rows)
            if (r->sound != nullptr)
                out.add(r->sound->name);
        return out;
    }

    int Browser::listSize() const { return static_cast<int>(plate->listed.size()); }
    int Browser::firstShown() const { return plate->table->first; }

    void Browser::scrollTo(int first)
    {
        plate->table->first = first;
        plate->table->place();
    }

    void Browser::showFile(const juce::String& name)
    {
        auto& p = *plate;
        for (std::size_t i = 0; i < p.listed.size(); ++i)
            if (const auto* s = p.listed[i]; s != nullptr && s->choice.isUserFile() && s->choice.file == name)
            {
                scrollTo(static_cast<int>(i));
                return;
            }
    }

    int Browser::previewSound() const noexcept { return plate->previewing; }

    juce::Rectangle<float> Browser::plateArea() const
    {
        return juce::Rectangle<float>(static_cast<float>(plate->getWidth()), plate->height).withPosition(plate->getPosition().toFloat()) + getPosition().toFloat();
    }

    std::vector<std::pair<juce::String, float>> Browser::headColumns() const
    {
        const auto& p = *plate;
        // as paintStill letters them: the row's grid from the table's inner left
        const float rowWidth = p.tableArea.getWidth() - 2.0f * edge, left = plateArea().getX() + p.tableArea.getX() + edge;
        const auto c = p.columnsOf(rowWidth);
        std::vector<std::pair<juce::String, float>> out;
        for (const auto& [word, x] : { std::pair<const char*, float> { "Name", c.name }, { "Kind", c.kind }, { "Room", c.room }, { "Made with", c.made },
                                       { "Style", c.style }, { "Family", c.family }, { "Rating", c.rating } })
            if (x >= 0.0f)
                out.emplace_back(word, left + x);
        std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        return out;
    }

    juce::String Browser::says() const
    {
        const auto& p = *plate;
        juce::StringArray out;
        const bool samples = p.tab == Tab::samples;
        const juce::String tabName = samples ? "Samples" : p.tab == Tab::mine ? "My sounds" : "Sounds";
        juce::String head = "browser, tab " + tabName;
        if (p.forCard.has_value())
        {
            const auto plays = p.cardPlays();
            head << ", For " << p.cardName() << ": " << (plays.has_value() ? plays->title() : juce::String("nothing"));
        }
        if (p.searchText.isNotEmpty())
            head << ", searched for \"" << p.searchText << "\"";
        if (samples)
        {
            head << ", Source: " << p.filter[sources];
            head << ", Family: " << (p.filter[families].isEmpty() ? juce::String("All families") : p.filter[families]);
            if (! p.forCard.has_value())
            {
                const auto target = p.sampleTarget();
                head << (target.has_value() ? ", a click goes into " + target->slot.code() + (target->becomesSample ? " (empty: made a Sample)" : "")
                                            : juce::String(", no Sample or Grain card and no empty slot in the layer: a click changes nothing"));
            }
        }
        else
        {
            if (p.tab == Tab::sounds)
                head << ", Room: " << (p.filter[rooms].isEmpty() ? juce::String("All rooms") : p.filter[rooms]);
            head << ", Kind: " << (p.filter[kinds].isEmpty() ? juce::String("All kinds") : p.filter[kinds]);
            head << ", Made with: " << (p.filter[made].isEmpty() ? juce::String("Anything") : p.filter[made]);
        }
        if (! p.forCard.has_value()) // WP14: where a click loads, Whole by default and again after closing
            head << ", Load into: " << (samples ? (model.loadTarget() == 1 ? "B" : "A") : model.loadTarget() < 0 ? "Whole" : model.loadTarget() == 1 ? "B" : "A");
        out.add(head);
        out.add("  layers: " + p.layerLine(0) + "; " + p.layerLine(1));
        if (const auto locks = p.lockWords(); locks.isNotEmpty())
            out.add("  " + locks + " (a load keeps them)");
        if (p.emptyShown)
            out.add("  No saved sounds yet (Show folder)");
        else
        {
            const int shown = rowsInView();
            out.add("  " + juce::String(listSize()) + (samples ? " samples" : " sounds") + "; rows " + juce::String(p.table->first + 1) + " to "
                    + juce::String(p.table->first + shown) + " in view:");
            for (const auto& r : p.table->rows)
                if (r->sound != nullptr)
                    out.add("  " + juce::String(r->cursor ? "> " : "  ") + r->describe().fromFirstOccurrenceOf("row, ", false, false));
        }
        if (p.foot->sampleShown)
            out.add("  in " + p.cardName() + ": " + (p.foot->name.isEmpty() ? juce::String("nothing") : p.foot->name)
                    + (p.foot->key.isNotEmpty() ? ", Rating: " + starWords(p.foot->rating) : juce::String())
                    + (p.previewing >= 0 ? " (another sample in the slot for an audition; this one comes back on Escape or a second play)" : ""));
        else
            out.add("  loaded into layer " + juce::String(p.shownLayer() == 1 ? "B" : "A") + ": "
                    + (p.foot->name.isEmpty() ? juce::String("nothing") : p.foot->name)
                    + (p.foot->key.isNotEmpty() ? ", Rating: " + starWords(p.foot->rating) : juce::String())
                    + (p.previewing >= 0 ? " (another sound in for an audition; this one comes back on Escape or a second play)" : ""));
        const auto* phrase = p.playing != -1 ? p.soundById(p.playing) : nullptr;
        out.add("  phrase playing: " + (phrase != nullptr ? phrase->title() : p.playing != -1 && p.playing == p.foot->sound ? p.foot->name : juce::String("none")));
        const bool edited = synth.dirtyInWork();
        out.add("  top bar: " + synth.nameInWork() + (edited ? " (edited), Revert shown" : ""));
        out.add("  hint line: " + (p.hint.isEmpty() ? juce::String("empty") : p.hint));
        return out.joinIntoString("\n");
    }
}
