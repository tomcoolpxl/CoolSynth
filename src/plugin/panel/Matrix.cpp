#include "plugin/panel/Matrix.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "ui/kit/BarDraw.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/FloatShadow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
#include "synth/v3/ModMatrix.h"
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
        /** D404: what does nothing now ends its hint line with the reason; a modulation whose target's slot is Off,
            " · idle: slot empty" (as WP11's "idle: layer empty"; 0.9.6). */
        juce::String idleWords(const coolsynth::ui::RoutingRow& row) { return row.slotEmpty ? dot + "idle: slot empty" : juce::String(); }
        const juce::String times(juce::CharPointer_UTF8("\xc3\x97"));

        // WP42 (0.18.0), the designer's Matrix lane: 10 under the tab row (or the Pinned bar), to 13 over the hint line as
        // the layer tab's lanes; its strip 22 wide joined at its left; his box 28 in from the lane's left and 6 from its
        // other edges, a card's plate 8 round; inside it 14 each side (the content 58 to 1244; 62 to 1240 since 0.25.0) and 12 down his head line
        // 0.25.0 (D604): on the designer's content, 20 to 1260 (TopLayout.h): the lane from 20, 1240 wide, the box 48 to
        // 1254, the content 62 to 1240
        constexpr float laneX = topLayout::left, laneTop = 10.0f, laneWidth = topLayout::right - topLayout::left, laneFoot = 13.0f, stripWidth = 22.0f;
        constexpr float boxX = laneX + 28.0f, boxTop = 16.0f, boxRight = laneX + laneWidth - 6.0f, boxFoot = laneFoot + 6.0f;
        constexpr float contentX = boxX + 14.0f, rightEdge = boxRight - 14.0f, headsMiddle = boxTop + 12.0f + 8.0f;
        constexpr float matrixDial = 30.8f; // WP36: the grid knob's ring as before (its track's outer edge), the new look
        // The foot line, 6 over the box's foot: his note at the left, Grid and List (WP41's buttons, 28 high) at the right
        constexpr float footControl = 28.0f, footInset = 6.0f;
        // The list: his rows from 34 under the box's top; over the foot line 6
        constexpr int listTop = static_cast<int>(boxTop) + 34, listBottomGap = static_cast<int>(boxFoot + footInset + footControl) + 6;
        // a row: his 30 high, 36 apart; its component 6 wider than the content each side (the selection's wash)
        constexpr int rowX = static_cast<int>(contentX) - 6, rowWidth = static_cast<int>(rightEdge - contentX) + 12, rowHeight = 30, rowPitch = 36;
        constexpr int groupGap = 12, headHeight = 10, headGap = 4;
        // In a row (its own pixels, from rowX): his source well 150 by 28, the amount's track 220 at his 162 and its value
        // well at his 394, the target at his 474; the app's Scaled by at 970 on the board, the curve's word ending 28
        // before the content's right, his × 16 wide at its end (its click 24 square). 0.25.0 (D604): the row 8 narrower
        // on his content (1190), Scaled by, the curve and the × 8 further left
        constexpr float numberX = 6.0f, nameX = 26.0f, sourceX = 6.0f, sourceWidth = 150.0f, amountX = 168.0f, targetX = 480.0f,
                        viaX = 914.0f, curveRight = static_cast<float>(rowWidth) - 6.0f - 28.0f, removeMiddle = static_cast<float>(rowWidth) - 6.0f - 8.0f;
        const std::array<float, 4> headX { contentX, contentX + 160.0f, contentX + 470.0f, contentX + viaX - sourceX };
        // 0.32.0 (D647; the drawing's two columns, 28 apart on the content): a half row 593 wide, 16 between the
        // two rows' plates; the source's well 118, the track 110 and the value 10 after each, the target after
        // them, no Scaled by column (a route's Scaled by follows its target's words)
        constexpr int columnGap = 16, halfRowWidth = (rowWidth - columnGap) / 2;
        struct RowShape
        {
            float width, sourceWidth, amountX, track, targetX, viaX, curveRight, removeMiddle;
            bool viaColumn;
            float viaWidth = 160.0f, curveWidth = 80.0f;
            bool viaChip = false; // 0.35.0: the half row's Scaled by in a chip as the Modulator's, a dash when none
        };
        RowShape shapeOf(bool half)
        {
            if (! half)
                return { static_cast<float>(rowWidth), sourceWidth, amountX, 220.0f, targetX, viaX, curveRight, removeMiddle, true };
            // 0.35.0 (the drawing loose-ends-2026-12-23, part 3): a Scaled by column in each half, a chip 92 wide 167
            // before the row's end; the amount's track 60 and Moves from 250 to make room
            const float w = static_cast<float>(halfRowWidth);
            return { w, 118.0f, 134.0f, 60.0f, 250.0f, w - 167.0f, w - 6.0f - 28.0f, w - 6.0f - 8.0f, true, 92.0f, 40.0f, true };
        }
        constexpr float viaChipHeight = 22.0f;
        juce::Font viaChipFont() { return kit::cssFont(kit::Face::labelBold, 10.5f); }
        const char* const headWords[] { "Modulator", "Amount", "Moves", "Scaled by" }; // 0.25.0 (D604): his "Modulator" (was "Source"); Scaled by kept (D591)
        juce::Font wellWordsFont() { return kit::cssFont(kit::Face::labelBold, 11.0f); } // his source well: Inter 11 SemiBold
        juce::Font targetFont() { return kit::cssFont(kit::Face::label, 12.0f); }        // his target: Inter 12 Medium
        using G = Matrix::Grid;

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
        constexpr float thumbWidth = 3.0f, thumbInset = 6.0f, thumbRound = 1.5f; // WP41's scroll bar: 3 wide, 6 in

        juce::Font numberFont() { return kit::cssFont(kit::Face::mono, 10.0f); }          // .kv, .mh .no, the grid's .knum
        juce::Font boxNumberFont() { return kit::cssFont(kit::Face::mono, 12.0f); }       // the knob's box's amount (.num 12px)

        /** A source's place among the columns (WP16: the source menu's order, D402): the macros, the envelopes, the LFOs
            and random, then what is played; any other after them by its number. */
        int sourceRank(int source)
        {
            using S = sv3::ModSource;
            static const S order[] { S::macro1, S::macro2, S::macro3, S::macro4, S::macro5, S::macro6, S::macro7, S::macro8,
                                     S::env1, S::env2, S::env3, S::genv, S::follower, S::lfo1, S::lfo2, S::glfo1, S::glfo2, S::step, S::chaos,
                                     S::drift, S::noteRandom, S::velocity, S::releaseVelocity, S::key, S::aftertouch, S::wheel,
                                     S::bend, S::expression };
            for (int i = 0; i < static_cast<int>(std::size(order)); ++i)
                if (static_cast<int>(order[i]) == source)
                    return i;
            return 100 + source;
        }

        /** A point on a knob's travel (-135 to 135 degrees, 0 at the top) from its middle, `n` from 0 to 1. */
        juce::Point<float> onTravel(juce::Point<float> c, float radius, float n)
        {
            const float a = juce::degreesToRadians(-135.0f + 270.0f * n);
            return { c.x + radius * std::sin(a), c.y - radius * std::cos(a) };
        }

        /** A destination's key in the grid: its owner, tag and target, as the list names them. */
        juce::String destinationKey(const Matrix::Line& l) { return l.owner + "|" + l.row.targetTag + "|" + l.target(); }

        /** A column head's name in at most two lines of 68 (the drawing's .chd .silk): words wrapped, a number kept with
            the word before it ("LFO 1"). */
        juce::StringArray headLines(const juce::String& name)
        {
            juce::StringArray words;
            words.addTokens(name, " ", {});
            words.removeEmptyStrings();
            for (int i = words.size() - 1; i > 0; --i)
                if (words[i].containsOnly("0123456789"))
                {
                    words.set(i - 1, words[i - 1] + " " + words[i]);
                    words.remove(i);
                }
            juce::StringArray out;
            for (const auto& w : words)
            {
                if (out.isEmpty() || widthOf(type::silk(), out[out.size() - 1] + " " + w) > 68.0f)
                    out.add(w);
                else
                    out.set(out.size() - 1, out[out.size() - 1] + " " + w);
            }
            while (out.size() > 2)
            {
                out.set(1, out[1] + " " + out[2]);
                out.remove(2);
            }
            return out;
        }

        /** A tag as the Matrix draws it (.tag): its lettering's width and 5 each side, 16 high. */
        float tagWidth(const juce::String& tag) { return std::ceil(widthOf(kit::tagFont(), tag) + 10.0f); } // whole pixels (D406)

        /** A slot's code as a target's tag: "G2", "P1", "I3", "F2" (not "AMP", "ENV", "LFO"). */
        bool slotTag(const juce::String& tag)
        {
            return tag.length() >= 2 && juce::String("GPIF").containsChar(tag[0]) && tag.substring(1).containsOnly("0123456789");
        }

        /** The tag's words (0.11.0, WP34 bundle 3): a slot by its name as the rule gives it, "VA 2", "Reverb 2"; any
            other tag as it is ("AMP", "ENV", "LFO"). */
        juce::String tagWordsOf(const juce::AudioProcessorValueTreeState& state, const Matrix::Line& l)
        {
            const auto& tag = l.row.targetTag;
            if (! slotTag(tag))
                return tag;
            return coolsynth::ui::names::nameOf(state, coolsynth::ui::names::prefixOf(l.row.layer, tag));
        }

        /** A slot's setting in the panel's words (0.11.0 repair, MainKnobs::panelName): the Ladder's "G3 To Cutoff" as
            "Source 3 To Cutoff"; the cells' MCP names keep the routing's own. Any other line's setting as it is. */
        juce::String settingWordsOf(const juce::AudioProcessorValueTreeState& state, const Matrix::Line& l)
        {
            if (! slotTag(l.row.targetTag))
                return l.row.targetSetting;
            namespace mk = coolsynth::panel::mainKnobs;
            const auto prefix = coolsynth::ui::names::prefixOf(l.row.layer, l.row.targetTag);
            const int section = coolsynth::ui::names::sectionOf(prefix);
            const auto* type = dynamic_cast<const juce::AudioParameterChoice*>(state.getParameter(prefix + ".type"));
            if (type == nullptr || section < 0)
                return l.row.targetSetting;
            const auto kind = section == 0 ? mk::Kind::source : section == 1 ? mk::Kind::filter : mk::Kind::effect;
            return mk::panelName(kind, type->getCurrentChoiceName(), l.row.targetSetting);
        }

        /** What follows the tag: the setting alone under a slot's name (its type is in the name), else the target. */
        juce::String afterTagOf(const juce::AudioProcessorValueTreeState& state, const Matrix::Line& l)
        {
            return slotTag(l.row.targetTag) ? settingWordsOf(state, l) : l.target();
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

        /** The grid's name for a cell: its column's source and its row's target, without spaces
            ("matrix.cell.Warmth.A.P2.Ladder.Cutoff"). */
        juce::String cellNameOf(const juce::String& source, const Matrix::Line& l)
        {
            juce::StringArray parts { source, l.owner };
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

        /** The grid's cells' window: a group, not a focus container (the grid's own holder is one). */
        class CellsWindow final : public juce::Component
        {
        public:
            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
            }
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

    juce::Path curveMark(int curve)
    {
        // the source's -1 to 1 across from x 2 to 18, what the curve makes of it up from y 12 to 2, its zero at 7
        juce::Path p;
        if (curve == static_cast<int>(sv3::ModCurve::quantized)) // the drawing's stairs, M2 12 H6 V9.5 H10 V7 H14 V4.5 H18 V2
        {
            p.startNewSubPath(2.0f, 12.0f);
            for (float step = 1.0f; step <= 4.0f; step += 1.0f)
            {
                p.lineTo(2.0f + 4.0f * step, 14.5f - 2.5f * step);
                p.lineTo(2.0f + 4.0f * step, 12.0f - 2.5f * step);
            }
            return p;
        }
        // the engine's own applyCurve (0.9.7, WP23): Exponential, Logarithmic and S-Curve keep the sign, so they turn
        // through zero (Exponential flat there, Logarithmic steep); Linear and Unipolar are the drawing's lines
        const auto bent = static_cast<sv3::ModCurve>(juce::jlimit(0, sv3::modCurveCount - 1, curve));
        constexpr int pieces = 32;
        for (int i = 0; i <= pieces; ++i)
        {
            const float x = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(pieces);
            const juce::Point<float> at { 10.0f + 8.0f * x, 7.0f - 5.0f * sv3::applyCurve(bent, x) };
            if (i == 0)
                p.startNewSubPath(at);
            else
                p.lineTo(at);
        }
        return p;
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
               && a.stale == b.stale && a.bypassed == b.bypassed && group == o.group && source == o.source && via == o.via && curve == o.curve && owner == o.owner && fixed == o.fixed;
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
            setTitle(which == Menu::source ? "Source" : which == Menu::via ? "Scaled by" : which == Menu::target ? "Target" : "Curve");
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
              source(o, i, Menu::source), via(o, i, Menu::via), curve(o, i, Menu::curve), target(o, i, Menu::target)
        {
            // 0.22.0: over the target's words on the fixed Env 2 row, which the EG card's Target sets
            addChildComponent(target);
            setMouseClickGrabsKeyboardFocus(false);
            remove.square = true;
            remove.speakAs("Remove routing"); // WP12: "×" named
            remove.onClick = [this] { owner.removeLine(owner.lineAt(index)); };
            // WP42: the source's well (his 150 by 28, 1 down), the amount's track and value well, Scaled by, the curve's
            // word and his × (its click 24 square about his 16 wide mark)
            shapeTo(false);
            // Tab from the row goes through its parts left to right (WP12), not by their tops (the bar sits lower)
            int order = 0;
            for (auto* c : std::initializer_list<juce::Component*> { &source, &bar, &via, &curve, &remove })
                c->setExplicitFocusOrder(++order);
            for (auto* c : std::initializer_list<juce::Component*> { &source, &bar, &remove, &via, &curve })
                addChildComponent(*c);
        }

        void click() override { owner.select(owner.lineAt(index)); }

        /** 0.32.0: its parts for a whole row or a half one (two columns). */
        void shapeTo(bool half)
        {
            if (shapedHalf.has_value() && *shapedHalf == half)
                return;
            shapedHalf = half;
            const auto s = shapeOf(half);
            target.setBounds(juce::roundToInt(s.targetX) - 4, 0, juce::roundToInt(s.viaX - s.targetX) - 8, rowHeight);
            source.setBounds(juce::roundToInt(sourceX), 1, juce::roundToInt(s.sourceWidth), 28);
            bar.track = s.track;
            bar.setBounds(juce::roundToInt(s.amountX), 0, juce::roundToInt(s.track + 12.0f + AmountBar::wellWidth), rowHeight);
            remove.setBounds(juce::roundToInt(s.removeMiddle) - 12, 3, 24, 24);
            via.setBounds(juce::roundToInt(s.viaX), 0, juce::roundToInt(s.viaWidth), rowHeight);
            curve.setBounds(juce::roundToInt(s.curveRight - s.curveWidth), 0, juce::roundToInt(s.curveWidth), rowHeight);
            via.setInterceptsMouseClicks(s.viaColumn, s.viaColumn);
            via.setAlpha(1.0f);
            repaint();
        }
        std::optional<bool> shapedHalf;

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
        MenuCell source, via, curve, target;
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

    /** An empty cell of the grid (WP16): a sunk socket, drawn in the kept image. A double-click, the MCP's click with the
        choice "double-click", Return or Space make a routing of its column's source on its row's setting at +25 %, one
        undo step; a single click adds nothing and says how (after 0.11.0: "Drag up or down to add a modulation ·
        double-click: add at +25 %"), as the MCP's plain click; a layer with no free row of the kind fades its sockets,
        and they take nothing but say why. A button to a screen reader: "Add Warmth → A · P2 Ladder · Cutoff". */
    class Matrix::Socket final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        explicit Socket(Matrix& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
        }

        ~Socket() override
        {
            if (held != nullptr)
                held->endChangeGesture(); // the panel closed in a drag's middle: its step kept
        }

        int cell = -1;

        void click() override
        {
            if (! juce::isPositiveAndBelow(cell, static_cast<int>(owner.gridCellList.size())))
                return;
            const auto& c = owner.gridCellList[static_cast<std::size_t>(cell)];
            owner.focusAfterAdd = hasKeyboardFocus(false);
            juce::String why;
            if (! owner.makeAt(c.column, c.row, why) && why.isNotEmpty() && owner.onNotice)
                owner.onNotice(why);
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            ++clicks; // the first click's words not said: the double-click adds
            if (! e.mods.isPopupMenu())
                click();
        }

        // A drag up or down from a socket makes the routing and turns it in one move, one undo step (WP16; TODO 62):
        // past 3 px the routing is made at 0 inside the drag's gesture, then the drag turns it as a knob's (180 px the
        // whole way, 800 with Shift). The socket keeps the drag when the grid gives its place to the new knob.
        void mouseDown(const juce::MouseEvent& e) override
        {
            downY = lastY = e.position.y;
            held = nullptr;
            refused = e.mods.isPopupMenu();
            amount = 0.0f;
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (refused || e.mods.isPopupMenu())
                return;
            if (held == nullptr)
            {
                if (std::abs(e.position.y - downY) < startPixels || ! juce::isPositiveAndBelow(cell, static_cast<int>(owner.gridCellList.size())))
                    return;
                const auto& c = owner.gridCellList[static_cast<std::size_t>(cell)];
                juce::String why;
                if (! owner.holdAt(c.column, c.row, why, held) || held == nullptr)
                {
                    held = nullptr;
                    refused = true; // said once, the rest of the drag does nothing
                    if (why.isNotEmpty() && owner.onNotice)
                        owner.onNotice(why);
                    return;
                }
                lastY = downY;
            }
            const float dy = lastY - e.position.y;
            lastY = e.position.y;
            if (dy == 0.0f)
                return;
            const float travel = e.mods.isShiftDown() ? coolsynth::controls::Knob::fineDragPixels : coolsynth::controls::Knob::dragPixels;
            amount = juce::jlimit(-1.0f, 1.0f, amount + 2.0f * dy / travel); // the knob's travel, -1 to 1
            owner.synth.getInterfaceModel().dragTo(*held, held->convertTo0to1(amount));
            owner.refresh();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (auto* p = std::exchange(held, nullptr))
            {
                owner.synth.getInterfaceModel().endDrag(*p);
                owner.refresh();
            }
            // a single click (after 0.11.0): nothing added, how to add said once the double-click's time has gone by
            // without a second click
            else if (! refused && ! e.mods.isPopupMenu() && e.getNumberOfClicks() == 1 && std::abs(e.position.y - downY) < startPixels
                     && getLocalBounds().contains(e.getPosition()))
            {
                const int serial = ++clicks;
                juce::Component::SafePointer<Socket> self(this);
                juce::Timer::callAfterDelay(juce::MouseEvent::getDoubleClickTimeout() + 20, [self, serial]
                {
                    if (self != nullptr && self->clicks == serial)
                        (void) self->owner.saySocketClick(self->cell);
                });
            }
            refused = false;
        }

        /** Whether a drag from it holds a routing it made (for the tests). */
        [[nodiscard]] bool holding() const noexcept { return held != nullptr; }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (focus::isPressKey(key))
            {
                click();
                return true;
            }
            return owner.cellKey(key, cell);
        }

        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override
        {
            return { juce::Rectangle<float>(26.0f, 26.0f).withCentre({ 22.0f, 22.0f }), 13.0f, false };
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        static constexpr float startPixels = 3.0f;
        Matrix& owner;
        int clicks = 0; // a single click's words wait for this to stay unchanged (a double-click moves it)
        juce::RangedAudioParameter* held = nullptr;
        float downY = 0.0f, lastY = 0.0f, amount = 0.0f;
        bool refused = false;
    };

    /** A connection the engine always makes, in the grid while its group's fold is open (WP16): a ring in the source's
        colour, drawn in the kept image; nothing to turn or remove. A click selects its routing. */
    class Matrix::FixedRing final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        explicit FixedRing(Matrix& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
        }

        int cell = -1;

        [[nodiscard]] int line() const
        {
            return juce::isPositiveAndBelow(cell, static_cast<int>(owner.gridCellList.size())) ? owner.gridCellList[static_cast<std::size_t>(cell)].line : -1;
        }

        void click() override
        {
            if (const int l = line(); l >= 0)
                owner.select(l);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (focus::isPressKey(key))
            {
                click();
                return true;
            }
            return owner.cellKey(key, cell);
        }

        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override
        {
            return { juce::Rectangle<float>(26.0f, 26.0f).withCentre({ 22.0f, 22.0f }), 13.0f, false };
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        Matrix& owner;
    };

    /** Over every cell (WP16, the pick): each knob's dot at its band's end and its number 36 down its box, drawn after all
        the cells so no cell's knob covers a number. It takes no mouse; it paints where a knob repainted (the knob's box
        holds its dot and number). */
    class Matrix::NumberLayer final : public juce::Component
    {
    public:
        explicit NumberLayer(Matrix& o) : owner(o) { setInterceptsMouseClicks(false, false); }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            for (const auto& c : owner.gridCellList)
            {
                if (c.kind != GridCell::Kind::knob)
                    continue;
                auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c.part);
                if (knob == nullptr || ! knob->isVisible() || ! knob->hasSetting())
                    continue;
                const auto area = knob->getBounds().toFloat();
                if (! g.clipRegionIntersects(area.getSmallestIntegerContainer()))
                    continue;
                const float alpha = owner.lineOpacity(c.line);
                const juce::Point<float> middle { area.getX() + 22.0f, area.getY() + 22.0f };
                // the dot (C's klive): at the band's end, on its radius, filled and rimmed 0.8
                const auto at = onTravel(middle, G::printedRadius, knob->value());
                const auto disc = juce::Rectangle<float>(2.0f * G::dotRadius, 2.0f * G::dotRadius).withCentre(at);
                g.setColour(p.cellDot.withMultipliedAlpha(alpha));
                g.fillEllipse(disc);
                g.setColour(p.cellDotRim.withMultipliedAlpha(alpha));
                g.drawEllipse(disc, 0.8f);
                // the number: the amount's setting's own text, centred under the knob, no backing
                if (! knob->typing())
                {
                    kit::wordInk(g, p.cellNumber.withMultipliedAlpha(alpha));
                    g.setFont(numberFont());
                    kit::shapedText(g, knob->valueText(), knob->numberArea().translated(area.getX(), area.getY()), juce::Justification::centred, false);
                }
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return createIgnoredAccessibilityHandler(*this); }

    private:
        Matrix& owner;
    };

    namespace
    {
        /** A word in the knob's box a click works ("×", "Show in the list ›"): lettered in the box's image. */
        class BoxLink final : public juce::Component, public Clickable
        {
        public:
            BoxLink()
            {
                setWantsKeyboardFocus(true);
                setMouseClickGrabsKeyboardFocus(false);
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
            }
            std::function<void()> onClick;
            void click() override
            {
                if (onClick)
                    onClick();
            }
            bool keyPressed(const juce::KeyPress& key) override
            {
                if (! focus::isPressKey(key))
                    return false;
                click();
                return true;
            }
            void mouseUp(const juce::MouseEvent& e) override
            {
                if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                    click();
            }
            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                    juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
            }
        };

        // The knob's box (the drawing's .kbox, the window drawing's .box: 300 wide, a 1 px edge, padding 10 by 12): its
        // parts in its own coordinates. The head on one line, the amount 7 under it, two rows of 26, the foot 6 under
        // them over a line, its buttons 8 under the line
        constexpr float kbPad = 13.0f, kbHeadMiddle = 16.0f, kbAmountY = 28.0f, kbRowsTop = 46.0f, kbRowHeight = 26.0f;
        constexpr float kbLabelWidth = 72.0f, kbGap = 10.0f, kbFootLine = 104.0f, kbFootTop = 113.0f, kbCapHeight = 20.0f, kbHeight = 144.0f;
        const juce::String listWords(juce::CharPointer_UTF8("Show in the list \xe2\x80\xba"));

        /** A .cap2 in the box, 8 each side (.kbox .cap2: padding 0 8), with a lens or a ▾: its width. */
        float capWidth(const juce::String& text, bool lens)
        {
            auto words = text;
            const bool arrow = words.endsWith(juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")));
            if (arrow)
                words = words.dropLastCharacters(2);
            const float w = arrow ? widthOf(type::capRoom(), words + " ") + 6.0f : widthOf(type::capRoom(), words);
            return std::ceil(1.0f + 8.0f + (lens ? 14.0f : 0.0f) + w + 8.0f + 1.0f);
        }
    }

    /** The selected knob's box (WP16, the drawing's kbox): what the cell cannot show. Its head names the routing, then
        its amount; Scaled by and Curve open their menus; Bypass keeps it and stops it; "Show in the list ›" goes to its
        row; Remove takes it away. × or Escape closes it (the selection goes). Floats over the grid with the box's shadow. */
    class Matrix::Box final : public Section
    {
    public:
        Box(Context c, Matrix& o)
            : Section(std::move(c)), owner(o),
              via(skin(), repaints(), juce::String(juce::CharPointer_UTF8("None \xe2\x96\xbe")), false),
              curve(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Linear \xe2\x96\xbe")), false),
              bypass(skin(), repaints(), "Bypass", true), remove(skin(), repaints(), "Remove", false)
        {
            makeSeeThrough();
            nameRegion("Modulation");
            setFocusContainerType(FocusContainerType::keyboardFocusContainer);
            for (auto* cap : { &via, &curve, &remove })
                cap->square = true;
            bypass.square = true;
            for (auto* cap : { &via, &curve, &bypass, &remove })
                cap->small = true; // 0.13.2: on the box, the designer's small button
            bypass.kind = CapButton::Kind::toggle;
            bypass.lit = [this] { return owner.isLine(line) && owner.shown[static_cast<std::size_t>(line)].row.bypassed; };
            via.onClick = [this] { owner.showMenu(line, Matrix::Menu::via, via); };
            curve.onClick = [this] { owner.showMenu(line, Matrix::Menu::curve, curve); };
            bypass.onClick = [this]
            {
                if (owner.isLine(line))
                    owner.setBypass(line, ! owner.shown[static_cast<std::size_t>(line)].row.bypassed);
            };
            remove.onClick = [this] { owner.removeLine(line); };
            close.onClick = [this] { owner.deselect(); };
            list.onClick = [this]
            {
                const int l = line;
                owner.showGrid(false);
                owner.select(l);
            };
            close.setTitle("Close");
            close.setHelpText("Close" + dot + "click");
            list.setTitle("Show in the list");
            list.setHelpText("Show in the list" + dot + "click");
            bypass.setHelpText("Bypass: keep the modulation, moving nothing" + dot + "click");
            remove.setHelpText("Remove modulation" + dot + "click");
            amount = std::make_unique<Readout>(repaints(), [this] { return owner.amountText(line); },
                                               [this](juce::Graphics& g, const juce::String& text)
                                               {
                                                   kit::wordInk(g, skin().colours.number);
                                                   g.setFont(boxNumberFont());
                                                   kit::shapedText(g, text, getLocalBoundsOf(*amount), juce::Justification::centredLeft, false);
                                               });
            amount->titleOf = [](const juce::String&) { return juce::String("Amount"); };
            for (auto* part : std::initializer_list<juce::Component*> { &close, amount.get(), &via, &curve, &bypass, &list, &remove })
                addAndMakeVisible(*part);
            setVisible(false);
        }

        static juce::Rectangle<float> getLocalBoundsOf(const juce::Component& c) { return c.getLocalBounds().toFloat(); }

        /** Shows routing `l`: its words, its choices' names; remade when they changed. */
        void show(int l)
        {
            line = l;
            if (! owner.isLine(l))
                return;
            const auto& at = owner.shown[static_cast<std::size_t>(l)];
            const auto arrow = juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe"));
            const auto viaText = (at.via.isEmpty() ? juce::String("None") : at.via) + arrow, curveText = at.curve + arrow;
            const auto head = at.source + arrowWord + settingWordsOf(owner.synth.getValueTreeState(), at); // the panel's words (0.11.0 repair)
            // a slot by its place, "Master · Reverb 2" (0.11.0, WP34 bundle 3); else "A · AMP"
            const auto where = slotTag(at.row.targetTag)
                                   ? coolsynth::ui::names::placeOf(owner.synth.getValueTreeState(), coolsynth::ui::names::prefixOf(at.row.layer, at.row.targetTag))
                                   : at.owner + dot + at.row.targetTag + (at.row.targetType.isNotEmpty() ? " " + at.row.targetType : juce::String());
            const bool same = viaText == via.text() && curveText == curve.text() && head == headWords && where == whereWords && laidOut;
            via.setText(viaText);
            curve.setText(curveText);
            via.setTitle("Scaled by: " + (at.via.isEmpty() ? juce::String("None") : at.via));
            curve.setTitle("Curve: " + at.curve);
            via.setHelpText("Scaled by: " + (at.via.isEmpty() ? juce::String("none") : at.via) + dot + "click: change");
            curve.setHelpText("Curve: " + at.curve + dot + "click: change");
            remove.setTitle("Remove " + at.source + arrowWord + at.row.targetName);
            nameRegion(at.source + arrowWord + at.row.targetName);
            headWords = head;
            whereWords = where;
            amount->refresh();
            bypass.refresh();
            if (same)
                return;
            laidOut = true;
            // its parts in place: the close mark on the head's line; the amount; the rows' caps after their labels; the foot
            close.setBounds(whole({ G::boxWidth - kbPad - 10.0f, 7.0f, 14.0f, 17.0f }));
            amount->setBounds(whole({ kbPad, kbAmountY, static_cast<float>(G::boxWidth) - 2.0f * kbPad, 14.0f }));
            const float capX = kbPad + kbLabelWidth + kbGap;
            via.setBounds(whole({ capX, kbRowsTop + 3.0f, capWidth(viaText, false), kbCapHeight }));
            curve.setBounds(whole({ capX, kbRowsTop + kbRowHeight + 3.0f, capWidth(curveText, false), kbCapHeight }));
            bypass.setBounds(whole({ kbPad, kbFootTop, capWidth("Bypass", true), kbCapHeight }));
            const float rw = capWidth("Remove", false);
            remove.setBounds(whole({ static_cast<float>(G::boxWidth) - kbPad - rw, kbFootTop, rw, kbCapHeight }));
            const float lw = widthOf(type::silk(), listWords);
            list.setBounds(whole({ static_cast<float>(remove.getX()) - kbGap - lw - 2.0f, kbFootTop + 1.5f, lw + 4.0f, 17.0f }));
            remake();
        }

        static juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        bool hitTest(int, int y) override { return static_cast<float>(y) < kbHeight; }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (key != juce::KeyPress::escapeKey)
                return false;
            const int l = line;
            owner.deselect();
            if (const int c = owner.cellOfLine(l); c >= 0)
                if (auto* part = owner.gridCellList[static_cast<std::size_t>(c)].part)
                    focus::moveTo(*part, focus::How::keys);
            return true;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::dialogWindow);
        }

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            // D421; its soft shadow drawn on the board in front of the Matrix, the plate cut out (0.11.0 repair)
            kit::drawFloatingBox(g, skin(), { 0.0f, 0.0f, static_cast<float>(G::boxWidth), kbHeight }, std::nullopt, kit::BoxShadow::none);
            const auto silk = type::silk();
            // the head: the routing in the ink, where it is dim, the close mark at the right (the drawing's kbox head)
            letterCaps(g, silk, p.ink, headWords, kbPad, kbHeadMiddle);
            letterCaps(g, silk, p.dim, whereWords, kbPad + widthOf(silk, headWords) + 8.0f, kbHeadMiddle);
            const auto x = juce::String(juce::CharPointer_UTF8("\xc3\x97"));
            letterByInk(g, silk, p.dim, x, static_cast<float>(G::boxWidth) - kbPad - widthOf(silk, x), kbHeadMiddle);
            // the rows: the label 72 wide, its cap 10 after it
            letterCaps(g, silk, p.dim, "Scaled by", kbPad, kbRowsTop + kbRowHeight * 0.5f);
            letterCaps(g, silk, p.dim, "Curve", kbPad, kbRowsTop + kbRowHeight * 1.5f);
            via.paintStill(g, via.getBounds().toFloat());
            curve.paintStill(g, curve.getBounds().toFloat());
            // the foot over its line: Bypass, the words to the list, Remove
            g.setColour(p.line);
            g.fillRect(kbPad, kbFootLine, static_cast<float>(G::boxWidth) - 2.0f * kbPad, 1.0f);
            bypass.paintStill(g, bypass.getBounds().toFloat());
            remove.paintStill(g, remove.getBounds().toFloat());
            letterCaps(g, silk, p.ink, listWords, static_cast<float>(list.getX()) + 2.0f, kbFootTop + kbCapHeight * 0.5f);
        }

        Matrix& owner;
        int line = -1;
        BoxLink close, list;
        CapButton via, curve, bypass, remove;
        std::unique_ptr<Readout> amount;
        juce::String headWords, whereWords;
        bool laidOut = false;
        // q12's soft shadow (0.11.0 repair): on the board just in front of the Matrix, so the Matrix's edge does not cut it
        FloatShadow shadow { skin(), *this, 16.0f, 6.0f, 2 };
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
            setHelpText(l.source + arrowWord + l.row.targetName + ": " + text() + dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset" + dot
                        + "Ctrl-click: type" + dot + "wheel: step" + idleWords(l.row));
        }
        if (visibleWithin(*this))
            owner.repaints().ask(*this);
    }

    juce::String Matrix::AmountBar::text() const { return owner.amountText(owner.lineAt(index)); }

    juce::Rectangle<float> Matrix::AmountBar::numberArea() const { return { track + 12.0f, wellY, wellWidth, wellHeight }; }

    void Matrix::AmountBar::paint(juce::Graphics& g)
    {
        // WP42, the designer's slider: the fill from the track's middle in the source's colour, as high as the track, 3
        // round, no handle (at 0 a dot of 6, so the place shows); the value JetBrains Mono 11 (0.25.0, D604: his newest
        // list's, plain on the card in the ink from the left of its 68, no well)
        const auto& p = owner.skin().colours;
        const float half = track * 0.5f, middle = groundX + half, a = juce::jlimit(-1.0f, 1.0f, value);
        const float from = std::min(middle, middle + a * half), length = std::abs(a) * half;
        const float drawn = std::max(length, groundHeight), x = juce::jlimit(groundX, groundX + track - drawn, from - (drawn - length) * 0.5f);
        g.setColour(colour);
        g.fillRoundedRectangle(juce::Rectangle<float>(x, groundY, drawn, groundHeight), groundHeight * 0.5f);
        if (typingBox == nullptr)
        {
            kit::wordInk(g, p.ink);
            g.setFont(kit::cssFont(kit::Face::mono, 11.0f));
            kit::shapedText(g, text(), numberArea(), juce::Justification::centredLeft, false);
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
            held = p;
            model.beginDrag(*p); // at the first movement: a click alone is no undo step
            dragging = true;
        }
        else if (p != held)
            return; // the line moved to another row under the drag: the rest of it does nothing (WP15)
        // the bar's width is the whole travel, -1 to 1; with Shift a quarter as fast (the two-faces mock-up's bars)
        dragStart = juce::jlimit(-1.0f, 1.0f, dragStart + dx * 2.0f / track / (e.mods.isShiftDown() ? fineDivisor : 1.0f));
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row, dragStart);
        events.byPlayer();
        owner.refresh();
    }

    void Matrix::AmountBar::mouseUp(const juce::MouseEvent& e)
    {
        const bool clicked = ! dragging && getLocalBounds().contains(e.getPosition());
        if (auto* p = std::exchange(held, nullptr); dragging && p != nullptr)
            owner.synth.getInterfaceModel().endDrag(*p); // the amount it opened, whatever row the line shows now
        dragging = false;
        if (clicked && e.mods.isCommandDown() && ! e.mods.isPopupMenu() && owner.amountParameter(owner.lineAt(index)) != nullptr)
            openTyping(); // Ctrl-click (Cmd-click on a Mac) types, as on a knob (WP15 bundle 6; TODO 62)
    }

    void Matrix::AmountBar::mouseDoubleClick(const juce::MouseEvent& e)
    {
        // one meaning all over it, as a knob's (WP15 bundle 6; TODO 62): the amount back to its default, the number too;
        // typing is Ctrl-click, Return and the menu's Enter value
        auto* p = owner.amountParameter(owner.lineAt(index));
        if (p == nullptr || e.mods.isPopupMenu())
            return;
        events.byPlayer();
        owner.routings.setAmount(owner.shown[static_cast<std::size_t>(owner.lineAt(index))].row,
                                 p->convertFrom0to1(p->getDefaultValue())); // one undo step
        owner.refresh();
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
        if (controls::keyOnlyShowsMark() && (key == juce::KeyPress::returnKey || controls::keyStep(key, 0, true).kind != controls::KeyStep::Kind::none))
        {
            controls::keyOnlyShowsMark() = false; // one key only
            return true;                          // U5: clicked with the mouse, this key only shows the mark
        }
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
        if (p == nullptr || t.isEmpty())
            return false;
        if (! t.containsOnly("+-.0123456789"))
        {
            // said on the hint line as a refusal, as a knob's (WP15 bundle 6)
            owner.synth.getInterfaceModel().refuse(controls::Knob::refusalOf(getTitle(), typed));
            return false;
        }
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
        auto& editor = *typingBox;
        const auto place = [this]
        {
            const float w = kit::shapedWidth(numberFont(), typingBox->getText()) + 6.0f + 2.0f + 2.0f;
            typingBox->setBounds(juce::Rectangle<float>(static_cast<float>(getWidth()) - w, numberArea().getCentreY() - 7.5f, w, 15.0f).toNearestInt());
        };
        editor.setTitle(getTitle() + " value"); // its name to a screen reader (WP12)
        editor.setText(text(), false);
        editor.onTextChange = place;
        editor.setSelectAllWhenFocused(true);
        editor.onReturnKey = [this]
        {
            const auto typed = typingBox->getText();
            if (typed.trim().isNotEmpty() && ! setTypedText(typed))
            {
                // refused (WP15 bundle 6): the box stays open, its text selected to type over; Escape keeps the amount
                if (typingBox != nullptr)
                    typingBox->selectAll();
                return;
            }
            closeTyping();
        };
        editor.onEscapeKey = [this] { closeTyping(); };
        editor.onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<AmountBar>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
        place();
        addAndMakeVisible(editor);
        editor.grabKeyboardFocus();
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
          gridButton(skin(), repaints(), "Grid", false), listButton(skin(), repaints(), "List", false)
    {
        listButton.lit = [this] { return ! view.matrixAsGrid; };
        gridButton.lit = [this] { return view.matrixAsGrid; };
        listButton.onClick = [this] { showGrid(false); };
        gridButton.onClick = [this] { showGrid(true); };
        listButton.setHelpText("List view" + dot + "click");
        gridButton.setHelpText("Grid view" + dot + "click");
        addAndMakeVisible(gridButton); // WP16: Grid first, in the Tab order too
        addAndMakeVisible(listButton);
        // the list's and the grid's holders (WP12): a list of rows, a group of cells, each named with its count
        listArea = std::make_unique<RoutingsBox>(juce::AccessibilityRole::list);
        gridArea = std::make_unique<RoutingsBox>(juce::AccessibilityRole::group);
        listButton.kind = gridButton.kind = CapButton::Kind::radio; // the View radio group (WP12)
        gridButton.joinRight = listButton.joinLeft = true; // 0.35.1: one switch, Grid | List
        listButton.fillWhenLit = gridButton.fillWhenLit = true; // WP42: WP41's buttons, the chosen one filled in ink, no lens
        for (auto* area : { listArea.get(), gridArea.get() })
        {
            area->setInterceptsMouseClicks(false, true);
            addAndMakeVisible(*area);
        }
        // the grid's cells' window inside its rows' window, and over the cells the layer of their dots and numbers
        // (a group of its own for a screen reader: a plain holder would be an element without a role)
        cellsArea = std::make_unique<CellsWindow>();
        cellsArea->setTitle("Knobs and sockets");
        cellsArea->setInterceptsMouseClicks(false, true);
        gridArea->addAndMakeVisible(*cellsArea);
        numbers = std::make_unique<NumberLayer>(*this);
        cellsArea->addAndMakeVisible(*numbers);
        box = std::make_unique<Box>(context, *this);
        addChildComponent(*box);
        map.add("matrix", *this);
        // the list's and the grid's holders as a screen reader names them (WP12): their count
        map.add("matrix.rows", *listArea, [this] { return "list, " + listArea->getTitle() + (listShowing() ? juce::String() : juce::String(" (not shown)")); });
        map.add("matrix.cells", *gridArea, [this]
        {
            return "grid, " + gridArea->getTitle() + ", " + juce::String(gridColumnList.size()) + " sources across, " + juce::String(static_cast<int>(gridRowList.size()))
                   + " rows" + (listShowing() ? juce::String(" (not shown)") : juce::String());
        });
        map.add("matrix.grid", gridButton, [this] { return juce::String("button, ") + (gridButton.isLit() ? "lit" : "unlit"); });
        map.add("matrix.list", listButton, [this] { return juce::String("button, ") + (listButton.isLit() ? "lit" : "unlit"); });
        auto& b = *box;
        map.add("matrix.box", b, [this]
        {
            if (! box->isVisible() || ! isLine(box->line))
                return juce::String("the knob's box, closed");
            const auto& at = shown[static_cast<std::size_t>(box->line)];
            return "the knob's box of " + at.source + arrowWord + at.row.targetName + ": " + amountText(box->line) + ", scaled by "
                   + (at.via.isEmpty() ? juce::String("nothing") : at.via) + ", " + at.curve + (at.row.bypassed ? ", bypassed" : "");
        });
        map.add("matrix.box.close", b.close, [] { return juce::String("button, closes the box"); });
        map.add("matrix.box.amount", *b.amount, [this] { return "amount, " + box->amount->text(); });
        map.add("matrix.box.via", b.via, [this] { return "scaled by, " + box->via.text().upToLastOccurrenceOf(" ", false, false) + " (click: its menu; with a choice: one of the sources, or None)"; });
        map.add("matrix.box.curve", b.curve, [this] { return "curve, " + box->curve.text().upToLastOccurrenceOf(" ", false, false) + " (click: its menu; with a choice: one of the curves)"; });
        map.add("matrix.box.bypass", b.bypass, [this] { return juce::String("switch, Bypass, ") + (box->bypass.isLit() ? "on: the modulation moves nothing" : "off"); });
        map.add("matrix.box.list", b.list, [] { return juce::String("button, Show in the list"); });
        map.add("matrix.box.remove", b.remove, [] { return juce::String("button, removes the modulation"); });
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
        for (auto& k : knobPool)
            map.remove(*k);
        for (auto& s : socketPool)
            map.remove(*s);
        for (auto& r : ringPool)
            map.remove(*r);
        for (auto* part : std::initializer_list<juce::Component*> { box.get(), &box->close, box->amount.get(), &box->via, &box->curve, &box->bypass, &box->list, &box->remove })
            map.remove(*part);
        for (auto& fold : folds)
            map.remove(*fold);
        map.remove(*listArea);
        map.remove(*gridArea);
    }

    bool Matrix::isLine(int index) const { return juce::isPositiveAndBelow(index, static_cast<int>(shown.size())); }

    int Matrix::lineOfCell(const juce::Component* c) const
    {
        if (c == nullptr)
            return -1;
        for (const auto& cell : gridCellList)
            if (cell.part == c)
                return cell.line;
        return -1;
    }

    int Matrix::cellOfLine(int line) const
    {
        for (std::size_t n = 0; n < gridCellList.size() && line >= 0; ++n)
            if (gridCellList[n].line == line)
                return static_cast<int>(n);
        return -1;
    }

    float Matrix::lineOpacity(int line) const
    {
        if (! isLine(line))
            return 1.0f;
        const auto& l = shown[static_cast<std::size_t>(line)];
        return l.fixed ? G::fixedOpacity : l.row.bypassed ? G::bypassedOpacity : l.row.stale ? G::fixedOpacity : 1.0f;
    }

    void Matrix::toggleFixed(int layer)
    {
        if (layer != 0 && layer != 1)
            return;
        auto& open = view.fixedRowsOpen[static_cast<std::size_t>(layer)];
        open = ! open;
        synth.rememberViewState(); // kept per computer with the other folds (D378)
        rebuild(); // the grid's fixed rings come and go with the fold too
    }

    juce::String Matrix::groupName(int group)
    {
        // a layer's effects in the rack's words for their row ("Layer A effects"; 0.12.2)
        static const char* const names[groupTotal] { "Layer A", "Layer B", "Layer A effects", "Layer B effects", "Master effects" };
        return names[juce::jlimit(0, groupTotal - 1, group)];
    }

    int Matrix::groupCount(int group) const
    {
        int n = 0;
        for (const auto& l : shown)
            n += l.group == group && ! l.fixed ? 1 : 0;
        return n;
    }

    juce::Colour Matrix::wellWordsColour(int source) const
    {
        // 0.18.1: a source's name on its dark well. Ice's macros are darkened for its pale card, and the green and blue
        // ones (Thickness, Tail) read faint on the well; below 4.5 to 1 there, the bright set Fresh draws on its dark card
        const auto& p = skin().colours;
        const auto colour = sourceColour(source);
        if (! p.light || kit::contrastRatio(colour, p.well) >= 4.5f)
            return colour;
        static const auto dark = kit::fresh(); // never changed by code
        for (int k = 0; k < sv3::macroCount; ++k)
            if (source == static_cast<int>(sv3::macroSource(k)))
                return dark.macro[static_cast<std::size_t>(k)];
        return colour == p.ink ? p.wellInk : colour;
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
            case S::env1: case S::env2: case S::env3: case S::genv: case S::follower: return p.envelope; // the follower 0.27.0
            case S::lfo1: case S::lfo2: case S::glfo1: case S::glfo2: return p.lfo;
            case S::step: case S::chaos: case S::drift: return p.seqHue; // 0.29.0: the step sequencer's lime, as its tile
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
            // an effect route under its layer's effects, or under the master effects when it moves one (0.12.2)
            l.group = r.kind == Kind::effectRoute ? (r.targetTag.startsWith("F") ? 4 : (r.layer == 1 ? 3 : 2)) : (r.layer == 1 ? 1 : 0);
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
        // only amounts moved: each row's bar and each knob repaints itself when its own changed
        for (std::size_t i = 0; i < now.size(); ++i)
            shown[i].row.amount = now[i].row.amount;
        for (std::size_t n = 0; n < listed.size() && n < rowPool.size(); ++n)
            if (const auto& l = shown[static_cast<std::size_t>(listed[n])]; ! l.fixed)
            {
                rowPool[n]->bar.show(l.row.amount, sourceColour(l.row.source));
                // the row's line follows its amount, as its bar's own does (the words as layOutList has them)
                rowPool[n]->setHelpText(l.source + arrowWord + l.row.targetName + ": " + amountText(listed[n]) + dot + "click: select" + idleWords(l.row));
            }
        // the grid's knobs read their settings (their dots and numbers, in the layer over them, repaint with them); the
        // knob's box its amount
        // (the list showing, they wait: poll reads them as the grid comes back)
        if (shownGrid)
            for (const auto& c : gridCellList)
                if (c.kind == GridCell::Kind::knob)
                    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c.part))
                        (void) knob->refresh();
        if (box->isVisible())
            box->amount->refresh();
    }

    void Matrix::layOutList()
    {
        // The list's content: a group's head, then its rows; on a layer, its connections the engine always makes
        // folded to one line (D378) under its own rows, open on theirs; 12 between groups. The fold line keeps the
        // drawing's .fold margin of 8 above it. A fold acts as a head: its open rows follow 4 under its line (headGap)
        constexpr int foldHeight = 24, foldGap = 8, underFold = 4;
        // 0.32.0 (D647): with a busy sound (one column runs past the list's window and both layers have routes) two
        // columns: Layer A and its effects at the left, Layer B and its effects at the right, the master effects under
        // the shorter one
        const auto layOut = [this](bool two)
        {
            listed.clear();
            lineY.clear();
            lineColumn.clear();
            foldY = { -1, -1 };
            foldColumn = { 0, 0 };
            std::array<int, 2> y { 0, 0 };
            std::array<bool, 2> firstGroup { true, true };
            for (int g = 0; g < groupTotal; ++g)
            {
                groupY[static_cast<std::size_t>(g)] = -1;
                groupColumn[static_cast<std::size_t>(g)] = 0;
                if (! groupShown(g))
                    continue; // 0.22.0: an effects group without routes has no head
                const int c = ! two ? 0 : g == 4 ? (y[1] < y[0] ? 1 : 0) : g % 2;
                auto& at = y[static_cast<std::size_t>(c)];
                if (! std::exchange(firstGroup[static_cast<std::size_t>(c)], false))
                    at += groupGap;
                groupY[static_cast<std::size_t>(g)] = at;
                groupColumn[static_cast<std::size_t>(g)] = c;
                at += headHeight + headGap;
                for (std::size_t i = 0; i < shown.size(); ++i)
                    if (shown[i].group == g && ! shown[i].fixed)
                    {
                        listed.push_back(static_cast<int>(i));
                        lineY.push_back(at);
                        lineColumn.push_back(c);
                        at += rowPitch;
                    }
                if (g < 2 && fixedCount(g) > 0)
                {
                    at += foldGap;
                    foldY[static_cast<std::size_t>(g)] = at;
                    foldColumn[static_cast<std::size_t>(g)] = c;
                    at += foldHeight;
                    if (view.fixedRowsOpen[static_cast<std::size_t>(g)])
                    {
                        at += underFold;
                        for (std::size_t i = 0; i < shown.size(); ++i)
                            if (shown[i].group == g && shown[i].fixed)
                            {
                                listed.push_back(static_cast<int>(i));
                                lineY.push_back(at);
                                lineColumn.push_back(c);
                                at += rowPitch;
                            }
                    }
                }
            }
            contentHeight = std::max(y[0], y[1]);
        };
        layOut(false);
        const int window = listArea != nullptr ? listArea->getHeight() : 0;
        twoColumns = window > 0 && contentHeight > window && groupShown(0) && groupShown(1);
        if (twoColumns)
            layOut(true);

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
            for (auto* part : std::initializer_list<juce::Component*> { &row, &row.source, &row.bar, &row.remove, &row.via, &row.curve, &row.target })
                map.remove(*part);
            for (auto* part : std::initializer_list<juce::Component*> { &row.source, &row.bar, &row.remove, &row.via, &row.curve })
                part->setVisible(present && ! fixed);
            // 0.22.0: the fixed Env 2 row's target is the EG card's Target, chosen here too
            row.target.setVisible(present && targetChoosable(listed[n]));
            if (! present)
                continue;
            const auto& l = shown[static_cast<std::size_t>(listed[n])];
            if (row.target.isVisible())
            {
                row.target.setHelpText("Target: " + l.target() + dot + "click: change (the EG card's Target)");
                map.add(base + ".target", row.target, [this, n]
                {
                    return "target, " + (n < listed.size() ? shown[static_cast<std::size_t>(listed[n])].target() : juce::String())
                           + " (the EG card's Target; click with a choice: " + choicesFor(n < listed.size() ? listed[n] : -1, Menu::target).joinIntoString(", ") + ")";
                });
            }
            const auto where = [this, &row] { return visibleWithin(row) ? juce::String() : juce::String(" (not in view)"); };
            const auto line = [this, n]() -> const Line* { return n < listed.size() ? &shown[static_cast<std::size_t>(listed[n])] : nullptr; };
            row.setTitle(l.source + arrowWord + l.row.targetName);
            row.setHelpText(l.source + arrowWord + l.row.targetName + (l.fixed ? juce::String(": fixed") : ": " + amountText(listed[n])) + dot + "click: select"
                            + idleWords(l.row));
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
                if (at->row.slotEmpty)
                    text << ", idle: slot empty";
                else if (at->row.stale)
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
        // the grid's cells name lines of the routings before: they go before the list's lay-out places anything
        gridCellList.clear();
        gridRowList.clear();
        layOutList();

        // the selection follows its routing, wherever it went; a socket's new routing is selected (its box opens)
        const auto added = std::exchange(selectAfterAdd, juce::String());
        selected = -1;
        for (std::size_t n = 0; n < shown.size(); ++n)
        {
            const auto key = keyOf(shown[n].row);
            if (added.isNotEmpty() && key.upToLastOccurrenceOf("|", true, false) == added)
            {
                selected = static_cast<int>(n);
                selectedKey = key;
                break;
            }
            if (selectedKey.isNotEmpty() && key == selectedKey)
                selected = static_cast<int>(n);
        }
        layOutGrid();
        updateStops();
        setScroll(scroll, gridScrollX, gridScrollY);
        placeRows();
        placeCells();
        placeBox();
        remake();
        // the new knob in view, the keys on it when they were on its socket
        if (added.isNotEmpty() && selected >= 0 && shownGrid)
            if (const int c = cellOfLine(selected); c >= 0)
            {
                bringCellIntoView(c);
                cursorCell = c;
                cursorKey = cellName(c);
                updateStops();
                if (focusAfterAdd)
                    if (auto* part = gridCellList[static_cast<std::size_t>(c)].part)
                        focus::moveTo(*part, focus::How::keys);
            }
        focusAfterAdd = false;
    }

    namespace
    {
        /** The cell a part of the grid is, or -1. */
        int indexOfPart(const std::vector<Matrix::GridCell>& cells, const juce::Component* part)
        {
            for (std::size_t i = 0; i < cells.size(); ++i)
                if (cells[i].part == part)
                    return static_cast<int>(i);
            return -1;
        }

        /** A group head's fold words in the grid ("6 fixed", after its ▸): their place's width, the mark's included. */
        constexpr float foldMark = 0.66f * 9.5f;
        juce::String foldWords(int count) { return juce::String(count) + " fixed"; }
    }

    void Matrix::layOutGrid()
    {
        // In the grid: every routing, and a layer's connections the engine always makes while its fold is open
        const auto inGrid = [this](const Line& l)
        {
            return ! l.fixed || (juce::isPositiveAndBelow(l.group, 2) && view.fixedRowsOpen[static_cast<std::size_t>(l.group)]);
        };

        // The columns: the sources in use, by their names, in the source menu's order (the drawing's ORDER)
        gridColumnList.clear();
        columnLine.clear();
        for (std::size_t n = 0; n < shown.size(); ++n)
            if (inGrid(shown[n]) && ! gridColumnList.contains(shown[n].source))
            {
                gridColumnList.add(shown[n].source);
                columnLine.push_back(static_cast<int>(n));
            }
        {
            std::vector<int> order(columnLine.size());
            std::iota(order.begin(), order.end(), 0);
            std::stable_sort(order.begin(), order.end(), [this](int a, int b)
            {
                return sourceRank(shown[static_cast<std::size_t>(columnLine[static_cast<std::size_t>(a)])].row.source)
                       < sourceRank(shown[static_cast<std::size_t>(columnLine[static_cast<std::size_t>(b)])].row.source);
            });
            juce::StringArray names;
            std::vector<int> firsts;
            for (const int i : order)
            {
                names.add(gridColumnList[i]);
                firsts.push_back(columnLine[static_cast<std::size_t>(i)]);
            }
            gridColumnList = names;
            columnLine = firsts;
        }

        // The rows: under each group's head its destinations, by first appearance (its routings', then its open fold's);
        // a destination has a row for each routing of one source on it (a second routing of the same pair, which only a
        // file or a host makes, gets a second row of the same destination)
        int y = 0;
        for (int g = 0; g < groupTotal; ++g)
        {
            gridGroupY[static_cast<std::size_t>(g)] = -1;
            if (! groupShown(g))
                continue; // 0.22.0: an effects group without routes has no head
            y += G::groupGap;
            gridGroupY[static_cast<std::size_t>(g)] = y;
            y += G::headHeight + G::headGap;
            std::vector<int> firsts;
            juce::StringArray keys;
            for (const bool fixedPass : { false, true })
                for (std::size_t n = 0; n < shown.size(); ++n)
                    if (const auto& l = shown[n]; l.group == g && l.fixed == fixedPass && inGrid(l) && ! keys.contains(destinationKey(l)))
                    {
                        keys.add(destinationKey(l));
                        firsts.push_back(static_cast<int>(n));
                    }
            for (std::size_t d = 0; d < firsts.size(); ++d)
            {
                int copies = 1;
                for (const auto& source : gridColumnList)
                {
                    int count = 0;
                    for (const auto& l : shown)
                        count += l.group == g && inGrid(l) && l.source == source && destinationKey(l) == keys[static_cast<int>(d)] ? 1 : 0;
                    copies = std::max(copies, count);
                }
                for (int k = 0; k < copies; ++k)
                {
                    gridRowList.push_back({ g, firsts[d], k, y });
                    y += G::rowHeight;
                }
            }
        }
        gridHeight = y + 8; // the drawing's 8 under the last row

        // The cells: a knob for each routing (the k-th of a source on a destination in its k-th row), a ring for each
        // open fold's connection, a socket in each empty cell of a destination's first row
        for (std::size_t r = 0; r < gridRowList.size(); ++r)
        {
            const auto row = gridRowList[r];
            const auto& dest = shown[static_cast<std::size_t>(row.line)];
            const auto key = destinationKey(dest);
            // a layer with every row of its group's kind in use (24 of 24 matrix rows; its 8 effect routes, in its
            // effects' group and the master effects'): all its sockets fade and take nothing
            const bool full = routings.freeRows(dest.row.layer, effectGroup(row.group) ? Kind::effectRoute : Kind::matrix) == 0;
            for (int col = 0; col < gridColumnList.size(); ++col)
            {
                int seen = 0, line = -1;
                for (std::size_t n = 0; n < shown.size() && line < 0; ++n)
                    if (const auto& l = shown[n]; l.group == row.group && inGrid(l) && l.source == gridColumnList[col] && destinationKey(l) == key
                                                  && seen++ == row.copy)
                        line = static_cast<int>(n);
                GridCell cell;
                cell.row = static_cast<int>(r);
                cell.column = col;
                cell.line = line;
                if (line >= 0)
                    cell.kind = shown[static_cast<std::size_t>(line)].fixed ? GridCell::Kind::ring : GridCell::Kind::knob;
                else if (row.copy == 0)
                {
                    cell.kind = GridCell::Kind::socket;
                    cell.full = full;
                }
                else
                    continue; // a second row's empty cell: nothing (a new routing goes in the first)
                gridCellList.push_back(cell);
            }
        }

        // Their parts, from the pools: a knob of the panel's own, a socket, a ring
        for (auto& k : knobPool)
            map.remove(*k);
        for (auto& s : socketPool)
            map.remove(*s);
        for (auto& rg : ringPool)
            map.remove(*rg);
        std::size_t knobs = 0, sockets = 0, rings = 0;
        for (auto& c : gridCellList)
        {
            if (c.kind == GridCell::Kind::knob)
            {
                if (knobs == knobPool.size())
                {
                    auto made = std::make_unique<coolsynth::controls::Knob>(skin(), synth.getInterfaceModel(), repaints(), static_cast<float>(G::knob), false);
                    auto* part = made.get();
                    part->bandFrom = 0.5f; // an amount has a middle: the band runs from the top, right for plus, left for minus
                    part->dial = matrixDial; // WP36: the grid keeps its 30.8 ring in its 40 rows
                    part->numberElsewhere = juce::Rectangle<float>(0.0f, G::numberTop, static_cast<float>(G::knob), G::numberHeight);
                    part->onClick = [this, part]
                    {
                        if (const int l = lineOfCell(part); l >= 0)
                            select(l);
                    };
                    part->onMenu = [this, part]
                    {
                        if (const int l = lineOfCell(part); l >= 0)
                            showCellMenu(l, *part);
                    };
                    part->keysFirst = [this, part](const juce::KeyPress& key) { return cellKey(key, indexOfPart(gridCellList, part)); };
                    part->describe = [this, part]
                    {
                        const int l = lineOfCell(part);
                        if (! isLine(l))
                            return part->name;
                        return part->name + ": " + amountText(l) + (shown[static_cast<std::size_t>(l)].row.bypassed ? dot + "bypassed" : juce::String());
                    };
                    cellsArea->addChildComponent(*part);
                    knobPool.push_back(std::move(made));
                }
                c.part = knobPool[knobs++].get();
            }
            else if (c.kind == GridCell::Kind::socket)
            {
                if (sockets == socketPool.size())
                {
                    auto made = std::make_unique<Socket>(*this);
                    cellsArea->addChildComponent(*made);
                    socketPool.push_back(std::move(made));
                }
                c.part = socketPool[sockets++].get();
            }
            else
            {
                if (rings == ringPool.size())
                {
                    auto made = std::make_unique<FixedRing>(*this);
                    cellsArea->addChildComponent(*made);
                    ringPool.push_back(std::move(made));
                }
                c.part = ringPool[rings++].get();
            }
        }
        for (std::size_t n = knobs; n < knobPool.size(); ++n)
        {
            knobPool[n]->setVisible(false);
            knobPool[n]->setWantsKeyboardFocus(false);
        }
        for (std::size_t n = sockets; n < socketPool.size(); ++n)
        {
            socketPool[n]->cell = -1;
            socketPool[n]->setVisible(false);
            socketPool[n]->setWantsKeyboardFocus(false);
        }
        for (std::size_t n = rings; n < ringPool.size(); ++n)
        {
            ringPool[n]->cell = -1;
            ringPool[n]->setVisible(false);
            ringPool[n]->setWantsKeyboardFocus(false);
        }
        numbers->toFront(false); // over every cell

        // Their words: a knob a slider "Warmth → A · P2 Ladder · Cutoff" at "-35 %", a socket a button "Add …", a ring
        for (std::size_t i = 0; i < gridCellList.size(); ++i)
        {
            auto& c = gridCellList[i];
            const auto& dest = shown[static_cast<std::size_t>(gridRowList[static_cast<std::size_t>(c.row)].line)];
            const auto name = cellName(static_cast<int>(i));
            auto* part = c.part;
            const auto where = [part] { return visibleWithin(*part) ? juce::String() : juce::String(" (not in view)"); };
            if (c.kind == GridCell::Kind::knob)
            {
                auto& k = *static_cast<coolsynth::controls::Knob*>(part);
                const auto& l = shown[static_cast<std::size_t>(c.line)];
                k.name = l.source + arrowWord + l.row.targetName;
                k.band = sourceColour(l.row.source);
                k.bind(amountParameter(c.line));
                k.setAlpha(lineOpacity(c.line));
                map.add(name, k, [this, &k, where]
                {
                    const int line = lineOfCell(&k);
                    if (! isLine(line))
                        return juce::String();
                    const auto& at = shown[static_cast<std::size_t>(line)];
                    return "knob, " + at.source + arrowWord + at.row.targetName + ", " + amountText(line) + ", scaled by "
                           + (at.via.isEmpty() ? juce::String("nothing") : at.via) + ", " + at.curve + (at.row.bypassed ? ", bypassed" : "")
                           + (line == selected ? " (selected: its box open)" : "")
                           + (taken && indexOfPart(gridCellList, &k) == cursorCell ? " (taken: Up and Down turn it, Escape lets go)" : "") + where()
                           + " (click: select it; with a value from 0 to 1: its amount, 0.5 none)";
                });
            }
            else if (c.kind == GridCell::Kind::socket)
            {
                auto& s = *static_cast<Socket*>(part);
                s.cell = static_cast<int>(i);
                const auto what = gridColumnList[c.column] + arrowWord + dest.row.targetName;
                retitle(s, "Add " + what);
                s.setHelpText(squareHint(c.column, c.row));
                s.setMouseCursor(c.full ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
                const bool full = c.full;
                map.add(name, s, [what, full, where]
                {
                    return "socket, empty: " + what + (full ? juce::String(" (faded: the layer's mod slots are all in use)")
                                                            : juce::String(" (click: says how to add; the choice 'double-click': adds it at +25 %)"))
                           + where();
                });
            }
            else
            {
                auto& rg = *static_cast<FixedRing*>(part);
                rg.cell = static_cast<int>(i);
                const auto& l = shown[static_cast<std::size_t>(c.line)];
                retitle(rg, l.source + arrowWord + l.row.targetName + ", fixed");
                rg.setHelpText(l.source + arrowWord + l.row.targetName + ": fixed" + dot + "click: select");
                const auto what = l.source + arrowWord + l.row.targetName;
                map.add(name, rg, [what, where] { return "ring, " + what + ", always made by the engine" + where(); });
            }
        }

        // the keys' cell, by its name through the rebuild
        cursorCell = -1;
        for (std::size_t i = 0; i < gridCellList.size() && cursorKey.isNotEmpty(); ++i)
            if (cellName(static_cast<int>(i)) == cursorKey)
                cursorCell = static_cast<int>(i);
        if (cursorCell < 0 || gridCellList[static_cast<std::size_t>(cursorCell)].kind != GridCell::Kind::knob)
            taken = false;
    }

    juce::String Matrix::cellName(int cell) const
    {
        if (! juce::isPositiveAndBelow(cell, static_cast<int>(gridCellList.size())))
            return {};
        const auto& c = gridCellList[static_cast<std::size_t>(cell)];
        const auto& r = gridRowList[static_cast<std::size_t>(c.row)];
        if (! isLine(r.line))
            return {};
        const auto name = cellNameOf(gridColumnList[c.column], shown[static_cast<std::size_t>(r.line)]);
        return r.copy > 0 ? name + "." + juce::String(r.copy + 1) : name;
    }

    bool Matrix::listShowing() const { return ! shownGrid; }

    int Matrix::gridContentHeight() const { return gridHeight; }
    int Matrix::gridContentWidth() const { return gridColumnList.size() * G::columnWidth; }
    int Matrix::gridBottom() const { return getHeight() - G::bottomGap; }

    juce::Rectangle<float> Matrix::cellBox(int cell) const
    {
        if (! juce::isPositiveAndBelow(cell, static_cast<int>(gridCellList.size())))
            return {};
        const auto& c = gridCellList[static_cast<std::size_t>(cell)];
        const auto& r = gridRowList[static_cast<std::size_t>(c.row)];
        return { static_cast<float>(G::cellsX + c.column * G::columnWidth + (G::columnWidth - G::knob) / 2 - gridScrollX),
                 static_cast<float>(G::top + r.y + G::knobMiddle - G::knob / 2 - gridScrollY), static_cast<float>(G::knob), static_cast<float>(G::knob) };
    }

    bool Matrix::boxOpen() const { return box->isVisible(); }
    juce::Rectangle<int> Matrix::boxArea() const { return box->getBounds().withHeight(static_cast<int>(kbHeight)); }

    void Matrix::resized()
    {
        // WP42: Grid and List at the foot line's right end, WP41's buttons 28 high sized from Inter, 8 apart, Grid first
        const float footTop = static_cast<float>(getHeight()) - boxFoot - footInset - footControl;
        listCap = { rightEdge - screen::buttonWidth("List"), footTop, screen::buttonWidth("List"), footControl };
        // 0.35.1 (the owner): one joined switch, Grid | List, 1 apart as the title bar's segments
        gridCap = { listCap.getX() - 1.0f - screen::buttonWidth("Grid"), footTop, screen::buttonWidth("Grid"), footControl };
        listButton.setBounds(listCap.getSmallestIntegerContainer());
        gridButton.setBounds(gridCap.getSmallestIntegerContainer());
        listArea->setBounds(0, listTop, getWidth(), std::max(0, getHeight() - listTop - listBottomGap));
        gridArea->setBounds(0, G::top, getWidth(), std::max(0, gridBottom() - G::top));
        cellsArea->setBounds(G::cellsX, 0, std::max(0, juce::roundToInt(rightEdge) - G::cellsX), gridArea->getHeight());
        numbers->setBounds(cellsArea->getLocalBounds());
        setScroll(scroll, gridScrollX, gridScrollY);
        placeRows();
        placeCells();
        placeBox();
    }

    int Matrix::maxScroll() const { return std::max(0, contentHeight - listArea->getHeight()); }

    void Matrix::setScroll(int list, int gridX, int gridY)
    {
        list = juce::jlimit(0, maxScroll(), list);
        gridX = juce::jlimit(0, std::max(0, gridContentWidth() - cellsArea->getWidth()), gridX);
        gridY = juce::jlimit(0, std::max(0, gridContentHeight() - gridArea->getHeight()), gridY);
        if (list == scroll && gridX == gridScrollX && gridY == gridScrollY)
            return;
        // the list's scroll alone, the list in view: only the list's window of the kept image changes (its rows, folds
        // and thumb), drawn again in place (D577: a notch made the whole Matrix's picture anew, 9 ms at 175 %)
        const bool listAlone = ! shownGrid && gridX == gridScrollX && gridY == gridScrollY;
        scroll = list;
        gridScrollX = gridX;
        gridScrollY = gridY;
        placeRows();
        placeCells();
        placeBox();
        if (listAlone && redrawPart(listArea->getBounds()))
            return;
        remake(); // what scrolls is in the kept image
    }

    int Matrix::columnX(int column) const noexcept { return twoColumns && column == 1 ? rowX + halfRowWidth + columnGap : rowX; }

    int Matrix::columnWidth() const noexcept { return twoColumns ? halfRowWidth : rowWidth; }

    void Matrix::placeRows()
    {
        const int height = listArea->getHeight();
        for (std::size_t n = 0; n < rowPool.size(); ++n)
        {
            auto& row = *rowPool[n];
            const bool present = n < listed.size();
            const int y = present ? lineY[n] - scroll : 0;
            const int column = present ? lineColumn[n] : 0;
            row.shapeTo(twoColumns);
            row.setBounds(columnX(column), y, columnWidth(), rowHeight);
            row.setVisible(present && listShowing() && y + rowHeight > 0 && y < height);
        }
        // a layer's fold: its own line in the list; in the grid its words at the right end of the group's head
        for (int layer = 0; layer < 2; ++layer)
        {
            auto& fold = *folds[static_cast<std::size_t>(layer)];
            auto* home = listShowing() ? listArea.get() : gridArea.get();
            if (fold.getParentComponent() != home)
                home->addChildComponent(fold);
            if (listShowing())
            {
                const int y = foldY[static_cast<std::size_t>(layer)] - scroll;
                fold.setBounds(columnX(foldColumn[static_cast<std::size_t>(layer)]), y, columnWidth(), 24);
                fold.setVisible(foldY[static_cast<std::size_t>(layer)] >= 0 && y + 24 > 0 && y < height);
            }
            else
            {
                const int count = fixedCount(layer);
                const float w = foldMark + widthOf(kit::cssFont(kit::Face::measure, 10.0f), foldWords(count)); // 0.13.0: the old room
                const int y = gridGroupY[static_cast<std::size_t>(layer)] - gridScrollY + G::headHeight / 2 - 8;
                fold.setBounds(juce::roundToInt(rightEdge - w) - 3, y, juce::roundToInt(std::ceil(w)) + 6, 16);
                fold.setVisible(count > 0 && y + 16 > 0 && y < gridArea->getHeight());
            }
        }
    }

    void Matrix::placeCells()
    {
        const auto window = cellsArea->getLocalBounds();
        const int knobHeight = static_cast<int>(std::ceil(G::numberTop + G::numberHeight)); // its box and its number under it
        for (const auto& c : gridCellList)
        {
            if (c.part == nullptr)
                continue;
            const auto& row = gridRowList[static_cast<std::size_t>(c.row)];
            const int x = c.column * G::columnWidth + (G::columnWidth - G::knob) / 2 - gridScrollX;
            const int y = row.y + G::knobMiddle - G::knob / 2 - gridScrollY;
            c.part->setBounds(x, y, G::knob, c.kind == GridCell::Kind::knob ? knobHeight : G::knob);
            c.part->setVisible(shownGrid && c.part->getBounds().intersects(window));
        }
        numbers->setBounds(window);
    }

    void Matrix::placeBox()
    {
        // the selected knob's box: beside the grid where it has room, else just right of the knob's column, else left of
        // it (the drawing's kbox); its top on the knob's row, inside the rows' window
        const int cell = shownGrid && isLine(selected) && ! shown[static_cast<std::size_t>(selected)].fixed ? cellOfLine(selected) : -1;
        if (cell < 0)
        {
            box->setVisible(false);
            return;
        }
        box->show(selected);
        const auto& c = gridCellList[static_cast<std::size_t>(cell)];
        const int right = juce::roundToInt(rightEdge), columns = gridContentWidth();
        const int column = G::cellsX + c.column * G::columnWidth - gridScrollX;
        const int left = G::cellsX + columns + G::boxGap + G::boxWidth <= right ? G::cellsX + columns + G::boxGap
                         : column + G::columnWidth + G::boxWidth <= right ? column + G::columnWidth
                                                                           : std::max(rowX, column - G::boxWidth);
        const int top = juce::jlimit(G::top, std::max(G::top, gridBottom() - static_cast<int>(kbHeight)),
                                     G::top + gridRowList[static_cast<std::size_t>(c.row)].y - gridScrollY);
        box->setBounds(left, top, G::boxWidth, static_cast<int>(kbHeight) + 16); // and the room of its shadow
        box->setVisible(true);
        box->toFront(false);
    }

    void Matrix::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        // The wheel scrolls the list a row a notch; the grid a row, with Shift (or a wheel turned sideways) a column.
        // Over a knob the knob takes it, as every knob of the panel
        const int steps = wheelSteps(wheel, wheelSum);
        if (steps == 0)
            return;
        if (listShowing())
            setScroll(scroll - steps * rowPitch, gridScrollX, gridScrollY);
        else if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))
            setScroll(scroll, gridScrollX - steps * G::columnWidth, gridScrollY);
        else
            setScroll(scroll, gridScrollX, gridScrollY - steps * G::rowHeight);
    }

    void Matrix::poll()
    {
        listButton.refresh();
        gridButton.refresh();
        if (view.matrixAsGrid != shownGrid)
        {
            shownGrid = view.matrixAsGrid;
            taken = false;
            if (shownGrid)
                for (const auto& c : gridCellList)
                    if (c.kind == GridCell::Kind::knob)
                        if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c.part))
                            (void) knob->refresh();
            placeRows();
            placeCells();
            placeBox();
            updateStops();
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
        if (! isLine(index))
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
        if (const int c = cellOfLine(index); c >= 0)
            bringCellIntoView(c);
    }

    void Matrix::bringCellIntoView(int cell)
    {
        if (! juce::isPositiveAndBelow(cell, static_cast<int>(gridCellList.size())))
            return;
        const auto& c = gridCellList[static_cast<std::size_t>(cell)];
        const auto& r = gridRowList[static_cast<std::size_t>(c.row)];
        // the whole cell, its number too; a group's first row with its head
        const bool first = c.row == 0 || gridRowList[static_cast<std::size_t>(c.row - 1)].group != r.group;
        const int top = first ? gridGroupY[static_cast<std::size_t>(r.group)] : r.y - 2;
        const int bottom = r.y + G::knobMiddle - G::knob / 2 + static_cast<int>(std::ceil(G::numberTop + G::numberHeight));
        const int left = c.column * G::columnWidth, h = gridArea->getHeight(), w = cellsArea->getWidth();
        int sy = gridScrollY, sx = gridScrollX;
        if (top < sy)
            sy = top;
        else if (bottom > sy + h)
            sy = bottom - h;
        if (left < sx)
            sx = left;
        else if (left + G::columnWidth > sx + w)
            sx = left + G::columnWidth - w;
        setScroll(scroll, sx, sy);
    }

    void Matrix::select(int index)
    {
        if (! isLine(index))
            return;
        bringIntoView(index);
        const bool moved = index != selected;
        selected = index;
        selectedKey = keyOf(shown[static_cast<std::size_t>(index)].row);
        if (const int c = cellOfLine(index); c >= 0 && c != cursorCell)
        {
            cursorCell = c;
            cursorKey = cellName(c);
            taken = false;
        }
        updateStops();
        placeBox();
        if (moved)
            remake(); // the list's lit row, the grid's ring round the chosen knob, are in its kept image
    }

    void Matrix::deselect()
    {
        if (selected < 0 && ! box->isVisible())
            return;
        selected = -1;
        selectedKey.clear();
        taken = false;
        placeBox();
        updateStops();
        remake();
    }

    void Matrix::setBypass(int index, bool bypassed)
    {
        if (! isLine(index) || shown[static_cast<std::size_t>(index)].fixed)
            return;
        routings.setBypass(shown[static_cast<std::size_t>(index)].row, bypassed); // one undo step
        if (changed)
            changed();
    }

    void Matrix::showCellMenu(int index, juce::Component& near)
    {
        if (! isLine(index) || shown[static_cast<std::size_t>(index)].fixed)
            return;
        select(index);
        // the knob's menu (D448's look): Bypass with its lens, Show in the list, Remove
        using Etched = coolsynth::panel::Menu;
        Etched::Spec spec;
        spec.mapName = "matrix.menu";
        spec.columns.push_back({});
        Etched::Item bypassItem;
        bypassItem.text = "Bypass";
        bypassItem.id = 1;
        bypassItem.lens = true;
        bypassItem.ticked = shown[static_cast<std::size_t>(index)].row.bypassed;
        Etched::Item line;
        line.kind = Etched::Item::Kind::separator;
        Etched::Item listItem;
        listItem.text = "Show in the list";
        listItem.id = 2;
        Etched::Item removeItem;
        removeItem.text = "Remove";
        removeItem.id = 3;
        spec.columns.front().items = { bypassItem, line, listItem, removeItem };
        const auto key = keyOf(shown[static_cast<std::size_t>(index)].row);
        juce::Component::SafePointer<Matrix> self(this);
        Etched::showFor(near, std::move(spec), [self, key](int chosen)
        {
            if (self == nullptr)
                return;
            int at = -1;
            for (std::size_t n = 0; n < self->shown.size(); ++n)
                if (keyOf(self->shown[n].row) == key)
                    at = static_cast<int>(n);
            if (at < 0)
                return;
            if (chosen == 1)
                self->setBypass(at, ! self->shown[static_cast<std::size_t>(at)].row.bypassed);
            else if (chosen == 2)
            {
                self->showGrid(false);
                self->select(at);
            }
            else if (chosen == 3)
                self->removeLine(at);
        });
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
        if (juce::isPositiveAndBelow(cursorCell, static_cast<int>(gridCellList.size())) && gridCellList[static_cast<std::size_t>(cursorCell)].line >= 0)
            return gridCellList[static_cast<std::size_t>(cursorCell)].line;
        if (cellOfLine(selected) >= 0)
            return selected;
        for (const auto& c : gridCellList)
            if (c.kind == GridCell::Kind::knob)
                return c.line;
        return -1;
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
        const int rows = static_cast<int>(listed.size());
        for (std::size_t n = 0; n < rowPool.size(); ++n)
        {
            auto& row = *rowPool[n];
            row.setWantsKeyboardFocus(static_cast<int>(n) == cursorAt);
            if (static_cast<int>(n) >= rows)
                continue;
            // where the row is, as a screen reader says it after the name: "Layer A, 5 of 24", ", fixed" on a fixed one
            const auto& l = shown[static_cast<std::size_t>(listed[n])];
            row.setDescription(groupName(l.group) + ", " + juce::String(static_cast<int>(n) + 1) + " of " + juce::String(rows)
                               + (l.fixed ? ", fixed" : ""));
        }
        // The grid (WP12, the APG's grid): one Tab stop, the keys' cell; the selected knob's, else the first knob's
        if (! juce::isPositiveAndBelow(cursorCell, static_cast<int>(gridCellList.size())))
        {
            cursorCell = cellOfLine(selected);
            for (std::size_t i = 0; i < gridCellList.size() && cursorCell < 0; ++i)
                if (gridCellList[i].kind == GridCell::Kind::knob)
                    cursorCell = static_cast<int>(i);
            if (cursorCell < 0 && ! gridCellList.empty())
                cursorCell = 0;
            if (cursorCell >= 0)
                cursorKey = cellName(cursorCell);
        }
        for (std::size_t i = 0; i < gridCellList.size(); ++i)
            if (auto* part = gridCellList[i].part)
            {
                part->setWantsKeyboardFocus(static_cast<int>(i) == cursorCell);
                // where the cell is, after its name: "Layer A, row 2 of 5, column 3 of 9"
                const auto& c = gridCellList[i];
                const int group = gridRowList[static_cast<std::size_t>(c.row)].group;
                int rowInGroup = 0, groupRows = 0;
                for (std::size_t r = 0; r < gridRowList.size(); ++r)
                    if (gridRowList[r].group == group)
                    {
                        ++groupRows;
                        if (static_cast<int>(r) <= c.row)
                            ++rowInGroup;
                    }
                part->setDescription(groupName(group) + ", row " + juce::String(rowInGroup) + " of " + juce::String(groupRows)
                                     + ", column " + juce::String(c.column + 1) + " of " + juce::String(gridColumnList.size()));
            }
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
        const int page = std::max(1, listArea->getHeight() / rowPitch - 1);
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
        else if (const auto c = key.getTextCharacter(); juce::CharacterFunctions::isLetterOrDigit(c) && ! playedByComputerKeys(*this, key))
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

    bool Matrix::cellKey(const juce::KeyPress& key, int cell)
    {
        if (! juce::isPositiveAndBelow(cell, static_cast<int>(gridCellList.size())))
            return false;
        const auto c = gridCellList[static_cast<std::size_t>(cell)];
        const int code = key.getKeyCode();
        const auto mods = key.getModifiers();
        // A knob taken (Enter): its own keys turn it (Up and Down, Shift fine) until Escape lets it go
        if (taken && cell == cursorCell && c.kind == GridCell::Kind::knob)
        {
            if (key != juce::KeyPress::escapeKey)
                return false;
            taken = false;
            updateStops();
            return true;
        }
        if (code == juce::KeyPress::returnKey && c.kind == GridCell::Kind::knob && ! mods.isAnyModifierKeyDown())
        {
            select(c.line);
            cursorCell = cell;
            cursorKey = cellName(cell);
            taken = true;
            updateStops();
            return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            if (selected < 0)
                return false;
            deselect();
            return true;
        }
        // The arrows from cell to cell, the sockets among them (the APG's grid); Home and End a row's ends, with Ctrl
        // the grid's
        const int count = static_cast<int>(gridCellList.size());
        int to = -1;
        if (mods.isAltDown() || ((mods.isCtrlDown() || mods.isCommandDown()) && code != juce::KeyPress::homeKey && code != juce::KeyPress::endKey))
            return false;
        if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
        {
            const int dx = code == juce::KeyPress::rightKey ? 1 : -1;
            for (int i = 0; i < count; ++i)
            {
                const auto& o = gridCellList[static_cast<std::size_t>(i)];
                if (o.row == c.row && (o.column - c.column) * dx > 0
                    && (to < 0 || std::abs(o.column - c.column) < std::abs(gridCellList[static_cast<std::size_t>(to)].column - c.column)))
                    to = i;
            }
        }
        else if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
        {
            const int dy = code == juce::KeyPress::downKey ? 1 : -1;
            for (int r = c.row + dy; r >= 0 && r < static_cast<int>(gridRowList.size()) && to < 0; r += dy)
                for (int i = 0; i < count && to < 0; ++i)
                    if (gridCellList[static_cast<std::size_t>(i)].row == r && gridCellList[static_cast<std::size_t>(i)].column == c.column)
                        to = i;
        }
        else if (code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey)
        {
            const bool home = code == juce::KeyPress::homeKey, whole = mods.isCtrlDown() || mods.isCommandDown();
            for (int i = 0; i < count; ++i)
            {
                const auto& o = gridCellList[static_cast<std::size_t>(i)];
                if (! whole && o.row != c.row)
                    continue;
                if (to < 0)
                {
                    to = i;
                    continue;
                }
                const auto& b = gridCellList[static_cast<std::size_t>(to)];
                const bool before = std::make_pair(o.row, o.column) < std::make_pair(b.row, b.column);
                if (before == home)
                    to = i;
            }
        }
        else
            return false;
        if (to < 0 || to == cell)
            return true; // the grid's edge: the cell stays
        moveCursorTo(to);
        return true;
    }

    void Matrix::moveCursorTo(int cell)
    {
        if (! juce::isPositiveAndBelow(cell, static_cast<int>(gridCellList.size())))
            return;
        cursorCell = cell;
        cursorKey = cellName(cell);
        taken = false;
        const auto c = gridCellList[static_cast<std::size_t>(cell)];
        bringCellIntoView(cell);
        // a knob or a ring selects its routing (the knob's box opens beside it); a socket lets the selection go
        if (c.line >= 0)
            select(c.line);
        else if (selected >= 0)
            deselect();
        updateStops();
        if (c.part != nullptr)
            focus::moveTo(*c.part, focus::How::keys);
    }

    float Matrix::curveGap(const juce::String& lettered)
    {
        // WP42: the word right-aligned 28 before the content's right, in its cell of 80 (the room left of it)
        return 80.0f - widthOf(type::silk(), lettered);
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
        // a notice as the card's box says it (after 0.11.0): "Modulation removed: Warmth → A · P2 Ladder · Cutoff · Undo
        // brings it back"
        const auto words = undoNotice::of("Modulation removed: " + shown[static_cast<std::size_t>(index)].source + arrowWord + row.targetName);
        routings.remove(row); // one undo step
        if (onNotice)
            onNotice(words);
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

    bool Matrix::targetChoosable(int index) const
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(shown.size())))
            return false;
        const auto& l = shown[static_cast<std::size_t>(index)];
        return l.fixed && l.row.source == static_cast<int>(sv3::ModSource::env2) && targetSetting(l.row.layer) != nullptr;
    }

    juce::AudioParameterChoice* Matrix::targetSetting(int layer) const
    {
        return dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2Target")));
    }

    juce::StringArray Matrix::choicesFor(int index, Menu menu) const
    {
        if (menu == Menu::curve)
            return pv::modCurveNames();
        if (menu == Menu::target)
        {
            // 0.22.0: the EG card's Target, by its own words
            auto* p = targetChoosable(index) ? targetSetting(shown[static_cast<std::size_t>(index)].row.layer) : nullptr;
            return p != nullptr ? p->choices : juce::StringArray();
        }
        // the sources by the names the layer gives them; "scaled by" has Off first, a source does not (D378)
        juce::StringArray names;
        const int layer = juce::isPositiveAndBelow(index, static_cast<int>(shown.size())) ? shown[static_cast<std::size_t>(index)].row.layer : 0;
        for (int i = menu == Menu::source ? 1 : 0; i < sv3::ModSources::count; ++i)
            names.add(routings.sourceName(layer, i));
        if (menu == Menu::via)
            names.set(0, "None"); // Scaled by's row above the groups (D405), as the row's hint says "none"
        return names;
    }

    void Matrix::setTarget(int index, int choice)
    {
        if (! targetChoosable(index))
            return;
        auto* p = targetSetting(shown[static_cast<std::size_t>(index)].row.layer);
        if (! juce::isPositiveAndBelow(choice, p->choices.size()) || choice == p->getIndex())
            return;
        auto& model = synth.getInterfaceModel();
        model.beginDrag(*p); // one undo step, as the EG card's switch
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(choice)));
        model.endDrag(*p);
        if (changed)
            changed();
    }

    bool Matrix::choose(int index, Menu menu, const juce::String& choice, juce::String& error)
    {
        if (menu == Menu::target)
        {
            const auto names = choicesFor(index, menu);
            const int found = names.indexOf(choice.trim(), true);
            if (names.isEmpty() || found < 0)
            {
                error = names.isEmpty() ? juce::String("only the fixed Env 2 row has a target to choose") : "choose one of: " + names.joinIntoString(", ");
                return false;
            }
            setTarget(index, found);
            return true;
        }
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
            if (found < 0) // the engine's codes before 0.31.0 ("Note Random", "GLFO 1")
                found = pv::modSourceCodes().indexOf(choice.trim(), true);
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

    bool Matrix::makeAt(int column, int row, juce::String& why)
    {
        juce::RangedAudioParameter* none = nullptr;
        return makeOrHoldAt(column, row, why, false, none);
    }

    bool Matrix::holdAt(int column, int row, juce::String& why, juce::RangedAudioParameter*& held)
    {
        return makeOrHoldAt(column, row, why, true, held);
    }

    bool Matrix::makeOrHoldAt(int column, int row, juce::String& why, bool hold, juce::RangedAudioParameter*& held)
    {
        // A socket's double-click (WP16): a routing from its column's source to its row's setting at +25 %, in the
        // setting's layer, one undo step
        if (! juce::isPositiveAndBelow(column, gridColumnList.size()) || ! juce::isPositiveAndBelow(row, static_cast<int>(gridRowList.size())))
            return false;
        if (std::any_of(gridCellList.begin(), gridCellList.end(), [column, row](const GridCell& c)
                        { return c.row == row && c.column == column && c.kind != GridCell::Kind::socket; }))
            return false; // a knob or a ring is there
        const auto& to = shown[static_cast<std::size_t>(gridRowList[static_cast<std::size_t>(row)].line)];
        const int source = shown[static_cast<std::size_t>(columnLine[static_cast<std::size_t>(column)])].row.source;
        const auto& sourceName = gridColumnList[column];
        // a faded socket takes nothing: its layer's rows are all in use
        if (std::any_of(gridCellList.begin(), gridCellList.end(), [column, row](const GridCell& c) { return c.row == row && c.column == column && c.full; }))
        {
            why = fullWords(row);
            return false;
        }
        if (to.row.targetId.isEmpty())
        {
            why = to.row.targetName + " can't be a destination here.";
            return false;
        }
        // the drop's check (D415, WP09): a voice's source on an effect route, a source already on the setting, or a
        // layer with every row of the kind in use makes no row
        using Reach = coolsynth::ui::ModRoutings::Reach;
        auto kind = Kind::matrix;
        if (! routings.rowKindFor(to.row.layer, to.row.targetId, kind))
            kind = to.row.kind == Kind::effectRoute ? Kind::effectRoute : Kind::matrix;
        const auto reach = routings.reach(to.row.layer, source, to.row.targetId);
        if (reach == Reach::already)
        {
            why = sourceName + " already modulates " + to.row.targetName + ".";
            return false;
        }
        if (reach == Reach::full)
        {
            why = "Layer " + juce::String(to.row.layer == 1 ? "B" : "A") + ": all "
                  + (kind == Kind::effectRoute ? juce::String("effect mod slots") : juce::String("24 mod slots")) + " in use.";
            return false;
        }
        const int index = reach != Reach::yes ? -1
                          : hold ? routings.addHeld(to.row.layer, source, to.row.targetId, held)
                                 : routings.add(to.row.layer, source, to.row.targetId, G::addAmount); // one undo step
        if (index < 0)
        {
            why = sourceName + " can't modulate " + to.row.targetName + ".";
            return false;
        }
        // the new routing selected when it shows (keyOf's words up to its target's name)
        selectAfterAdd = juce::String(static_cast<int>(kind)) + "|" + juce::String(to.row.layer) + "|" + juce::String(index) + "|" + juce::String(source) + "|";
        if (changed)
            changed();
        return true;
    }

    juce::String Matrix::fullWords(int row) const
    {
        const auto& to = shown[static_cast<std::size_t>(gridRowList[static_cast<std::size_t>(row)].line)];
        return "Layer " + juce::String(to.row.layer == 1 ? "B" : "A") + ": all "
               + (effectGroup(gridRowList[static_cast<std::size_t>(row)].group) ? juce::String("effect mod slots") : juce::String("24 mod slots")) + " in use.";
    }

    juce::String Matrix::socketHowWords()
    {
        return "Drag up or down to add a modulation" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "double-click: add at +25 %";
    }

    juce::String Matrix::socketClickWords(int cell) const
    {
        if (! juce::isPositiveAndBelow(cell, static_cast<int>(gridCellList.size())))
            return {};
        const auto& c = gridCellList[static_cast<std::size_t>(cell)];
        if (c.kind != GridCell::Kind::socket)
            return {};
        return c.full ? fullWords(c.row) : socketHowWords();
    }

    bool Matrix::saySocketClick(int cell)
    {
        const auto words = socketClickWords(cell);
        if (words.isEmpty())
            return false;
        if (onNotice)
            onNotice(words);
        return true;
    }

    int Matrix::socketCellOf(const juce::Component* part) const
    {
        if (auto* s = dynamic_cast<const Socket*>(part))
            return s->cell;
        return -1;
    }

    bool Matrix::doubleClickSocket(const juce::Component* part)
    {
        if (auto* s = dynamic_cast<const Socket*>(part); s != nullptr && juce::isPositiveAndBelow(s->cell, static_cast<int>(gridCellList.size())))
        {
            const auto& c = gridCellList[static_cast<std::size_t>(s->cell)];
            juce::String why;
            if (makeAt(c.column, c.row, why))
                return true;
            if (why.isNotEmpty() && onNotice)
                onNotice(why);
        }
        return false;
    }

    juce::String Matrix::squareHint(int column, int row) const
    {
        for (const auto& c : gridCellList)
            if (c.row == row && c.column == column)
            {
                if (c.kind != GridCell::Kind::socket)
                    return {}; // a knob or a ring: its own words
                const auto& to = shown[static_cast<std::size_t>(gridRowList[static_cast<std::size_t>(row)].line)];
                return gridColumnList[column] + arrowWord + to.row.targetName + dot
                       + (c.full ? "Layer " + juce::String(to.row.layer == 1 ? "B" : "A") + ": all mod slots in use" : juce::String("double-click: add at +25 %") + dot + "drag: add and turn");
            }
        return {};
    }

    void Matrix::showMenu(int index, Menu which, juce::Component& near)
    {
        if (which == Menu::target)
        {
            // 0.22.0: the fixed Env 2 row's target, the EG card's Target; `matrix.row.N.target.menu`
            if (! targetChoosable(index))
                return;
            const auto names = choicesFor(index, which);
            const int current = targetSetting(shown[static_cast<std::size_t>(index)].row.layer)->getIndex();
            using Etched = coolsynth::panel::Menu;
            Etched::Spec spec;
            spec.choice = true;
            spec.head = "Target";
            spec.columns.push_back({});
            for (int i = 0; i < names.size(); ++i)
                spec.columns.front().items.push_back(Etched::Item { Etched::Item::Kind::row, names[i], {}, i + 1, true, i == current });
            juce::Component::SafePointer<Matrix> self(this);
            Etched::showFor(near, std::move(spec), [self, index](int chosen)
            {
                if (self != nullptr && chosen > 0)
                    self->setTarget(index, chosen - 1);
            });
            return;
        }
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
                { S::env1, S::env2, S::env3, S::genv, S::follower }, // the follower 0.27.0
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
        out.add(juce::String("the Matrix as a ") + (shownGrid ? "grid" : "list") + "; new modulation: drag a source onto a knob (the drag tool)"
                + (shownGrid ? juce::String(", or double-click an empty socket (+25 %), or drag up or down from it (adds and turns)") : juce::String()));
        for (int g = 0; g < groupTotal; ++g)
        {
            if (! groupShown(g))
                continue; // 0.22.0: an effects group without routes has no head
            out.add("  0" + juce::String(g + 1) + " " + groupName(g) + ", " + juce::String(groupCount(g)) + (g < 2 ? " of 24" : "") + ":");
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
                if (l.row.bypassed)
                    text << "   bypassed";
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
        if (shownGrid)
        {
            // the grid as it stands: its columns, then each row with its knobs and how many sockets
            juce::String head = "  the grid: " + juce::String(gridColumnList.size()) + " sources across (" + gridColumnList.joinIntoString(", ") + "), "
                                + juce::String(static_cast<int>(gridRowList.size())) + " rows";
            if (const int most = std::max(0, gridContentWidth() - cellsArea->getWidth()); most > 0)
                head << "; scrolls across: " << gridScrollX << " of " << most;
            if (const int most = std::max(0, gridContentHeight() - gridArea->getHeight()); most > 0)
                head << "; scrolls down: " << gridScrollY << " of " << most;
            out.add(head);
            for (std::size_t r = 0; r < gridRowList.size(); ++r)
            {
                const auto& row = gridRowList[r];
                const auto& d = shown[static_cast<std::size_t>(row.line)];
                juce::StringArray knobs;
                int empty = 0, faded = 0;
                for (std::size_t i = 0; i < gridCellList.size(); ++i)
                {
                    const auto& c = gridCellList[i];
                    if (c.row != static_cast<int>(r))
                        continue;
                    if (c.kind == GridCell::Kind::socket)
                    {
                        ++empty;
                        faded += c.full ? 1 : 0;
                        continue;
                    }
                    const auto& l = shown[static_cast<std::size_t>(c.line)];
                    juce::String k = l.source + " " + (l.fixed ? juce::String("fixed") : amountText(c.line));
                    if (l.via.isNotEmpty())
                        k << " " << times << " " << l.via;
                    if (l.row.bypassed)
                        k << " bypassed";
                    if (c.line == selected)
                        k << " (selected)";
                    if (static_cast<int>(i) == cursorCell)
                        k << (taken ? " (keys: taken)" : " (keys)");
                    knobs.add(k);
                }
                juce::String text = "    " + d.row.targetName + (row.copy > 0 ? " (row " + juce::String(row.copy + 1) + ")" : juce::String()) + ": "
                                    + (knobs.isEmpty() ? juce::String("no knob") : knobs.joinIntoString(", "));
                if (empty > 0)
                    text << "; " << empty << (empty == 1 ? " socket" : " sockets") << (faded == empty ? " (faded: the layer is full)" : "");
                // the name as the grid draws it: the type over the tag and setting (0.9.6)
                if (const auto name = gridName(static_cast<int>(r)); name.type.isNotEmpty())
                    text << "; drawn as " << name.type.quoted() << " over " << (name.tag + " " + name.setting).quoted();
                else if (name.tag.isNotEmpty()) // a slot's tag its name (0.11.0, WP34 bundle 3): "Ladder" beside "Cutoff"
                    text << "; drawn as the tag " << name.tag.quoted() << " beside " << name.setting.quoted();
                out.add(text);
            }
            if (box->isVisible() && isLine(box->line))
            {
                const auto& at = shown[static_cast<std::size_t>(box->line)];
                out.add("  the knob's box (matrix.box) open on " + at.source + arrowWord + at.row.targetName + ": " + amountText(box->line) + ", scaled by "
                        + (at.via.isEmpty() ? juce::String("nothing") : at.via) + ", " + at.curve + (at.row.bypassed ? ", bypassed" : ""));
            }
        }
        return out.joinIntoString("\n");
    }

    // ---- Drawing ---------------------------------------------------------------------------------------------------

    void Matrix::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        // WP42: the designer's Matrix lane (the layers' lane look, 10 round), its strip joined at its left in the LFOs'
        // blue, and his box in it, a card's plate
        const float height = static_cast<float>(getHeight());
        const juce::Rectangle<float> lane { laneX, laneTop, laneWidth, height - laneTop - laneFoot };
        paintLane(g, lane, 10.0f, p.laneModulation);
        kit::noteDrawn("lane", lane, "Matrix");
        Rack::paintLaneLabel(g, skin(), "Matrix", lane.withWidth(stripWidth), p.laneModulationHue, p.laneModulationHue, true);
        const juce::Rectangle<float> card { boxX, boxTop, boxRight - boxX, height - boxTop - boxFoot };
        kit::drawPlate(g, skin(), card, false, false, std::nullopt, 8.0f); // his cards' 8
        kit::noteDrawn("card", card, "Matrix");
        // the foot line: his note at the left, Grid and List at the right
        kit::bar::groupShadow(g, skin(), gridCap.getUnion(listCap));
        gridButton.paintStill(g, gridCap);
        listButton.paintStill(g, listCap);
        letter(g, type::silk(), p.dim, juce::String("New modulation: drag a modulator onto a knob."), contentX, listCap.getCentreY()); // 0.25.0 (D604): his words
        if (shownGrid)
            paintGrid(g);
        else
            paintList(g);
        if (footRule)
            paintRule(g, static_cast<float>(getHeight()) - 1.0f);
    }

    void Matrix::setFootRule(bool on)
    {
        if (footRule == on)
            return;
        footRule = on;
        remake();
    }

    void Matrix::paintList(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        const auto silk = type::silk();
        // WP42: his head line (Inter 10 Medium, dim), Scaled by kept; at its right end his count, of the layer shown last
        if (! twoColumns)
            for (std::size_t i = 0; i < headX.size(); ++i)
                letter(g, silk, p.dim, juce::String(headWords[i]), headX[i], headsMiddle);
        else
            for (int c = 0; c < 2; ++c)
            {
                // 0.32.0: each column its Modulator, Amount and Moves over its own parts; 0.35.0: and Scaled by
                const auto s = shapeOf(true);
                const float x0 = static_cast<float>(columnX(c)) + sourceX;
                letter(g, silk, p.dim, juce::String(headWords[0]), x0, headsMiddle);
                letter(g, silk, p.dim, juce::String(headWords[1]), x0 + s.amountX - sourceX, headsMiddle);
                letter(g, silk, p.dim, juce::String(headWords[2]), x0 + s.targetX - sourceX, headsMiddle);
                letter(g, silk, p.dim, juce::String(headWords[3]), x0 + s.viaX - sourceX, headsMiddle);
            }
        {
            const auto count = juce::String(groupCount(view.lastLayerTab == 1 ? 1 : 0)) + " of 24";
            letter(g, silk, p.dim, count, rightEdge - widthOf(silk, count), headsMiddle);
        }

        juce::Graphics::ScopedSaveState clip(g);
        const auto area = listArea->getBounds();
        g.reduceClipRegion(area);
        const auto top = static_cast<float>(area.getY() - scroll);
        for (int group = 0; group < groupTotal; ++group)
        {
            if (groupY[static_cast<std::size_t>(group)] < 0)
                continue; // 0.22.0: an empty effects group
            // .mh: its number in --gen, its name, its count, a line to the end
            const float y = top + static_cast<float>(groupY[static_cast<std::size_t>(group)]);
            if (y > static_cast<float>(area.getBottom()) || y + headHeight < static_cast<float>(area.getY()))
                continue;
            const float middle = y + headHeight * 0.5f;
            const float left = static_cast<float>(columnX(groupColumn[static_cast<std::size_t>(group)]));
            const float end = twoColumns ? left + static_cast<float>(columnWidth()) - 6.0f : rightEdge;
            // WP42: its number at the content's left, its name 20 after it
            letter(g, numberFont(), p.source, "0" + juce::String(group + 1), left + numberX, middle);
            const auto name = groupName(group);
            const auto count = juce::String(groupCount(group)) + (group < 2 ? " of 24" : "");
            float x = left + nameX;
            letter(g, silk, p.ink, name, x, middle);
            x += widthOf(silk, name) + 10.0f;
            letter(g, silk, p.dim, count, x, middle);
            x += widthOf(silk, count) + 10.0f;
            g.setColour(p.line);
            g.fillRect(std::round(x), y + 4.0f, end - std::round(x), 1.0f); // on a whole pixel (D406)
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
            g.fillRoundedRectangle(boxRight - thumbInset - thumbWidth, along.getStart(), thumbWidth, along.getLength(), thumbRound);
        }
    }

    void Matrix::paintFold(juce::Graphics& g, int layer, float y)
    {
        // .fold, as the drawing's "▸ Effects: Delay, Reverb": 24 high, 4 round, a dashed 1 px edge in --dash, ▸ or ▾
        // and its words in .silk at 11 in (WP11: "6 fixed", the layer's own count)
        const auto& p = skin().colours;
        const juce::Rectangle<float> plate { static_cast<float>(columnX(foldColumn[static_cast<std::size_t>(juce::jlimit(0, 1, layer))])), y, static_cast<float>(columnWidth()), 24.0f };
        juce::Path edge, dashed;
        edge.addRoundedRectangle(plate.reduced(0.5f), 3.5f);
        const float dashes[] { 3.0f, 3.0f };
        juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
        g.setColour(p.dash);
        g.fillPath(dashed);
        const float middle = plate.getCentreY();
        const bool open = view.fixedRowsOpen[static_cast<std::size_t>(layer)];
        // the rack's fold lines' inset: the arrow and the words 11 in (D406)
        triangle(g, p.dim, { plate.getX() + 11.0f + 0.66f * 9.5f * 0.5f, middle }, 9.5f, open);
        letter(g, type::silk(), p.dim, juce::String(fixedCount(layer)) + " fixed", plate.getX() + 11.0f + 0.66f * 9.5f, middle);
    }

    void Matrix::paintLine(juce::Graphics& g, int place, float y)
    {
        const auto& p = skin().colours;
        const int index = listed[static_cast<std::size_t>(place)];
        const auto& l = shown[static_cast<std::size_t>(index)];
        const auto silk = type::silk();
        const int column = lineColumn[static_cast<std::size_t>(place)];
        const float x = static_cast<float>(columnX(column)), middle = y + rowHeight * 0.5f;
        const auto s = shapeOf(twoColumns);
        // .mr.fixed at 62 %. A stale row the same way: pale and still working (D404)
        const bool dim = l.fixed || l.row.stale;
        if (dim)
            g.beginTransparencyLayer(0.62f);
        const juce::Rectangle<float> plate { x, y, s.width, static_cast<float>(rowHeight) };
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
        // WP42, the designer's row: no stripes; the source in a well, Inter 11 SemiBold in the source's colour (a fixed
        // row's in the dim ink). 0.25.0 (D604, his newest list, Consolidate.dc.html line 333): the well 150 by 22 on the
        // row's middle (his padding 4 by 8 round a line of 11), 6 round, the name 8 in from its left
        const auto colour = sourceColour(l.row.source);
        {
            const juce::Rectangle<float> well { x + sourceX, middle - 11.0f, s.sourceWidth, 22.0f };
            g.setColour(p.well);
            g.fillRoundedRectangle(well, 6.0f);
            kit::noteDrawn("well", well, l.source);
            const auto font = fittedTo(wellWordsFont(), l.source, s.sourceWidth - 16.0f);
            kit::wordInk(g, l.fixed ? p.wellDim : wellWordsColour(l.row.source));
            g.setFont(font);
            kit::shapedText(g, l.source, well.reduced(8.0f, 0.0f), juce::Justification::centredLeft, false);
        }
        if (l.fixed)
            letter(g, silk, p.dim, juce::String("Fixed"), x + s.amountX, middle);
        else
        {
            // his track (220 by 6, 12 down, 3 round, the bar's track colour); 0.25.0 (D604): his value plain on the card,
            // its well went (the bar letters it)
            const juce::Rectangle<float> track { x + s.amountX + AmountBar::groundX, y + AmountBar::groundY, s.track, AmountBar::groundHeight };
            g.setColour(p.barTrack);
            g.fillRoundedRectangle(track, AmountBar::groundHeight * 0.5f);
        }
        // a row with no destination (only a host or a file makes one) has no target to print; its place stays empty
        if (const auto& tag = l.row.targetTag; tag.isNotEmpty())
        {
            // his target as words, "→ VA 2 · Detune", Inter 12 Medium: the slot's name and the setting (0.11.0's tag words)
            // a slot by its name ("VA 2 · Detune"); any other target whose words name their part as they are ("Env 1 ·
            // Times", "LFO 1 · Rate"), else after its section ("Amp · Pitch")
            const auto after = afterTagOf(synth.getValueTreeState(), l);
            const auto named = slotTag(tag) ? tagWordsOf(synth.getValueTreeState(), l) + dot + after
                               : after.contains(dot) ? after
                                                     : (tag == "AMP" ? juce::String("Amp") : tag) + dot + after;
            // 0.32.0: in a half row no Scaled by column: a route's Scaled by follows its target's words
            const auto words = juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 ")) + named + (! s.viaColumn && l.via.isNotEmpty() ? " " + times + " " + l.via : juce::String());
            const bool chooser = targetChoosable(listed[static_cast<std::size_t>(place)]); // 0.22.0: Env 2's, a menu
            const float room = (s.viaColumn ? s.viaX : s.curveRight - 44.0f) - 12.0f - s.targetX - (chooser ? 10.0f : 0.0f);
            const auto font = fittedTo(targetFont(), words, room);
            letter(g, font, p.ink, words, x + s.targetX, middle);
            if (chooser)
                triangle(g, p.ink, { x + s.targetX + widthOf(font, words) + 7.0f, middle + 0.5f }, 10.0f, true);
        }
        if (s.viaChip)
        {
            // 0.35.0 (the drawing loose-ends-2026-12-23, part 3): "× Mod Wheel" in a chip as the Modulator's well (92 by
            // 22, 6 round, 10.5 SemiBold, 8 in), in the scaler's colour; none: a dash 10 long in the hair's colour
            if (l.via.isNotEmpty())
            {
                const juce::Rectangle<float> chip { x + s.viaX, middle - viaChipHeight * 0.5f, s.viaWidth, viaChipHeight };
                g.setColour(p.well);
                g.fillRoundedRectangle(chip, 6.0f);
                const auto said = times + " " + l.via;
                kit::noteDrawn("well", chip, said);
                kit::wordInk(g, l.fixed ? p.wellDim : wellWordsColour(l.row.via));
                g.setFont(fittedTo(viaChipFont(), said, s.viaWidth - 16.0f));
                kit::shapedText(g, said, chip.reduced(8.0f, 0.0f), juce::Justification::centredLeft, false);
            }
            else
            {
                g.setColour(p.hair);
                g.fillRect(juce::Rectangle<float>(x + s.viaX + 8.0f, middle - 0.75f, 10.0f, 1.5f));
                kit::noteDrawn("dash", { x + s.viaX + 8.0f, middle - 0.75f, 10.0f, 1.5f }, "no Scaled by");
            }
        }
        else if (l.via.isNotEmpty() && s.viaColumn)
        {
            g.setColour(sourceColour(l.row.via));
            g.fillEllipse(x + viaX, middle - 4.5f, 9.0f, 9.0f);
            letter(g, silk, p.ink, times + " " + l.via, x + viaX + 17.0f, middle);
        }
        if (! l.fixed)
        {
            // his curve word (Inter 10 Medium, dim) ending 28 before the content's right; his × at the end, dim
            const auto word = curveLettered(l.curve); // D442: "Exp", "Log" where the whole word does not fit
            letter(g, silk, p.dim, word, x + s.curveRight - widthOf(silk, word), middle);
            letter(g, type::cap(), p.dim, times, x + s.removeMiddle - widthOf(type::cap(), times) * 0.5f, middle);
            kit::noteDrawn("remove", { x + s.removeMiddle - 8.0f, middle - 8.0f, 16.0f, 16.0f });
        }
        if (dim)
            g.endTransparencyLayer();
    }

    void Matrix::paintGridHeads(juce::Graphics& g)
    {
        // The column heads (.chd): 70 wide, the source's name in at most two lines of 11 centred over a bar 50 by 3 in its
        // colour, the bar at the head's foot (32 down), the name 4 over it; they scroll across with the cells
        const auto& p = skin().colours;
        const auto silk = type::silk();
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(juce::Rectangle<int>(G::cellsX, G::headsTop, juce::roundToInt(rightEdge) - G::cellsX, G::headsHeight));
        for (int j = 0; j < gridColumnList.size(); ++j)
        {
            const float left = static_cast<float>(G::cellsX + j * G::columnWidth - gridScrollX);
            if (left + G::columnWidth < static_cast<float>(G::cellsX) || left > rightEdge)
                continue;
            const float top = static_cast<float>(G::headsTop);
            g.setColour(sourceColour(shown[static_cast<std::size_t>(columnLine[static_cast<std::size_t>(j)])].row.source));
            g.fillRoundedRectangle(left + 10.0f, top + 29.0f, 50.0f, 3.0f, 1.5f);
            const auto lines = headLines(gridColumnList[j]);
            for (int k = 0; k < lines.size(); ++k)
            {
                const float middle = top + 25.0f - 11.0f * static_cast<float>(lines.size() - 1 - k) - 5.5f;
                letter(g, silk, p.ink, lines[k], left + 35.0f - widthOf(silk, lines[k]) * 0.5f, middle);
            }
        }
    }

    void Matrix::paintCell(juce::Graphics& g, const GridCell& c, juce::Point<float> knobTopLeft)
    {
        const auto& p = skin().colours;
        const juce::Point<float> middle { knobTopLeft.x + G::knob * 0.5f, knobTopLeft.y + G::knob * 0.5f };
        switch (c.kind)
        {
            case GridCell::Kind::socket:
            {
                // the sunk socket: the knob's body's size in black, its lower rim lit (M11.6 24 A11 11 0 0 0 32.4 24)
                if (c.full)
                    g.beginTransparencyLayer(G::fullOpacity);
                g.setColour(p.socket);
                g.fillEllipse(juce::Rectangle<float>(2.0f * G::socketRadius, 2.0f * G::socketRadius).withCentre(middle));
                juce::Path rim;
                rim.addCentredArc(middle.x, knobTopLeft.y + 24.0f - std::sqrt(11.0f * 11.0f - 10.4f * 10.4f), 11.0f, 11.0f, 0.0f,
                                  std::atan2(10.4f, -std::sqrt(11.0f * 11.0f - 10.4f * 10.4f)),
                                  juce::MathConstants<float>::twoPi - std::atan2(10.4f, -std::sqrt(11.0f * 11.0f - 10.4f * 10.4f)), true);
                g.setColour(p.capLit);
                g.strokePath(rim, juce::PathStrokeType(1.0f));
                if (c.full)
                    g.endTransparencyLayer();
                break;
            }
            case GridCell::Kind::ring:
            {
                // a connection the engine always makes: a ring 7 round in the source's colour, 2 wide, filled with the
                // panel, at 62 %
                const auto& l = shown[static_cast<std::size_t>(c.line)];
                const auto disc = juce::Rectangle<float>(2.0f * G::fixedRadius, 2.0f * G::fixedRadius).withCentre(middle);
                g.beginTransparencyLayer(G::fixedOpacity);
                g.setColour(p.panel);
                g.fillEllipse(disc);
                g.setColour(sourceColour(l.row.source));
                g.drawEllipse(disc, 2.0f);
                g.endTransparencyLayer();
                break;
            }
            case GridCell::Kind::knob:
            {
                // the card knob's still part (ticks, the printed line, shadow, body); its band, pointer, dot and number move
                const auto& l = shown[static_cast<std::size_t>(c.line)];
                const float alpha = lineOpacity(c.line);
                if (alpha < 1.0f)
                    g.beginTransparencyLayer(alpha);
                const auto* knob = dynamic_cast<const coolsynth::controls::Knob*>(c.part);
                kit::drawKnobStill(g, skin(), middle, { static_cast<float>(G::knob), knob != nullptr ? knob->value() : 0.5f, sourceColour(l.row.source), false, 0.5f, matrixDial });
                if (l.via.isNotEmpty()) // what scales it: a dot 5 across at the box's top right, in the scaling source's colour
                {
                    g.setColour(sourceColour(l.row.via));
                    g.fillEllipse(knobTopLeft.x + G::knob - 6.0f, knobTopLeft.y + 1.0f, G::viaDot, G::viaDot);
                }
                if (alpha < 1.0f)
                    g.endTransparencyLayer();
                if (c.line == selected)
                {
                    // the selection: a ring of 20 over the knob's travel and 15 degrees past each end, open at the bottom
                    // where its number stands
                    juce::Path ring;
                    ring.addCentredArc(middle.x, middle.y, G::ringRadius, G::ringRadius, 0.0f, juce::degreesToRadians(-120.0f), juce::degreesToRadians(120.0f), true);
                    g.setColour(p.cellRing);
                    g.strokePath(ring, juce::PathStrokeType(2.0f));
                }
                break;
            }
        }
    }

    juce::Colour Matrix::gridGroupNumberColour() const
    {
        // Silver takes the grid number's #7a3a04: the orange is 1.8 to 1 on its ground (WP21)
        const auto& p = skin().colours;
        return p.light ? p.cellNumber : p.source;
    }

    Matrix::GridName Matrix::gridName(int index) const
    {
        GridName name;
        if (index < 0 || index >= static_cast<int>(gridRowList.size()))
            return name;
        const auto& row = gridRowList[static_cast<std::size_t>(index)];
        const auto& l = shown[static_cast<std::size_t>(row.line)];
        if (l.row.targetTag.isEmpty())
            return name;
        const auto& p = skin().colours;
        const auto silk = type::silk();
        // 0.11.0 (WP34 bundle 3): a slot's tag its name, no type line over the setting (the name holds the type)
        name.code = l.row.targetTag;
        name.tag = tagWordsOf(synth.getValueTreeState(), l);
        name.setting = settingWordsOf(synth.getValueTreeState(), l); // the panel's words (0.11.0 repair)
        name.type = slotTag(l.row.targetTag) ? juce::String() : l.row.targetType;
        const float top = static_cast<float>((gridArea != nullptr ? gridArea->getY() : 0) - gridScrollY + row.y);
        const float middle = top + G::knobMiddle, tx = static_cast<float>(rowX) + numberX, w = tagWidth(name.tag);
        name.tagBox = { tx, middle - 8.0f, w, 16.0f };
        name.settingX = tx + w + 8.0f;
        name.settingMiddle = middle;
        name.settingRight = name.settingX + widthOf(silk, name.setting);
        name.typeMiddle = middle - gridTypeAbove;
        name.typeRight = name.type.isEmpty() ? name.settingX : name.settingX + widthOf(silk, name.type);
        name.settingColour = p.ink;
        name.typeColour = p.light ? p.dim : p.paleLine; // the printed scale's colour in Graphite, the dim words' in Silver
        return name;
    }

    void Matrix::paintGrid(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        const auto silk = type::silk();
        paintGridHeads(g);

        juce::Graphics::ScopedSaveState clip(g);
        const auto area = gridArea->getBounds();
        g.reduceClipRegion(area);
        const float top = static_cast<float>(area.getY() - gridScrollY);
        for (int group = 0; group < groupTotal; ++group)
        {
            if (gridGroupY[static_cast<std::size_t>(group)] < 0)
                continue; // 0.22.0: an empty effects group
            // the group's head as the list's (.mh), its fixed connections folded into its right end ("▸ 6 fixed")
            const float y = top + static_cast<float>(gridGroupY[static_cast<std::size_t>(group)]);
            if (y > static_cast<float>(area.getBottom()) || y + G::headHeight < static_cast<float>(area.getY()))
                continue;
            const float middle = y + G::headHeight * 0.5f;
            letter(g, numberFont(), gridGroupNumberColour(), "0" + juce::String(group + 1), static_cast<float>(rowX) + numberX, middle);
            const auto name = groupName(group);
            const auto count = juce::String(groupCount(group)) + (group < 2 ? " of 24" : "");
            float x = static_cast<float>(rowX) + nameX;
            letter(g, silk, p.ink, name, x, middle);
            x += widthOf(silk, name) + 10.0f;
            letter(g, silk, p.dim, count, x, middle);
            x += widthOf(silk, count) + 10.0f;
            float end = rightEdge;
            if (const int fixed = group < 2 ? fixedCount(group) : 0; fixed > 0)
            {
                const auto words = foldWords(fixed);
                const float wx = rightEdge - widthOf(silk, words);
                triangle(g, p.dim, { wx - foldMark * 0.5f, middle }, 9.5f, view.fixedRowsOpen[static_cast<std::size_t>(group)]);
                letter(g, silk, p.dim, words, wx, middle);
                end = wx - foldMark - 10.0f;
            }
            g.setColour(p.line);
            g.fillRect(std::round(x), y + 4.0f, std::round(end) - std::round(x), 1.0f); // on a whole pixel (D406)
        }
        // the rows (.trow): every other one from a group's first striped, the destination's tag and name on the knob's
        // middle, 10 in
        int inGroup = 0, groupNow = -1;
        for (const auto& row : gridRowList)
        {
            if (row.group != groupNow)
            {
                groupNow = row.group;
                inGroup = 0;
            }
            const bool striped = inGroup++ % 2 == 0;
            const float y = top + static_cast<float>(row.y);
            if (y > static_cast<float>(area.getBottom()) || y + G::rowHeight < static_cast<float>(area.getY()))
                continue;
            if (striped)
            {
                g.setColour(p.stripe);
                g.fillRoundedRectangle(static_cast<float>(rowX), y, static_cast<float>(rowWidth), static_cast<float>(G::rowHeight), 4.0f);
            }
            if (const auto name = gridName(static_cast<int>(&row - gridRowList.data())); name.tag.isNotEmpty())
            {
                // the setting whole on the knob's middle line, the type 12 over it (WP21 part 2 A); a name past the
                // first column is still clipped short of it
                juce::Graphics::ScopedSaveState words(g);
                g.reduceClipRegion(juce::Rectangle<int>(0, juce::roundToInt(y), G::cellsX - 6, G::rowHeight));
                const bool plain = ! slotTag(name.code);
                kit::drawTag(g, skin(), name.tagBox, name.tag, tagColour(name.code), plain ? std::optional<juce::Colour>(p.panel) : std::nullopt);
                letter(g, silk, name.settingColour, name.setting, name.settingX, name.settingMiddle);
                if (name.type.isNotEmpty())
                    letter(g, silk, name.typeColour, name.type, name.settingX, name.typeMiddle);
            }
        }
        // the cells, in their window from x 213 to the tab's right edge
        {
            juce::Graphics::ScopedSaveState cells(g);
            g.reduceClipRegion(juce::Rectangle<int>(G::cellsX, area.getY(), juce::roundToInt(rightEdge) - G::cellsX, area.getHeight()));
            for (const auto& c : gridCellList)
            {
                const auto& row = gridRowList[static_cast<std::size_t>(c.row)];
                const juce::Point<float> at { static_cast<float>(G::cellsX + c.column * G::columnWidth + (G::columnWidth - G::knob) / 2 - gridScrollX),
                                              top + static_cast<float>(row.y + G::knobMiddle - G::knob / 2) };
                if (at.x > rightEdge || at.x + G::knob + 2.0f < static_cast<float>(G::cellsX) || at.y > static_cast<float>(area.getBottom())
                    || at.y + G::knob < static_cast<float>(area.getY()))
                    continue;
                paintCell(g, c, at);
            }
        }
        // the grid going on further down or across: the list's thumb (D412) at the right edge, across at the window's foot
        const float windowHeight = static_cast<float>(area.getHeight()), content = static_cast<float>(gridContentHeight());
        g.setColour(p.dash);
        if (content > windowHeight + 0.5f)
        {
            const auto along = thumbAlong(static_cast<float>(area.getY()), windowHeight, content, static_cast<float>(gridScrollY));
            g.fillRoundedRectangle(boxRight - thumbInset - thumbWidth, along.getStart(), thumbWidth, along.getLength(), thumbRound);
        }
        const float wide = static_cast<float>(gridContentWidth()), across = rightEdge - static_cast<float>(G::cellsX);
        if (wide > across + 0.5f)
        {
            const auto along = thumbAlong(static_cast<float>(G::cellsX), across, wide, static_cast<float>(gridScrollX));
            g.fillRoundedRectangle(along.getStart(), static_cast<float>(gridBottom()) - thumbWidth, along.getLength(), thumbWidth, thumbRound);
        }
    }
}
