#include "plugin/panel/Matrix.h"

#include <algorithm>
#include <cmath>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/Modulation.h"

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
        const juce::Rectangle<float> listButtonArea { 17.0f, 10.0f, 61.7f, 26.0f };
        const juce::Rectangle<float> gridButtonArea { 86.7f, 10.0f, 64.91f, 26.0f };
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

        juce::Font pinsFont() { return kit::cssFont(kit::Face::labelBold, 9.5f, 0.08f); } // .pins text, uppercase
        juce::Font valueFont() { return kit::cssFont(kit::Face::mono, 9.0f); }            // .pins .val
        juce::Font numberFont() { return kit::cssFont(kit::Face::mono, 10.0f); }          // .kv, .mh .no

        /** A tag as the Matrix draws it (.tag): its lettering's width and 5 each side, 16 high. */
        float tagWidth(const juce::String& tag) { return widthOf(kit::tagFont(), tag) + 10.0f; }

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

    juce::String Matrix::percent(float amount)
    {
        // the drawing's pct(): one decimal under 5 %, else whole
        const float a = 100.0f * amount;
        return (std::abs(amount) < 0.05f ? juce::String(a, 1) : juce::String(juce::roundToInt(a))) + "%";
    }

    // ---- The parts of a row ----------------------------------------------------------------------------------------

    /** What scales a row, or its curve: a click opens the menu of the choices. Its words are in the kept image. */
    class Matrix::MenuCell final : public juce::Component, public Clickable
    {
    public:
        MenuCell(Matrix& o, int i, bool scaledBy) : owner(o), index(i), via(scaledBy)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void click() override { owner.showMenu(index, via, *this); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        Matrix& owner;
        const int index;
        const bool via;
    };

    /** A row of the list (.mr): its still parts are in the Matrix's kept image; it holds the parts a click works. A
        click on the row itself selects it. */
    class Matrix::Row final : public juce::Component, public Clickable
    {
    public:
        Row(Matrix& o, int i)
            : owner(o), index(i), bar(o, i), remove(o.skin(), o.repaints(), times, false), via(o, i, true), curve(o, i, false)
        {
            setMouseClickGrabsKeyboardFocus(false);
            remove.square = true;
            remove.onClick = [this] { owner.removeLine(index); };
            bar.setBounds(juce::roundToInt(amountX) - 2, 6, juce::roundToInt(numberEnd - amountX) + 4, 20);
            remove.setBounds(juce::roundToInt(removeX), 3, 30, 26);
            via.setBounds(juce::roundToInt(viaX), 0, 170, rowHeight);
            curve.setBounds(juce::roundToInt(curveX), 0, 76, rowHeight);
            for (auto* c : std::initializer_list<juce::Component*> { &bar, &remove, &via, &curve })
                addChildComponent(*c);
        }

        void click() override { owner.select(index); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::listItem,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        Matrix& owner;
        const int index;
        AmountBar bar;
        CapButton remove;
        MenuCell via, curve;
    };

    /** A routing in the grid: a lit lens, larger for a larger amount, its amount beside it; a ring for a connection
        the engine always makes. It paints all of itself, since its size follows the amount; the board's lines and
        holes are in the kept image. A click selects its routing. */
    class Matrix::Cell final : public juce::Component, public Clickable
    {
    public:
        explicit Cell(Matrix& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        int pin = -1;
        static constexpr float middle = 17.0f; // the lens's centre in the cell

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

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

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
            // GAP (WP05 question): a stale routing in the grid: here dimmed as the list's built-in rows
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
                const auto value = Matrix::percent(shownAmount).dropLastCharacters(1);
                letterOnBaseline(g, valueFont(), p.dim, value, at.x + rad + 4.0f, at.y + rad + 3.0f);
            }
            if (routing.row.stale)
                g.endTransparencyLayer();
            if (shownChosen)
            {
                // GAP (WP05 question): no drawing shows a selected lens; here the drawing's selected chip's outline
                // (.chip.sel: 2 px in --text, 1 px off)
                g.setColour(p.ink);
                g.drawEllipse(disc(outer + 2.0f), 2.0f);
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        Matrix& owner;
        float shownAmount = -9.0f;
        bool shownChosen = false;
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
        if (painted && amount == value && c == colour)
            return;
        painted = true;
        value = amount;
        colour = c;
        if (juce::isPositiveAndBelow(index, static_cast<int>(owner.shown.size())))
        {
            const auto& l = owner.shown[static_cast<std::size_t>(index)];
            setTitle(l.source + arrowWord + l.row.targetName);
            // GAP (WP05 question): the hint line's words for an amount
            setHelpText(l.source + arrowWord + l.row.targetName + ": " + text() + dot + "drag left or right, Shift for fine" + dot
                        + "double-click: none" + dot + "the wheel: a step");
        }
        if (visibleWithin(*this))
            owner.repaints().ask(*this);
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    }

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
            g.setColour(p.number);
            g.setFont(numberFont());
            kit::shapedText(g, text(), numberArea(), juce::Justification::centredRight, false);
        }
    }

    void Matrix::AmountBar::mouseDown(const juce::MouseEvent& e)
    {
        dragging = false;
        downX = e.position.x;
        dragStart = value;
    }

    void Matrix::AmountBar::mouseDrag(const juce::MouseEvent& e)
    {
        auto* p = owner.amountParameter(index);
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
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(index)].row, dragStart);
        owner.refresh();
    }

    void Matrix::AmountBar::mouseUp(const juce::MouseEvent&)
    {
        if (dragging)
            if (auto* p = owner.amountParameter(index))
                owner.synth.getInterfaceModel().endDrag(*p);
        dragging = false;
    }

    void Matrix::AmountBar::mouseDoubleClick(const juce::MouseEvent& e)
    {
        if (owner.amountParameter(index) == nullptr || e.mods.isPopupMenu())
            return;
        if (numberArea().contains(e.position))
            openTyping();
        else
        {
            owner.routings.setAmount(owner.shown[static_cast<std::size_t>(index)].row, 0.0f); // one undo step
            owner.refresh();
        }
    }

    void Matrix::AmountBar::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        auto* p = owner.amountParameter(index);
        if (p == nullptr)
            return;
        if (const int steps = wheelSteps(wheel, wheelSum); steps != 0)
        {
            owner.synth.getInterfaceModel().nudge(*p, static_cast<float>(steps) * wheelStep);
            owner.refresh();
        }
    }

    bool Matrix::AmountBar::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::returnKey && owner.amountParameter(index) != nullptr)
        {
            openTyping();
            return true;
        }
        return false;
    }

    void Matrix::AmountBar::focusGained(FocusChangeType) { owner.bringIntoView(index); }

    bool Matrix::AmountBar::setTypedText(const juce::String& typed)
    {
        // As the number reads: a percentage, "-35", "-35%" or "-35 %"
        const auto t = typed.trim().removeCharacters("% ");
        if (owner.amountParameter(index) == nullptr || t.isEmpty() || ! t.containsOnly("+-.0123456789"))
            return false;
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(index)].row, juce::jlimit(-1.0f, 1.0f, t.getFloatValue() / 100.0f));
        owner.refresh();
        return true;
    }

    void Matrix::AmountBar::openTyping()
    {
        if (typingBox != nullptr)
            return;
        retiredBox.reset();
        // GAP (WP05 question): no drawing shows the typing box; as a knob's (WP04), the little screen's glass
        const auto& p = owner.skin().colours;
        typingBox = std::make_unique<juce::TextEditor>();
        auto& box = *typingBox;
        box.setFont(numberFont());
        box.setJustification(juce::Justification::centredRight);
        box.setIndents(2, 0);
        box.setBorder({});
        box.setColour(juce::TextEditor::backgroundColourId, p.screen);
        box.setColour(juce::TextEditor::textColourId, p.wellInk);
        box.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        box.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        box.setColour(juce::CaretComponent::caretColourId, p.wellInk);
        box.setText(text(), false);
        box.setSelectAllWhenFocused(true);
        box.onReturnKey = [this]
        {
            const auto typed = typingBox->getText();
            closeTyping();
            (void) setTypedText(typed);
        };
        box.onEscapeKey = [this] { closeTyping(); };
        box.onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<AmountBar>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
        box.setBounds(numberArea().expanded(2.0f, 1.0f).getSmallestIntegerContainer());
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
        struct Value final : juce::AccessibilityTextValueInterface
        {
            explicit Value(AmountBar& b) : bar(b) {}
            bool isReadOnly() const override { return bar.owner.amountParameter(bar.index) == nullptr; }
            juce::String getCurrentValueAsString() const override { return bar.text(); }
            void setValueAsString(const juce::String& text) override { (void) bar.setTypedText(text); }
            AmountBar& bar;
        };
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                            juce::AccessibilityHandler::Interfaces { std::make_unique<Value>(*this) });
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
        // GAP (WP05 question): the hint line's words for these
        listButton.setHelpText("The routings as a list" + dot + "click");
        gridButton.setHelpText("The routings as a grid" + dot + "click");
        listButton.setBounds(listButtonArea.getSmallestIntegerContainer());
        gridButton.setBounds(gridButtonArea.getSmallestIntegerContainer());
        addAndMakeVisible(listButton);
        addAndMakeVisible(gridButton);
        listArea = std::make_unique<juce::Component>();
        gridArea = std::make_unique<juce::Component>();
        for (auto* area : { listArea.get(), gridArea.get() })
        {
            area->setInterceptsMouseClicks(false, true);
            addAndMakeVisible(*area);
        }
        map.add("matrix", *this);
        map.add("matrix.list", listButton, [this] { return juce::String("button, ") + (listButton.isLit() ? "lit" : "unlit"); });
        map.add("matrix.grid", gridButton, [this] { return juce::String("button, ") + (gridButton.isLit() ? "lit" : "unlit"); });
        shownGrid = view.matrixAsGrid;
    }

    Matrix::~Matrix()
    {
        for (auto& row : rowPool)
            for (auto* part : std::initializer_list<juce::Component*> { row.get(), &row->bar, &row->remove, &row->via, &row->curve })
                map.remove(*part);
        for (auto& cell : cellPool)
            map.remove(*cell);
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
        // and chaos --lfo, the rest --text. GAP (WP05 question): the sources the drawing has no chip for (drift,
        // aftertouch, MPE, pitch bend, expression) take --text here
        const auto& p = skin().colours;
        using S = sv3::ModSource;
        switch (static_cast<S>(source))
        {
            case S::macro1: return p.macro[0];
            case S::macro2: return p.macro[1];
            case S::macro3: return p.macro[2];
            case S::macro4: return p.macro4;
            case S::env1: case S::env2: case S::env3: case S::genv: return p.envelope;
            case S::lfo1: case S::lfo2: case S::glfo1: case S::glfo2: case S::step: case S::chaos: return p.lfo;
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
            // GAP (WP05 question): which layer an effect route belongs to is not printed; its grid letter is "M" on a
            // master effect, as the drawing's, and the layer's on an insert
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
        for (std::size_t i = 0; i < shown.size() && i < rowPool.size(); ++i)
            if (! shown[i].fixed)
                rowPool[i]->bar.show(shown[i].row.amount, sourceColour(shown[i].row.source));
        for (auto& cell : cellPool)
            cell->update();
    }

    void Matrix::rebuild()
    {
        // The list's content: a group's head, then its rows; 12 between groups
        lineY.assign(shown.size(), 0);
        int y = groupGap;
        std::size_t i = 0;
        for (int g = 0; g < 3; ++g)
        {
            groupY[static_cast<std::size_t>(g)] = y;
            y += headHeight + headGap;
            for (; i < shown.size() && shown[i].group == g; ++i)
            {
                lineY[i] = y;
                y += rowHeight;
            }
            if (g < 2)
                y += groupGap;
        }
        contentHeight = y;

        // The rows, from the pool; their names in the map
        while (rowPool.size() < shown.size())
        {
            auto row = std::make_unique<Row>(*this, static_cast<int>(rowPool.size()));
            listArea->addChildComponent(*row);
            rowPool.push_back(std::move(row));
        }
        for (std::size_t n = 0; n < rowPool.size(); ++n)
        {
            auto& row = *rowPool[n];
            const auto base = "matrix.row." + juce::String(static_cast<int>(n) + 1);
            const bool present = n < shown.size();
            const bool fixed = present && shown[n].fixed;
            for (auto* part : std::initializer_list<juce::Component*> { &row, &row.bar, &row.remove, &row.via, &row.curve })
                map.remove(*part);
            for (auto* part : std::initializer_list<juce::Component*> { &row.bar, &row.remove, &row.via, &row.curve })
                part->setVisible(present && ! fixed);
            if (! present)
                continue;
            const auto& l = shown[n];
            const auto where = [this, &row] { return visibleWithin(row) ? juce::String() : juce::String(" (not in view)"); };
            row.setTitle(l.source + arrowWord + l.row.targetName);
            // GAP (WP05 question): the hint line's words for a row, its remove button, its "scaled by" and its curve
            row.setHelpText(l.source + arrowWord + l.row.targetName + (l.fixed ? ": always made by the engine" : ": " + percent(l.row.amount))
                            + dot + "click to select");
            map.add(base, row, [this, n, where]
            {
                if (n >= shown.size())
                    return juce::String();
                const auto& line = shown[n];
                juce::String text = "routing, " + line.source + arrowWord + line.row.targetName;
                if (line.fixed)
                    text << ", always made by the engine";
                else
                    text << ", " << percent(line.row.amount) << ", scaled by " << (line.via.isEmpty() ? juce::String("nothing") : line.via) << ", " << line.curve;
                if (line.row.stale)
                    text << ", stale (the slot no longer has that setting)";
                if (static_cast<int>(n) == selected)
                    text << " (selected)";
                return text + where();
            });
            if (fixed)
                continue;
            row.remove.setHelpText("Remove this routing" + dot + "click");
            row.via.setHelpText("Scaled by: " + (l.via.isEmpty() ? juce::String("nothing") : l.via) + dot + "click to choose");
            row.curve.setHelpText("Curve: " + l.curve + dot + "click to choose");
            row.bar.show(l.row.amount, sourceColour(l.row.source));
            map.add(base + ".amount", row.bar, [&row, where] { return "amount, " + row.bar.text() + where(); });
            map.add(base + ".remove", row.remove, [where] { return "button, removes the routing" + where(); });
            map.add(base + ".via", row.via, [this, n, where]
            {
                return "scaled by, " + (n < shown.size() && shown[n].via.isNotEmpty() ? shown[n].via : juce::String("nothing"))
                       + " (click with a choice: one of the sources, or Off)" + where();
            });
            map.add(base + ".curve", row.curve, [this, n, where]
            {
                return "curve, " + (n < shown.size() ? shown[n].curve : juce::String()) + " (click with a choice: "
                       + pv::modCurveNames().joinIntoString(", ") + ")" + where();
            });
        }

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
            cell.setTitle(l.source + arrowWord + l.row.targetName);
            cell.setHelpText(l.source + arrowWord + l.row.targetName + (l.fixed ? ": always made by the engine" : ": " + percent(l.row.amount))
                             + dot + "click to select");
            map.add(cellName(l), cell, [this, &cell]
            {
                const int line = cell.line();
                if (line < 0)
                    return juce::String();
                const auto& at = shown[static_cast<std::size_t>(line)];
                return juce::String(at.fixed ? "ring, " : "lens, ") + at.source + arrowWord + at.row.targetName + ", "
                       + (at.fixed ? juce::String("always made by the engine") : percent(at.row.amount)) + (line == selected ? " (selected)" : "")
                       + (visibleWithin(cell) ? juce::String() : juce::String(" (not in view)"));
            });
            cell.update();
        }

        // the selection follows its routing, wherever it went
        selected = -1;
        for (std::size_t n = 0; n < shown.size() && selectedKey.isNotEmpty(); ++n)
            if (keyOf(shown[n].row) == selectedKey)
                selected = static_cast<int>(n);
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
            const bool present = n < shown.size();
            const int y = present ? lineY[n] - scroll : 0;
            row.setBounds(rowX, y, rowWidth, rowHeight);
            row.setVisible(present && listShowing() && y + rowHeight > 0 && y < height);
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
            cell->setBounds(juce::roundToInt(x - Cell::middle), juce::roundToInt(y - Cell::middle), 66, 36);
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
            const int y = lineY[static_cast<std::size_t>(index)], height = listArea->getHeight();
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
        if (listShowing())
            remake(); // the list's lit row is in its kept image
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

    juce::StringArray Matrix::choicesFor(int index, bool via) const
    {
        if (! via)
            return pv::modCurveNames();
        juce::StringArray names;
        const int layer = juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) ? shown[static_cast<std::size_t>(index)].row.layer : 0;
        for (int i = 0; i < sv3::ModSources::count; ++i)
            names.add(routings.sourceName(layer, i));
        return names;
    }

    bool Matrix::choose(int index, bool via, const juce::String& choice, juce::String& error)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) || shown[static_cast<std::size_t>(index)].fixed)
        {
            error = "a connection the engine always makes has neither";
            return false;
        }
        const auto names = choicesFor(index, via);
        int found = names.indexOf(choice.trim(), true);
        if (found < 0 && via) // the engine's own names too ("Macro 4" for a macro the sound names)
            found = pv::modSourceNames().indexOf(choice.trim(), true);
        if (found < 0)
        {
            error = "choose one of: " + names.joinIntoString(", ");
            return false;
        }
        bringIntoView(index);
        const auto row = shown[static_cast<std::size_t>(index)].row;
        if (via)
            routings.setVia(row, found);
        else
            routings.setCurve(row, found);
        if (changed)
            changed();
        return true;
    }

    void Matrix::showMenu(int index, bool via, juce::Component& near)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) || shown[static_cast<std::size_t>(index)].fixed)
            return;
        // GAP (WP05 question): the menus' look in the etched panel; here JUCE's own, as today's learn menu
        const auto& row = shown[static_cast<std::size_t>(index)].row;
        const auto names = choicesFor(index, via);
        const int current = via ? row.via : row.curve;
        juce::PopupMenu menu;
        menu.addSectionHeader(via ? "Scaled by" : "Curve");
        for (int i = 0; i < names.size(); ++i)
            menu.addItem(i + 1, names[i], true, i == current);
        juce::Component::SafePointer<Matrix> self(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&near), [self, row, via](int chosen)
        {
            if (self == nullptr || chosen == 0)
                return;
            if (via)
                self->routings.setVia(row, chosen - 1);
            else
                self->routings.setCurve(row, chosen - 1);
            if (self->changed)
                self->changed();
        });
    }

    juce::String Matrix::says() const
    {
        juce::StringArray out;
        out.add(juce::String("the Matrix as a ") + (shownGrid ? "grid" : "list") + "; new routings: drag a source onto a knob (in a later version)");
        static const char* const groupNames[] { "Layer A", "Layer B", "Master effects" };
        for (int g = 0; g < 3; ++g)
        {
            out.add("  0" + juce::String(g + 1) + " " + groupNames[g] + ", " + juce::String(groupCount(g)) + (g < 2 ? " of 24" : "") + " routings:");
            for (std::size_t n = 0; n < shown.size(); ++n)
            {
                const auto& l = shown[n];
                if (l.group != g)
                    continue;
                juce::String text = "    " + juce::String(static_cast<int>(n) + 1) + ". " + l.source + arrowWord + l.row.targetName + "   ";
                if (l.fixed)
                    text << "always made by the engine";
                else
                    text << percent(l.row.amount) << "   scaled by " << (l.via.isEmpty() ? juce::String("nothing") : l.via) << "   " << l.curve;
                if (l.row.stale)
                    text << "   stale";
                if (static_cast<int>(n) == selected)
                    text << "   (selected)";
                out.add(text);
            }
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
            const auto words = juce::String("New routings: drag a source onto a knob").toUpperCase();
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
            letter(g, numberFont(), p.source, "0" + juce::String(group + 1), static_cast<float>(rowX), middle);
            const auto name = juce::String(groupNames[group]).toUpperCase();
            const auto count = (juce::String(groupCount(group)) + (group < 2 ? " of 24" : "") + " routings").toUpperCase();
            float x = static_cast<float>(rowX) + 22.0f;
            letter(g, silk, p.ink, name, x, middle);
            x += widthOf(silk, name) + 10.0f;
            letter(g, silk, p.dim, count, x, middle);
            x += widthOf(silk, count) + 10.0f;
            g.setColour(p.line);
            g.fillRect(x, y + 4.5f, rightEdge - x, 1.0f);
        }
        for (std::size_t i = 0; i < shown.size(); ++i)
        {
            const float y = top + static_cast<float>(lineY[i]);
            if (y + rowHeight >= static_cast<float>(area.getY()) && y <= static_cast<float>(area.getBottom()))
                paintLine(g, static_cast<int>(i), y);
        }
        // GAP (WP05 question): no drawing shows a list that does not fit; here the plainest mark that there is more,
        // a thin bar at the list's right edge in --dash, as long and as far down as the part in view
        if (const int most = maxScroll(); most > 0)
        {
            const float h = static_cast<float>(area.getHeight());
            const float thumb = std::max(16.0f, h * h / static_cast<float>(contentHeight));
            const float at = static_cast<float>(area.getY()) + (h - thumb) * static_cast<float>(scroll) / static_cast<float>(most);
            g.setColour(p.dash);
            g.fillRoundedRectangle(rightEdge - 6.0f, at, 3.0f, thumb, 1.5f);
        }
    }

    void Matrix::paintLine(juce::Graphics& g, int index, float y)
    {
        const auto& p = skin().colours;
        const auto& l = shown[static_cast<std::size_t>(index)];
        const auto silk = type::silk();
        const float x = static_cast<float>(rowX), middle = y + rowHeight * 0.5f;
        int inGroup = 0;
        for (int i = index - 1; i >= 0 && shown[static_cast<std::size_t>(i)].group == l.group; --i)
            ++inGroup;
        // .mr.fixed at 62 %. GAP (WP05 question): a stale row is not in the drawing; here dimmed the same way
        const bool dim = l.fixed || l.row.stale;
        if (dim)
            g.beginTransparencyLayer(0.62f);
        const juce::Rectangle<float> plate { x, y, static_cast<float>(rowWidth), static_cast<float>(rowHeight) };
        if (index == selected)
        {
            // GAP (WP05 question): no drawing shows a selected row; here lit as the sound list's chosen row (--sel)
            g.setColour(p.selection);
            g.fillRoundedRectangle(plate, 4.0f);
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
            letter(g, silk, p.dim, juce::String("Always made by the engine").toUpperCase(), x + amountX, middle);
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
        // GAP (WP05 question): a row with no destination has no target to print; its place stays empty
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
            // GAP (WP05 question): the drawing shows Linear's mark only; every curve shows it here
            g.setColour(p.ink);
            g.drawLine(x + curveX + 2.0f, y + 9.0f + 12.0f, x + curveX + 18.0f, y + 9.0f + 2.0f, 1.5f);
            letter(g, silk, p.dim, l.curve.toUpperCase(), x + curveWordX, middle);
            if (juce::isPositiveAndBelow(index, static_cast<int>(rowPool.size())))
                rowPool[static_cast<std::size_t>(index)]->remove.paintStill(g, { x + removeX, y + 3.0f, 30.0f, 26.0f });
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
            g.drawLine(o.x + gx0 - 14.0f, y, o.x + gx0 + static_cast<float>(nt) * cw - cw * 0.5f + 12.0f, y, 1.0f);
            g.setColour(sourceColour(shown[static_cast<std::size_t>(gridSourceLine[static_cast<std::size_t>(i)])].row.source));
            g.fillEllipse(o.x + 14.0f - 5.0f, y - 5.0f, 10.0f, 10.0f);
            letterOnBaseline(g, font, p.ink, gridSources[i].toUpperCase(), o.x + 28.0f, y + 3.5f);
        }
        // the targets: a line down, and over it, turned 52 degrees, its layer's letter, its tag and its name
        for (int j = 0; j < nt; ++j)
        {
            const auto& l = shown[static_cast<std::size_t>(gridTargetLine[static_cast<std::size_t>(j)])];
            const float x = o.x + gx0 + static_cast<float>(j) * cw + cw * 0.5f;
            g.setColour(p.line);
            g.drawLine(x, o.y + gy0 - 6.0f, x, o.y + gy0 + static_cast<float>(ns) * rh - rh * 0.5f + 12.0f, 1.0f);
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
        for (const auto* words : { "A lit lens: a routing, larger for a larger amount, its amount beside it", "\xc2\xb7", "A ring: always made by the engine" })
        {
            const auto text = juce::String(juce::CharPointer_UTF8(words)).toUpperCase();
            letter(g, silk, p.dim, text, x - static_cast<float>(gridScrollX), legend);
            x += widthOf(silk, text) + 16.0f;
        }
        // GAP (WP05 question): as the list's, the plainest mark that the grid goes on further down or across
        const float content = gy0 + rh * static_cast<float>(ns) + 8.0f + 2.0f + 9.5f + 8.0f, wide = gx0 + cw * static_cast<float>(nt) + 110.0f;
        const float h = static_cast<float>(area.getHeight()), w = static_cast<float>(area.getWidth());
        g.setColour(p.dash);
        if (content > h + 0.5f)
        {
            const float thumb = std::max(16.0f, h * h / content);
            g.fillRoundedRectangle(rightEdge - 6.0f, static_cast<float>(area.getY()) + (h - thumb) * static_cast<float>(gridScrollY) / (content - h), 3.0f, thumb, 1.5f);
        }
        if (wide > w + 0.5f)
        {
            const float thumb = std::max(16.0f, w * w / wide);
            g.fillRoundedRectangle(static_cast<float>(area.getX()) + (w - thumb) * static_cast<float>(gridScrollX) / (wide - w), static_cast<float>(area.getBottom()) - 4.0f, thumb, 3.0f, 1.5f);
        }
    }
}
