#include "plugin/panel/KeysRow.h"

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"

/*
    Layout: coolsynth-etched-window.html, state "Lid closed": the hint line (.hintline) 26 high, its words at 16 in
    from the edge, "Hide the keys" ending 16 from the right; the keys (.keys) 1246 wide and 56 high on their dark
    ground, 12 above the frame's edge. Both sit 0.34 higher than the drawing's (see PlayStrip.cpp).
*/
namespace coolsynth::panel
{
    namespace
    {
        constexpr float hintMiddle = 13.0f;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // The keys: their ground (17, 0, 1246, 56) in the row, 3 of it round the keys
        const juce::Rectangle<float> groundArea { 17.0f, 0.0f, 1246.0f, 56.0f };
        constexpr int firstKey = 36, shownKeySpan = 59; // C2 to B6: the drawing's 35 white keys (the old panel showed 36)

        /** The old panel's flat keys (D191), coloured as the drawing's: white keys light at the top, 2 apart on the
            dark ground, black keys flat and short. */
        class FlatKeyboard final : public juce::MidiKeyboardComponent
        {
        public:
            FlatKeyboard(juce::MidiKeyboardState& state, const kit::Skin& s)
                : juce::MidiKeyboardComponent(state, juce::MidiKeyboardComponent::horizontalKeyboard), skin(s)
            {
                setColour(keySeparatorLineColourId, juce::Colours::transparentBlack);
                setColour(whiteNoteColourId, s.colours.keysGround); // JUCE fills its whole area with it first: the gaps
                setColour(shadowColourId, juce::Colours::transparentBlack);
                setOpaque(true);
            }

            juce::String getWhiteNoteText(int) override { return {}; }

            void paint(juce::Graphics& g) override
            {
                g.fillAll(skin.colours.keysGround);
                juce::MidiKeyboardComponent::paint(g);
            }

