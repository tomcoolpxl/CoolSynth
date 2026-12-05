#include "plugin/panel/Browser.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "interface/InterfaceModel.h"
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
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));

        // the dialog
        constexpr float edge = 1.0f, headHeight = 50.0f, padX = 16.0f, padY = 12.0f, footHeight = 50.0f, hintHeight = 26.0f;
        constexpr float headCapTop = 13.0f, capHeight = 26.0f, gap = 8.0f, intoGap = 4.0f, wellWidth = 360.0f;
        constexpr float columnWidth = 168.0f, columnGap = 10.0f, labelHeight = 10.0f, labelGap = 6.0f, tableHeadHeight = 24.0f;
        constexpr float footCapTop = 12.0f;
        // a row
        constexpr float rowPad = 12.0f, cellGap = 10.0f, lensWidth = 14.0f, playWidth = 26.0f;
        constexpr float kindWidth = 110.0f, roomWidth = 110.0f, madeWidth = 120.0f, ratingWidth = 80.0f;
        constexpr float playCapTop = 4.0f, playCapHeight = 20.0f, rowMiddle = 13.5f, pillTop = 5.0f, pillHeight = 17.0f, pillGap = 4.0f;
        // the glyphs, in em of their font size
        constexpr float playInkLeft = 0.065f, playInkWidth = 0.745f, playInkHeight = 0.835f, playAdvance = 0.861f;
        constexpr float stopInk = 0.46f, stopAdvance = 0.604f;
        constexpr float starInkLeft = 0.005f, starInkWidth = 0.8225f, starAdvance = 0.833f;
        constexpr float rowStarEm = 11.0f, rowStarSpacing = 1.0f, footStarEm = 13.0f, footStarSpacing = 2.0f;
        constexpr float rowPlayEm = 8.0f, rowPlayPad = 6.0f, footPlayEm = 10.0f, footPlayPad = 8.0f;
        // the empty My sounds (the browser page's .empty: the big line, the silk line, the cap, 10 apart)
        constexpr float emptyBig = 13.0f, emptySilk = 9.5f, emptyGap = 10.0f;

        constexpr int kinds = 1, rooms = 0, made = 2; // the filter columns

        juce::Font bigFont() { return kit::cssFont(kit::Face::labelBold, 13.0f, 0.06f); } // .empty .big

        /** A cap's width as the drawing's .cap2: its 1 px edges, 11 each side, a lens 7 and 7 after it, on a whole pixel. */
        float capWidth(const juce::String& text, bool lens)
        {
            return std::ceil(2.0f * edge + 22.0f + (lens ? 14.0f : 0.0f) + widthOf(type::cap(), text.toUpperCase()));
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** The stars' orange: --gen, and on silver --gen-a (the SILVER string of coolsynth-etched-arcs.html, #b5500a). */
        juce::Colour starColour(const kit::Skin& skin) { return skin.colours.light ? juce::Colour(0xffb5500a) : skin.colours.source; }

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

        /** A sound as the browser lists it. */
        struct Sound
        {
            int id = -1; // as InterfaceModel's: a factory sound's index, a saved one's from mySoundBase
            juce::String name, room, kind;
            juce::StringArray pills;
            juce::File file; // a saved sound's

            [[nodiscard]] bool mine() const { return file != juce::File(); }
            [[nodiscard]] juce::String ratingKey() const { return mine() ? Ratings::mineKey(name) : Ratings::factoryKey(room, name); }
        };

        /** The factory's sounds in bank order, made once. */
        const std::vector<Sound>& factorySounds()
        {
            static const std::vector<Sound> all = []
            {
                std::vector<Sound> out;
                for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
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

        /** The bank's rooms in its order (15 since Atelier came, D428). */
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
            static const juce::StringArray names { "VA", "FM", "WT", "Sample", "Grain", "Physical", "Chip", "TB-303", "808", "Kick", "Noise", "Filter" };
            return names;
        }

        /** A row's columns, from its left (.bt's grid): Room only on Sounds. */
        struct Columns
        {
            float lens = 0.0f, play = 0.0f, name = 0.0f, nameWidth = 0.0f, kind = 0.0f, room = -1.0f, made = 0.0f, rating = 0.0f;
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

            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                    juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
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
    class Browser::FilterRow final : public juce::Component, public Clickable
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
            rows.push_back(std::make_unique<FilterRow>(*this, all, juce::String()));
            for (const auto& v : values)
                rows.push_back(std::make_unique<FilterRow>(*this, v, v));
            rows.back()->last = true;
            for (auto& r : rows)
                addChildComponent(*r);
        }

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
            for (auto& r : rows)
                if (r->chosen != (r->value == value))
                {
                    r->chosen = r->value == value;
                    r->repaint();
                }
        }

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
        const int index; // rooms, kinds or made
        std::vector<std::unique_ptr<FilterRow>> rows;
        int first = 0;
        float wheelSum = 0.0f;
    };

    /** A row of the table (.bt): the cursor's row lit (.bt.is) with its lens; the play button, lit while its phrase
        plays (D412); the name, kind, room, pills and stars. Pooled: a row in view shows whichever sound the scroll puts
        there, and is never deleted. */
    class Browser::TableRow final : public juce::Component, public Clickable
    {
    public:
        TableRow(Plate& p, int s) : plate(p), slot(s), menuSpot(false)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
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

        Plate& plate;
        const int slot;
        const Sound* sound = nullptr;
        int at = -1; // its place in the list
        int rating = 0;
        bool cursor = false, lit = false, last = false;
        Spot play, menuSpot;
        std::array<std::unique_ptr<Spot>, Ratings::maxStars> starSpots;
    };

    /** The table's rows inside its list's edge, under its head row. */
    class Browser::Table final : public juce::Component
    {
    public:
        explicit Table(Plate& p) : plate(p) { setMouseClickGrabsKeyboardFocus(false); }

        [[nodiscard]] int wholeRows() const { return juce::jmax(1, static_cast<int>(static_cast<float>(getHeight()) / rowHeight)); }
        void place();
        void resized() override { place(); }
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void paintOverChildren(juce::Graphics&) override;

        Plate& plate;
        std::vector<std::unique_ptr<TableRow>> rows;
        int first = 0;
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
            nameSpot.setMouseCursor(juce::MouseCursor::NormalCursor);
            addChildComponent(nameSpot);
            addChildComponent(stop);
            for (auto& s : stars)
            {
                s = std::make_unique<Spot>();
                addChildComponent(*s);
            }
        }

        void update();
        void paint(juce::Graphics&) override;

        Plate& plate;
        Spot nameSpot, stop;
        std::array<std::unique_ptr<Spot>, Ratings::maxStars> stars;
        juce::String name;   // the loaded sound's, empty: none
        int sound = -1, rating = 0;
        bool lit = false;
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
              tabSamples(skin(), repaints(), "Samples", false), intoA(skin(), repaints(), "A", true), intoB(skin(), repaints(), "B", true),
              close(skin(), repaints(), "Close", false), undo(skin(), repaints(), "Undo", false), clear(skin(), repaints(), "Clear layer A", false),
              showFolder(skin(), repaints(), "Show folder", false),
              hintLine(repaints(), [this] { return hint; }, [this](juce::Graphics& g, const juce::String& t)
              {
                  // the panel's hint line's look (D430): the hint lettering in the dim ink, on its own middle
                  const auto font = type::hint();
                  letter(g, font, skin().colours.dim, HintLine::fitted(t, font, static_cast<float>(hintLine.getWidth())), 0.0f,
                         static_cast<float>(hintLine.getHeight()) * 0.5f, static_cast<float>(hintLine.getWidth()));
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
            field.onEscapeKey = [this] { owner.hide(); };

            tabSounds.onClick = [this] { chooseTab(Tab::sounds); };
            tabMine.onClick = [this] { chooseTab(Tab::mine); };
            // tabSamples: the Samples tab is chunk 11's; its cap is in the head as the page draws it
            tabSounds.setHelpText("Sounds" + dot + "click");
            tabMine.setHelpText("My sounds" + dot + "click");
            tabSamples.setHelpText("Samples" + dot + "click");
            intoA.lit = [this] { return model.loadLayer() == 0; };
            intoB.lit = [this] { return model.loadLayer() == 1; };
            intoA.onClick = [this] { setInto(0); };
            intoB.onClick = [this] { setInto(1); };
            intoA.setHelpText("Into layer A" + dot + "click");
            intoB.setHelpText("Into layer B" + dot + "click");
            close.onClick = [this] { owner.hide(); };
            close.setHelpText("Close" + dot + "click" + dot + "Esc");
            undo.onClick = [this]
            {
                endPreview();
                synth.restoreEditRecall(); // the edit back, as the list's Undo row (D225)
                changed();
            };
            clear.onClick = [this]
            {
                endPreview();
                model.clearLayer(model.loadLayer()); // as the list's "Clear layer" row (D194, D404)
                changed();
            };
            showFolder.onClick = [this] { if (owner.actions.showFolder) owner.actions.showFolder(); };
            showFolder.setHelpText("Show folder" + dot + "click");

            filters[rooms] = std::make_unique<FilterColumn>(*this, rooms, "All rooms", factoryRooms());
            filters[kinds] = std::make_unique<FilterColumn>(*this, kinds, "All kinds", coolsynth::presets::soundKinds());
            filters[made] = std::make_unique<FilterColumn>(*this, made, "Anything", madeWithNames());
            table = std::make_unique<Table>(*this);
            foot = std::make_unique<Foot>(*this);

            for (auto* b : { &tabSounds, &tabMine, &tabSamples, &intoA, &intoB, &close })
                addAndMakeVisible(*b);
            addAndMakeVisible(field);
            for (auto& f : filters)
                addChildComponent(*f);
            addAndMakeVisible(*table);
            addAndMakeVisible(*foot);
            addChildComponent(undo);
            addAndMakeVisible(clear);
            addChildComponent(showFolder);
            addAndMakeVisible(hintLine);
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
                }
                if (model.soundFillsBothLayers(s.id))
                    s.pills.insert(0, "A+B"); // as the page draws a saved sound of both layers
                mine.push_back(std::move(s));
            }
            return true;
        }

        [[nodiscard]] const std::vector<Sound>& source() const { return tab == Tab::mine ? mine : factorySounds(); }

        [[nodiscard]] const Sound* soundById(int id) const
        {
            if (id < 0)
                return nullptr;
            if (Model::soundIsMine(id))
            {
                for (const auto& s : mine)
                    if (s.id == id)
                        return &s;
                return nullptr;
            }
            const auto& all = factorySounds();
            return id < static_cast<int>(all.size()) ? &all[static_cast<std::size_t>(id)] : nullptr;
        }

        /** The sound the Into layer plays (InterfaceModel's id), -1 for none or one the bank does not have. */
        [[nodiscard]] int loadedSound() const
        {
            const auto& s = synth.layerSound(model.loadLayer());
            if (s.mySound != juce::File())
            {
                for (const auto& m : mine)
                    if (m.file == s.mySound)
                        return m.id;
                return -1;
            }
            return s.program;
        }

        [[nodiscard]] bool passes(const Sound& s) const
        {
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

        /** A click on a row, the arrow keys: the sound into the Into layer, as in the list (D389, D415). */
        void load(int id)
        {
            endPreview(); // the sound in work back first, so the load keeps it for Undo as any load does (D225)
            model.loadSoundInto(id, model.loadLayer());
            changed();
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
            if (to == now)
                return;
            load(listed[static_cast<std::size_t>(to)]->id);
            keepInView(to);
        }

        /** A row's play button (D390, D412): the sound loaded for a preview and its kind's phrase; on the sound the
            layer plays already, the phrase alone; while it plays, a stop. */
        void playRow(const Sound& s)
        {
            if (playing == s.id)
            {
                if (owner.actions.stopPhrase)
                    owner.actions.stopPhrase();
                return;
            }
            if (s.id == previewing || (previewing < 0 && s.id == loadedSound()))
            {
                if (owner.actions.playPhrase)
                    owner.actions.playPhrase(s.kind);
            }
            else if (owner.actions.preview)
            {
                owner.actions.preview(s.id, s.kind); // the processor keeps the sound in work once and loads this one
                previewing = s.id;
            }
            phraseOf = s.id;
            owner.lookAgain();
        }

        /** The foot's button: the loaded sound's phrase, or a stop while it plays. */
        void playLoaded()
        {
            const int id = loadedSound();
            if (playing >= 0 && playing == id)
            {
                if (owner.actions.stopPhrase)
                    owner.actions.stopPhrase();
                return;
            }
            if (owner.actions.playPhrase)
                owner.actions.playPhrase(synth.soundKind());
            phraseOf = id;
        }

        /** A click on star `k` (1 to 5) of a sound: those stars, or none on the stars it has (D412, D415). */
        void rate(const Sound& s, int k)
        {
            const auto key = s.ratingKey();
            (void) Ratings::setStars(key, Ratings::afterClick(Ratings::stars(key), k));
            table->place();
            foot->update();
        }

        void setInto(int layer)
        {
            endPreview();
            model.setLoadLayer(layer);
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
        }

        void chooseFilter(int column, const juce::String& value)
        {
            endPreview();
            filter[column] = value;
            filters[static_cast<std::size_t>(column)]->choose(value);
            table->first = 0;
            relist();
            keepInView(cursorRow());
        }

        void chooseTab(Tab t)
        {
            if (t == Tab::samples || t == tab)
                return; // Samples: chunk 11
            endPreview();
            tab = t;
            table->first = 0;
            layOut();
            relist();
            keepInView(cursorRow());
            namePartsIfShown();
        }

        /** The list's row menu (chunk 6) on a row, without "Back" (D415): opened 16 after the name's end, on the row's
            middle, as the list's. */
        void openMenu(TableRow& row)
        {
            if (row.sound == nullptr)
                return;
            auto* board = findParentComponentOfClass<Board>();
            if (board == nullptr)
                return;
            const int sound = row.sound->id;
            const bool mine = Model::soundIsMine(sound), both = model.soundFillsBothLayers(sound);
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
            column.items = { item("Load into layer A", 1, ! both), item("Load into layer B", 2, ! both), rule,
                             item("Rename" + ellipsis, 3, mine), item("Delete" + ellipsis, 4, mine), item("Show in folder", 5, mine) };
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
                    default: return; // closed, nothing picked
                }
                plate.changed();
            });
        }

        // ---- The layout ----

        [[nodiscard]] std::vector<int> shownColumns() const
        {
            return tab == Tab::sounds ? std::vector<int> { rooms, kinds, made } : std::vector<int> { kinds, made };
        }

        void layOut()
        {
            const float w = static_cast<float>(getWidth()), h = height;
            // the head: the tabs, the search, then at the right "Into" A B and Close
            float x = edge + padX;
            for (auto* b : { &tabSounds, &tabMine, &tabSamples })
            {
                const float cw = capWidth(b->text(), false);
                capAreas[b] = { x, headCapTop, cw, capHeight };
                x += cw + gap;
            }
            wellArea = { x, headCapTop, wellWidth, capHeight };
            const float closeWidth = capWidth(close.text(), false);
            capAreas[&close] = { w - edge - padX - closeWidth, headCapTop, closeWidth, capHeight };
            capAreas[&intoB] = { capAreas[&close].getX() - gap - capWidth("B", true), headCapTop, capWidth("B", true), capHeight };
            capAreas[&intoA] = { capAreas[&intoB].getX() - intoGap - capWidth("A", true), headCapTop, capWidth("A", true), capHeight };
            intoX = capAreas[&intoA].getX() - intoGap - widthOf(type::silk(), "INTO");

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
            tableArea = { x, listTop, w - edge - padX - x, contentBottom - listTop };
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

            for (auto* b : { &tabSounds, &tabMine, &tabSamples, &intoA, &intoB, &close, &showFolder })
                b->setBounds(whole(capAreas[b]));
            search->setBounds(whole(wellArea.reduced(edge)));
            remake();
        }

        /** Undo and Clear at the foot's right, Clear last (D417); Undo only while an edit is kept (D225). */
        void layOutFoot()
        {
            const float w = static_cast<float>(getWidth());
            const float top = height - edge - footHeight + footCapTop;
            undoShown = synth.hasEditRecall();
            undo.setText("Undo: back to " + synth.editRecallName() + " (edited)");
            clear.setText("Clear layer " + juce::String(model.loadLayer() == 1 ? "B" : "A"));
            undo.setHelpText(undo.text() + dot + "click");
            clear.setHelpText(clear.text() + dot + "click");
            const float clearWidth = capWidth(clear.text(), false), undoWidth = capWidth(undo.text(), false);
            capAreas[&clear] = { w - edge - padX - clearWidth, top, clearWidth, capHeight };
            capAreas[&undo] = { capAreas[&clear].getX() - gap - undoWidth, top, undoWidth, capHeight };
            clear.setBounds(whole(capAreas[&clear]));
            undo.setBounds(whole(capAreas[&undo]));
            undo.setVisible(undoShown);
            shownUndo = undoShown ? undo.text() : juce::String();
            shownClear = clear.text();
        }

        // ---- Painting ----

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            const float w = static_cast<float>(getWidth()), h = height;
            // the dialog on the browser's own ground (--bg), the dialogs' edge (D421)
            kit::drawFloatingBox(g, skin(), { 0.0f, 0.0f, w, h }, p.panel);
            // the head
            const float headMiddle = headCapTop + capHeight * 0.5f;
            for (auto* b : { &tabSounds, &tabMine, &tabSamples })
            {
                const bool hot = (b == &tabSounds && tab == Tab::sounds) || (b == &tabMine && tab == Tab::mine);
                const auto area = capAreas[b];
                if (hot) // .cap2.hot: the chosen tab, orange
                {
                    kit::drawCap(g, skin(), area, true);
                    letterCaps(g, type::cap(), p.hotInk, b->text().toUpperCase(), area.getX() + edge + 11.0f, area.getCentreY());
                }
                else
                    b->paintStill(g, area);
            }
            kit::drawWell(g, skin(), wellArea);
            letterCaps(g, type::silk(), p.dim, "INTO", intoX, headMiddle);
            for (auto* b : { &intoA, &intoB, &close })
                b->paintStill(g, capAreas[b]);
            g.setColour(p.line);
            g.fillRect(edge, edge + headHeight - 1.0f, w - 2.0f * edge, 1.0f); // .bh's rule

            // the filter columns: their labels and lists
            static const juce::StringArray labels { "ROOM", "KIND", "MADE WITH" };
            for (const auto& f : filterAreas)
            {
                letterCaps(g, type::silk(), p.dim, labels[f.column], f.labelX, labelMiddle);
                kit::drawPlate(g, skin(), f.area, false);
            }
            // the table: its label, its list, its head row
            letterCaps(g, type::silk(), p.dim, "SOUNDS", tableArea.getX(), labelMiddle);
            kit::drawPlate(g, skin(), tableArea, false);
            const float rowWidth = tableArea.getWidth() - 2.0f * edge, left = tableArea.getX() + edge;
            const float headTop = tableArea.getY() + edge;
            const auto c = columnsFor(rowWidth, tab == Tab::sounds);
            const float headMiddleRow = headTop + (tableHeadHeight - 1.0f) * 0.5f;
            letterCaps(g, type::silk(), p.dim, "NAME", left + c.name, headMiddleRow);
            letterCaps(g, type::silk(), p.dim, "KIND", left + c.kind, headMiddleRow);
            if (c.room >= 0.0f)
                letterCaps(g, type::silk(), p.dim, "ROOM", left + c.room, headMiddleRow);
            letterCaps(g, type::silk(), p.dim, "MADE WITH", left + c.made, headMiddleRow);
            letterCaps(g, type::silk(), p.dim, "RATING", left + c.rating, headMiddleRow);
            g.setColour(p.line);
            g.fillRect(left, headTop + tableHeadHeight - 1.0f, rowWidth, 1.0f);
            if (emptyShown)
            {
                // the browser page's My sounds empty
                letterCaps(g, bigFont(), p.ink, "No saved sounds yet", tableArea.getX(), emptyTop + emptyBig * 0.5f, tableArea.getWidth(),
                           juce::Justification::horizontallyCentred);
                letterCaps(g, type::silk(), p.dim, juce::String(juce::CharPointer_UTF8("SAVE SOUNDS WITH PREFS \xe2\x80\xba SAVE SOUND\xe2\x80\xa6")),
                           tableArea.getX(), emptyTop + emptyBig + emptyGap + emptySilk * 0.5f, tableArea.getWidth(), juce::Justification::horizontallyCentred);
                showFolder.paintStill(g, capAreas[&showFolder]);
            }
            // the hint line's rule (D430); the foot has none of its own under it
            g.setColour(p.line);
            g.fillRect(edge, hintTop, w - 2.0f * edge, 1.0f);
            if (undoShown)
                undo.paintStill(g, capAreas[&undo]);
            clear.paintStill(g, capAreas[&clear]);
        }

        // ---- On a frame ----

        void poll() override
        {
            intoA.refresh();
            intoB.refresh();
            const int now = owner.actions.phrasePlaying && owner.actions.phrasePlaying() ? phraseOf : -1;
            if (now != playing)
            {
                playing = now;
                table->place();
                foot->update();
            }
            if (hovered != nullptr)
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
            add("browser.tab.samples", tabSamples, [] { return juce::String("tab, Samples (WP10 chunk 11: not yet)"); });
            add("browser.search", *search, [this] { return "text field, " + (search->isEmpty() ? juce::String("empty") : "\"" + search->getText() + "\""); });
            add("browser.intoA", intoA, [this] { return juce::String("button, a single-layer sound loads into layer A: ") + (intoA.isLit() ? "lit" : "unlit"); });
            add("browser.intoB", intoB, [this] { return juce::String("button, a single-layer sound loads into layer B: ") + (intoB.isLit() ? "lit" : "unlit"); });
            static const juce::StringArray prefixes { "browser.room.", "browser.kind.", "browser.madeWith." };
            for (int c : shownColumns())
                for (auto& r : filters[static_cast<std::size_t>(c)]->rows)
                {
                    auto* row = r.get();
                    add(prefixes[c] + row->text, *row, [row]
                    {
                        return "filter row, " + row->text + (row->chosen ? " (chosen)" : "") + (row->isVisible() ? "" : " (scrolled out of view)");
                    });
                }
            for (auto& r : table->rows)
            {
                auto* row = r.get();
                const auto base = "browser.row." + juce::String(row->slot + 1);
                add(base, *row, [row] { return row->describe(); });
                add(base + ".play", row->play, [this, row]
                {
                    if (row->sound == nullptr)
                        return juce::String("no row");
                    return "button, " + juce::String(row->lit ? "stop (lit): " : "play: ") + "Preview: " + row->sound->name;
                });
                for (int k = 0; k < Ratings::maxStars; ++k)
                    add(base + ".star." + juce::String(k + 1), *row->starSpots[static_cast<std::size_t>(k)], [row, k]
                    {
                        return row->sound == nullptr ? juce::String("no row")
                                                     : "star " + juce::String(k + 1) + (k < row->rating ? ", lit" : ", unlit") + " (Rating: " + starWords(row->rating) + ")";
                    });
                add(base + ".menu", row->menuSpot, [row]
                {
                    return row->sound == nullptr ? juce::String("no row")
                                                 : "row menu of \"" + row->sound->name + "\", closed (a click opens it, as a right-click on the row does)";
                });
            }
            add("browser.foot.stop", foot->stop, [this]
            {
                return foot->name.isEmpty() ? juce::String("no sound loaded")
                                            : "button, " + juce::String(foot->lit ? "stop (lit): " : "play: ") + "Preview: " + foot->name;
            });
            for (int k = 0; k < Ratings::maxStars; ++k)
                add("browser.foot.star." + juce::String(k + 1), *foot->stars[static_cast<std::size_t>(k)], [this, k]
                {
                    return "star " + juce::String(k + 1) + (k < foot->rating ? ", lit" : ", unlit") + " (Rating: " + starWords(foot->rating) + ")";
                });
            if (undoShown)
                add("browser.undo", undo, [this] { return "button, " + undo.text(); });
            add("browser.clear", clear, [this] { return "button, " + clear.text(); });
            add("browser.hint", hintLine, [this] { return "hint line, " + (hint.isEmpty() ? juce::String("empty") : "\"" + hint + "\""); });
            if (emptyShown)
                add("browser.showFolder", showFolder, [] { return juce::String("button, Show folder"); });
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
        CapButton tabSounds, tabMine, tabSamples, intoA, intoB, close, undo, clear, showFolder;
        std::unique_ptr<SearchField> search;
        std::array<std::unique_ptr<FilterColumn>, 3> filters;
        std::unique_ptr<Table> table;
        std::unique_ptr<Foot> foot;
        Readout hintLine;

        Tab tab = Tab::sounds;
        std::array<juce::String, 3> filter; // the chosen rows' words; empty: the "All" row
        juce::String searchText;
        std::vector<Sound> mine;
        juce::Array<juce::File> mineFiles { juce::File("?") }; // never a real list: the first read reads
        std::vector<const Sound*> listed;
        int previewing = -1; // the sound a preview loaded
        int phraseOf = -1;   // the sound whose phrase was asked for last
        int playing = -1;    // the sound whose phrase plays now, as last polled
        juce::Component::SafePointer<juce::Component> hovered;
        juce::String hint;
        std::vector<juce::Component*> named;

        struct FilterArea
        {
            int column;
            juce::Rectangle<float> area;
            float labelX;
        };
        std::vector<FilterArea> filterAreas;
        std::map<const CapButton*, juce::Rectangle<float>> capAreas;
        juce::Rectangle<float> wellArea, tableArea;
        float height = 580.0f, intoX = 0.0f, hintTop = 0.0f, labelMiddle = 0.0f, emptyTop = 0.0f;
        bool undoShown = false, emptyShown = false;
        juce::String shownUndo, shownClear;
    };

    // ---- The parts' work ---------------------------------------------------------------------------------------------

    bool Browser::SearchField::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
        {
            plate.moveCursor(key == juce::KeyPress::upKey ? -1 : 1);
            return true;
        }
        return juce::TextEditor::keyPressed(key);
    }

    void Browser::FilterRow::click() { column.plate.chooseFilter(column.index, value); }

    void Browser::FilterRow::paint(juce::Graphics& g)
    {
        const auto& skin = column.plate.skin();
        const auto& p = skin.colours;
        const float w = static_cast<float>(getWidth());
        if (chosen)
        {
            g.setColour(p.selection);
            g.fillRect(0.0f, 0.0f, w, rowHeight);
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
        // the table's thumb (.thumb: 3 in from the right, 4 wide, 4 from the ends, at least 20 long, --dash)
        const float h = static_cast<float>(getHeight()), total = rowHeight * static_cast<float>(rows.size());
        if (total <= h + 1.0f)
            return;
        const float top = 4.0f + (h - 8.0f) * rowHeight * static_cast<float>(first) / total;
        const float length = juce::jmax(20.0f, (h - 8.0f) * h / total);
        g.setColour(plate.skin().colours.dash);
        g.fillRoundedRectangle(static_cast<float>(getWidth()) - 3.0f - 4.0f, top, 4.0f, length, 2.0f);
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
        last = listIndex == static_cast<int>(plate.listed.size()) - 1;
        setTitle(s->name);
        updateWords();
        resized();
        repaint();
    }

    void Browser::TableRow::updateWords()
    {
        if (sound == nullptr)
            return;
        const auto& n = sound->name;
        // a sound's row keeps its own tab's line in either browser (D442)
        setHelpText(n + dot + "click: load" + dot + "double-click: load and close" + dot + "right-click: menu");
        play.setHelpText("Preview: " + n + dot + (lit ? "click: stop" : "click: play"));
        for (int k = 0; k < Ratings::maxStars; ++k)
            starSpots[static_cast<std::size_t>(k)]->setHelpText(n + dot + "Rating: " + starWords(rating) + dot + "click: "
                                                                + (k + 1 == rating ? juce::String("clear") : starWords(k + 1)));
        const auto* s = sound;
        auto& p = plate;
        play.onClick = [&p, s] { p.playRow(*s); };
        for (int k = 0; k < Ratings::maxStars; ++k)
            starSpots[static_cast<std::size_t>(k)]->onClick = [&p, s, k] { p.rate(*s, k + 1); };
        menuSpot.onClick = [this] { plate.openMenu(*this); };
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
        if (sound->id != plate.loadedSound() || plate.previewing >= 0)
            plate.load(sound->id);
        plate.owner.hide(); // load and close (D415)
    }

    void Browser::TableRow::resized()
    {
        const auto c = columnsFor(static_cast<float>(getWidth()), plate.tab == Tab::sounds);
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
        const auto c = columnsFor(static_cast<float>(getWidth()), plate.tab == Tab::sounds);
        return c.name + (sound == nullptr ? 0.0f : juce::jmin(widthOf(type::item(), sound->name), c.nameWidth));
    }

    juce::String Browser::TableRow::describe() const
    {
        if (sound == nullptr)
            return "no row";
        juce::String s = "row, " + sound->name + ", " + (sound->kind.isEmpty() ? juce::String("no kind") : sound->kind);
        if (! sound->mine())
            s << ", " << sound->room;
        s << ", [" << sound->pills.joinIntoString(", ") << "], Rating: " << starWords(rating);
        if (cursor)
            s << " (the cursor, loaded)";
        if (sound->id == plate.previewing)
            s << " (loaded for a preview)";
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
        const auto c = columnsFor(w, plate.tab == Tab::sounds);
        if (cursor) // .bt.is
        {
            g.setColour(p.selection);
            g.fillRect(0.0f, 0.0f, w, rowHeight);
        }
        if (! last) // .bt's line, none under the list's last
        {
            g.setColour(p.line);
            g.fillRect(0.0f, rowHeight - 1.0f, w, 1.0f);
        }
        kit::drawLens(g, skin, { c.lens + 3.5f, rowMiddle }, cursor);
        // the play button (.cap2.sq.play: 20 high, padding 0 6, 8 px), lit while its phrase plays (.hot)
        const juce::Rectangle<float> cap { c.play, playCapTop, playWidth, playCapHeight };
        kit::drawCap(g, skin, cap, lit);
        drawPlayGlyph(g, lit ? p.hotInk : p.capInk, cap.getX() + edge + rowPlayPad, cap.getCentreY(), rowPlayEm, lit);
        {
            juce::Graphics::ScopedSaveState keep(g);
            g.reduceClipRegion(whole({ c.name, 0.0f, c.nameWidth, rowHeight }));
            letterCaps(g, type::item(), p.ink, sound->name, c.name, rowMiddle);
        }
        letterCaps(g, type::itemKind(), p.dim, sound->kind.toUpperCase(), c.kind, rowMiddle);
        if (c.room >= 0.0f)
            letterCaps(g, type::itemKind(), p.dim, sound->room.toUpperCase(), c.room, rowMiddle);
        for (const auto& [text, box] : placePills(sound->pills, c.made))
        {
            g.setColour(p.dash);
            g.drawRoundedRectangle(box.reduced(0.5f), 1.5f, 1.0f);
            letterCaps(g, type::engine(), p.dim, text, box.getX() + edge + 4.0f, box.getCentreY());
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
        first = juce::jlimit(0, juce::jmax(0, n - whole), first);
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
        plate.owner.pointTo(plate.hovered.getComponent()); // another sound under the pointer: a preview's row is left
    }

    void Browser::Table::paintOverChildren(juce::Graphics& g)
    {
        // .thumb: 3 in from the right, 4 wide, from 4 under the head to 4 above the end, at least 20 long, --dash
        const float h = static_cast<float>(getHeight()), total = rowHeight * static_cast<float>(plate.listed.size());
        if (total <= h + 1.0f)
            return;
        const float top = 4.0f + (h - 8.0f) * rowHeight * static_cast<float>(first) / total;
        const float length = juce::jmax(20.0f, (h - 8.0f) * h / total);
        g.setColour(plate.skin().colours.dash);
        g.fillRoundedRectangle(static_cast<float>(getWidth()) - 3.0f - 4.0f, top, 4.0f, length, 2.0f);
    }

    // the foot

    void Browser::Foot::update()
    {
        const int id = plate.loadedSound();
        const auto* s = plate.soundById(id);
        const auto newName = plate.synth.layerSound(plate.model.loadLayer()).name;
        const int newRating = s != nullptr ? Ratings::stars(s->ratingKey()) : 0;
        const bool newLit = plate.playing >= 0 && plate.playing == id;
        if (newName == name && id == sound && newRating == rating && newLit == lit)
            return;
        name = newName;
        sound = id;
        rating = newRating;
        lit = newLit;
        const float middle = footHeight * 0.5f, x = edge + padX;
        const float nameWidth = name.isEmpty() ? 0.0f : widthOf(type::silk(), name.toUpperCase());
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
            spot.setVisible(shown && s != nullptr);
            spot.setBounds(whole({ starsX + pitch * static_cast<float>(k), middle - 10.0f, pitch, 20.0f }));
        }
        // the words: as the top bar's name (D412: the foot holds the loaded sound in full)
        const auto shownName = plate.synth.getPatchName() + (plate.synth.isPatchDirty() ? " (edited)" : "");
        nameSpot.setHelpText("Sound: " + shownName);
        stop.setHelpText("Preview: " + name + dot + (lit ? "click: stop" : "click: play"));
        stop.onClick = [this] { plate.playLoaded(); };
        for (int k = 0; k < Ratings::maxStars; ++k)
        {
            stars[static_cast<std::size_t>(k)]->setHelpText(name + dot + "Rating: " + starWords(rating) + dot + "click: "
                                                            + (k + 1 == rating ? juce::String("clear") : starWords(k + 1)));
            stars[static_cast<std::size_t>(k)]->onClick = [this, k]
            {
                if (const auto* loaded = plate.soundById(sound))
                    plate.rate(*loaded, k + 1);
            };
        }
        repaint();
    }

    void Browser::Foot::paint(juce::Graphics& g)
    {
        if (name.isEmpty())
            return;
        const auto& skin = plate.skin();
        const auto& p = skin.colours;
        const float middle = footHeight * 0.5f;
        letterCaps(g, type::silk(), p.ink, name.toUpperCase(), edge + padX, middle); // .silk.ink
        const juce::Rectangle<float> cap { capX, footCapTop, capW, capHeight };
        kit::drawCap(g, skin, cap, lit);
        drawPlayGlyph(g, lit ? p.hotInk : p.capInk, cap.getX() + edge + footPlayPad, cap.getCentreY(), footPlayEm, lit);
        if (plate.soundById(sound) == nullptr)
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
        grabKeyboardFocus();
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
        plate->layOut();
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
        if (plate->readMine())
            plate->relist();
        else
            plate->table->place(); // the cursor, a rating, a lit play button
        plate->foot->update();
        // Undo and Clear follow the kept edit and the Into layer
        const auto undoNow = synth.hasEditRecall() ? "Undo: back to " + synth.editRecallName() + " (edited)" : juce::String();
        const auto clearNow = "Clear layer " + juce::String(model.loadLayer() == 1 ? "B" : "A");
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
            hide();
            return true;
        }
        if (key == juce::KeyPress::returnKey)
        {
            plate->pressEnter(); // the cursor's sound is loaded already: Enter closes (D415)
            return true;
        }
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
        {
            plate->moveCursor(key == juce::KeyPress::upKey ? -1 : 1);
            return true;
        }
        if (key == juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0) || key == juce::KeyPress('F', juce::ModifierKeys::commandModifier, 0))
        {
            focusSearch(); // Ctrl+F reaches the browser's search while it is open (D429)
            return true;
        }
        return false;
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
        if (juce::isPositiveAndBelow(column, 3))
            plate->chooseFilter(column, value);
    }

    juce::String Browser::hintText() const { return plate->hint; }

    void Browser::pointTo(juce::Component* c)
    {
        auto& p = *plate;
        p.hovered = c;
        p.hint = p.helpTextOf(c);
        (void) p.hintLine.refresh();
        // the preview ends when the pointer leaves its row (D390, the lead's answer)
        if (p.previewing >= 0)
        {
            const TableRow* row = c == nullptr ? nullptr : dynamic_cast<const TableRow*>(c);
            if (row == nullptr && c != nullptr)
                row = c->findParentComponentOfClass<TableRow>();
            if (row == nullptr || row->sound == nullptr || row->sound->id != p.previewing)
                p.endPreview();
        }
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

    int Browser::previewSound() const noexcept { return plate->previewing; }

    juce::Rectangle<float> Browser::plateArea() const
    {
        return juce::Rectangle<float>(static_cast<float>(plate->getWidth()), plate->height).withPosition(plate->getPosition().toFloat()) + getPosition().toFloat();
    }

    juce::String Browser::says() const
    {
        const auto& p = *plate;
        juce::StringArray out;
        const juce::String tabName = p.tab == Tab::mine ? "My sounds" : "Sounds";
        juce::String head = "browser, tab " + tabName;
        if (p.searchText.isNotEmpty())
            head << ", searched for \"" << p.searchText << "\"";
        if (p.tab == Tab::sounds)
            head << ", Room: " << (p.filter[rooms].isEmpty() ? juce::String("All rooms") : p.filter[rooms]);
        head << ", Kind: " << (p.filter[kinds].isEmpty() ? juce::String("All kinds") : p.filter[kinds]);
        head << ", Made with: " << (p.filter[made].isEmpty() ? juce::String("Anything") : p.filter[made]);
        out.add(head);
        if (p.emptyShown)
            out.add("  No saved sounds yet (Show folder)");
        else
        {
            const int shown = rowsInView();
            out.add("  " + juce::String(listSize()) + " sounds; rows " + juce::String(p.table->first + 1) + " to "
                    + juce::String(p.table->first + shown) + " in view:");
            for (const auto& r : p.table->rows)
                if (r->sound != nullptr)
                    out.add("  " + juce::String(r->cursor ? "> " : "  ") + r->describe().fromFirstOccurrenceOf("row, ", false, false));
        }
        const auto* loaded = p.soundById(p.loadedSound());
        out.add("  loaded into layer " + juce::String(model.loadLayer() == 1 ? "B" : "A") + ": "
                + (p.foot->name.isEmpty() ? juce::String("nothing") : p.foot->name)
                + (loaded != nullptr ? ", Rating: " + starWords(p.foot->rating) : juce::String())
                + (p.previewing >= 0 ? " (loaded for a preview; the sound in work comes back when the pointer leaves its row)" : ""));
        out.add("  phrase playing: " + (p.playing >= 0 && p.soundById(p.playing) != nullptr ? p.soundById(p.playing)->name : juce::String("none")));
        const bool edited = synth.isPatchDirty();
        out.add("  top bar: " + synth.getPatchName() + (edited ? " (edited), Revert shown" : ""));
        out.add("  hint line: " + (p.hint.isEmpty() ? juce::String("empty") : p.hint));
        return out.joinIntoString("\n");
    }
}
