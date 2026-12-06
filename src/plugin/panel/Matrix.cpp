#include "plugin/panel/Matrix.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Menu.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

/*
    Layout: coolsynth-etched-window.html, states "Matrix, list" and "Matrix, grid", width 1280, measured with one CSS
    pixel on one device pixel (build/wp05-measure/). The section lies under the editor's tab row, from the drawing's
    360.34 (here 360, 0.34 higher as everything under the knobs); in its own coordinates the List and Grid buttons,
    the column heads, the groups and the rows (32 high, the drawing's grid of columns 160 290 20 1fr 170 76 30 with
    gaps of 12 and 10 in), and the grid's pin board are where the drawing has them. It is as tall as the layer tab
    (D377), so the list scrolls where the drawing's 13 rows would have made it end.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using Kind = coolsynth::ui::RoutingRow::Kind;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String arrowWord(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        const juce::String times(juce::CharPointer_UTF8("\xc3\x97"));

        // The tools: List and Grid (.cap2 with a lens), the words at the row's right end
        // on whole pixels, 8 apart (D406)
        const juce::Rectangle<float> listButtonArea { 17.0f, 10.0f, 62.0f, 26.0f };
        const juce::Rectangle<float> gridButtonArea { 87.0f, 10.0f, 65.0f, 26.0f };
        constexpr float toolsMiddle = 23.0f, headsMiddle = 52.0f, rightEdge = 1263.0f;
        // The list: the column heads end at 62; under the last row 6, the section's padding 10 and its line
        constexpr int listTop = 62, listBottomGap = 17;
        constexpr int rowX = 17, rowWidth = 1246, rowHeight = 32, groupGap = 12, headHeight = 10, headGap = 4;
        // In a row: where each column starts
        constexpr float dotX = 10.0f, sourceX = 27.0f, amountX = 182.0f, numberEnd = 472.0f, arrowX = 484.0f, targetX = 516.0f,
                        viaX = 936.0f, curveX = 1118.0f, curveWordX = 1146.0f, removeX = 1206.0f;
        const std::array<float, 5> headX { 27.0f, 199.0f, 533.0f, 953.0f, 1135.0f };
        const char* const headWords[] { "Source", "Amount", "Moves", "Scaled by", "Curve" };
        // The grid (the drawing's svg .pins): 2 under the tools; its sources 40 apart from 158, its targets 48 apart
        // from 170; under it the legend, 2 down, and 8 more; then the section's padding 10 and its line
        constexpr int gridTop = 38, gridBottomGap = 11;
        constexpr float gx0 = 170.0f, gy0 = 158.0f, cw = 48.0f, rh = 40.0f;

        // The mark that a list or the grid goes on past its window: the browser drawing's thumb (D412), 4 wide, 3 in from
        // the edge, in --dash, round 2, at least 20 long, 4 clear of both ends. Along a window from start, length long,
        // over content scrolled by scrolled: where the thumb starts and how long it is.
        juce::Range<float> thumbAlong(float start, float length, float content, float scrolled)
        {
            const float track = length - 8.0f;
            const float thumb = std::max(20.0f, track * length / content);
            const float from = start + 4.0f + (track - thumb) * scrolled / (content - length);
            return { from, from + thumb };
        }
        constexpr float thumbWidth = 4.0f, thumbInset = 3.0f, thumbRound = 2.0f;

        juce::Font pinsFont() { return kit::cssFont(kit::Face::labelBold, 9.5f, 0.08f); } // .pins text, uppercase
        juce::Font valueFont() { return kit::cssFont(kit::Face::mono, 9.0f); }            // .pins .val
        juce::Font numberFont() { return kit::cssFont(kit::Face::mono, 10.0f); }          // .kv, .mh .no

        /** A tag as the Matrix draws it (.tag): its lettering's width and 5 each side, 16 high. */
        float tagWidth(const juce::String& tag) { return std::ceil(widthOf(kit::tagFont(), tag) + 10.0f); } // whole pixels (D406)

        /** A curve's mark in its 20 by 14 (D431, way B of coolsynth-etched-questions-4.html?q=6: each curve its own
            shape), in the order of the engine's curves. Linear and S-Curve are the drawing's; the other four are not
            drawn there. */
        juce::Path curveMark(int curve)
        {
            juce::Path p;
            p.startNewSubPath(2.0f, curve == 1 ? 7.0f : 12.0f);
            switch (curve)
            {
                case 2: p.quadraticTo(10.0f, 12.0f, 18.0f, 2.0f); break;          // Exponential: M2 12 Q10 12 18 2
                case 3: p.quadraticTo(2.0f, 7.0f, 18.0f, 2.0f); break;            // Logarithmic: M2 12 Q2 7 18 2
                case 4: p.cubicTo(10.0f, 12.0f, 10.0f, 2.0f, 18.0f, 2.0f); break; // S-Curve: M2 12 C10 12 10 2 18 2
                case 5:                                                            // Quantized: M2 12 H6 V9.5 H10 V7 H14 V4.5 H18 V2
                    for (float step = 1.0f; step <= 4.0f; step += 1.0f)
                    {
                        p.lineTo(2.0f + 4.0f * step, 14.5f - 2.5f * step);
                        p.lineTo(2.0f + 4.0f * step, 12.0f - 2.5f * step);
                    }
                    break;
                default: p.lineTo(18.0f, 2.0f); break;                             // Linear: M2 12 L18 2; Unipolar: M2 7 L18 2
            }
            return p;
        }

        /** True when the component and every parent under the window are visible (the window's own flag is the host's
            or the desktop's business: an editor not on screen yet still lays out and asks for its paints). */
        bool visibleWithin(const juce::Component& c)
        {
            for (auto* at = &c; at != nullptr && at->getParentComponent() != nullptr; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return true;
        }

        int wheelSteps(const juce::MouseWheelDetails& wheel, float& sum)
        {
            // A mouse wheel's notches (the old panel's D193): one notch is one step; a smooth wheel adds up
            const float delta = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
            if (wheel.isSmooth)
                sum += delta * 8.5f;
            else
            {
               #if JUCE_WINDOWS
                sum += delta / 0.234375f;
               #else
                sum += delta > 0.0f ? 1.0f : (delta < 0.0f ? -1.0f : 0.0f);
               #endif
            }
            const int steps = static_cast<int>(sum);
            sum -= static_cast<float>(steps);
            return steps;
        }

        juce::String keyOf(const coolsynth::ui::RoutingRow& r)
        {
            return juce::String(static_cast<int>(r.kind)) + "|" + juce::String(r.layer) + "|" + juce::String(r.index) + "|" + juce::String(r.source)
                   + "|" + r.targetName;
        }

        /** The grid's name for a cell: its source and its target, without spaces ("matrix.cell.Warmth.A.P2.Ladder.Cutoff"). */
        juce::String cellName(const Matrix::Line& l)
        {
            juce::StringArray parts { l.source, l.owner };
            for (const auto& part : { l.row.targetTag, l.row.targetType, l.row.targetSetting })
                if (part.isNotEmpty())
                    parts.add(part);
            return "matrix.cell." + parts.joinIntoString(".").removeCharacters(" ");
        }

        /** The list's or the grid's holder (WP12): a list of the rows, or the grid's group of lenses, to a screen reader,
            named with its count ("13 routings"); it clips what scrolls. */
        class RoutingsBox final : public juce::Component
        {
        public:
            explicit RoutingsBox(juce::AccessibilityRole r) : role(r) { setFocusContainerType(FocusContainerType::focusContainer); }
            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                return std::make_unique<juce::AccessibilityHandler>(*this, role);
            }
            const juce::AccessibilityRole role;
        };

        /** A name that changed, told to a screen reader. */
        void retitle(juce::Component& c, const juce::String& title)
        {
            if (c.getTitle() == title)
                return;
            c.setTitle(title);
            if (auto* h = c.getAccessibilityHandler())
                h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
        }
    }

    // ---- A line ----------------------------------------------------------------------------------------------------

    juce::String Matrix::Line::target() const
    {
        return row.targetType.isEmpty() ? row.targetSetting : row.targetType + dot + row.targetSetting;
    }

    bool Matrix::Line::sameStill(const Line& o) const
    {
        const auto& a = row;
        const auto& b = o.row;
        return a.kind == b.kind && a.layer == b.layer && a.index == b.index && a.source == b.source && a.via == b.via && a.curve == b.curve
               && a.targetName == b.targetName && a.targetTag == b.targetTag && a.targetType == b.targetType && a.targetSetting == b.targetSetting
               && a.stale == b.stale && group == o.group && source == o.source && via == o.via && curve == o.curve && owner == o.owner && fixed == o.fixed;
    }

    juce::String Matrix::amountText(int line) const
    {
        if (! juce::isPositiveAndBelow(line, static_cast<int>(shown.size())) || shown[static_cast<std::size_t>(line)].fixed)
            return {};
        // the setting's own text (D378); a setting not found reads as it would
        if (auto* p = amountParameter(line))
            return p->getText(p->convertTo0to1(shown[static_cast<std::size_t>(line)].row.amount), 64);
        return pv::routingAmountText(shown[static_cast<std::size_t>(line)].row.amount);
    }

    int Matrix::lineAt(int position) const
    {
        return juce::isPositiveAndBelow(position, static_cast<int>(listed.size())) ? listed[static_cast<std::size_t>(position)] : -1;
    }

    int Matrix::fixedCount(int layer) const
    {
        int n = 0;
        for (const auto& l : shown)
            n += l.fixed && l.group == layer ? 1 : 0;
        return n;
    }

    // ---- The parts of a row ----------------------------------------------------------------------------------------

    /** A row's source, what scales it, or its curve: a click opens the menu of the choices. Its words are in the kept
        image. `index` is its row's place in the list. */
    class Matrix::MenuCell final : public juce::Component, public Clickable
    {
    public:
        MenuCell(Matrix& o, int i, Menu which) : owner(o), index(i), menu(which)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            // a chooser to a screen reader and the keys (WP12): Return, Space and Alt+Down open its menu
            setTitle(which == Menu::source ? "Source" : which == Menu::via ? "Scaled by" : "Curve");
            setWantsKeyboardFocus(true);
        }

        void click() override { owner.showMenu(owner.lineAt(index), menu, *this); }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! focus::isPressKey(key) && key != juce::KeyPress(juce::KeyPress::downKey, juce::ModifierKeys::altModifier, 0))
                return false;
            click();
            return true;
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            const auto press = [this] { click(); };
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::comboBox,
                                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press)
                                                                                     .addAction(juce::AccessibilityActionType::showMenu, press),
                                                         [](juce::AccessibleState s) { return s.withExpandable().withCollapsed(); });
        }

        Matrix& owner;
        const int index;
        const Menu menu;
    };

    /** A row of the list (.mr): its still parts are in the Matrix's kept image; it holds the parts a click works. A
        click on the row itself selects it. `index` is its place in the list (matrix.row.N), not its line's. */
    class Matrix::Row final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        Row(Matrix& o, int i)
            : owner(o), index(i), bar(o, i), remove(o.skin(), o.repaints(), times, false),
              source(o, i, Menu::source), via(o, i, Menu::via), curve(o, i, Menu::curve)
        {
            setMouseClickGrabsKeyboardFocus(false);
            remove.square = true;
            remove.speakAs("Remove routing"); // WP12: "×" named
            remove.onClick = [this] { owner.removeLine(owner.lineAt(index)); };
            // the source's name, from its dot to the amount's column (the drawing's 160 wide cell)
            source.setBounds(juce::roundToInt(dotX), 0, 160, rowHeight);
            bar.setBounds(juce::roundToInt(amountX) - 2, 6, juce::roundToInt(numberEnd - amountX) + 4, 20);
            remove.setBounds(juce::roundToInt(removeX), 3, 30, 26);
            via.setBounds(juce::roundToInt(viaX), 0, 170, rowHeight);
            curve.setBounds(juce::roundToInt(curveX), 0, 76, rowHeight);
            // Tab from the row goes through its parts left to right (WP12), not by their tops (the bar sits lower)
            int order = 0;
            for (auto* c : std::initializer_list<juce::Component*> { &source, &bar, &via, &curve, &remove })
                c->setExplicitFocusOrder(++order);
            for (auto* c : std::initializer_list<juce::Component*> { &source, &bar, &remove, &via, &curve })
                addChildComponent(*c);
        }

        void click() override { owner.select(owner.lineAt(index)); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** A list item to a screen reader (WP12): selected on the selected routing; press selects it. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::listItem,
                                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }),
                                                         [this](juce::AccessibleState s)
                                                         {
                                                             s = s.withSelectable();
                                                             return owner.lineAt(index) == owner.selected && owner.selected >= 0 ? s.withSelected() : s;
                                                         });
        }

        /** The list's keys on the cursor's row (WP12); Tab goes on into its amount, Source, Scaled by, Curve, Remove. */
        bool keyPressed(const juce::KeyPress& key) override { return owner.listKey(key, index); }

        /** Its outline for the keys' mark: the row, the next touching it (the mark inside). */
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override { return { getLocalBounds().toFloat(), 4.0f, true }; }

        Matrix& owner;
        const int index;
        AmountBar bar;
        CapButton remove;
        MenuCell source, via, curve;
    };

    /** A layer's connections the engine always makes, folded to one line in the drawing's fold look (.fold: 24 high,
        4 round, a dashed edge in --dash, its words at 11 in), or open on their rows (D378). Its look is in the kept
        image; a click folds or opens it. */
    class Matrix::Fold final : public juce::Component, public Clickable
    {
    public:
        Fold(Matrix& o, int l) : owner(o), layer(l)
        {
            setWantsKeyboardFocus(true); // WP12: Return and Space fold or open it
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void click() override { owner.toggleFixed(layer); }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** A fold to a screen reader (WP12): expanded while the fixed rows show. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return focus::foldHandler(*this, [this] { return owner.view.fixedRowsOpen[static_cast<std::size_t>(layer)]; }, [this] { click(); });
        }

        Matrix& owner;
        const int layer;
    };

    /** A routing in the grid: a lit lens, larger for a larger amount, its amount beside it; a ring for a connection
        the engine always makes. It paints all of itself, since its size follows the amount; the board's lines and
        holes are in the kept image. A click selects its routing. */
    class Matrix::Cell final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        explicit Cell(Matrix& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        int pin = -1;
        static constexpr float middle = 20.0f; // the lens's centre in the cell: room for the chosen one's ring (D396)

        [[nodiscard]] int line() const
        {
            return juce::isPositiveAndBelow(pin, static_cast<int>(owner.pins.size())) ? owner.pins[static_cast<std::size_t>(pin)].line : -1;
        }

        void click() override
        {
            if (const int l = line(); l >= 0)
                owner.select(l);
        }

        /** Repaints when the amount or the selection changed. */
        void update()
        {
            const int l = line();
            const float amount = l >= 0 ? owner.shown[static_cast<std::size_t>(l)].row.amount : 0.0f;
            const bool chosen = l >= 0 && l == owner.selected;
            if (amount == shownAmount && chosen == shownChosen)
                return;
            shownAmount = amount;
            shownChosen = chosen;
            if (visibleWithin(*this))
                owner.repaints().ask(*this);
        }

        bool hitTest(int x, int y) override { return juce::Point<float>(middle, middle).getDistanceFrom({ static_cast<float>(x), static_cast<float>(y) }) <= 16.0f; }

        // A drag up or down changes its amount, one undo step a drag, as a knob's (180 design pixels for the whole
        // travel, 800 with Shift), through the list's path (D378); a click without a drag selects. A ring is not
        // dragged: it has no amount.
        static constexpr float dragPixels = 180.0f, fineDragPixels = 800.0f;

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            lastY = e.position.y;
            // from the setting as it is now, which an undo may have moved since the last frame
            auto* p = owner.amountParameter(line());
            dragValue = p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            const int l = line();
            auto* p = owner.amountParameter(l);
            if (p == nullptr || e.mods.isPopupMenu())
                return;
            const float dy = lastY - e.position.y;
            lastY = e.position.y;
            if (dy == 0.0f)
                return;
            if (! dragging)
            {
                owner.synth.getInterfaceModel().beginDrag(*p); // at the first movement: a click alone is no undo step
                dragging = true;
            }
            dragValue = juce::jlimit(-1.0f, 1.0f, dragValue + dy * 2.0f / (e.mods.isShiftDown() ? fineDragPixels : dragPixels));
            owner.routings.setAmount(owner.shown[static_cast<std::size_t>(l)].row, dragValue);
            owner.refresh();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (dragging)
            {
                if (auto* p = owner.amountParameter(line()))
                    owner.synth.getInterfaceModel().endDrag(*p);
            }
            else if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
            dragging = false;
        }

        [[nodiscard]] bool isDragging() const noexcept { return dragging; }

        void paint(juce::Graphics& g) override
        {
            const int l = line();
            if (l < 0)
                return;
            const auto& routing = owner.shown[static_cast<std::size_t>(l)];
            const auto& p = owner.skin().colours;
            const auto c = owner.sourceColour(routing.row.source);
            const juce::Point<float> at { middle, middle };
            const auto disc = [&at](float r) { return juce::Rectangle<float>(at.x - r, at.y - r, 2.0f * r, 2.0f * r); };
            // a stale routing in the grid: drawn pale and still working, as the list's built-in rows (D404)
            if (routing.row.stale)
                g.beginTransparencyLayer(0.62f);
            float outer = 8.0f;
            if (routing.fixed)
            {
                g.setColour(p.panel);
                g.fillEllipse(disc(7.0f));
                g.setColour(c);
                g.drawEllipse(disc(7.0f), 2.0f);
            }
            else
            {
                const float rad = 6.0f + 7.0f * std::sqrt(std::abs(shownAmount));
                outer = rad + 2.5f;
                g.setColour(p.screen);
                g.fillEllipse(disc(rad + 2.5f));
                g.setColour(c);
                g.fillEllipse(disc(rad));
                g.setColour(juce::Colours::white.withAlpha(0.4f));
                g.fillEllipse(juce::Rectangle<float>(at.x - rad * 0.3f - rad * 0.28f, at.y - rad * 0.32f - rad * 0.28f, rad * 0.56f, rad * 0.56f));
                // the setting's own number, without its unit (the drawing's lens has none); moved out past the chosen
                // lens's ring (D396: 9 from the lens in place of 4)
                const auto value = owner.amountText(l).upToLastOccurrenceOf(" %", false, false);
                letterOnBaseline(g, valueFont(), p.dim, value, at.x + rad + (shownChosen ? 9.0f : 4.0f), at.y + rad + 3.0f);
                outer = rad;
            }
            if (routing.row.stale)
                g.endTransparencyLayer();
            if (shownChosen)
            {
                // the chosen lens (D396, look B): a ring 2 wide in the lettering's ink, 5 out from the lens; its two lines
                // are the grid's, in its kept image
                g.setColour(p.ink);
                g.drawEllipse(disc(outer + 5.0f), 2.0f);
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        /** The grid's keys (WP12): the arrows to the next lens that way, Return and Space select it as a click. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (focus::isPressKey(key))
            {
                click();
                return true;
            }
            return owner.gridKey(key, pin);
        }

        /** Its outline for the keys' mark: round the largest lens. */
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override
        {
            return { juce::Rectangle<float>(2.0f * 14.0f, 2.0f * 14.0f).withCentre({ middle, middle }), 14.0f, false };
        }

    private:
        Matrix& owner;
        float shownAmount = -9.0f, lastY = 0.0f, dragValue = 0.0f;
        bool shownChosen = false, dragging = false;
    };

    // ---- The amount's bar ------------------------------------------------------------------------------------------

    Matrix::AmountBar::AmountBar(Matrix& o, int i) : owner(o), index(i)
    {
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(true);
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    }

    void Matrix::AmountBar::show(float amount, juce::Colour c)
    {
        // the value event only after the player's own change (WP12)
        events.changed(*this, painted && amount != value);
        if (painted && amount == value && c == colour)
            return;
        painted = true;
        value = amount;
        colour = c;
        if (const int line = owner.lineAt(index); line >= 0)
        {
            const auto& l = owner.shown[static_cast<std::size_t>(line)];
            setTitle(l.source + arrowWord + l.row.targetName);
            setHelpText(l.source + arrowWord + l.row.targetName + ": " + text() + dot + "drag" + dot + "Shift: fine" + dot + "double-click: 0" + dot
                        + "wheel: step");
        }
        if (visibleWithin(*this))
            owner.repaints().ask(*this);
    }

    juce::String Matrix::AmountBar::text() const { return owner.amountText(owner.lineAt(index)); }

    juce::Rectangle<float> Matrix::AmountBar::numberArea() const { return { numberRight - 44.0f, 4.25f, 44.0f, 11.5f }; }

    void Matrix::AmountBar::paint(juce::Graphics& g)
    {
        // .amt i (the fill from the middle, 3 in from the ground's top and bottom, 4 round) and .amt b (the handle:
        // 4 by 20, --capink in a 1 px ring of --capedge), then the number (.kv)
        const auto& p = owner.skin().colours;
        const float half = groundWidth * 0.5f, middle = groundX + half, a = juce::jlimit(-1.0f, 1.0f, value);
        if (std::abs(a) > 0.0f)
        {
            g.setColour(colour);
            g.fillRoundedRectangle(juce::Rectangle<float>(std::min(middle, middle + a * half), groundY + 3.0f, std::abs(a) * half, groundHeight - 6.0f), 4.0f);
        }
        const juce::Rectangle<float> handle { middle + a * half - 2.0f, groundY - 3.0f, 4.0f, 20.0f };
        g.setColour(p.capEdge);
        g.fillRoundedRectangle(handle.expanded(1.0f), 3.0f);
        g.setColour(p.capInk);
        g.fillRoundedRectangle(handle, 2.0f);
        if (typingBox == nullptr)
        {
            kit::wordInk(g, p.number);
            g.setFont(numberFont());
            kit::shapedText(g, text(), numberArea(), juce::Justification::centredRight, false);
        }
    }

    void Matrix::AmountBar::mouseDown(const juce::MouseEvent& e)
    {
        dragging = false;
        downX = e.position.x;
        // from the setting as it is now, which an undo may have moved since the last frame
        auto* p = owner.amountParameter(owner.lineAt(index));
        dragStart = p != nullptr ? p->convertFrom0to1(p->getValue()) : value;
    }

    void Matrix::AmountBar::mouseDrag(const juce::MouseEvent& e)
    {
        auto* p = owner.amountParameter(owner.lineAt(index));
        if (p == nullptr || e.mods.isPopupMenu())
            return;
        const float dx = e.position.x - downX;
        downX = e.position.x;
        if (dx == 0.0f)
            return;
        auto& model = owner.synth.getInterfaceModel();
        if (! dragging)
        {
            model.beginDrag(*p); // at the first movement: a click alone is no undo step
            dragging = true;
        }
        // the bar's width is the whole travel, -1 to 1; with Shift a quarter as fast (the two-faces mock-up's bars)
        dragStart = juce::jlimit(-1.0f, 1.0f, dragStart + dx * 2.0f / groundWidth / (e.mods.isShiftDown() ? fineDivisor : 1.0f));
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row, dragStart);
        events.byPlayer();
        owner.refresh();
    }

    void Matrix::AmountBar::mouseUp(const juce::MouseEvent&)
    {
        if (dragging)
            if (auto* p = owner.amountParameter(owner.lineAt(index)))
                owner.synth.getInterfaceModel().endDrag(*p);
        dragging = false;
    }

    void Matrix::AmountBar::mouseDoubleClick(const juce::MouseEvent& e)
    {
        if (owner.amountParameter(owner.lineAt(index)) == nullptr || e.mods.isPopupMenu())
            return;
        if (numberArea().contains(e.position))
            openTyping();
        else
        {
            events.byPlayer();
            owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row, 0.0f); // one undo step
            owner.refresh();
        }
    }

    void Matrix::AmountBar::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        auto* p = owner.amountParameter(owner.lineAt(index));
        if (p == nullptr)
            return;
        if (const int steps = wheelSteps(wheel, wheelSum); steps != 0)
        {
            events.byPlayer();
            owner.synth.getInterfaceModel().nudge(*p, static_cast<float>(steps) * wheelStep);
            owner.refresh();
        }
    }

    bool Matrix::AmountBar::keyPressed(const juce::KeyPress& key)
    {
        auto* p = owner.amountParameter(owner.lineAt(index));
        if (p == nullptr)
            return false;
        if (key == juce::KeyPress::returnKey)
        {
            openTyping();
            return true;
        }
        // the amount's keys (WP12): 1 % an arrow, 0.1 % with Shift, 10 % a Page key, the ends on Home and End, Delete 0 %
        const auto step = controls::keyStep(key, 0, true);
        using K = controls::KeyStep::Kind;
        switch (step.kind)
        {
            case K::none: return false;
            case K::by:
            {
                events.byPlayer();
                const float now = p->convertFrom0to1(p->getValue());
                owner.synth.getInterfaceModel().nudge(*p, p->convertTo0to1(juce::jlimit(-1.0f, 1.0f, now + step.by)) - p->getValue());
                owner.refresh();
                return true;
            }
            case K::minimum: setAmountTo(-1.0f); return true;
            case K::maximum: setAmountTo(1.0f); return true;
            case K::reset:
                events.byPlayer();
                owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row, 0.0f); // the double-click's
                owner.refresh();
                return true;
        }
        return false;
    }

    void Matrix::AmountBar::setAmountTo(float amount)
    {
        auto* p = owner.amountParameter(owner.lineAt(index));
        if (p == nullptr)
            return;
        auto& model = owner.synth.getInterfaceModel();
        events.byPlayer();
        model.beginDrag(*p);
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row, juce::jlimit(-1.0f, 1.0f, amount));
        model.endDrag(*p);
        owner.refresh();
    }

    void Matrix::AmountBar::focusGained(FocusChangeType) { owner.bringIntoView(owner.lineAt(index)); }

    bool Matrix::AmountBar::setTypedText(const juce::String& typed)
    {
        // A number, read as the setting reads it (D378): "-35", "-35%" or "-35 %" is -35 %; words are refused
        auto* p = owner.amountParameter(owner.lineAt(index));
        const auto t = typed.trim().removeCharacters("% ");
        if (p == nullptr || t.isEmpty() || ! t.containsOnly("+-.0123456789"))
            return false;
        events.byPlayer();
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row, p->convertFrom0to1(p->getValueForText(typed)));
        owner.refresh();
        return true;
    }

    void Matrix::AmountBar::openTyping()
    {
        if (typingBox != nullptr)
            return;
        retiredBox.reset();
        // The knob's typing box (D394): its well, the number selected in the panel's orange at 50 %, the caret after it;
        // 15 high, as wide as the text needs as the knob's, its right edge at the bar's
        typingBox = controls::Knob::makeTypingBox(owner.skin());
        auto& box = *typingBox;
        const auto place = [this]
        {
            const float w = kit::shapedWidth(numberFont(), typingBox->getText()) + 6.0f + 2.0f + 2.0f;
            typingBox->setBounds(juce::Rectangle<float>(static_cast<float>(getWidth()) - w, numberArea().getCentreY() - 7.5f, w, 15.0f).toNearestInt());
        };
        box.setTitle(getTitle() + " value"); // its name to a screen reader (WP12)
        box.setText(text(), false);
        box.onTextChange = place;
        box.setSelectAllWhenFocused(true);
        box.onReturnKey = [this]
        {
            const auto typed = typingBox->getText();
            closeTyping();
            (void) setTypedText(typed);
        };
        box.onEscapeKey = [this] { closeTyping(); };
        box.onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<AmountBar>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
        place();
        addAndMakeVisible(box);
        box.grabKeyboardFocus();
        owner.repaints().ask(*this);
    }

    void Matrix::AmountBar::closeTyping()
    {
        if (typingBox == nullptr)
            return;
        const bool hadKeys = typingBox->hasKeyboardFocus(true);
        retiredBox = std::move(typingBox); // kept until the next box: this is called from the box's own key handling
        removeChildComponent(retiredBox.get());
        if (hadKeys)
            grabKeyboardFocus();
        owner.repaints().ask(*this);
    }

    std::unique_ptr<juce::AccessibilityHandler> Matrix::AmountBar::createAccessibilityHandler()
    {
        // a slider from -100 % to +100 % by 1 % (WP12), its text the amount's own, typed as the box types it
        controls::SettingValue::Source source;
        source.text = [this] { return text(); };
        source.number = [this] { return static_cast<double>(value); };
        source.set = [this](double v) { setAmountTo(static_cast<float>(v)); };
        source.type = [this](const juce::String& t) { return setTypedText(t); };
        source.readOnly = [this] { return owner.amountParameter(owner.lineAt(index)) == nullptr; };
        source.minimum = -1.0;
        source.maximum = 1.0;
        source.interval = 0.01;
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                            juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
    }

    // ---- The section -----------------------------------------------------------------------------------------------

    Matrix::Matrix(Context c, SynthAudioProcessor& s, UiMap& names, std::function<void()> onChange)
        : Section(std::move(c)), synth(s), routings(s.getModRoutings()), view(s.getViewState()), map(names), changed(std::move(onChange)),
          listButton(skin(), repaints(), "List", true), gridButton(skin(), repaints(), "Grid", true)
    {
        listButton.lit = [this] { return ! view.matrixAsGrid; };
        gridButton.lit = [this] { return view.matrixAsGrid; };
        listButton.onClick = [this] { showGrid(false); };
        gridButton.onClick = [this] { showGrid(true); };
        listButton.setHelpText("List view" + dot + "click");
        gridButton.setHelpText("Grid view" + dot + "click");
        listButton.setBounds(listButtonArea.getSmallestIntegerContainer());
        gridButton.setBounds(gridButtonArea.getSmallestIntegerContainer());
        addAndMakeVisible(listButton);
        addAndMakeVisible(gridButton);
        // the list's and the grid's holders (WP12): a list of rows, a group of lenses, each named with its count
        listArea = std::make_unique<RoutingsBox>(juce::AccessibilityRole::list);
        gridArea = std::make_unique<RoutingsBox>(juce::AccessibilityRole::group);
        listButton.kind = gridButton.kind = CapButton::Kind::radio; // the View radio group (WP12)
        for (auto* area : { listArea.get(), gridArea.get() })
        {
            area->setInterceptsMouseClicks(false, true);
            addAndMakeVisible(*area);
        }
        map.add("matrix", *this);
        // the list's and the grid's holders as a screen reader names them (WP12): their count
        map.add("matrix.rows", *listArea, [this] { return "list, " + listArea->getTitle() + (listShowing() ? juce::String() : juce::String(" (not shown)")); });
        map.add("matrix.lenses", *gridArea, [this] { return "group, " + gridArea->getTitle() + (listShowing() ? juce::String(" (not shown)") : juce::String()); });
        map.add("matrix.list", listButton, [this] { return juce::String("button, ") + (listButton.isLit() ? "lit" : "unlit"); });
        map.add("matrix.grid", gridButton, [this] { return juce::String("button, ") + (gridButton.isLit() ? "lit" : "unlit"); });
        for (int layer = 0; layer < 2; ++layer)
        {
            auto fold = std::make_unique<Fold>(*this, layer);
            listArea->addChildComponent(*fold);
            auto& f = *fold;
            map.add(layer == 0 ? "matrix.fixed.A" : "matrix.fixed.B", f, [this, layer, &f]
            {
                return "fold, " + juce::String(view.fixedRowsOpen[static_cast<std::size_t>(layer)] ? "open" : "folded") + ": "
                       + juce::String(fixedCount(layer)) + " fixed (a click " + (view.fixedRowsOpen[static_cast<std::size_t>(layer)] ? "folds" : "opens")
                       + " it)" + (visibleWithin(f) ? juce::String() : juce::String(" (not in view)"));
            });
            folds[static_cast<std::size_t>(layer)] = std::move(fold);
        }
        shownGrid = view.matrixAsGrid;
    }

    Matrix::~Matrix()
    {
        for (auto& row : rowPool)
            for (auto* part : std::initializer_list<juce::Component*> { row.get(), &row->source, &row->bar, &row->remove, &row->via, &row->curve })
                map.remove(*part);
        for (auto& cell : cellPool)
            map.remove(*cell);
        for (auto& fold : folds)
            map.remove(*fold);
        map.remove(*listArea);
        map.remove(*gridArea);
    }

    int Matrix::lineOfCell(const juce::Component* c) const
    {
        for (const auto& cell : cellPool)
            if (cell.get() == c && juce::isPositiveAndBelow(cell->pin, static_cast<int>(pins.size())))
                return pins[static_cast<std::size_t>(cell->pin)].line;
        return -1;
    }

    void Matrix::toggleFixed(int layer)
    {
        if (layer != 0 && layer != 1)
            return;
        auto& open = view.fixedRowsOpen[static_cast<std::size_t>(layer)];
        open = ! open;
        synth.rememberViewState(); // kept per computer with the other folds (D378)
        layOutList();
        remake();
    }

    int Matrix::groupCount(int group) const
    {
        int n = 0;
        for (const auto& l : shown)
            n += l.group == group && ! l.fixed ? 1 : 0;
        return n;
    }

    juce::Colour Matrix::sourceColour(int source) const
    {
        // As the drawing's source chips colour them: the macros their own, envelopes --env, LFOs, the step sequencer
        // and chaos --lfo, the rest --text. The sources the drawing has no chip for (D382): Drift the LFOs'; aftertouch,
        // MPE, pitch bend and expression --text, with velocity, key and the wheel
        const auto& p = skin().colours;
        using S = sv3::ModSource;
        for (int k = 0; k < sv3::macroCount; ++k) // the sound's 8 macros, each its own (D380)
            if (source == static_cast<int>(sv3::macroSource(k)))
                return p.macro[static_cast<std::size_t>(k)];
        switch (static_cast<S>(source))
        {
            case S::env1: case S::env2: case S::env3: case S::genv: return p.envelope;
            case S::lfo1: case S::lfo2: case S::glfo1: case S::glfo2: case S::step: case S::chaos: case S::drift: return p.lfo;
            default: return p.ink;
        }
    }

    juce::Colour Matrix::tagColour(const juce::String& tag) const
    {
        const auto& p = skin().colours;
        if (tag.startsWith("G"))
            return p.source;
        if (tag.startsWith("P"))
            return p.filter;
        if (tag.startsWith("F") || tag.startsWith("I"))
            return p.effect;
        return p.ink; // AMP, ENV, LFO: --text, lettered in --bg
    }

    juce::RangedAudioParameter* Matrix::amountParameter(int index) const
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())))
            return nullptr;
        const auto& r = shown[static_cast<std::size_t>(index)].row;
        const auto part = r.layer == 1 ? pv::Part::b : pv::Part::a;
        if (r.kind == Kind::matrix)
            return synth.getValueTreeState().getParameter(pv::matrixParameterId(part, r.index + 1, "amount"));
        if (r.kind == Kind::effectRoute)
            return synth.getValueTreeState().getParameter(pv::effectRouteParameterId(part, r.index + 1, "amount"));
        return nullptr; // a connection the engine always makes: no amount to drag (the package)
    }

    std::vector<Matrix::Line> Matrix::linesNow()
    {
        std::vector<Line> out;
        const auto& curves = pv::modCurveNames();
        for (const auto& r : routings.rows())
        {
            Line l;
            l.row = r;
            l.group = r.kind == Kind::effectRoute ? 2 : (r.layer == 1 ? 1 : 0);
            l.source = routings.sourceName(r.layer, r.source);
            l.via = r.via > 0 ? routings.sourceName(r.layer, r.via) : juce::String();
            l.curve = curves[juce::jlimit(0, curves.size() - 1, r.curve)];
            l.fixed = r.kind == Kind::builtIn;
            // D431: which layer an effect route belongs to is not printed, the source's name alone; its grid letter is
            // "M" on a master effect, as the drawing's, and the layer's on an insert
            l.owner = r.targetTag.startsWith("F") ? "M" : (r.layer == 1 ? "B" : "A");
            out.push_back(std::move(l));
        }
        std::stable_sort(out.begin(), out.end(), [](const Line& a, const Line& b) { return a.group < b.group; });
        return out;
    }

    void Matrix::lookAgain() { refresh(); }
    void Matrix::readValues() { refresh(); }

    void Matrix::refresh()
    {
        auto now = linesNow();
        bool same = now.size() == shown.size();
        for (std::size_t i = 0; same && i < now.size(); ++i)
            same = now[i].sameStill(shown[i]);
        if (! same)
        {
            shown = std::move(now);
            rebuild();
            return;
        }
        // only amounts moved: each row's bar and each lens repaints itself when its own changed
        for (std::size_t i = 0; i < now.size(); ++i)
            shown[i].row.amount = now[i].row.amount;
        for (std::size_t n = 0; n < listed.size() && n < rowPool.size(); ++n)
            if (const auto& l = shown[static_cast<std::size_t>(listed[n])]; ! l.fixed)
            {
                rowPool[n]->bar.show(l.row.amount, sourceColour(l.row.source));
                // the row's line follows its amount, as its bar's own does (the words as layOutList has them)
                rowPool[n]->setHelpText(l.source + arrowWord + l.row.targetName + ": " + amountText(listed[n]) + dot + "click: select");
            }
        for (std::size_t n = 0; n < pins.size() && n < cellPool.size(); ++n)
            if (const auto& l = shown[static_cast<std::size_t>(pins[n].line)]; ! l.fixed)
            {
                cellPool[n]->setHelpText(l.source + arrowWord + l.row.targetName + ": " + amountText(pins[n].line) + dot + "drag" + dot + "Shift: fine"
                                         + dot + "click: select"); // and a lens's, as layOutGrid has them
                retitle(*cellPool[n], l.source + arrowWord + l.row.targetName + ", " + amountText(pins[n].line));
            }
        for (auto& cell : cellPool)
            cell->update();
    }

    void Matrix::layOutList()
    {
        // The list's content: a group's head, then its rows; on a layer, its connections the engine always makes
        // folded to one line (D378) under its own rows, open on theirs; 12 between groups. The fold line keeps the
        // drawing's .fold margin of 8 above it. A fold acts as a head: its open rows follow 4 under its line (headGap)
        constexpr int foldHeight = 24, foldGap = 8, underFold = 4;
        listed.clear();
        lineY.clear();
        foldY = { -1, -1 };
        int y = groupGap;
        for (int g = 0; g < 3; ++g)
        {
            groupY[static_cast<std::size_t>(g)] = y;
            y += headHeight + headGap;
            for (std::size_t i = 0; i < shown.size(); ++i)
                if (shown[i].group == g && ! shown[i].fixed)
                {
                    listed.push_back(static_cast<int>(i));
                    lineY.push_back(y);
                    y += rowHeight;
                }
            if (g < 2 && fixedCount(g) > 0)
            {
                y += foldGap;
                foldY[static_cast<std::size_t>(g)] = y;
                y += foldHeight;
                if (view.fixedRowsOpen[static_cast<std::size_t>(g)])
                {
                    y += underFold;
                    for (std::size_t i = 0; i < shown.size(); ++i)
                        if (shown[i].group == g && shown[i].fixed)
                        {
                            listed.push_back(static_cast<int>(i));
                            lineY.push_back(y);
                            y += rowHeight;
                        }
                }
            }
            if (g < 2)
                y += groupGap;
        }
        contentHeight = y;

        // The rows, from the pool; their names in the map, numbered as the list shows them
        while (rowPool.size() < listed.size())
        {
            auto row = std::make_unique<Row>(*this, static_cast<int>(rowPool.size()));
            listArea->addChildComponent(*row);
            rowPool.push_back(std::move(row));
        }
        for (std::size_t n = 0; n < rowPool.size(); ++n)
        {
            auto& row = *rowPool[n];
            const auto base = "matrix.row." + juce::String(static_cast<int>(n) + 1);
            const bool present = n < listed.size();
            const bool fixed = present && shown[static_cast<std::size_t>(listed[n])].fixed;
            for (auto* part : std::initializer_list<juce::Component*> { &row, &row.source, &row.bar, &row.remove, &row.via, &row.curve })
                map.remove(*part);
            for (auto* part : std::initializer_list<juce::Component*> { &row.source, &row.bar, &row.remove, &row.via, &row.curve })
                part->setVisible(present && ! fixed);
            if (! present)
                continue;
            const auto& l = shown[static_cast<std::size_t>(listed[n])];
            const auto where = [this, &row] { return visibleWithin(row) ? juce::String() : juce::String(" (not in view)"); };
            const auto line = [this, n]() -> const Line* { return n < listed.size() ? &shown[static_cast<std::size_t>(listed[n])] : nullptr; };
            row.setTitle(l.source + arrowWord + l.row.targetName);
            row.setHelpText(l.source + arrowWord + l.row.targetName + (l.fixed ? juce::String(": fixed") : ": " + amountText(listed[n])) + dot + "click: select");
            map.add(base, row, [this, n, line, where]
            {
                const auto* at = line();
                if (at == nullptr)
                    return juce::String();
                juce::String text = "modulation, " + at->source + arrowWord + at->row.targetName;
                if (at->fixed)
                    text << ", always made by the engine";
                else
                    text << ", " << amountText(listed[n]) << ", scaled by " << (at->via.isEmpty() ? juce::String("nothing") : at->via) << ", " << at->curve;
                if (at->row.stale)
                    text << ", stale (the slot no longer has that setting)";
                if (listed[n] == selected)
                    text << " (selected)";
                return text + where();
            });
            if (fixed)
                continue;
            row.source.setHelpText("Source: " + l.source + dot + "click: change");
            row.remove.setHelpText("Remove modulation" + dot + "click");
            row.via.setHelpText("Scaled by: " + (l.via.isEmpty() ? juce::String("none") : l.via) + dot + "click: change");
            row.curve.setHelpText("Curve: " + l.curve + dot + "click: change");
            row.bar.show(l.row.amount, sourceColour(l.row.source));
            map.add(base + ".source", row.source, [line, where]
            {
                const auto* at = line();
                return "source, " + (at != nullptr ? at->source : juce::String()) + " (click with a choice: one of the sources)" + where();
            });
            map.add(base + ".amount", row.bar, [&row, where] { return "amount, " + row.bar.text() + where(); });
            map.add(base + ".remove", row.remove, [where] { return "button, removes the modulation" + where(); });
            map.add(base + ".via", row.via, [line, where]
            {
                const auto* at = line();
                return "scaled by, " + (at != nullptr && at->via.isNotEmpty() ? at->via : juce::String("nothing"))
                       + " (click with a choice: one of the sources, or Off)" + where();
            });
            map.add(base + ".curve", row.curve, [line, where]
            {
                const auto* at = line();
                const auto curve = at != nullptr ? at->curve : juce::String();
                const auto lettered = curveLettered(curve); // D442: "Exp", "Log" where the whole word does not fit
                return "curve, " + curve + (lettered != curve ? " (shown " + lettered + ")" : juce::String()) + " (click with a choice: "
                       + pv::modCurveNames().joinIntoString(", ") + ")" + where();
            });
        }
        for (int layer = 0; layer < 2; ++layer)
        {
            auto& fold = *folds[static_cast<std::size_t>(layer)];
            const bool open = view.fixedRowsOpen[static_cast<std::size_t>(layer)];
            fold.setTitle(juce::String(fixedCount(layer)) + " fixed");
            fold.setHelpText(juce::String(fixedCount(layer)) + " fixed" + dot + (open ? "click: hide" : "click: show"));
        }
        setScroll(scroll, gridScrollX, gridScrollY);
        placeRows();
        updateStops();
    }

    void Matrix::rebuild()
    {
        layOutList();

        // The grid: its sources and targets in use, in the order of the rows, and a cell per routing
        gridSources.clear();
        gridTargets.clear();
        gridSourceLine.clear();
        gridTargetLine.clear();
        pins.clear();
        for (std::size_t n = 0; n < shown.size(); ++n)
        {
            const auto& l = shown[n];
            int s = gridSources.indexOf(l.source);
            if (s < 0)
            {
                s = gridSources.size();
                gridSources.add(l.source);
                gridSourceLine.push_back(static_cast<int>(n));
            }
            const auto key = l.owner + "|" + l.row.targetTag + "|" + l.target();
            int t = gridTargets.indexOf(key);
            if (t < 0)
            {
                t = gridTargets.size();
                gridTargets.add(key);
                gridTargetLine.push_back(static_cast<int>(n));
            }
            if (std::none_of(pins.begin(), pins.end(), [s, t](const Pin& pin) { return pin.source == s && pin.target == t; }))
                pins.push_back({ static_cast<int>(n), s, t });
        }
        while (cellPool.size() < pins.size())
        {
            auto cell = std::make_unique<Cell>(*this);
            gridArea->addChildComponent(*cell);
            cellPool.push_back(std::move(cell));
        }
        for (std::size_t n = 0; n < cellPool.size(); ++n)
        {
            auto& cell = *cellPool[n];
            map.remove(cell);
            cell.pin = n < pins.size() ? static_cast<int>(n) : -1;
            if (cell.pin < 0)
                continue;
            const auto& l = shown[static_cast<std::size_t>(pins[n].line)];
            // a screen reader hears the lens's amount with its name (WP12): "Warmth → A · P2 Ladder · Cutoff, 25 %"
            cell.setTitle(l.source + arrowWord + l.row.targetName + (l.fixed ? juce::String(", fixed") : ", " + amountText(pins[n].line)));
            cell.setHelpText(l.source + arrowWord + l.row.targetName + (l.fixed ? juce::String(": fixed") : ": " + amountText(pins[n].line) + dot + "drag" + dot + "Shift: fine")
                             + dot + "click: select");
            map.add(cellName(l), cell, [this, &cell]
            {
                const int line = cell.line();
                if (line < 0)
                    return juce::String();
                const auto& at = shown[static_cast<std::size_t>(line)];
                return juce::String(at.fixed ? "ring, " : "lens, ") + at.source + arrowWord + at.row.targetName + ", "
                       + (at.fixed ? juce::String("always made by the engine") : amountText(line) + " (click with a value sets it)")
                       + (line == selected ? " (selected)" : "")
                       + (visibleWithin(cell) ? juce::String() : juce::String(" (not in view)"));
            });
            cell.update();
        }

        // the selection follows its routing, wherever it went
        selected = -1;
        for (std::size_t n = 0; n < shown.size() && selectedKey.isNotEmpty(); ++n)
            if (keyOf(shown[n].row) == selectedKey)
                selected = static_cast<int>(n);
        for (auto& cell : cellPool)
            cell->update();
        updateStops();
        setScroll(scroll, gridScrollX, gridScrollY);
        placeRows();
        placeCells();
        remake();
    }

    bool Matrix::listShowing() const { return ! shownGrid; }

    void Matrix::resized()
    {
        listArea->setBounds(0, listTop, getWidth(), std::max(0, getHeight() - listTop - listBottomGap));
        gridArea->setBounds(rowX, gridTop, std::max(0, getWidth() - 2 * rowX), std::max(0, getHeight() - gridTop - gridBottomGap));
        setScroll(scroll, gridScrollX, gridScrollY);
        placeRows();
        placeCells();
    }

    int Matrix::maxScroll() const { return std::max(0, contentHeight - listArea->getHeight()); }

    void Matrix::setScroll(int list, int gridX, int gridY)
    {
        const int gridWidth = juce::roundToInt(gx0 + cw * static_cast<float>(gridTargets.size()) + 110.0f);
        const int gridHeight = juce::roundToInt(gy0 + rh * static_cast<float>(gridSources.size()) + 8.0f + 2.0f + 9.5f + 8.0f);
        list = juce::jlimit(0, maxScroll(), list);
        gridX = juce::jlimit(0, std::max(0, gridWidth - gridArea->getWidth()), gridX);
        gridY = juce::jlimit(0, std::max(0, gridHeight - gridArea->getHeight()), gridY);
        if (list == scroll && gridX == gridScrollX && gridY == gridScrollY)
            return;
        scroll = list;
        gridScrollX = gridX;
        gridScrollY = gridY;
        placeRows();
        placeCells();
        remake(); // what scrolls is in the kept image
    }

    void Matrix::placeRows()
    {
        const int height = listArea->getHeight();
        for (std::size_t n = 0; n < rowPool.size(); ++n)
        {
            auto& row = *rowPool[n];
            const bool present = n < listed.size();
            const int y = present ? lineY[n] - scroll : 0;
            row.setBounds(rowX, y, rowWidth, rowHeight);
            row.setVisible(present && listShowing() && y + rowHeight > 0 && y < height);
        }
        for (int layer = 0; layer < 2; ++layer)
        {
            auto& fold = *folds[static_cast<std::size_t>(layer)];
            const int y = foldY[static_cast<std::size_t>(layer)] - scroll;
            fold.setBounds(rowX, y, rowWidth, 24);
            fold.setVisible(foldY[static_cast<std::size_t>(layer)] >= 0 && listShowing() && y + 24 > 0 && y < height);
        }
    }

    void Matrix::placeCells()
    {
        for (auto& cell : cellPool)
        {
            if (cell->pin < 0)
            {
                cell->setVisible(false);
                continue;
            }
            const auto& pin = pins[static_cast<std::size_t>(cell->pin)];
            const float x = gx0 + static_cast<float>(pin.target) * cw + cw * 0.5f - static_cast<float>(gridScrollX);
            const float y = gy0 + static_cast<float>(pin.source) * rh + rh * 0.5f - static_cast<float>(gridScrollY);
            cell->setBounds(juce::roundToInt(x - Cell::middle), juce::roundToInt(y - Cell::middle), 70, 40);
            cell->setVisible(shownGrid && cell->getBounds().intersects(gridArea->getLocalBounds()));
        }
    }

    void Matrix::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        // The wheel scrolls the list a row a notch; the grid as far as a source's row, with Shift (or a wheel turned
        // sideways) across as far as a target's
        const int steps = wheelSteps(wheel, wheelSum);
        if (steps == 0)
            return;
        if (listShowing())
            setScroll(scroll - steps * rowHeight, gridScrollX, gridScrollY);
        else if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))
            setScroll(scroll, gridScrollX - steps * juce::roundToInt(cw), gridScrollY);
        else
            setScroll(scroll, gridScrollX, gridScrollY - steps * juce::roundToInt(rh));
    }

    void Matrix::poll()
    {
        listButton.refresh();
        gridButton.refresh();
        if (view.matrixAsGrid != shownGrid)
        {
            shownGrid = view.matrixAsGrid;
            placeRows();
            placeCells();
            remake();
        }
    }

    void Matrix::showGrid(bool grid)
    {
        view.matrixAsGrid = grid;
        poll();
    }

    void Matrix::bringIntoView(int index)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())))
            return;
        if (listShowing())
        {
            // a row of a folded fold is not in the list: nothing to bring
            const auto at = std::find(listed.begin(), listed.end(), index);
            if (at == listed.end())
                return;
            const int y = lineY[static_cast<std::size_t>(at - listed.begin())], height = listArea->getHeight();
            if (y < scroll)
                setScroll(y, gridScrollX, gridScrollY);
            else if (y + rowHeight > scroll + height)
                setScroll(y + rowHeight - height, gridScrollX, gridScrollY);
            return;
        }
        for (const auto& pin : pins)
            if (pin.line == index)
            {
                const int y = juce::roundToInt(gy0 + rh * static_cast<float>(pin.source)), x = juce::roundToInt(gx0 + cw * static_cast<float>(pin.target));
                const int h = gridArea->getHeight(), w = gridArea->getWidth();
                int sy = gridScrollY, sx = gridScrollX;
                if (y < sy)
                    sy = y;
                else if (y + juce::roundToInt(rh) > sy + h)
                    sy = y + juce::roundToInt(rh) - h;
                if (x < sx)
                    sx = x;
                else if (x + juce::roundToInt(cw) > sx + w)
                    sx = x + juce::roundToInt(cw) - w;
                setScroll(scroll, sx, sy);
            }
    }

    void Matrix::select(int index)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())))
            return;
        bringIntoView(index);
        if (index == selected)
            return;
        selected = index;
        selectedKey = keyOf(shown[static_cast<std::size_t>(index)].row);
        for (auto& cell : cellPool)
            cell->update();
        updateStops();
        remake(); // the list's lit row, the grid's two lines of the chosen lens (D396), are in its kept image
    }

    // ---- The keys and a screen reader (WP12) -----------------------------------------------------------------------

    int Matrix::cursorRow() const
    {
        if (listed.empty())
            return -1;
        const auto at = std::find(listed.begin(), listed.end(), selected);
        return selected >= 0 && at != listed.end() ? static_cast<int>(at - listed.begin()) : 0;
    }

    int Matrix::gridCursorLine() const
    {
        if (pins.empty())
            return -1;
        for (const auto& pin : pins)
            if (selected >= 0 && pin.line == selected)
                return selected;
        return pins.front().line;
    }

    bool Matrix::takesTab(juce::Component& c) const
    {
        for (auto* at = &c; at != nullptr && at != this; at = at->getParentComponent())
            for (const auto& row : rowPool)
                if (row.get() == at)
                    return row->getWantsKeyboardFocus();
        return true;
    }

    void Matrix::updateStops()
    {
        const int cursorAt = cursorRow();
        int routingCount = 0;
        for (const auto& l : shown)
            routingCount += l.fixed ? 0 : 1;
        const auto count = routingCount == 0 ? juce::String("No routings") : routingCount == 1 ? juce::String("1 routing") : juce::String(routingCount) + " routings";
        retitle(*listArea, count);
        retitle(*gridArea, count);
        static const char* const groupWords[] { "Layer A", "Layer B", "Master effects" };
        const int rows = static_cast<int>(listed.size());
        for (std::size_t n = 0; n < rowPool.size(); ++n)
        {
            auto& row = *rowPool[n];
            row.setWantsKeyboardFocus(static_cast<int>(n) == cursorAt);
            if (static_cast<int>(n) >= rows)
                continue;
            // where the row is, as a screen reader says it after the name: "Layer A, 5 of 24", ", fixed" on a fixed one
            const auto& l = shown[static_cast<std::size_t>(listed[n])];
            row.setDescription(juce::String(groupWords[juce::jlimit(0, 2, l.group)]) + ", " + juce::String(static_cast<int>(n) + 1) + " of " + juce::String(rows)
                               + (l.fixed ? ", fixed" : ""));
        }
        const int lens = gridCursorLine();
        for (auto& cell : cellPool)
            cell->setWantsKeyboardFocus(cell->pin >= 0 && cell->line() == lens);
    }

    bool Matrix::listKey(const juce::KeyPress& key, int place)
    {
        const int count = static_cast<int>(listed.size());
        if (! juce::isPositiveAndBelow(place, count))
            return false;
        if (focus::isPressKey(key))
        {
            select(lineAt(place));
            return true;
        }
        const auto mods = key.getModifiers();
        if (mods.isCtrlDown() || mods.isAltDown() || mods.isCommandDown())
            return false;
        const int page = std::max(1, listArea->getHeight() / rowHeight - 1);
        const int code = key.getKeyCode();
        int to = -1;
        if (code == juce::KeyPress::upKey)
            to = place - 1;
        else if (code == juce::KeyPress::downKey)
            to = place + 1;
        else if (code == juce::KeyPress::pageUpKey)
            to = place - page;
        else if (code == juce::KeyPress::pageDownKey)
            to = place + page;
        else if (code == juce::KeyPress::homeKey)
            to = 0;
        else if (code == juce::KeyPress::endKey)
            to = count - 1;
        else if (const auto c = key.getTextCharacter(); juce::CharacterFunctions::isLetterOrDigit(c))
        {
            // typed letters within 500 ms search the sources' names from the next row on, round the list (the APG's listbox)
            const auto now = juce::Time::getMillisecondCounter();
            typedWords = (now - typedAt < 500 ? typedWords : juce::String()) + juce::String::charToString(c);
            typedAt = now;
            const int from = typedWords.length() == 1 ? place + 1 : place;
            for (int k = 0; k < count && to < 0; ++k)
            {
                const int at = (from + k) % count;
                if (shown[static_cast<std::size_t>(listed[static_cast<std::size_t>(at)])].source.startsWithIgnoreCase(typedWords))
                    to = at;
            }
            if (to < 0)
                return true; // nothing starts so: the row stays
        }
        else
            return false;
        to = juce::jlimit(0, count - 1, to);
        if (to != place || lineAt(to) != selected)
            select(lineAt(to));
        updateStops();
        focus::moveTo(*rowPool[static_cast<std::size_t>(to)], focus::How::keys);
        return true;
    }

    bool Matrix::gridKey(const juce::KeyPress& key, int pin)
    {
        if (! juce::isPositiveAndBelow(pin, static_cast<int>(pins.size())) || key.getModifiers().isAnyModifierKeyDown())
            return false;
        const int code = key.getKeyCode();
        int dx = 0, dy = 0;
        if (code == juce::KeyPress::leftKey)
            dx = -1;
        else if (code == juce::KeyPress::rightKey)
            dx = 1;
        else if (code == juce::KeyPress::upKey)
            dy = -1;
        else if (code == juce::KeyPress::downKey)
            dy = 1;
        else if (code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey)
        {
            // the first or the last lens of the grid, by its rows and then its columns
            int best = -1;
            for (int n = 0; n < static_cast<int>(pins.size()); ++n)
            {
                const auto& p = pins[static_cast<std::size_t>(n)];
                const auto& b = best < 0 ? p : pins[static_cast<std::size_t>(best)];
                const bool before = std::make_pair(p.source, p.target) < std::make_pair(b.source, b.target);
                if (best < 0 || (code == juce::KeyPress::homeKey) == before)
                    best = n;
            }
            dx = dy = 0;
            pin = best;
        }
        else
            return false;
        int to = pin;
        if (dx != 0 || dy != 0)
        {
            // the nearest lens that way: along the line first (the row's or the column's), then the nearest across it
            const auto& from = pins[static_cast<std::size_t>(pin)];
            int bestAlong = 0, bestAcross = 0;
            to = -1;
            for (int n = 0; n < static_cast<int>(pins.size()); ++n)
            {
                const auto& p = pins[static_cast<std::size_t>(n)];
                const int along = dx != 0 ? (p.target - from.target) * dx : (p.source - from.source) * dy;
                const int across = std::abs(dx != 0 ? p.source - from.source : p.target - from.target);
                if (along <= 0)
                    continue;
                if (to < 0 || across < bestAcross || (across == bestAcross && along < bestAlong))
                {
                    to = n;
                    bestAlong = along;
                    bestAcross = across;
                }
            }
            if (to < 0)
                return true; // the grid's edge: the lens stays
        }
        const int line = pins[static_cast<std::size_t>(to)].line;
        select(line);
        updateStops();
        for (auto& cell : cellPool)
            if (cell->pin == to)
                focus::moveTo(*cell, focus::How::keys);
        return true;
    }

    float Matrix::curveGap(const juce::String& lettered)
    {
        // the word from its column (.cv's word) to the remove button (.cap2), as the row letters it, in capitals
        return removeX - curveWordX - widthOf(type::silk(), lettered.toUpperCase());
    }

    juce::String Matrix::curveLettered(const juce::String& curve)
    {
        // D442, way B of coolsynth-etched-questions-10.html?q=1: the short word known synths print (Hydrasynth, Digitone,
        // Iridium), only where the whole one would not keep a bar's name-to-value gap before the button; nothing moves
        juce::String shortWord;
        if (curve == "Exponential")
            shortWord = "Exp";
        else if (curve == "Logarithmic")
            shortWord = "Log";
        return shortWord.isNotEmpty() && curveGap(curve) < curveNear ? shortWord : curve;
    }

    void Matrix::removeLine(int index)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) || shown[static_cast<std::size_t>(index)].fixed)
            return;
        const auto row = shown[static_cast<std::size_t>(index)].row;
        routings.remove(row); // one undo step
        if (changed)
            changed();
    }

    bool Matrix::setAmountFromOutside(int index, float travel, juce::String& error)
    {
        auto* p = amountParameter(index);
        if (p == nullptr)
        {
            error = "it has no amount to set (a connection the engine always makes)";
            return false;
        }
        bringIntoView(index);
        auto& model = synth.getInterfaceModel();
        model.beginDrag(*p);
        routings.setAmount(shown[static_cast<std::size_t>(index)].row, juce::jlimit(-1.0f, 1.0f, juce::jlimit(0.0f, 1.0f, travel) * 2.0f - 1.0f));
        model.endDrag(*p);
        refresh();
        return true;
    }

    juce::StringArray Matrix::choicesFor(int index, Menu menu) const
    {
        if (menu == Menu::curve)
            return pv::modCurveNames();
        // the sources by the names the layer gives them; "scaled by" has Off first, a source does not (D378)
        juce::StringArray names;
        const int layer = juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) ? shown[static_cast<std::size_t>(index)].row.layer : 0;
        for (int i = menu == Menu::source ? 1 : 0; i < sv3::ModSources::count; ++i)
            names.add(routings.sourceName(layer, i));
        if (menu == Menu::via)
            names.set(0, "None"); // Scaled by's row above the groups (D405), as the row's hint says "none"
        return names;
    }

    bool Matrix::choose(int index, Menu menu, const juce::String& choice, juce::String& error)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) || shown[static_cast<std::size_t>(index)].fixed)
        {
            error = "a connection the engine always makes has none";
            return false;
        }
        const auto names = choicesFor(index, menu);
        int found = names.indexOf(choice.trim(), true);
        if (found < 0 && menu != Menu::curve) // the engine's own names too ("Macro 4" for a macro the sound names)
        {
            found = pv::modSourceNames().indexOf(choice.trim(), true);
            if (menu == Menu::source && found == 0)
                found = -1; // no source is not a choice
        }
        else if (found >= 0 && menu == Menu::source)
            ++found; // the menu leaves Off out
        if (found < 0)
        {
            error = "choose one of: " + names.joinIntoString(", ");
            return false;
        }
        bringIntoView(index);
        const auto row = shown[static_cast<std::size_t>(index)].row;
        if (menu == Menu::source)
            routings.setSource(row, found);
        else if (menu == Menu::via)
            routings.setVia(row, found);
        else
            routings.setCurve(row, found);
        if (changed)
            changed();
        return true;
    }

    bool Matrix::makeAt(int source, int target, juce::String& why)
    {
        // A double-click on an empty square of the grid (D378): a routing from that source to that target at 50 %,
        // made in the target's layer
        if (! juce::isPositiveAndBelow(source, gridSources.size()) || ! juce::isPositiveAndBelow(target, gridTargets.size()))
            return false;
        if (std::any_of(pins.begin(), pins.end(), [source, target](const Pin& pin) { return pin.source == source && pin.target == target; }))
            return false; // a lens or a ring is there
        const auto& from = shown[static_cast<std::size_t>(gridSourceLine[static_cast<std::size_t>(source)])].row;
        const auto& to = shown[static_cast<std::size_t>(gridTargetLine[static_cast<std::size_t>(target)])];
        if (to.row.targetId.isEmpty())
        {
            why = to.row.targetName + " can't be a destination here.";
            return false;
        }
        // the drop's check (D415, WP09): a voice's source on an effect route, or a source already on the setting,
        // makes no row
        using Reach = coolsynth::ui::ModRoutings::Reach;
        const auto reach = routings.reach(to.row.layer, from.source, to.row.targetId);
        if (reach == Reach::already)
            return false;
        if (reach == Reach::full)
        {
            const auto kind = to.row.kind == Kind::effectRoute ? Kind::effectRoute : Kind::matrix;
            why = "Layer " + juce::String(to.row.layer == 1 ? "B" : "A") + ": all "
                  + (kind == Kind::effectRoute ? juce::String("effect mod slots") : juce::String("24 mod slots")) + " in use.";
            return false;
        }
        if (reach != Reach::yes || routings.add(to.row.layer, from.source, to.row.targetId, 0.5f) < 0) // one undo step
        {
            why = gridSources[source] + " can't modulate " + to.row.targetName + ".";
            return false;
        }
        if (changed)
            changed();
        return true;
    }

    juce::String Matrix::squareHint(int source, int target) const
    {
        if (! juce::isPositiveAndBelow(source, gridSources.size()) || ! juce::isPositiveAndBelow(target, gridTargets.size()))
            return {};
        if (std::any_of(pins.begin(), pins.end(), [source, target](const Pin& pin) { return pin.source == source && pin.target == target; }))
            return {}; // a lens or a ring: its own words
        const auto& to = shown[static_cast<std::size_t>(gridTargetLine[static_cast<std::size_t>(target)])];
        return gridSources[source] + arrowWord + to.row.targetName + dot + "double-click: add";
    }

    namespace
    {
        /** The grid's square under a point of the Matrix (its source and target), or none. */
        std::optional<std::pair<int, int>> squareUnder(juce::Point<float> inMatrix, const juce::Component& gridArea, int scrollX, int scrollY)
        {
            if (! gridArea.getBounds().toFloat().contains(inMatrix))
                return std::nullopt;
            const auto at = inMatrix - gridArea.getPosition().toFloat() + juce::Point<float>(static_cast<float>(scrollX), static_cast<float>(scrollY));
            if (at.x < gx0 || at.y < gy0)
                return std::nullopt;
            return std::make_pair(static_cast<int>(std::floor((at.y - gy0) / rh)), static_cast<int>(std::floor((at.x - gx0) / cw)));
        }
    }

    void Matrix::mouseMove(const juce::MouseEvent& e)
    {
        // an empty square of the grid says what a double-click does (WP11); the board reads these words after this
        juce::String words;
        if (shownGrid)
            if (const auto square = squareUnder(e.getEventRelativeTo(this).position, *gridArea, gridScrollX, gridScrollY))
                words = squareHint(square->first, square->second);
        if (words != getHelpText())
            setHelpText(words);
    }

    void Matrix::mouseExit(const juce::MouseEvent&) { setHelpText({}); }

    void Matrix::mouseDoubleClick(const juce::MouseEvent& e)
    {
        // an empty square of the grid: the gridArea lets its clicks through to here
        if (! shownGrid || e.mods.isPopupMenu())
            return;
        const auto square = squareUnder(e.getEventRelativeTo(this).position, *gridArea, gridScrollX, gridScrollY);
        if (! square)
            return;
        juce::String why;
        if (! makeAt(square->first, square->second, why) && why.isNotEmpty() && onNotice)
            onNotice(why);
    }

    void Matrix::showMenu(int index, Menu which, juce::Component& near)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) || shown[static_cast<std::size_t>(index)].fixed)
            return;
        // the etched menu (D402): a choice, the current one's lens lit
        const auto& row = shown[static_cast<std::size_t>(index)].row;
        const auto names = choicesFor(index, which);
        // the menu's first item is the choice `first`: a source's menu leaves Off out (D378)
        const int first = which == Menu::source ? 1 : 0;
        const int current = which == Menu::source ? row.source : which == Menu::via ? row.via : row.curve;
        using Etched = coolsynth::panel::Menu;
        Etched::Spec spec;
        spec.choice = true;
        const auto itemOf = [&](int i) { return Etched::Item { Etched::Item::Kind::row, names[i], {}, i + 1, true, i + first == current }; };
        if (which == Menu::source || which == Menu::via)
        {
            // in four groups side by side, as the page has them (D402); a source the page does not list (MPE's pressure
            // and slide) stands under Playing. Scaled by in the same groups, "None" a row above them (D405)
            if (which == Menu::via)
            {
                spec.head = "Scaled by";
                spec.above.push_back(itemOf(0));
            }
            spec.columns = { { "Macros", {} }, { "Envelopes", {} }, { "LFOs and random", {} }, { "Playing", {} } };
            using S = sv3::ModSource;
            const std::vector<std::vector<S>> groups {
                { S::macro1, S::macro2, S::macro3, S::macro4, S::macro5, S::macro6, S::macro7, S::macro8 },
                { S::env1, S::env2, S::env3, S::genv },
                { S::lfo1, S::lfo2, S::glfo1, S::glfo2, S::step, S::chaos, S::drift, S::noteRandom },
                { S::velocity, S::releaseVelocity, S::key, S::aftertouch, S::wheel, S::bend, S::expression } };
            std::vector<bool> placedAlready(static_cast<std::size_t>(names.size()), false);
            if (which == Menu::via)
                placedAlready[0] = true; // None, above
            for (std::size_t g = 0; g < groups.size(); ++g)
                for (const auto s : groups[g])
                    if (const int i = static_cast<int>(s) - first; juce::isPositiveAndBelow(i, names.size()))
                    {
                        spec.columns[g].items.push_back(itemOf(i));
                        placedAlready[static_cast<std::size_t>(i)] = true;
                    }
            for (int i = 0; i < names.size(); ++i)
                if (! placedAlready[static_cast<std::size_t>(i)])
                    spec.columns[3].items.push_back(itemOf(i));
        }
        else
        {
            spec.head = "Curve";
            spec.columns.push_back({});
            for (int i = 0; i < names.size(); ++i)
                spec.columns.front().items.push_back(itemOf(i));
        }
        juce::Component::SafePointer<Matrix> self(this);
        Etched::showFor(near, std::move(spec), [self, row, which, first](int chosen)
        {
            if (self == nullptr || chosen == 0)
                return;
            const int choice = chosen - 1 + first;
            if (which == Menu::source)
                self->routings.setSource(row, choice); // one undo step
            else if (which == Menu::via)
                self->routings.setVia(row, choice);
            else
                self->routings.setCurve(row, choice);
            if (self->changed)
                self->changed();
        });
    }

    juce::String Matrix::says() const
    {
        juce::StringArray out;
        out.add(juce::String("the Matrix as a ") + (shownGrid ? "grid" : "list") + "; new modulation: drag a source onto a knob (the drag tool)");
        static const char* const groupNames[] { "Layer A", "Layer B", "Master effects" };
        for (int g = 0; g < 3; ++g)
        {
            out.add("  0" + juce::String(g + 1) + " " + groupNames[g] + ", " + juce::String(groupCount(g)) + (g < 2 ? " of 24" : "") + ":");
            bool foldSaid = false;
            for (std::size_t n = 0; n < listed.size(); ++n)
            {
                const int index = listed[n];
                const auto& l = shown[static_cast<std::size_t>(index)];
                if (l.group != g)
                    continue;
                if (l.fixed && ! foldSaid) // the fold's line before the rows it opened on
                {
                    out.add("    " + juce::String(juce::CharPointer_UTF8("\xe2\x96\xbe ")) + juce::String(fixedCount(g)) + " fixed (matrix.fixed."
                            + (g == 1 ? "B" : "A") + ", open)");
                    foldSaid = true;
                }
                juce::String text = "    " + juce::String(static_cast<int>(n) + 1) + ". " + l.source + arrowWord + l.row.targetName + "   ";
                if (l.fixed)
                    text << "fixed";
                else
                    text << amountText(index) << "   scaled by " << (l.via.isEmpty() ? juce::String("nothing") : l.via) << "   " << l.curve;
                if (l.row.stale)
                    text << "   stale";
                if (index == selected)
                    text << "   (selected)";
                out.add(text);
            }
            if (g < 2 && ! foldSaid && fixedCount(g) > 0) // folded: its line in the rows' place
                out.add("    " + juce::String(juce::CharPointer_UTF8("\xe2\x96\xb8 ")) + juce::String(fixedCount(g)) + " fixed (matrix.fixed."
                        + (g == 1 ? "B" : "A") + ", folded)");
        }
        if (! shownGrid && maxScroll() > 0)
            out.add("  (the list scrolls: " + juce::String(scroll) + " of " + juce::String(maxScroll()) + " design pixels; a row clicked by its name comes into view)");
        return out.joinIntoString("\n");
    }

    // ---- Drawing ---------------------------------------------------------------------------------------------------

    void Matrix::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        listButton.paintStill(g, listButtonArea);
        gridButton.paintStill(g, gridButtonArea);
        {
            const auto words = juce::String("New modulation: drag a source onto a knob").toUpperCase();
            letter(g, type::silk(), p.dim, words, rightEdge - widthOf(type::silk(), words), toolsMiddle);
        }
        if (shownGrid)
            paintGrid(g);
        else
            paintList(g);
        paintRule(g, static_cast<float>(getHeight()) - 1.0f);
    }

    void Matrix::paintList(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        const auto silk = type::silk();
        for (std::size_t i = 0; i < headX.size(); ++i)
            letter(g, silk, p.dim, juce::String(headWords[i]).toUpperCase(), headX[i], headsMiddle);

        juce::Graphics::ScopedSaveState clip(g);
        const auto area = listArea->getBounds();
        g.reduceClipRegion(area);
        const auto top = static_cast<float>(area.getY() - scroll);
        static const char* const groupNames[] { "Layer A", "Layer B", "Master effects" };
        for (int group = 0; group < 3; ++group)
        {
            // .mh: its number in --gen, its name, its count, a line to the end
            const float y = top + static_cast<float>(groupY[static_cast<std::size_t>(group)]);
            if (y > static_cast<float>(area.getBottom()) || y + headHeight < static_cast<float>(area.getY()))
                continue;
            const float middle = y + headHeight * 0.5f;
            // its number on the rows' lamp line, its name on their names' line (D406)
            letter(g, numberFont(), p.source, "0" + juce::String(group + 1), static_cast<float>(rowX) + dotX, middle);
            const auto name = juce::String(groupNames[group]).toUpperCase();
            const auto count = (juce::String(groupCount(group)) + (group < 2 ? " of 24" : "")).toUpperCase();
            float x = static_cast<float>(rowX) + sourceX;
            letter(g, silk, p.ink, name, x, middle);
            x += widthOf(silk, name) + 10.0f;
            letter(g, silk, p.dim, count, x, middle);
            x += widthOf(silk, count) + 10.0f;
            g.setColour(p.line);
            g.fillRect(std::round(x), y + 4.0f, rightEdge - std::round(x), 1.0f); // on a whole pixel (D406)
        }
        for (std::size_t n = 0; n < listed.size(); ++n)
        {
            const float y = top + static_cast<float>(lineY[n]);
            if (y + rowHeight >= static_cast<float>(area.getY()) && y <= static_cast<float>(area.getBottom()))
                paintLine(g, static_cast<int>(n), y);
        }
        for (int layer = 0; layer < 2; ++layer)
            if (const int at = foldY[static_cast<std::size_t>(layer)]; at >= 0)
                paintFold(g, layer, top + static_cast<float>(at));
        // a list that does not fit: the browser drawing's thumb at its right edge (D412)
        if (const int most = maxScroll(); most > 0)
        {
            const auto along = thumbAlong(static_cast<float>(area.getY()), static_cast<float>(area.getHeight()), static_cast<float>(contentHeight), static_cast<float>(scroll));
            g.setColour(p.dash);
            g.fillRoundedRectangle(rightEdge - thumbInset - thumbWidth, along.getStart(), thumbWidth, along.getLength(), thumbRound);
        }
    }

    void Matrix::paintFold(juce::Graphics& g, int layer, float y)
    {
        // .fold, as the drawing's "▸ Effects: Delay, Reverb": 24 high, 4 round, a dashed 1 px edge in --dash, ▸ or ▾
        // and its words in .silk at 11 in (WP11: "6 fixed", the layer's own count)
        const auto& p = skin().colours;
        const juce::Rectangle<float> box { static_cast<float>(rowX), y, static_cast<float>(rowWidth), 24.0f };
        juce::Path edge, dashed;
        edge.addRoundedRectangle(box.reduced(0.5f), 3.5f);
        const float dashes[] { 3.0f, 3.0f };
        juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
        g.setColour(p.dash);
        g.fillPath(dashed);
        const float middle = box.getCentreY();
        const bool open = view.fixedRowsOpen[static_cast<std::size_t>(layer)];
        // the rack's fold lines' inset: the arrow and the words 11 in (D406)
        triangle(g, p.dim, { box.getX() + 11.0f + 0.66f * 9.5f * 0.5f, middle }, 9.5f, open);
        letter(g, type::silk(), p.dim, (juce::String(fixedCount(layer)) + " fixed").toUpperCase(), box.getX() + 11.0f + 0.66f * 9.5f, middle);
    }

    void Matrix::paintLine(juce::Graphics& g, int place, float y)
    {
        const auto& p = skin().colours;
        const int index = listed[static_cast<std::size_t>(place)];
        const auto& l = shown[static_cast<std::size_t>(index)];
        const auto silk = type::silk();
        const float x = static_cast<float>(rowX), middle = y + rowHeight * 0.5f;
        // every other row from the first of its group, and again from the first under an open fold
        int inGroup = 0;
        for (int i = place - 1; i >= 0; --i)
        {
            const auto& before = shown[static_cast<std::size_t>(listed[static_cast<std::size_t>(i)])];
            if (before.group != l.group || before.fixed != l.fixed)
                break;
            ++inGroup;
        }
        // .mr.fixed at 62 %. A stale row the same way: pale and still working (D404)
        const bool dim = l.fixed || l.row.stale;
        if (dim)
            g.beginTransparencyLayer(0.62f);
        const juce::Rectangle<float> plate { x, y, static_cast<float>(rowWidth), static_cast<float>(rowHeight) };
        if (index == selected)
        {
            // the chosen row (D396, look B of coolsynth-etched-matrix-states.html): the sound list's wash (--sel), and a
            // bar 3 wide in the panel's orange at its left edge, inside its round corners (inset 3px 0 0 --gen)
            g.setColour(p.selection);
            g.fillRoundedRectangle(plate, 4.0f);
            juce::Graphics::ScopedSaveState s(g);
            juce::Path round;
            round.addRoundedRectangle(plate, 4.0f);
            g.reduceClipRegion(round);
            g.setColour(p.source);
            g.fillRect(plate.withWidth(3.0f));
        }
        else if (inGroup % 2 == 0) // .mr:nth-child(odd): every other row from the first of its group
        {
            g.setColour(p.stripe);
            g.fillRoundedRectangle(plate, 4.0f);
        }
        const auto colour = sourceColour(l.row.source);
        const juce::Rectangle<float> lens { x + dotX, middle - 4.5f, 9.0f, 9.0f };
        g.setColour(colour);
        if (l.fixed) // .ring: 9 across, a 2 px edge in the source's colour
            g.drawEllipse(lens.reduced(1.0f), 2.0f);
        else // .dot
            g.fillEllipse(lens);
        letter(g, silk, p.ink, l.source.toUpperCase(), x + sourceX, middle);
        if (l.fixed)
            letter(g, silk, p.dim, juce::String("fixed").toUpperCase(), x + amountX, middle);
        else
        {
            // .amt: the little screen's glass, 7 round, with the crisp glass edge, and its middle line (u)
            const juce::Rectangle<float> ground { x + amountX + AmountBar::groundX - 2.0f, y + 9.0f, AmountBar::groundWidth, AmountBar::groundHeight };
            g.setColour(p.screen);
            g.fillRoundedRectangle(ground, 7.0f);
            kit::drawSetInEdge(g, skin(), ground, 7.0f);
            g.setColour(juce::Colours::white.withAlpha(0.28f));
            g.fillRect(ground.getCentreX(), ground.getY() + 2.0f, 1.0f, ground.getHeight() - 4.0f);
        }
        {
            // the arrow (.wire, 1.4 wide)
            juce::Path arrow;
            const float ax = x + arrowX, ay = y + 11.0f;
            arrow.startNewSubPath(ax + 1.0f, ay + 5.0f);
            arrow.lineTo(ax + 18.0f, ay + 5.0f);
            arrow.startNewSubPath(ax + 13.0f, ay + 1.0f);
            arrow.lineTo(ax + 18.0f, ay + 5.0f);
            arrow.lineTo(ax + 13.0f, ay + 9.0f);
            g.setColour(p.trace);
            g.strokePath(arrow, juce::PathStrokeType(1.4f));
        }
        // a row with no destination (only a host or a file makes one) has no target to print; its place stays empty
        if (const auto& tag = l.row.targetTag; tag.isNotEmpty())
        {
            const float w = tagWidth(tag);
            const bool plain = ! (tag.startsWith("G") || tag.startsWith("P") || tag.startsWith("F") || tag.startsWith("I"));
            kit::drawTag(g, skin(), { x + targetX, middle - 8.0f, w, 16.0f }, tag, tagColour(tag), plain ? std::optional<juce::Colour>(p.panel) : std::nullopt);
            letter(g, silk, p.ink, l.target().toUpperCase(), x + targetX + w + 8.0f, middle);
        }
        if (l.via.isNotEmpty())
        {
            g.setColour(sourceColour(l.row.via));
            g.fillEllipse(x + viaX, middle - 4.5f, 9.0f, 9.0f);
            letter(g, silk, p.ink, (times + " " + l.via).toUpperCase(), x + viaX + 17.0f, middle);
        }
        if (! l.fixed)
        {
            // D431: each curve its own mark, 1.5 wide in the ink
            g.setColour(p.ink);
            g.strokePath(curveMark(juce::jlimit(0, pv::modCurveNames().size() - 1, l.row.curve)), juce::PathStrokeType(1.5f),
                         juce::AffineTransform::translation(x + curveX, y + 9.0f));
            letter(g, silk, p.dim, curveLettered(l.curve).toUpperCase(), x + curveWordX, middle); // D442: "Exp", "Log" where the whole word does not fit
            if (juce::isPositiveAndBelow(place, static_cast<int>(rowPool.size())))
                rowPool[static_cast<std::size_t>(place)]->remove.paintStill(g, { x + removeX, y + 3.0f, 30.0f, 26.0f });
        }
        if (dim)
            g.endTransparencyLayer();
    }

    void Matrix::paintGrid(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        juce::Graphics::ScopedSaveState clip(g);
        const auto area = gridArea->getBounds();
        g.reduceClipRegion(area);
        const juce::Point<float> o { static_cast<float>(area.getX() - gridScrollX), static_cast<float>(area.getY() - gridScrollY) };
        const int ns = gridSources.size(), nt = gridTargets.size();
        const auto font = pinsFont();
        // the sources: a line across, a dot in its colour, its name
        for (int i = 0; i < ns; ++i)
        {
            const float y = o.y + gy0 + static_cast<float>(i) * rh + rh * 0.5f;
            g.setColour(p.line);
            g.drawLine(o.x + gx0 - 14.0f, y + 0.5f, o.x + gx0 + static_cast<float>(nt) * cw - cw * 0.5f + 12.0f, y + 0.5f, 1.0f); // on the pixels' middles (D406)
            g.setColour(sourceColour(shown[static_cast<std::size_t>(gridSourceLine[static_cast<std::size_t>(i)])].row.source));
            g.fillEllipse(o.x + dotX, y - 4.5f, 9.0f, 9.0f); // on the list's lamp line, as large (D406)
            letterOnBaseline(g, font, p.ink, gridSources[i].toUpperCase(), o.x + sourceX, y + 3.5f); // on the list's names line (D406)
        }
        // the targets: a line down, and over it, turned 52 degrees, its layer's letter, its tag and its name
        for (int j = 0; j < nt; ++j)
        {
            const auto& l = shown[static_cast<std::size_t>(gridTargetLine[static_cast<std::size_t>(j)])];
            const float x = o.x + gx0 + static_cast<float>(j) * cw + cw * 0.5f;
            g.setColour(p.line);
            g.drawLine(x + 0.5f, o.y + gy0 - 6.0f, x + 0.5f, o.y + gy0 + static_cast<float>(ns) * rh - rh * 0.5f + 12.0f, 1.0f);
            juce::Graphics::ScopedSaveState turned(g);
            g.addTransform(juce::AffineTransform::rotation(juce::degreesToRadians(-52.0f)).translated(x - 3.0f, o.y + gy0 - 14.0f));
            letterOnBaseline(g, font, p.dim, l.owner, 0.0f, 0.0f);
            const auto& tag = l.row.targetTag;
            const float tw = static_cast<float>(tag.length()) * 6.0f + 7.0f;
            if (tag.isNotEmpty())
            {
                const bool plain = ! (tag.startsWith("G") || tag.startsWith("P") || tag.startsWith("F") || tag.startsWith("I"));
                g.setColour(tagColour(tag));
                g.fillRoundedRectangle(14.0f, -9.0f, tw, 11.0f, 2.0f);
                letterOnBaseline(g, type::glassTag(), plain ? p.panel : p.onTag, tag, 17.5f, -0.5f);
            }
            letterOnBaseline(g, font, p.ink, l.target().toUpperCase(), tw + 20.0f, 0.0f);
        }
        // the chosen lens's row line and column line in the lettering's ink (D396, look B), under the lenses
        for (const auto& pin : pins)
            if (pin.line == selected && selected >= 0)
            {
                const float y = o.y + gy0 + static_cast<float>(pin.source) * rh + rh * 0.5f, x = o.x + gx0 + static_cast<float>(pin.target) * cw + cw * 0.5f;
                g.setColour(p.ink);
                g.drawLine(o.x + gx0 - 14.0f, y + 0.5f, o.x + gx0 + static_cast<float>(nt) * cw - cw * 0.5f + 12.0f, y + 0.5f, 1.0f);
                g.drawLine(x + 0.5f, o.y + gy0 - 6.0f, x + 0.5f, o.y + gy0 + static_cast<float>(ns) * rh - rh * 0.5f + 12.0f, 1.0f);
            }
        // a hole where no routing is
        for (int i = 0; i < ns; ++i)
            for (int j = 0; j < nt; ++j)
                if (std::none_of(pins.begin(), pins.end(), [i, j](const Pin& pin) { return pin.source == i && pin.target == j; }))
                {
                    const juce::Rectangle<float> hole { o.x + gx0 + static_cast<float>(j) * cw + cw * 0.5f - 3.5f, o.y + gy0 + static_cast<float>(i) * rh + rh * 0.5f - 3.5f, 7.0f, 7.0f };
                    g.setColour(p.screen);
                    g.fillEllipse(hole);
                    g.setColour(p.dash);
                    g.drawEllipse(hole.reduced(0.5f), 1.0f);
                }
        // the legend under it
        const float legend = o.y + gy0 + static_cast<float>(ns) * rh + 8.0f + 2.0f + 4.75f;
        const auto silk = type::silk();
        float x = static_cast<float>(area.getX());
        for (const auto* words : { "Lens: modulation, larger for a larger amount", "\xc2\xb7", "Ring: fixed" }) // WP11 (D403)
        {
            const auto text = juce::String(juce::CharPointer_UTF8(words)).toUpperCase();
            letter(g, silk, p.dim, text, x - static_cast<float>(gridScrollX), legend);
            x += widthOf(silk, text) + 16.0f;
        }
        // the grid going on further down or across: the list's thumb (D412), across at the bottom edge the same way
        const float content = gy0 + rh * static_cast<float>(ns) + 8.0f + 2.0f + 9.5f + 8.0f, wide = gx0 + cw * static_cast<float>(nt) + 110.0f;
        const float h = static_cast<float>(area.getHeight()), w = static_cast<float>(area.getWidth());
        g.setColour(p.dash);
        if (content > h + 0.5f)
        {
            const auto along = thumbAlong(static_cast<float>(area.getY()), h, content, static_cast<float>(gridScrollY));
            g.fillRoundedRectangle(rightEdge - thumbInset - thumbWidth, along.getStart(), thumbWidth, along.getLength(), thumbRound);
        }
        if (wide > w + 0.5f)
        {
            const auto along = thumbAlong(static_cast<float>(area.getX()), w, wide, static_cast<float>(gridScrollX));
            g.fillRoundedRectangle(along.getStart(), static_cast<float>(area.getBottom()) - thumbInset - thumbWidth, along.getLength(), thumbWidth, thumbRound);
        }
    }
}
