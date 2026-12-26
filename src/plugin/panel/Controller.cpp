#include "plugin/panel/Controller.h"
#include "plugin/panel/FloatShadow.h"

#include <map>

#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"

/*
    Layout: coolsynth-etched-controller.html at one CSS pixel on one device pixel, on whole pixels (D406). The plate 760
    wide, its 1 px edge, 16 above and 20 at the sides inside it, 14 under the columns; the head 26 high, 16 above the
    columns; two columns 345 and 346 wide, 28 apart with a 1 px line at the right one's left edge, as Preferences. A row:
    its name, 16 under its top its caps (26 high, 6 apart) or none, 6 under them its words (11.5 px, lines of 15, at most
    330 wide); rows 16 apart. A step: "Step 1 of 17" 48 under the head's top, its place (22 px) under it, what to do
    (13 px, lines of 18.2, 560 wide), the current mapping and what was heard, a line, and Back, Skip, the steps' dots,
    Done.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace cm = coolsynth::midi;

        // 0.17.0 (WP41): the designer's measures, as Preferences: the head and the buttons 28 high, the plate 10 round,
        // the title Inter 12 SemiBold, the lines Inter 11 Regular, buttons sized from Inter
        constexpr float plateWidth = 760.0f, edge = 1.0f, padTop = 16.0f, padSide = 20.0f, padBottom = 16.0f;
        constexpr float headHeight = screen::control, headGap = 16.0f, contentX = edge + padSide, contentTop = edge + padTop, contentWidth = 718.0f;
        constexpr float columnWidth[2] { 345.0f, 346.0f }, columnGap = 28.0f;
        constexpr float capsDown = 16.0f, capHeight = screen::control, capGap = 6.0f, saysGap = 6.0f, saysLine = 15.0f, saysWidth = 330.0f, rowGap = 16.0f;
        constexpr float labelMiddle = 4.75f;
        // a step
        constexpr float stepNumberMiddle = 70.0f, placeTop = 84.0f, placeHeight = 24.0f, howTop = 118.0f, howLine = 18.2f, howWidth = 560.0f;
        constexpr float currentMiddle = 171.0f, heardTop = 181.0f, heardHeight = 16.0f, footLine = 215.0f, footCaps = 228.0f;
        constexpr float dotSize = 5.0f, dotGap = 4.0f, dotsAfter = 8.0f;

        juce::Font titleFont() { return screen::title(); }
        juce::Font saysFont() { return screen::sentence(); }
        juce::Font dropFont() { return kit::cssFont(kit::Face::mono, 11.0f); }              // .drop: the well's face at 11
        juce::Font placeFont() { return kit::cssFont(kit::Face::labelBold, 22.0f, 0.0f); }  // .place
        juce::Font howFont() { return kit::cssFont(kit::Face::body, 13.0f); }               // .how
        juce::Font heardFont() { return kit::cssFont(kit::Face::body, 12.5f); }             // .heard: system-ui

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** A button's width from Inter (WP41): the words and 12 each side; a switch's the words and 34; the × 28 square. */
        float capWidth(const CapButton& b)
        {
            if (b.square)
                return screen::control;
            return b.switchDot ? screen::switchWidth(b.text()) : screen::buttonWidth(b.text());
        }

        /** Words broken into lines no wider than `width`, at spaces. */
        juce::StringArray linesOf(const juce::Font& font, const juce::String& text, float width)
        {
            juce::StringArray lines;
            juce::String line;
            for (const auto& word : juce::StringArray::fromTokens(text, " ", ""))
            {
                const auto tried = line.isEmpty() ? word : line + " " + word;
                if (line.isNotEmpty() && widthOf(font, tried) > width)
                {
                    lines.add(line);
                    line = word;
                }
                else
                    line = tried;
            }
            if (line.isNotEmpty())
                lines.add(line);
            return lines;
        }

        // the card's words and doings, shared with the web page's box (interface/ControllerSetupCard.h)
        namespace card = coolsynth::ui::controllerCard;
        using card::progressWords;

        // 0.35.0 (D669, docs/design/mockups/hints-midi-2026-12-23/ part 2): the learned controls' list under the columns
        constexpr float learnedGap = 16.0f, learnedPadTop = 10.0f, learnedHead = 22.0f, learnedColumnsHead = 18.0f, learnedRowsGap = 4.0f;
        constexpr float learnedRow = 28.0f, learnedEmptyTop = 18.0f, learnedEmptyBottom = 10.0f;
        constexpr int learnedMostRows = 12;

        juce::Font learnedHeadFont() { return kit::cssFont(kit::Face::labelBold, 11.0f); }  // .mh b
        juce::Font learnedCountFont() { return kit::cssFont(kit::Face::mono, 11.0f); }     // .mh .cnt
        juce::Font learnedColumnFont() { return kit::cssFont(kit::Face::labelBold, 10.0f); } // .mcols
        juce::Font learnedNumberFont() { return kit::cssFont(kit::Face::mono, 10.0f); }    // .mr .n, .fld
        juce::Font learnedControlFont() { return kit::cssFont(kit::Face::mono, 11.0f); }   // .mr .cc
        juce::Font learnedMovesFont() { return kit::cssFont(kit::Face::label, 11.0f); }    // .mr .c2

        /** Words cut with "…" to fit `room`. */
        juce::String cutToFit(const juce::Font& font, const juce::String& text, float room)
        {
            if (widthOf(font, text) <= room)
                return text;
            const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
            auto t = text;
            while (t.isNotEmpty() && widthOf(font, t + dots) > room)
                t = t.dropLastCharacters(1);
            return t.trimEnd() + dots;
        }
    }

    /** 0.35.0 (D669): the learned controls, one row each (docs/design/mockups/hints-midi-2026-12-23/ part 2): its number,
        the controller ("CC 74 ch 1"), what it moves ("A · P1 Ladder · Cutoff"), the range swept as two fields with a bar
        between them (a field drags, Ctrl fine, a double-click gives back its end; lowest over highest turns it round),
        Learn (another controller for the row; amber while it listens, Cancel) and ×. Twelve rows show at most, the rest
        by the wheel or the bar at the right. Each change is one undo step, as a learn and a Remove are (0.9.3). */
    class LearnedList final : public juce::Component
    {
    public:
        // .mr: 22 150 1fr 60 56 60 52 22, 8 apart, 6 in at the left, 22 at the right for the scroll bar
        static constexpr float padLeft = 6.0f, padRight = 22.0f, gap = 8.0f;
        static constexpr std::array<float, 8> widths { 22.0f, 150.0f, 0.0f, 60.0f, 56.0f, 60.0f, 52.0f, 22.0f };

        static float columnX(int c, float width)
        {
            float fixed = 0.0f;
            for (auto w : widths)
                fixed += w;
            const float moves = width - padLeft - padRight - fixed - gap * static_cast<float>(widths.size() - 1);
            float x = padLeft;
            for (int i = 0; i < c; ++i)
                x += (i == 2 ? moves : widths[static_cast<std::size_t>(i)]) + gap;
            return x;
        }
        static float columnWidth(int c, float width) { return c == 2 ? columnX(3, width) - gap - columnX(2, width) : widths[static_cast<std::size_t>(c)]; }

        /** A range's end: its value as the setting writes it, in a field; a drag moves it (Ctrl fine), a double-click
            gives back its end of the whole range; the MCP's click with a value 0 to 1 sets it. */
        class Field final : public juce::Component, public Settable
        {
        public:
            Field()
            {
                setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                setMouseClickGrabsKeyboardFocus(false);
            }
            std::function<float()> value;                  // the setting's 0-1 shown
            std::function<juce::String(float)> textOf;
            std::function<void(float)> onMove, onSet;      // while dragging; once, at its end
            float whole = 0.0f;                            // its end of the whole range (the double-click's)
            const kit::Skin* skin = nullptr;

            [[nodiscard]] juce::String text() const { return textOf && value ? textOf(value()) : juce::String(); }

            void paint(juce::Graphics& g) override
            {
                if (skin == nullptr)
                    return;
                const auto area = getLocalBounds().toFloat();
                kit::drawWell(g, *skin, area, 4.0f);
                const auto font = learnedNumberFont();
                const auto words = cutToFit(font, text(), area.getWidth() - 12.0f);
                letterCaps(g, font, skin->colours.wellInk, words, area.getX() + 6.0f, area.getCentreY(), area.getWidth() - 12.0f, juce::Justification::centredRight);
            }

            void mouseDown(const juce::MouseEvent&) override
            {
                start = value ? value() : 0.0f;
                moved = false;
            }
            void mouseDrag(const juce::MouseEvent& e) override
            {
                // up or right raises it; 200 px the whole range, ten times finer with Ctrl (0.33.0's editing)
                const float travel = static_cast<float>(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
                if (! moved && std::abs(travel) < 2.0f)
                    return;
                moved = true;
                now = juce::jlimit(0.0f, 1.0f, start + travel / (e.mods.isCtrlDown() ? 2000.0f : 200.0f));
                if (onMove)
                    onMove(now);
            }
            void mouseUp(const juce::MouseEvent&) override
            {
                if (moved && onSet)
                    onSet(now);
                moved = false;
            }
            void mouseDoubleClick(const juce::MouseEvent&) override
            {
                if (onSet)
                    onSet(whole);
            }
            bool setFromOutside(float travel, juce::String& said) override
            {
                if (! onSet)
                    return false;
                onSet(juce::jlimit(0.0f, 1.0f, travel));
                said = text();
                return true;
            }

        private:
            float start = 0.0f, now = 0.0f;
            bool moved = false;
        };

        struct Row
        {
            Row(const kit::Skin& s, Repaints& r)
                : learn(s, r, card::words().learn, false), remove(s, r, juce::String(juce::CharPointer_UTF8("\xc3\x97")), false)
            {
                learn.small = remove.small = true;
                remove.square = remove.centred = true;
                learn.centred = true;
                remove.speakAs("Remove this mapping");
                low.skin = high.skin = &s;
                for (juce::Component* c : { static_cast<juce::Component*>(&learn), static_cast<juce::Component*>(&remove),
                                            static_cast<juce::Component*>(&low), static_cast<juce::Component*>(&high) })
                    box.addAndMakeVisible(*c);
            }
            RowGroup box;
            CapButton learn, remove;
            Field low, high;
        };

        /** One learned setting as the row shows it. */
        using Line = card::Learned;

        LearnedList(const kit::Skin& s, Repaints& r, SynthAudioProcessor& p) : skin(s), repaints(r), synth(p)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setTitle(card::words().learnedTitle);
        }

        ~LearnedList() override { stopListening(); }

        /** The rows read again from the computer's mapping. */
        void refresh()
        {
            lines = card::learnedLines(synth.getInterfaceModel());
            if (listeningId.isNotEmpty() && std::none_of(lines.begin(), lines.end(), [this](const Line& l) { return l.id == listeningId; }))
                stopListening();
            while (rows.size() < lines.size())
            {
                rows.push_back(std::make_unique<Row>(skin, repaints));
                addChildComponent(rows.back()->box);
                bindOnce(rows.size() - 1);
            }
            for (std::size_t i = 0; i < rows.size(); ++i)
                rows[i]->box.setVisible(i < lines.size());
            relabel();
            scroll = juce::jlimit(0.0f, maxScroll(), scroll);
            placeRows();
            repaint();
        }

        [[nodiscard]] float maxScroll() const { return std::max(0.0f, learnedRow * static_cast<float>(lines.size()) - static_cast<float>(getHeight())); }
        void scrollTo(float y)
        {
            scroll = juce::jlimit(0.0f, maxScroll(), y);
            placeRows();
            repaint();
        }
        [[nodiscard]] float scrolled() const noexcept { return scroll; }

        void resized() override
        {
            scroll = juce::jlimit(0.0f, maxScroll(), scroll);
            placeRows();
        }

        void paint(juce::Graphics& g) override
        {
            const auto& p = skin.colours;
            const float w = static_cast<float>(getWidth());
            for (std::size_t i = 0; i < lines.size(); ++i)
            {
                const float top = static_cast<float>(i) * learnedRow - scroll;
                if (top + learnedRow <= 0.0f || top >= static_cast<float>(getHeight()))
                    continue;
                const auto& l = lines[i];
                const auto& row = *rows[i];
                const float middle = top + learnedRow * 0.5f;
                if (i % 2 == 0) // .mrows .mr:nth-child(odd)
                {
                    g.setColour(p.ink.withAlpha(0.06f));
                    g.fillRoundedRectangle({ 0.0f, top, w - 14.0f, learnedRow }, 4.0f);
                }
                letterCaps(g, learnedNumberFont(), p.dim, juce::String(static_cast<int>(i) + 1), columnX(0, w), middle, columnWidth(0, w), juce::Justification::centredRight);
                const bool listening = l.id == listeningId;
                if (listening)
                    letterCaps(g, learnedMovesFont().boldened(), p.number, cutToFit(learnedMovesFont().boldened(), heard.isNotEmpty() ? heard : card::words().listening, columnWidth(1, w)),
                               columnX(1, w), middle);
                else
                    letterCaps(g, learnedControlFont(), p.ink, cutToFit(learnedControlFont(), l.control, columnWidth(1, w)), columnX(1, w), middle);
                letterCaps(g, learnedMovesFont(), p.ink, cutToFit(learnedMovesFont(), l.moves, columnWidth(2, w)), columnX(2, w), middle);
                // .rb: the whole range's track, the part swept on it; turned round, fading towards its high end
                const float low = shownLow(i), high = shownHigh(i);
                const juce::Rectangle<float> track { columnX(4, w), middle - 2.0f, columnWidth(4, w), 4.0f };
                g.setColour(p.line);
                g.fillRoundedRectangle(track, 2.0f);
                const float a = std::min(low, high), b = std::max(low, high);
                const auto swept = juce::Rectangle<float>(track.getX() + a * track.getWidth(), track.getY(), std::max(2.0f, (b - a) * track.getWidth()), track.getHeight());
                if (high < low)
                    g.setGradientFill(juce::ColourGradient(p.ink, swept.getX(), 0.0f, p.ink.withMultipliedAlpha(0.25f), swept.getRight(), 0.0f, false));
                else
                    g.setColour(p.ink);
                g.fillRoundedRectangle(swept, 2.0f);
                // Learn and ×: their bodies here (a button's paint draws only its lens); listening, Learn is amber, Cancel
                const auto at = [top](const CapButton& cap) { return cap.getBounds().toFloat().translated(0.0f, top); };
                if (listening)
                {
                    const auto area = at(row.learn);
                    g.setColour(p.amber);
                    g.fillRoundedRectangle(area, 2.0f);
                    letterCaps(g, type::cap(), p.amberInk, card::words().cancel, area.getX(), area.getCentreY(), area.getWidth(), juce::Justification::centred);
                }
                else
                    row.learn.paintStill(g, at(row.learn));
                row.remove.paintStill(g, at(row.remove));
            }
            // the scroll bar (.sbar): 6 wide, 4 in from the right, its thumb as long as the share shown
            if (maxScroll() > 0.0f)
            {
                const auto bar = barArea();
                g.setColour(p.ink.withAlpha(0.08f));
                g.fillRoundedRectangle(bar, 3.0f);
                g.setColour(p.dim);
                g.fillRoundedRectangle(thumbArea(), 3.0f);
            }
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            scrollTo(scroll - wheel.deltaY * learnedRow * 6.0f);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            draggingBar = maxScroll() > 0.0f && e.position.x >= barArea().getX() - 4.0f;
            if (! draggingBar)
                return;
            if (! thumbArea().contains(e.position)) // a click on the track: the thumb's middle there
                scrollTo((e.position.y - barArea().getY() - thumbArea().getHeight() * 0.5f) / std::max(1.0f, barArea().getHeight() - thumbArea().getHeight()) * maxScroll());
            barStart = scroll;
        }
        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (draggingBar)
                scrollTo(barStart + static_cast<float>(e.getDistanceFromDragStartY()) / std::max(1.0f, barArea().getHeight() - thumbArea().getHeight()) * maxScroll());
        }

        /** Every half second or so from the card: a learn taken over elsewhere ends this one's amber. */
        void tick()
        {
            if (listeningId.isNotEmpty() && ! cm::ControllerSetup::instance().learningWith(token))
            {
                listeningId = {};
                heard = {};
                relabel();
                repaint();
            }
        }

        void stopListening()
        {
            if (listeningId.isNotEmpty())
                cm::ControllerSetup::instance().stopLearning(token);
            listeningId = {};
            heard = {};
            relabel();
            repaint();
        }

        /** The mapping changed from here: the card lays itself out again (its height follows the rows). */
        std::function<void()> onChanged;

        // ---- what a row's parts do, each one undo step (0.9.3's learn and Remove) ----
        juce::String nameOf(const juce::String& id) const
        {
            for (const auto& l : lines)
                if (l.id == id)
                    return l.moves;
            return id;
        }

        /** The mapping changed from here (card::editMap and the rest, one undo step each): the rows again. */
        void edited()
        {
            refresh();
            if (onChanged)
                onChanged();
        }

        void edit(const juce::String& label, cm::ControllerMap changed)
        {
            card::editMap(synth, label, std::move(changed));
            edited();
        }

        void setRange(const juce::String& id, float low, float high)
        {
            pendingId = {};
            if (! card::setRange(synth, id, nameOf(id), low, high))
            {
                repaint();
                return;
            }
            edited();
        }

        void remove(const juce::String& id)
        {
            if (listeningId == id)
                stopListening();
            card::removeLearned(synth, id, nameOf(id));
            edited();
        }

        void removeAll()
        {
            stopListening();
            if (card::removeAllLearned(synth))
                edited();
        }

        /** Learn on a row: the next control moved takes the row, its range kept; a second click cancels. */
        void learn(const juce::String& id)
        {
            if (listeningId == id)
            {
                stopListening();
                return;
            }
            stopListening();
            auto& setup = cm::ControllerSetup::instance();
            juce::Component::SafePointer<LearnedList> self(this);
            listeningId = id;
            heard = {};
            token = setup.learn(&synth.getControllerInput(), cm::ControllerSetup::Expect::turn,
                                [self, id](const cm::ControllerSetup::Heard& h)
                                {
                                    if (self == nullptr)
                                        return;
                                    self->listeningId = {};
                                    self->heard = {};
                                    if (h.button)
                                    {
                                        self->relabel();
                                        self->repaint();
                                        if (auto* board = self->findParentComponentOfClass<Board>())
                                            board->setNotice(self->nameOf(id) + " needs a knob, not a button. Click Learn to retry.", 6000);
                                        return;
                                    }
                                    auto changed = cm::ControllerSetup::instance().map();
                                    changed.link(id, h.control, h.encoding); // its range and its row kept
                                    self->edit("MIDI learn " + self->nameOf(id), std::move(changed));
                                },
                                [self](const juce::String& progress)
                                {
                                    if (self == nullptr)
                                        return;
                                    self->heard = progressWords(progress).upToFirstOccurrenceOf(". ", false, false);
                                    self->repaint();
                                });
            relabel();
            repaint();
        }

        [[nodiscard]] const std::vector<Line>& shownLines() const noexcept { return lines; }
        [[nodiscard]] const juce::String& listening() const noexcept { return listeningId; }
        [[nodiscard]] Row* rowAt(std::size_t i) const { return i < lines.size() ? rows[i].get() : nullptr; }
        [[nodiscard]] Row* pooledRow(std::size_t i) const { return i < rows.size() ? rows[i].get() : nullptr; }
        [[nodiscard]] int rowCount() const noexcept { return static_cast<int>(lines.size()); }

    private:
        float shownLow(std::size_t i) const { return lines[i].id == pendingId ? pendingLow : lines[i].low; }
        float shownHigh(std::size_t i) const { return lines[i].id == pendingId ? pendingHigh : lines[i].high; }

        juce::Rectangle<float> barArea() const { return { static_cast<float>(getWidth()) - 10.0f, 2.0f, 6.0f, static_cast<float>(getHeight()) - 4.0f }; }
        juce::Rectangle<float> thumbArea() const
        {
            const auto bar = barArea();
            const float total = learnedRow * static_cast<float>(lines.size());
            const float h = std::max(16.0f, bar.getHeight() * static_cast<float>(getHeight()) / std::max(1.0f, total));
            const float y = bar.getY() + (bar.getHeight() - h) * (maxScroll() > 0.0f ? scroll / maxScroll() : 0.0f);
            return { bar.getX(), y, bar.getWidth(), h };
        }

        /** A row's words now: its group's name, Learn or Cancel. */
        void relabel()
        {
            for (std::size_t i = 0; i < lines.size() && i < rows.size(); ++i)
            {
                auto& row = *rows[i];
                row.box.setTitle(juce::String(static_cast<int>(i) + 1) + ". " + lines[i].moves);
                row.learn.setText(lines[i].id == listeningId ? card::words().cancel : card::words().learn);
            }
        }

        /** A pooled row's parts, once: each reads its line when used (a click may rebuild the lines under it). */
        void bindOnce(std::size_t i)
        {
            auto& row = *rows[i];
            juce::Component::SafePointer<LearnedList> self(this);
            const auto idOf = [self, i]() -> juce::String { return self != nullptr && i < self->lines.size() ? self->lines[i].id : juce::String(); };
            row.learn.onClick = [self, idOf] { if (const auto id = idOf(); id.isNotEmpty()) self->learn(id); };
            row.remove.onClick = [self, idOf] { if (const auto id = idOf(); id.isNotEmpty()) self->remove(id); };
            for (int end = 0; end < 2; ++end)
            {
                auto& field = end == 0 ? row.low : row.high;
                field.whole = end == 0 ? 0.0f : 1.0f;
                field.setTitle(end == 0 ? "Lowest" : "Highest");
                field.textOf = [self, idOf](float v) -> juce::String
                {
                    return self != nullptr ? card::rangeText(self->synth, idOf(), v) : juce::String(juce::roundToInt(v * 100.0f)) + " %";
                };
                field.value = [self, i, end] { return self == nullptr || i >= self->lines.size() ? 0.0f : end == 0 ? self->shownLow(i) : self->shownHigh(i); };
                field.onMove = [self, i, end](float v)
                {
                    if (self == nullptr || i >= self->lines.size())
                        return;
                    if (self->pendingId != self->lines[i].id)
                    {
                        self->pendingId = self->lines[i].id;
                        self->pendingLow = self->lines[i].low;
                        self->pendingHigh = self->lines[i].high;
                    }
                    (end == 0 ? self->pendingLow : self->pendingHigh) = v;
                    self->repaint();
                };
                field.onSet = [self, i, end](float v)
                {
                    if (self == nullptr || i >= self->lines.size())
                        return;
                    const auto l = self->lines[i];
                    self->setRange(l.id, end == 0 ? v : l.low, end == 0 ? l.high : v);
                };
            }
        }

        void placeRows()
        {
            const float w = static_cast<float>(getWidth());
            for (std::size_t i = 0; i < lines.size(); ++i)
            {
                auto& row = *rows[i];
                const float top = static_cast<float>(i) * learnedRow - scroll;
                row.box.setBounds(whole({ 0.0f, top, w - 14.0f, learnedRow }));
                row.low.setBounds(whole({ columnX(3, w), 4.0f, columnWidth(3, w), 20.0f }));
                row.high.setBounds(whole({ columnX(5, w), 4.0f, columnWidth(5, w), 20.0f }));
                row.learn.setBounds(whole({ columnX(6, w), 3.0f, columnWidth(6, w), 22.0f }));
                row.remove.setBounds(whole({ columnX(7, w), 3.0f, columnWidth(7, w), 22.0f }));
            }
        }

        const kit::Skin& skin;
        Repaints& repaints;
        SynthAudioProcessor& synth;
        std::vector<Line> lines;
        std::vector<std::unique_ptr<Row>> rows; // pooled, one a line
        float scroll = 0.0f, barStart = 0.0f;
        bool draggingBar = false;
        juce::String listeningId, heard;
        int token = 0;
        juce::String pendingId; // a field being dragged: its row's range as it goes, set at its end
        float pendingLow = 0.0f, pendingHigh = 1.0f;
    };

    /** The list of known controllers (.well.drop): the chosen one's name, a click opens the menu of them. */
    class ControllerDrop final : public juce::Component, public Clickable
    {
    public:
        ControllerDrop()
        {
            setWantsKeyboardFocus(true); // WP12: a chooser on the keys
            setMouseClickGrabsKeyboardFocus(false);
        }

        std::function<void()> onClick;
        std::function<juce::String()> valueText; // the chosen controller's name
        void click() override { if (onClick) onClick(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** Return, Space and Alt+Down open the list (WP12, a chooser). */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! focus::isPressKey(key) && key != juce::KeyPress(juce::KeyPress::downKey, juce::ModifierKeys::altModifier, 0))
                return false;
            click();
            return true;
        }

        /** A chooser to a screen reader (WP12): "Controller presets", its value the chosen one's name. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            struct Text final : juce::AccessibilityTextValueInterface
            {
                explicit Text(ControllerDrop& d) : drop(d) {}
                bool isReadOnly() const override { return true; }
                juce::String getCurrentValueAsString() const override { return drop.valueText ? drop.valueText() : juce::String(); }
                void setValueAsString(const juce::String&) override {}
                ControllerDrop& drop;
            };
            const auto press = [this] { click(); };
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::comboBox,
                                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press)
                                                                                     .addAction(juce::AccessibilityActionType::showMenu, press),
                                                         [](juce::AccessibleState s) { return s.withExpandable().withCollapsed(); },
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Text>(*this) });
        }
    };

    class ControllerCard::Plate final : public Section
    {
    public:
        Plate(Context c, ControllerCard& o) : Section(std::move(c)), owner(o), synth(o.synth),
              close(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xc3\x97")), false),
              load(skin(), repaints(), card::words().load, false),
              start(skin(), repaints(), card::words().start, false),
              driverOn(skin(), repaints(), card::words().on, false),
              driverOff(skin(), repaints(), card::words().off, false),
              removeAll(skin(), repaints(), card::words().resetAll, false),
              removeYes(skin(), repaints(), card::words().remove, false),
              removeNo(skin(), repaints(), card::words().cancel, false),
              back(skin(), repaints(), card::words().back, false),
              skip(skin(), repaints(), card::words().skip, false),
              done(skin(), repaints(), card::words().done, false),
              cancel(skin(), repaints(), card::words().cancel, false),
              learnedAll(skin(), repaints(), card::words().removeAllLearned, false),
              learnedYes(skin(), repaints(), card::words().remove, false),
              learnedNo(skin(), repaints(), card::words().cancel, false),
              learned(skin(), repaints(), o.synth),
              guided(o.synth)
        {
            // the guided setup's flow is the shared one (card::GuidedSetup); the card shows its steps and says them
            guided.onStep = [this] { showStep(); };
            guided.onHeard = [this] { setHeard(guided.heard()); };
            guided.onEnd = [this]
            {
                layOut();
                owner.resized();
            };
            // 0.35.0 (D669): the learned controls' Remove all… asks first, in its head; the guided setup's mappings stay
            learnedAll.onClick = [this]
            {
                if (! cm::ControllerSetup::instance().map().settings.empty())
                {
                    confirmingLearned = true;
                    layOut();
                }
            };
            learnedNo.onClick = [this] { confirmingLearned = false; layOut(); };
            learnedYes.onClick = [this]
            {
                confirmingLearned = false;
                learned.removeAll(); // one undo step; lays the card out again
            };
            learned.onChanged = [this]
            {
                layOut();
                owner.resized();
            };
            addChildComponent(learned);
            makeSeeThrough();
            close.square = true;
            close.centred = true;
            driverOn.switchDot = driverOff.switchDot = true; // WP41: the designer's switches, the chosen one on
            close.onClick = [this] { owner.hide(); };
            // the MiniLab's driver on or off (D211): off, the MiniLab is a controller like any other
            driverOn.lit = [] { return cm::ControllerSetup::instance().miniLabDriverOn(); };
            driverOff.lit = [] { return ! cm::ControllerSetup::instance().miniLabDriverOn(); };
            driverOn.onClick = [this] { cm::ControllerSetup::instance().setMiniLabDriverOn(true); layOut(); };
            driverOff.onClick = [this] { cm::ControllerSetup::instance().setMiniLabDriverOn(false); layOut(); };
            load.onClick = [this]
            {
                (void) card::loadPreset(chosen);
                layOut();
            };
            start.onClick = [this] { beginSteps(); };
            // Reset asks first, in the card (D211)
            removeAll.onClick = [this] { confirming = true; layOut(); };
            removeNo.onClick = [this] { confirming = false; layOut(); };
            removeYes.onClick = [this]
            {
                confirming = false;
                card::removeEverything();
                layOut();
            };
            back.onClick = [this] { guided.back(); };
            skip.onClick = [this] { guided.skip(); };
            done.onClick = [this] { endSteps(); };
            cancel.onClick = [this] { guided.cancel(); }; // K14 (0.9.6): the setup as it was before Start
            drop.onClick = [this] { openList(); };
            drop.valueText = [this] { const auto* p = chosenProfile(); return p != nullptr ? p->name : card::words().noneChosen; };
            drop.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            drop.setTitle("Controller presets");
            drop.setHelpText("Controller presets: choose a controller");
            for (auto* b : allCaps())
            {
                b->small = true; // 0.13.2: on the box, the designer's small button
                addChildComponent(*b);
            }
            addChildComponent(drop);
            for (auto& line : stepLines)
                addChildComponent(line);
            // two rows a tool reads and never clicks (WP11 bundle 5): Single control's words, the MiniLab driver's state
            for (auto* spot : { &singleSpot, &driverSpot })
            {
                spot->setInterceptsMouseClicks(false, false);
                spot->setAccessible(false); // a screen reader hears the row's group and its words (TODO 56)
                addChildComponent(*spot);
            }
        }

        ~Plate() override = default;

        std::vector<CapButton*> allCaps()
        {
            return { &close, &load, &start, &driverOn, &driverOff, &removeAll, &removeYes, &removeNo, &back, &skip, &done, &cancel,
                     &learnedAll, &learnedYes, &learnedNo };
        }

        /** A row: its name, its caps or the list, its lines of words, its column. */
        struct Item
        {
            juce::String label;
            std::vector<CapButton*> caps;
            bool list = false;
            juce::StringArray says;
            int column = 0;
            float top = 0.0f;
        };

        [[nodiscard]] static float columnX(int c) { return c == 0 ? contentX : contentX + columnWidth[0] + columnGap - 1.0f; }
        [[nodiscard]] static float contentXOf(int c) { return c == 0 ? contentX : columnX(1) + 1.0f + columnGap; }
        [[nodiscard]] static float contentWidthOf(int c) { return c == 0 ? columnWidth[0] : columnWidth[1] - columnGap - 1.0f; }

        const cm::ReadyProfile* chosenProfile() const
        {
            const auto& all = cm::readyProfiles();
            return chosen >= 0 && chosen < static_cast<int>(all.size()) ? &all[static_cast<std::size_t>(chosen)] : nullptr;
        }

        std::vector<Item> items() const
        {
            // the rows and their words are the shared card's (card::rows); the card adds its controls by each row's key
            const auto cap = [](const CapButton& b) { return const_cast<CapButton*>(&b); };
            std::vector<Item> all;
            for (const auto& row : card::rows(synth.getInterfaceModel(), chosen, confirming))
            {
                Item item { row.label, {}, false, linesOf(saysFont(), row.says, std::min(saysWidth, contentWidthOf(row.column))), row.column };
                if (row.key == "presets")
                {
                    item.list = true;
                    item.caps = { cap(load) };
                }
                else if (row.key == "guided")
                    item.caps = { cap(start) };
                else if (row.key == "driver")
                    item.caps = { cap(driverOn), cap(driverOff) };
                else if (row.key == "reset")
                    item.caps = confirming ? std::vector<CapButton*> { cap(removeYes), cap(removeNo) } : std::vector<CapButton*> { cap(removeAll) };
                all.push_back(std::move(item));
            }
            return all;
        }

        /** Places everything for what shows; its height follows. */
        void layOut()
        {
            for (auto* b : allCaps())
                b->setVisible(false);
            drop.setVisible(false);
            singleSpot.setVisible(false);
            driverSpot.setVisible(false);
            learned.setVisible(false);
            capAreas.clear();
            const auto place = [this](CapButton& b, juce::Rectangle<float> area)
            {
                b.setBounds(whole(area));
                capAreas[&b] = area;
                b.setVisible(true);
                (void) b.refresh(); // its lens as it is now, before the first frame
            };
            const float closeWidth = capWidth(close);
            place(close, { contentX + contentWidth - closeWidth, contentTop, closeWidth, headHeight });
            for (auto& g : groups)
                g->box.setVisible(false);
            showStepLines();
            if (stepping())
            {
                // Back and Skip from the left, Done at the right, under the line
                float x = contentX;
                for (auto* b : { &back, &skip })
                {
                    place(*b, { x, footCaps, capWidth(*b), capHeight });
                    x += capWidth(*b) + 8.0f;
                }
                dotsX = x - 8.0f + dotsAfter;
                place(done, { contentX + contentWidth - capWidth(done), footCaps, capWidth(done), capHeight });
                place(cancel, { contentX + contentWidth - capWidth(done) - 8.0f - capWidth(cancel), footCaps, capWidth(cancel), capHeight });
                height = footCaps + capHeight + 15.0f + edge;
                remake();
                return;
            }
            shown = items();
            const float colsTop = contentTop + headHeight + headGap;
            std::array<float, 2> y { colsTop, colsTop };
            // each row a group named by its label to a screen reader (WP12, TODO 56): its list, caps and words inside it
            while (groups.size() < shown.size())
            {
                groups.push_back(std::make_unique<Group>());
                addChildComponent(groups.back()->box);
            }
            for (std::size_t i = 0; i < shown.size(); ++i)
            {
                auto& item = shown[i];
                auto& at = y[static_cast<std::size_t>(item.column)];
                item.top = at;
                float x = contentXOf(item.column), bottom = at + capsDown;
                // the row's height first: the group holds it all
                if (item.list || ! item.caps.empty())
                    bottom = at + capsDown + capHeight;
                if (! item.says.isEmpty())
                    bottom += saysGap + saysLine * static_cast<float>(item.says.size());
                auto& group = *groups[i];
                group.box.setTitle(item.label);
                group.box.setBounds(whole({ contentXOf(item.column), at, contentWidthOf(item.column), bottom - at }));
                group.box.setVisible(true);
                const auto origin = group.box.getPosition();
                if (item.list)
                {
                    // the list takes the row's room before its Load
                    const float listWidth = contentWidthOf(item.column) - capGap - capWidth(load);
                    dropArea = { x, at + capsDown, listWidth, capHeight };
                    group.box.addChildComponent(drop);
                    drop.setBounds(whole(dropArea) - origin);
                    drop.setVisible(true);
                    x += listWidth + capGap;
                }
                for (auto* b : item.caps)
                {
                    place(*b, { x, at + capsDown, capWidth(*b), capHeight });
                    group.box.addChildComponent(*b);
                    b->setBounds(b->getBounds() - origin);
                    x += capWidth(*b) + capGap;
                }
                const bool hasControl = item.list || ! item.caps.empty();
                const float saysTop = at + capsDown + (hasControl ? capHeight : 0.0f) + saysGap;
                group.says.say(item.says.joinIntoString(" "));
                group.says.setBounds(whole({ contentXOf(item.column), saysTop, contentWidthOf(item.column), saysLine * static_cast<float>(item.says.size()) }) - origin);
                if (item.label == "Single control" || item.label == "MiniLab 3 driver")
                {
                    auto& spot = item.label == "Single control" ? singleSpot : driverSpot;
                    spot.setBounds(whole({ contentXOf(item.column), item.top, contentWidthOf(item.column), bottom - item.top }));
                    spot.setVisible(true);
                }
                at = bottom + rowGap;
            }
            colsBottom = juce::jmax(y[0], y[1]) - rowGap;

            // 0.35.0 (D669): the learned controls under the columns: a line, its head (the count, Remove all…), the
            // columns' names and the rows, twelve at most and as many as the window has room for; or the empty words
            learnedCount = static_cast<int>(cm::ControllerSetup::instance().map().settings.size());
            if (learnedCount == 0)
                confirmingLearned = false;
            learnedTop = colsBottom + learnedGap;
            learnedHeadTop = learnedTop + 1.0f + learnedPadTop;
            const auto headCap = [&](CapButton& b, float right)
            {
                const float w = capWidth(b) - 4.0f;
                place(b, { right - w, learnedHeadTop, w, learnedHead });
                return right - w;
            };
            if (confirmingLearned)
                learnedConfirmX = headCap(learnedYes, headCap(learnedNo, contentX + contentWidth) - capGap);
            else
            {
                learnedConfirmX = headCap(learnedAll, contentX + contentWidth);
                learnedAll.setEnabled(learnedCount > 0);
            }
            singleSpot.setBounds(whole({ contentX, learnedHeadTop, contentWidth, learnedHead }));
            singleSpot.setVisible(true);
            learnedColumnsTop = learnedHeadTop + learnedHead + learnedRowsGap;
            float bottom = learnedColumnsTop;
            if (learnedCount == 0)
            {
                emptyLines = linesOf(saysFont(), card::learnedEmptyWords(card::Surface::panel), contentWidth - 12.0f);
                bottom = learnedColumnsTop + learnedEmptyTop + saysLine * static_cast<float>(emptyLines.size()) + learnedEmptyBottom;
                learned.refresh();
            }
            else
            {
                const float rowsTop = learnedColumnsTop + learnedColumnsHead + learnedRowsGap;
                const float room = owner.getHeight() > 0 ? static_cast<float>(owner.getHeight()) - 24.0f : 10000.0f;
                const int fit = static_cast<int>(std::floor((room - rowsTop - padBottom - edge) / learnedRow));
                const int rowsShown = juce::jmin(learnedCount, learnedMostRows, juce::jmax(3, fit));
                learned.setBounds(whole({ contentX, rowsTop, contentWidth, learnedRow * static_cast<float>(rowsShown) }));
                learned.refresh();
                learned.setVisible(true);
                bottom = rowsTop + learnedRow * static_cast<float>(rowsShown);
            }
            height = bottom + padBottom + edge;
            remake();
            owner.nameLearnedRows();
        }

        /** The learned controls' head, columns' names and empty words, into the kept image. */
        void paintLearned(juce::Graphics& g)
        {
            const auto& p = skin().colours;
            g.setColour(p.line);
            g.fillRect(contentX, learnedTop, contentWidth, 1.0f);
            const float middle = learnedHeadTop + learnedHead * 0.5f;
            const juce::String title(card::words().learnedTitle);
            letterCaps(g, learnedHeadFont(), p.ink, title, contentX, middle);
            letterCaps(g, learnedCountFont(), p.dim, learnedCount == 0 ? card::words().learnedNone : juce::String(learnedCount),
                       contentX + widthOf(learnedHeadFont(), title) + 8.0f, middle);
            if (confirmingLearned)
            {
                const auto words = card::removeAllLearnedWords(learnedCount);
                letterCaps(g, saysFont(), p.ink, words, contentX, middle, learnedConfirmX - 10.0f - contentX, juce::Justification::centredRight);
                learnedYes.paintStill(g, capAreas[&learnedYes]);
                learnedNo.paintStill(g, capAreas[&learnedNo]);
            }
            else if (learnedCount == 0)
            {
                g.beginTransparencyLayer(0.45f); // .rall.dim: nothing to remove
                learnedAll.paintStill(g, capAreas[&learnedAll]);
                g.endTransparencyLayer();
            }
            else
                learnedAll.paintStill(g, capAreas[&learnedAll]);
            if (learnedCount == 0)
            {
                for (int i = 0; i < emptyLines.size(); ++i)
                    letter(g, saysFont(), p.dim, emptyLines[i], contentX + 6.0f,
                           learnedColumnsTop + learnedEmptyTop + saysLine * (static_cast<float>(i) + 0.5f));
                return;
            }
            // .mcols: the columns' names over the rows
            const float headMiddle = learnedColumnsTop + learnedColumnsHead * 0.5f;
            letterCaps(g, learnedColumnFont(), p.dim, card::words().controllerColumn, contentX + LearnedList::columnX(1, contentWidth), headMiddle);
            letterCaps(g, learnedColumnFont(), p.dim, card::words().movesColumn, contentX + LearnedList::columnX(2, contentWidth), headMiddle);
            letterCaps(g, learnedColumnFont(), p.dim, card::words().rangeColumn, contentX + LearnedList::columnX(3, contentWidth), headMiddle);
        }

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            const juce::Rectangle<float> outline { 0.0f, 0.0f, plateWidth, height };
            kit::drawFloatingBox(g, skin(), outline, std::nullopt, kit::BoxShadow::none, kit::dialogCorner); // D421; WP41; 0.18.0: the soft shadow a FloatShadow draws behind it
            const float middle = contentTop + headHeight * 0.5f;
            letterCaps(g, titleFont(), p.ink, stepping() ? card::words().guidedTitle : card::words().title,
                       contentX, middle);
            close.paintStill(g, capAreas[&close]);
            if (stepping())
            {
                paintStep(g);
                return;
            }
            for (const auto& item : shown)
            {
                const float x = contentXOf(item.column);
                letter(g, type::silk(), p.ink, item.label, x, item.top + labelMiddle);
                if (item.list)
                {
                    // .well.drop: the chosen controller or "Choose a controller", ▾ at its right
                    kit::drawWell(g, skin(), dropArea, screen::wellCorner);
                    const auto* chosenOne = chosenProfile();
                    juce::Graphics::ScopedSaveState s(g);
                    g.reduceClipRegion(whole(dropArea.reduced(1.0f)));
                    letterCaps(g, dropFont(), p.wellInk, chosenOne != nullptr ? chosenOne->name : card::words().choose, dropArea.getX() + 10.0f,
                               dropArea.getCentreY(), dropArea.getWidth() - 30.0f);
                    triangle(g, p.wellUnit, { dropArea.getRight() - 10.0f - 2.0f, dropArea.getCentreY() }, 10.0f, true);
                }
                for (auto* b : item.caps)
                    b->paintStill(g, capAreas[b]);
                const bool hasControl = item.list || ! item.caps.empty();
                const float saysTop = item.top + capsDown + (hasControl ? capHeight : 0.0f) + saysGap;
                for (int i = 0; i < item.says.size(); ++i)
                    letter(g, saysFont(), p.dim, item.says[i], x, saysTop + saysLine * (static_cast<float>(i) + 0.5f));
            }
            // the right column's line, as high as the columns
            const float colsTop = contentTop + headHeight + headGap;
            g.setColour(p.line);
            g.fillRect(columnX(1), colsTop, 1.0f, colsBottom - colsTop);
            paintLearned(g);
        }

        void paintStep(juce::Graphics& g)
        {
            const auto& p = skin().colours;
            const auto words = stepTexts();
            letter(g, type::silk(), p.dim, words[0], contentX, stepNumberMiddle);
            letterCaps(g, placeFont(), p.ink, words[1], contentX, placeTop + placeHeight * 0.5f);
            const auto how = linesOf(howFont(), words[2], howWidth);
            for (int i = 0; i < how.size(); ++i)
                letter(g, howFont(), p.ink, how[i], contentX, howTop + howLine * (static_cast<float>(i) + 0.5f));
            letter(g, type::silk(), p.dim, words[3], contentX, currentMiddle);
            letter(g, heardFont(), guided.heard().isNotEmpty() ? p.source : p.dim, words[4], contentX, heardTop + heardHeight * 0.5f);
            g.setColour(p.line);
            g.fillRect(contentX, footLine, contentWidth, 1.0f);
            for (auto* b : { &back, &skip, &cancel, &done })
                b->paintStill(g, capAreas[b]);
            // the steps as dots: done in the lettering's ink, this one in the sound's colour with its ring, the rest faint
            const int step = guided.at();
            for (int i = 0; i < guided.count(); ++i)
            {
                const juce::Rectangle<float> dot { dotsX + (dotSize + dotGap) * static_cast<float>(i), footCaps + (capHeight - dotSize) * 0.5f, dotSize, dotSize };
                if (i == step)
                {
                    g.setColour(p.source.withAlpha(0.3f));
                    g.fillEllipse(dot.expanded(2.0f));
                }
                g.setColour(i < step ? p.ink : i == step ? p.source : p.dash);
                g.fillEllipse(dot);
            }
        }

        /** The guided setup's painted lines as text elements over them (WP12, TODO 56), shown while it steps. */
        void showStepLines()
        {
            const auto words = stepTexts();
            const int lines = linesOf(howFont(), words[2], howWidth).size();
            const juce::Rectangle<float> areas[] {
                { contentX, stepNumberMiddle - 5.0f, contentWidth, 10.0f },
                { contentX, placeTop, contentWidth, placeHeight },
                { contentX, howTop, howWidth, howLine * static_cast<float>(juce::jmax(1, lines)) },
                { contentX, currentMiddle - 5.0f, contentWidth, 10.0f },
                { contentX, heardTop, contentWidth, heardHeight } };
            for (std::size_t i = 0; i < stepLines.size(); ++i)
            {
                stepLines[i].say(stepping() ? words[static_cast<int>(i)] : juce::String());
                stepLines[i].setBounds(whole(areas[i]));
            }
        }

        /** What was heard, on the page, on its text element, and said (WP12, TODO 56). */
        void setHeard(const juce::String& words)
        {
            remake();
            showStepLines();
            if (words.isNotEmpty())
                if (auto* board = findParentComponentOfClass<Board>())
                    board->sayLater("setup.heard", [words] { return words; }, 0);
        }

        [[nodiscard]] bool stepping() const noexcept { return guided.active(); }
        [[nodiscard]] juce::StringArray stepTexts() const { return guided.texts(); }

        void openList()
        {
            Menu::Spec spec;
            spec.choice = true;
            spec.mapName = "controller.preset"; // D443: its rows by their names, controller.preset.<name> (WP11 bundle 5)
            spec.columns.push_back({});
            int id = 0;
            for (const auto& profile : cm::readyProfiles())
            {
                ++id;
                spec.columns.front().items.push_back({ Menu::Item::Kind::row, profile.name, {}, id, true, id - 1 == chosen });
            }
            juce::Component::SafePointer<Plate> self(this);
            Menu::showFor(drop, std::move(spec), [self](int picked)
            {
                if (self == nullptr || picked == 0)
                    return;
                self->chosen = picked - 1;
                self->layOut();
            });
        }

        // ---- the guided setup (D211, its steps D404, D411) ----
        void beginSteps()
        {
            learned.stopListening(); // a row's Learn gives way to the guided setup
            confirmingLearned = false;
            confirming = false;
            guided.start();
        }

        /** Done, Escape: back to the card. */
        void endSteps() { guided.done(); }

        /** A new step of the shared flow: shown and said. */
        void showStep()
        {
            back.setEnabled(guided.at() > 0);
            layOut();
            owner.resized();
            // the step said (WP12, TODO 56): "Step 4 of 17. Knob 1: Turn the knob a little right, then left, and release."
            if (auto* board = findParentComponentOfClass<Board>())
            {
                const auto words = stepTexts();
                board->sayLater("setup.heard", {}, 0); // what the last step heard is no longer news
                board->sayLater("setup", [words] { return words[0] + ". " + words[1] + ": " + words[2]; }, 0);
            }
        }

        void tick()
        {
            guided.tick(); // the next step after a heard control's pause; another window's learn waited for
            auto& setup = cm::ControllerSetup::instance();
            learned.tick();
            bool moved = false; // a switch's state is in the kept image (WP41): made again when one moved
            for (auto* b : allCaps())
                if (b->isVisible())
                    moved = b->refresh() || moved;
            if (moved)
                remake();
            // a controller plugged in or out, another program's save: the words again
            if (! stepping() && setup.revision() != shownSerial)
            {
                shownSerial = setup.revision();
                layOut();
                owner.resized();
            }
        }

        /** A row to a screen reader: its group, its words as one text element. */
        struct Group
        {
            Group() { box.addChildComponent(says); }
            RowGroup box;
            TextLine says;
        };

        ControllerCard& owner;
        SynthAudioProcessor& synth;
        CapButton close, load, start, driverOn, driverOff, removeAll, removeYes, removeNo, back, skip, done, cancel;
        CapButton learnedAll, learnedYes, learnedNo; // 0.35.0 (D669): the learned controls' Remove all…, then Remove and Cancel
        LearnedList learned;
        bool confirmingLearned = false;
        int learnedCount = 0;
        float learnedTop = 0.0f, learnedHeadTop = 0.0f, learnedColumnsTop = 0.0f, learnedConfirmX = 0.0f;
        juce::StringArray emptyLines;
        ControllerDrop drop;
        std::vector<std::unique_ptr<Group>> groups;  // pooled, one a row shown
        std::array<TextLine, 5> stepLines;           // the guided setup's step, place, how, Current, what was heard
        juce::Component singleSpot, driverSpot; // read by name, never clicked (WP11 bundle 5)
        std::map<const CapButton*, juce::Rectangle<float>> capAreas;
        std::vector<Item> shown;
        juce::Rectangle<float> dropArea;
        float height = 300.0f, colsBottom = 0.0f, dotsX = 0.0f;
        bool confirming = false;
        int chosen = -1;
        int shownSerial = -1;
        card::GuidedSetup guided; // the guided setup's flow, shared with the web page's box
    };

    ControllerCard::ControllerCard(Section::Context context, SynthAudioProcessor& s, UiMap& names) : synth(s), map(names)
    {
        setVisible(false);
        setMouseClickGrabsKeyboardFocus(false);
        plate = std::make_unique<Plate>(std::move(context), *this);
        addChildComponent(*plate);
        plateShadow = std::make_unique<FloatShadow>(plate->skin(), *plate, 12.0f, kit::dialogCorner); // 0.18.0: the menus' soft shadow
    }

    ControllerCard::~ControllerCard()
    {
        forgetNames();
    }

    void ControllerCard::forgetNames()
    {
        for (auto* b : plate->allCaps())
            map.remove(*b);
        map.remove(plate->drop);
        map.remove(plate->singleSpot);
        map.remove(plate->driverSpot);
        for (auto& line : plate->stepLines)
            map.remove(line);
        for (auto& group : plate->groups)
            map.remove(group->box);
        forgetLearnedNames();
    }

    void ControllerCard::forgetLearnedNames()
    {
        map.remove(plate->learned);
        for (std::size_t i = 0;; ++i)
        {
            // the pooled rows, those shown and those kept for later
            auto* row = plate->learned.pooledRow(i);
            if (row == nullptr)
                break;
            for (juce::Component* c : { static_cast<juce::Component*>(&row->box), static_cast<juce::Component*>(&row->learn),
                                        static_cast<juce::Component*>(&row->remove), static_cast<juce::Component*>(&row->low),
                                        static_cast<juce::Component*>(&row->high) })
                map.remove(*c);
        }
    }

    void ControllerCard::nameLearnedRows()
    {
        // 0.35.0 (D669): the learned controls by their row's number, as the list numbers them:
        // controller.learned.<n> (read), .low and .high (a value 0 to 1), .learn, .remove
        forgetLearnedNames();
        if (! isVisible())
            return;
        auto& list = plate->learned;
        map.add("controller.learned", list, [&list]
        {
            const int n = list.rowCount();
            if (n == 0)
                return juce::String("list, no learned controls");
            const int first = static_cast<int>(list.scrolled() / learnedRow) + 1;
            const int last = juce::jmin(n, static_cast<int>((list.scrolled() + static_cast<float>(list.getHeight()) - 1.0f) / learnedRow) + 1);
            return "list, " + juce::String(n) + " learned controls, rows " + juce::String(first) + " to " + juce::String(last) + " in view; the wheel scrolls it";
        });
        const auto dot = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "));
        for (int i = 0; i < list.rowCount(); ++i)
        {
            auto* row = list.rowAt(static_cast<std::size_t>(i));
            if (row == nullptr)
                break;
            const auto base = "controller.learned." + juce::String(i + 1);
            const auto index = static_cast<std::size_t>(i);
            map.add(base, row->box, [&list, index, dot]
            {
                if (index >= list.shownLines().size())
                    return juce::String("row, gone");
                const auto& l = list.shownLines()[index];
                auto* r = list.rowAt(index);
                return "row, " + (list.listening() == l.id ? juce::String("listening for a control") : l.control) + dot + l.moves + dot
                       + (r != nullptr ? r->low.text() + " to " + r->high.text() : juce::String()) + (l.high < l.low ? " (turned round)" : "");
            });
            map.add(base + ".low", row->low, [row] { return "field, lowest: " + row->low.text() + "; a value 0 to 1 sets it"; });
            map.add(base + ".high", row->high, [row] { return "field, highest: " + row->high.text() + "; a value 0 to 1 sets it"; });
            map.add(base + ".learn", row->learn, [row] { return "button, " + row->learn.text() + ": the next control moved takes this row"; });
            map.add(base + ".remove", row->remove, [] { return juce::String("button, removes this mapping (one undo step)"); });
        }
    }

    Section& ControllerCard::plateSection() noexcept { return *plate; }
    bool ControllerCard::stepping() const noexcept { return plate->stepping(); }

    void ControllerCard::show()
    {
        plate->confirming = false;
        plate->confirmingLearned = false;
        plate->guided.stop();
        const auto& setup = cm::ControllerSetup::instance();
        plate->chosen = card::presetInUse();
        plate->shownSerial = setup.revision();
        plate->layOut();
        setVisible(true);
        plate->setVisible(true);
        resized();
        toFront(false);
        startTimerHz(10);
        // its parts in the board's map while it shows (WP04, WP11 bundle 5, D443): a tool loads a preset, starts and steps
        // the guided setup and removes the mappings as a click does; the MiniLab driver's row is read, never clicked (a
        // tool does not take the MiniLab from its driver); a step listens for the real controller, or the controller tool
        auto* p = plate.get();
        const auto button = [](const juce::String& does) { return [does] { return "button, " + does; }; };
        map.add("controller.close", p->close, button("closes the controller setup"));
        map.add("controller.presets", p->drop, [p] { return "list, the controller presets: " + (p->chosenProfile() != nullptr ? p->chosenProfile()->name : juce::String("none chosen"))
                                                           + "; a click opens them, controller.preset.<name> picks one"; });
        map.add("controller.load", p->load, button("loads the chosen preset as this computer's mapping"));
        map.add("controller.guided", p->start, button("starts the guided setup"));
        map.add("controller.step.back", p->back, button("the guided setup's step before"));
        map.add("controller.step.skip", p->skip, button("skips this step of the guided setup"));
        map.add("controller.step.done", p->done, button("ends the guided setup"));
        map.add("controller.step.cancel", p->cancel, button("ends the guided setup and puts back the mapping as it was before Start"));
        // 0.35.0 (D669): the learned controls' head in Single control's place, read, never clicked
        map.add("controller.single", p->singleSpot, []
        {
            const auto n = static_cast<int>(cm::ControllerSetup::instance().map().settings.size());
            return "words, " + card::words().learnedTitle + ": " + (n == 0 ? card::words().learnedNone : juce::String(n))
                   + "; right-click a knob on the panel and choose MIDI learn to add one";
        });
        map.add("controller.learned.removeAll", p->learnedAll, button("asks to remove every learned control (the guided setup's mappings stay)"));
        map.add("controller.learned.removeAll.remove", p->learnedYes, button("removes every learned control, one undo step"));
        map.add("controller.learned.removeAll.cancel", p->learnedNo, button("keeps the learned controls"));
        map.add("controller.reset", p->removeAll, button("asks to remove every mapping on this computer"));
        map.add("controller.reset.remove", p->removeYes, button("removes every mapping on this computer"));
        map.add("controller.reset.cancel", p->removeNo, button("keeps the mappings"));
        map.add("controller.driver", p->driverSpot, []
        {
            return "read only, the MiniLab 3 driver: " + juce::String(cm::ControllerSetup::instance().miniLabDriverOn() ? "On" : "Off")
                   + " (a tool does not switch it)";
        });
        // its rows as a screen reader's groups (TODO 56): controller.row.<label>
        for (std::size_t i = 0; i < p->shown.size() && i < p->groups.size(); ++i)
        {
            auto& group = p->groups[i]->box;
            map.add("controller.row." + p->shown[i].label, group, [&group] { return "group, " + group.getTitle() + (group.isVisible() ? "" : " (not shown)"); });
        }
        // the guided setup's lines as a screen reader hears them (TODO 56): its step, place, what to move, Current, what was heard
        static const char* const lineNames[] { "number", "place", "how", "current", "heard" };
        for (std::size_t i = 0; i < p->stepLines.size(); ++i)
        {
            auto& line = p->stepLines[i];
            map.add("controller.step." + juce::String(lineNames[i]), line,
                    [&line] { return "text, " + (line.isVisible() ? "\"" + line.getTitle() + "\"" : juce::String("not shown")); });
        }
        nameLearnedRows();
        repaint();
    }

    void ControllerCard::hide()
    {
        plate->guided.stop();
        plate->learned.stopListening();
        plate->confirmingLearned = false;
        plate->confirming = false;
        stopTimer();
        setVisible(false);
        plate->setVisible(false);
        forgetNames();
    }

    void ControllerCard::startSteps() { plate->beginSteps(); }

    void ControllerCard::endSteps() { plate->endSteps(); }

    void ControllerCard::timerCallback() { plate->tick(); }

    void ControllerCard::resized()
    {
        // 0.35.0: the learned controls show as many rows as the window has room for: laid out again when its height moved
        if (getHeight() != laidOutHeight)
        {
            laidOutHeight = getHeight();
            if (isVisible() && ! plate->stepping())
                plate->layOut();
        }
        // centred in the board, on whole pixels; never drawn smaller (it fits the closed window, 546 with the keys hidden)
        const float x = std::round((static_cast<float>(getWidth()) - plateWidth) * 0.5f);
        const float y = std::round((static_cast<float>(getHeight()) - plate->height) * 0.5f);
        plate->setBounds(whole({ x, y, plateWidth, plate->height + 12.0f }));
    }

    void ControllerCard::remake() { plate->remake(); }

    void ControllerCard::paint(juce::Graphics& g) { g.fillAll(juce::Colours::black.withAlpha(0.5f)); } // the window behind, dimmed

    void ControllerCard::mouseDown(const juce::MouseEvent& e)
    {
        // a click beside the card closes it (not while a step listens: a click is too easy then)
        if (! plate->stepping() && ! plateArea().contains(e.getEventRelativeTo(getParentComponent()).position))
            hide();
    }

    juce::Rectangle<float> ControllerCard::plateArea() const
    {
        return juce::Rectangle<float>(plateWidth, plate->height).withPosition(plate->getPosition().toFloat()) + getPosition().toFloat();
    }

    juce::Rectangle<float> ControllerCard::columnArea(int c) const
    {
        const float colsTop = contentTop + headHeight + headGap;
        return juce::Rectangle<float>(Plate::columnX(c), colsTop, columnWidth[c == 0 ? 0 : 1], plate->colsBottom - colsTop) + plateArea().getPosition();
    }

    std::vector<ControllerCard::Row> ControllerCard::rows() const
    {
        std::vector<Row> out;
        if (plate->stepping())
            return out;
        const auto origin = plateArea().getPosition();
        for (const auto& item : plate->shown)
        {
            Row r;
            r.label = item.label;
            r.column = item.column;
            r.says = item.says;
            const bool hasControl = item.list || ! item.caps.empty();
            float right = Plate::contentXOf(item.column);
            for (const auto& line : item.says)
                right = std::max(right, Plate::contentXOf(item.column) + widthOf(saysFont(), line));
            for (auto* b : item.caps)
                right = std::max(right, plate->capAreas.at(b).getRight());
            const float bottom = item.top + capsDown + (hasControl ? capHeight : 0.0f) + (item.says.isEmpty() ? 0.0f : saysGap + saysLine * static_cast<float>(item.says.size()));
            r.area = juce::Rectangle<float>(Plate::contentXOf(item.column), item.top, right - Plate::contentXOf(item.column), bottom - item.top) + origin;
            out.push_back(r);
        }
        return out;
    }

    juce::StringArray ControllerCard::stepWords() const
    {
        if (! plate->stepping())
            return {};
        auto words = plate->stepTexts();
        juce::StringArray out { words[0], words[1] };
        out.addArray(linesOf(howFont(), words[2], howWidth));
        out.add(words[3]);
        out.add(words[4]);
        return out;
    }

    CapButton* ControllerCard::capCalled(const juce::String& text) const
    {
        for (auto* b : plate->allCaps())
            if (b->isVisible() && b->text() == text)
                return b;
        return nullptr;
    }

    juce::String ControllerCard::chosenController() const
    {
        const auto* p = plate->chosenProfile();
        return p != nullptr ? p->name : juce::String();
    }

    bool ControllerCard::chooseController(const juce::String& name)
    {
        const auto& all = cm::readyProfiles();
        for (std::size_t i = 0; i < all.size(); ++i)
            if (all[i].name == name)
            {
                plate->chosen = static_cast<int>(i);
                plate->layOut();
                resized();
                return true;
            }
        return false;
    }

    void ControllerCard::hearForTesting(const juce::String& progress)
    {
        plate->guided.hear(progress); // as the learning's progress does: shown, on its text element, said
    }

    std::vector<ControllerCard::LearnedRow> ControllerCard::learnedRows() const
    {
        std::vector<LearnedRow> out;
        const auto& list = plate->learned;
        for (std::size_t i = 0; i < list.shownLines().size(); ++i)
        {
            const auto& l = list.shownLines()[i];
            auto* row = list.rowAt(i);
            out.push_back({ l.control, l.moves, row != nullptr ? row->low.text() : juce::String(), row != nullptr ? row->high.text() : juce::String(),
                            list.listening() == l.id });
        }
        return out;
    }

    int ControllerCard::learnedRowsShown() const
    {
        return plate->learned.isVisible() ? juce::roundToInt(static_cast<float>(plate->learned.getHeight()) / learnedRow) : 0;
    }

    int ControllerCard::learnedFirstInView() const { return static_cast<int>(plate->learned.scrolled() / learnedRow + 0.5f); }

    void ControllerCard::scrollLearnedTo(int row)
    {
        auto& list = plate->learned;
        list.scrollTo(row < 0 ? list.maxScroll() : learnedRow * static_cast<float>(row));
    }
}