            void drawWhiteNote(int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour) override
            {
                // .keys .w: 2 apart, a gradient from #fbfaf6 to #e6e2d8, 2 round at the bottom
                const auto key = area.reduced(1.0f, 0.0f);
                juce::Path shape;
                shape.addRoundedRectangle(key.getX(), key.getY(), key.getWidth(), key.getHeight(), 2.0f, 2.0f, false, false, true, true);
                // held (D394, look B of coolsynth-etched-states.html): from #f3a56c down to the panel's orange
                if (isDown)
                    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff3a56cu), 0.0f, key.getY(), skin.colours.source, 0.0f, key.getBottom(), false));
                else
                    g.setGradientFill(juce::ColourGradient(skin.colours.whiteKeyTop, 0.0f, key.getY(), skin.colours.whiteKeyBottom, 0.0f, key.getBottom(), false));
                g.fillPath(shape);
                if (isOver)
                    footLine(g, shape, key);
            }

            /** The key under the mouse (D394, look B): a thin orange line at its foot, inside it (inset 0 -3px 0 --gen). */
            void footLine(juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> key) const
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(shape);
                g.setColour(skin.colours.source);
                g.fillRect(key.withTop(key.getBottom() - 3.0f));
            }

            void drawBlackNote(int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override
            {
                // .keys .k: #141416, 2 round at the bottom, 32 high
                // held (D394, look B): the panel's orange, plain; under the mouse the same foot line as a white key's
                juce::Path shape;
                shape.addRoundedRectangle(area.getX(), area.getY(), area.getWidth(), area.getHeight(), 2.0f, 2.0f, false, false, true, true);
                g.setColour(isDown ? skin.colours.source : skin.colours.blackKey);
                g.fillPath(shape);
                if (isOver)
                    footLine(g, shape, area);
            }

        private:
            const kit::Skin& skin;
        };
    }

    /** "▾ Hide the keys" or "▸ Show the keys" (.silk at the hint line's right): a click folds or shows the keys. */
    class HintLine::Fold final : public juce::Component, public Clickable
    {
    public:
        Fold(HintLine& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        std::function<void()> onClick;

        void click() override { owner.clickFold(); }

        [[nodiscard]] juce::String words() const { return owner.view.keysFolded ? "Show the keys" : "Hide the keys"; }
        /** Its words on the hint line (WP11). */
        [[nodiscard]] juce::String hint() const { return words() + dot + "click"; } // as printed (D403)

        void paint(juce::Graphics& g) override
        {
            // GAP (WP04 question): no hover look for it in the drawing
            const auto font = type::silk();
            const auto text = words().toUpperCase();
            const float w = static_cast<float>(getWidth()), textWidth = widthOf(font, text);
            const float middle = static_cast<float>(getHeight()) * 0.5f;
            letter(g, font, owner.skin().colours.dim, text, w - textWidth, middle);
            triangle(g, owner.skin().colours.dim, { w - textWidth - widthOf(font, " ") - 3.0f, middle }, 9.5f, ! owner.view.keysFolded);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                owner.clickFold();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { owner.clickFold(); }));
        }

        HintLine& owner;
    };

    HintLine::HintLine(Context c, coolsynth::ui::ViewState& v, UiMap& names, std::function<void()> toggleKeys)
        : Section(std::move(c)), view(v), map(names),
          line(repaints(), [this] { return says(); },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // GAP (WP04 question): a notice (a control learned, a sound that replaced both layers) in the
                   // lettering's own colour, the rest in the drawing's dim
                   // its first ink on the panel's left line, 17, as the logo's and the labels' (D406)
                   const auto words = fitted(text, type::hint(), room());
                   letter(g, type::hint(), notice.isNotEmpty() || loading.isNotEmpty() ? skin().colours.ink : skin().colours.dim, words,
                          -inkLeftOf(type::hint(), words), hintMiddle, room());
               })
    {
        fold = std::make_unique<Fold>(*this);
        fold->onClick = std::move(toggleKeys);
        fold->setTitle(fold->words());
        fold->setHelpText(fold->hint());
        // the fold arrow ends 16 from the right, as the drawing's; wide enough for either of its words
        fold->setBounds(1263 - 110, 0, 110, height);
        line.setBounds(17, 0, 1263 - 110 - 17 - 8, height);
        addAndMakeVisible(line);
        addAndMakeVisible(*fold);
        map.add("hintLine", *this);
        map.add("hint", line, [this] { return "display, " + line.text(); });
        map.add("keys.fold", *fold, [this] { return "button, " + fold->words(); });
        line.refresh();
    }

    HintLine::~HintLine() = default;

    void HintLine::clickFold()
    {
        if (fold->onClick)
            fold->onClick();
        fold->setTitle(fold->words());
        fold->setHelpText(fold->hint());
        repaints().ask(*fold);
        remake(); // its bottom edge is the frame's while the keys are folded
    }

    void HintLine::setHover(const juce::String& text)
    {
        hover = text;
        line.refresh();
    }

    void HintLine::setNotice(const juce::String& text, int milliseconds)
    {
        notice = text;
        noticeUntil = text.isNotEmpty() && milliseconds > 0 ? juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds) : 0;
        line.refresh();
    }

    void HintLine::setLoading(const juce::String& instrument)
    {
        // called on every frame: nothing to do while nothing loads
        if (instrument.isEmpty() && loading.isEmpty())
            return;
        // the ellipsis as fitted() writes it: U+2026 where the face has it, else three dots
        static const juce::String dots = []
        {
            const auto font = type::hint();
            return font.getTypefacePtr() != nullptr && font.getTypefacePtr()->getNominalGlyphForCodepoint(0x2026).has_value()
                       ? juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")) : juce::String("...");
        }();
        const auto now = instrument.isEmpty() ? juce::String() : "Loading " + instrument + dots;
        if (now == loading)
            return;
        loading = now;
        line.refresh();
    }

    juce::String HintLine::says() const
    {
        if (notice.isNotEmpty())
            return notice;
        if (loading.isNotEmpty())
            return loading;
        return hover.isNotEmpty() ? hover : juce::String("Point at a control to see what it does.");
    }

    juce::String HintLine::lettered() const { return fitted(says(), type::hint(), room()); }

    juce::String HintLine::fitted(const juce::String& text, const juce::Font& font, float room)
    {
        const auto fits = [&](const juce::String& t) { return widthOf(font, t) <= room; };
        if (fits(text))
            return text;
        // U+2026 where the face has it, else three dots (as a compact card's bar letters a long name)
        static const juce::String dots = font.getTypefacePtr() != nullptr && font.getTypefacePtr()->getNominalGlyphForCodepoint(0x2026).has_value()
                                             ? juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")) : juce::String("...");
        auto words = text;
        // The "mod:" list first: its first sources, then how many more
        const juce::String mod = "mod: ";
        int at = -1;
        if (words.startsWith(mod))
            at = 0;
        else if (const int i = words.indexOf(dot + mod); i >= 0)
            at = i + dot.length();
        if (at >= 0)
        {
            const int from = at + mod.length();
            const int end = words.indexOf(from, dot);
            const auto head = words.substring(0, from);
            const auto tail = end < 0 ? juce::String() : words.substring(end);
            const auto sources = juce::StringArray::fromTokens(words.substring(from, end < 0 ? words.length() : end), ",", "");
            juce::String shortest;
            for (int keep = sources.size() - 1; keep >= 1; --keep)
            {
                juce::StringArray kept;
                for (int i = 0; i < keep; ++i)
                    kept.add(sources[i].trim());
                shortest = head + kept.joinIntoString(", ") + " and " + juce::String(sources.size() - keep) + " more" + tail;
                if (fits(shortest))
                    return shortest;
            }
            if (shortest.isNotEmpty())
                words = shortest;
        }
        // the longest start that fits with the dots after it, found by halves (each try is shaped once)
        int low = 0, high = words.length() - 1;
        while (low < high)
        {
            const int n = (low + high + 1) / 2;
            if (fits(words.substring(0, n).trimEnd() + dots))
                low = n;
            else
                high = n - 1;
        }
        const auto cut = words.substring(0, low).trimEnd() + dots;
        return fits(cut) ? cut : juce::String();
    }

    void HintLine::poll()
    {
        if (noticeUntil != 0 && static_cast<juce::int32>(juce::Time::getMillisecondCounter() - noticeUntil) >= 0)
            setNotice({}, 0);
    }

    void HintLine::paintStill(juce::Graphics& g) { paintPanel(g); }

    KeysRow::KeysRow(Context c, juce::MidiKeyboardState& state, coolsynth::ui::InterfaceModel& m, UiMap& names)
        : Section(std::move(c)), model(m), map(names)
    {
        auto flat = std::make_unique<FlatKeyboard>(state, skin());
        flat->setWantsKeyboardFocus(false);
        flat->setMouseClickGrabsKeyboardFocus(false);
        flat->setScrollButtonsVisible(false);
        flat->setAvailableRange(firstKey, firstKey + shownKeySpan);
        // the keys inside their ground: 3 round them, less the 1 each white key keeps to its side
        flat->setBounds(19, 3, 1242, 50);
        flat->setKeyWidth(1242.0f / 35.0f);
        flat->setBlackNoteLengthProportion(32.0f / 50.0f);
        flat->setBlackNoteWidthProportion(1240.0f * 0.019f / (1242.0f / 35.0f));
        flat->setTitle("Keys");
        flat->setHelpText("Keys" + dot + "click: play");
        keys = std::move(flat);
        addAndMakeVisible(*keys);
        map.add("keysRow", *this);
        map.add("keyboard", *keys, [this] { return "keys, " + says(); });
        poll();
    }

    KeysRow::~KeysRow() = default;

    juce::Component& KeysRow::keyboard() noexcept { return *keys; }

    juce::String KeysRow::says() const
    {
        juce::String text = juce::MidiMessage::getMidiNoteName(shownStart, true, true, 4) + " to "
                            + juce::MidiMessage::getMidiNoteName(shownStart + shownKeySpan, true, true, 4);
        if (model.keyboardKeys() > 0)
            text << "; the line over your keyboard's " << model.keyboardKeys() << " keys: "
                 << juce::MidiMessage::getMidiNoteName(model.keyboardLowKey(), true, true, 4) << " to "
                 << juce::MidiMessage::getMidiNoteName(model.keyboardLowKey() + model.keyboardKeySpan(), true, true, 4);
        return text;
    }

    void KeysRow::poll()
    {
        // Five octaves. Without a MiniLab the octave shifts them; with one they move, by whole octaves, only as far as
        // needed to keep its 25 keys in sight (the old panel's D192)
        int start = juce::jlimit(0, 127 - shownKeySpan, firstKey + 12 * model.octaveShift());
        if (model.hardwareConnected())
        {
            const int low = model.keyboardLowKey(), high = low + model.keyboardKeySpan();
            start = firstKey;
            while (high > start + shownKeySpan && start + 12 <= 127 - shownKeySpan)
                start += 12;
            while (low < start && start >= 12)
                start -= 12;
        }
        if (start != shownStart)
        {
            shownStart = start;
            keys->setAvailableRange(start, start + shownKeySpan);
            keys->setKeyWidth(static_cast<float>(keys->getWidth()) / 35.0f);
            remake();
        }
        if (model.keyboardLowKey() != shownLow || model.keyboardKeys() != shownKeys)
        {
            shownLow = model.keyboardLowKey();
            shownKeys = model.keyboardKeys();
            remake();
        }
    }

    void KeysRow::paintStill(juce::Graphics& g)
    {
        paintPanel(g);
        g.setColour(skin().colours.keysGround);
        g.fillRoundedRectangle(groundArea, 4.0f);
        // The line over the player's keyboard (D192, D218), as far as its notes tell.
        // GAP (WP04 question): no drawing shows it; the old panel's teal line, 3 high, here in the ground's top edge
        // over the keys, without the words "Your keyboard" (there is no room for them under the hint line)
        const int low = model.keyboardLowKey(), high = low + model.keyboardKeySpan();
        if (model.keyboardKeys() > 0 && high >= shownStart && low <= shownStart + shownKeySpan)
        {
            auto& k = *keys;
            const auto first = k.getRectangleForKey(juce::jmax(low, shownStart));
            const auto last = k.getRectangleForKey(juce::jmin(high, shownStart + shownKeySpan));
            const float x0 = static_cast<float>(k.getX()) + first.getX(), x1 = static_cast<float>(k.getX()) + last.getRight();
            g.setColour(coolsynth::ui::tintColour(coolsynth::ui::Tint::home).withAlpha(0.85f));
            g.fillRoundedRectangle(juce::Rectangle<float>(x0 + 1.0f, 0.0f, x1 - x0 - 2.0f, 3.0f), 1.5f);
        }
    }
}
