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
        // The Pitch and Mod strips left of the keys (D406, coolsynth-etched-additions.html section 4): each its name upright
        // (9 wide), 6, the kit's well upright (22 by 56), 6 apart; the keys 8 after them.
        constexpr float stripLabelWidth = 9.0f, stripGap = 6.0f, stripWidth = 22.0f, stripHeight = 56.0f;
        constexpr float pitchLabelX = 17.0f, pitchX = pitchLabelX + stripLabelWidth + stripGap, modLabelX = pitchX + stripWidth + stripGap,
                        modX = modLabelX + stripLabelWidth + stripGap;
        juce::Font stripFont() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.1f); } // .wlab, uppercase
        // The keys: their ground in the row from 8 after the strips to 1263, 3 of it round the keys
        const juce::Rectangle<float> groundArea { modX + stripWidth + 8.0f, 0.0f, 1263.0f - (modX + stripWidth + 8.0f), 56.0f };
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
            setWantsKeyboardFocus(true); // WP12: Return and Space fold or show the keys
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        std::function<void()> onClick;

        void click() override { owner.clickFold(); }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

        [[nodiscard]] juce::String words() const { return owner.view.keysFolded ? "Show the keys" : "Hide the keys"; }
        /** Its words on the hint line (WP11). */
        [[nodiscard]] juce::String hint() const { return words() + dot + "click"; } // as printed (D403)

        void paint(juce::Graphics& g) override
        {
            // No hover look: no approved drawing gives a lettered control one; the hint line and the hand are its hover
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
                   // D431: a notice (a control learned, a sound that replaced both layers) in the lettering's own
                   // colour, the rest in the drawing's dim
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

    void HintLine::setNotice(const juce::String& text, int milliseconds, bool important, bool said)
    {
        notice = text;
        noticeUntil = text.isNotEmpty() && milliseconds > 0 ? juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds) : 0;
        line.refresh();
        if (text.isNotEmpty() && said && onNotice)
            onNotice(text, important);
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
        if (now.isNotEmpty() && onNotice)
            onNotice(now, false);
    }

    juce::String HintLine::says() const
    {
        if (notice.isNotEmpty())
            return notice;
        if (loading.isNotEmpty())
            return loading;
        return hover.isNotEmpty() ? hover : restingNow.isNotEmpty() ? restingNow : juce::String("Point at a control to see what it does.");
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
        // U2: the resting words followed; new ones said once, over what is being said (a fault the player must hear)
        if (auto now = resting ? resting() : juce::String(); now != restingNow)
        {
            const bool news = restingNow.isEmpty() && now.isNotEmpty();
            restingNow = std::move(now);
            line.refresh();
            if (news && onNotice)
                onNotice(restingNow, true);
        }
    }

    void HintLine::paintStill(juce::Graphics& g) { paintPanel(g); }

    KeysRow::Strip::Strip(KeysRow& o, bool isPitch, std::function<void(const juce::MidiMessage&)> sendIt)
        : owner(o), pitch(isPitch), send(std::move(sendIt))
    {
        setTitle(pitch ? "Pitch" : "Mod");
        setWantsKeyboardFocus(true); // WP12: a setting's keys
        setMouseClickGrabsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
        updateWords();
    }

    void KeysRow::Strip::set(float v)
    {
        v = pitch ? juce::jlimit(-1.0f, 1.0f, v) : juce::jlimit(0.0f, 1.0f, v);
        // only the player moves it (the mouse, the keys, the MCP, a screen reader): each move its value event (WP12)
        events.byPlayer();
        events.changed(*this, v != shown);
        if (v != shown || ! sent)
        {
            shown = v;
            sent = true;
            if (send)
                send(pitch ? juce::MidiMessage::pitchWheel(1, bendValue())
                           : juce::MidiMessage::controllerEvent(1, 1, juce::roundToInt(shown * 127.0f)));
            updateWords();
            owner.repaints().ask(*this);
        }
    }

    int KeysRow::Strip::bendValue() const noexcept { return juce::jlimit(0, 16383, 8192 + juce::roundToInt(shown * 8191.0f)); }

    bool KeysRow::Strip::setFromOutside(float travel, juce::String& said)
    {
        set(pitch ? 2.0f * juce::jlimit(0.0f, 1.0f, travel) - 1.0f : travel);
        said = getHelpText();
        return true;
    }

    void KeysRow::Strip::mouseDown(const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu())
            dragTo(e.position.y);
    }

    void KeysRow::Strip::mouseDrag(const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu())
            dragTo(e.position.y);
    }

    void KeysRow::Strip::mouseUp(const juce::MouseEvent&)
    {
        if (pitch)
            set(0.0f); // the bend springs back; the mod wheel stays where it was left
    }

    void KeysRow::Strip::paint(juce::Graphics& g)
    {
        const auto& skin = owner.skin();
        const auto area = getLocalBounds().toFloat();
        kit::drawWell(g, skin, area);
        const auto inside = area.reduced(1.0f);
        const float handle = handleCentre();
        if (pitch)
        {
            // the rest's line across the middle (.wheel u)
            g.setColour(juce::Colours::white.withAlpha(0.28f));
            g.fillRect(inside.getX() + 3.0f, inside.getCentreY(), inside.getWidth() - 6.0f, 1.0f);
        }
        else if (shown > 0.0f)
        {
            // the mod wheel's fill from the foot (.wheel i), in the sound's colour at 85 %
            g.setColour(skin.colours.source.withAlpha(0.85f));
            g.fillRoundedRectangle(juce::Rectangle<float>(inside.getX() + 3.0f, handle, inside.getWidth() - 6.0f, inside.getBottom() - 3.0f - handle), 2.0f);
        }
        // the handle (.wheel b): 6 high, 1 in from each side, in the caps' lettering with their edge round it
        const juce::Rectangle<float> grip { inside.getX() + 1.0f, handle - 3.0f, inside.getWidth() - 2.0f, 6.0f };
        g.setColour(skin.colours.capEdge);
        g.fillRoundedRectangle(grip.expanded(1.0f), 3.0f);
        g.setColour(skin.colours.capInk);
        g.fillRoundedRectangle(grip, 2.0f);
    }

    bool KeysRow::Strip::keyPressed(const juce::KeyPress& key)
    {
        // the travel's steps (1/50 an arrow), over Pitch's -1 to 1 twice as far in its own units
        const auto step = controls::keyStep(key);
        const float span = pitch ? 2.0f : 1.0f, low = pitch ? -1.0f : 0.0f;
        using K = controls::KeyStep::Kind;
        switch (step.kind)
        {
            case K::none:    return false;
            case K::by:      set(shown + step.by * span); return true;
            case K::minimum: set(low); return true;
            case K::maximum: set(1.0f); return true;
            case K::reset:   set(0.0f); return true;
        }
        return false;
    }

    void KeysRow::Strip::focusLost(FocusChangeType)
    {
        if (pitch && shown != 0.0f)
            set(0.0f);
    }

    std::unique_ptr<juce::AccessibilityHandler> KeysRow::Strip::createAccessibilityHandler()
    {
        // its words as the hint line has them, its place -1 to 1 (Pitch) or 0 to 1 (Mod) by the arrow's step (WP12)
        controls::SettingValue::Source source;
        source.text = [this] { return getHelpText(); };
        source.number = [this] { return static_cast<double>(shown); };
        source.set = [this](double v) { set(static_cast<float>(v)); };
        source.minimum = pitch ? -1.0 : 0.0;
        source.maximum = 1.0;
        source.interval = pitch ? 2.0 / 50.0 : 1.0 / 50.0;
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                            juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
    }

    float KeysRow::Strip::handleCentre() const
    {
        // 3 in from the well's inside at either end of the travel
        const auto inside = getLocalBounds().toFloat().reduced(1.0f);
        const float up = pitch ? (shown + 1.0f) * 0.5f : shown;
        return inside.getY() + 3.0f + (1.0f - up) * (inside.getHeight() - 6.0f);
    }

    void KeysRow::Strip::dragTo(float y)
    {
        const auto inside = getLocalBounds().toFloat().reduced(1.0f);
        const float up = juce::jlimit(0.0f, 1.0f, (inside.getBottom() - 3.0f - y) / (inside.getHeight() - 6.0f));
        set(pitch ? 2.0f * up - 1.0f : up);
    }

    void KeysRow::Strip::updateWords()
    {
        // the name and the value, no mouse words (D406). The bend in semitones by the bend range of the layer in view, as
        // the engine bends (the MIDI value from the middle over 8192, times the range), one decimal: "Pitch bend: +1.5 st",
        // "-2.0 st"; "0" at rest (D414)
        juce::String words;
        if (pitch)
        {
            const float range = owner.bendRange ? owner.bendRange() : 2.0f;
            const float semitones = static_cast<float>(bendValue() - 8192) / 8192.0f * range;
            const auto tenths = juce::roundToInt(semitones * 10.0f);
            words = "Pitch bend: " + (tenths == 0 ? juce::String("0") : (tenths > 0 ? "+" : "") + juce::String(static_cast<float>(tenths) / 10.0f, 1) + " st");
        }
        else
            words = "Mod wheel: " + juce::String(juce::roundToInt(shown * 100.0f)) + " %";
        if (words != getHelpText())
            setHelpText(words);
    }

    KeysRow::KeysRow(Context c, juce::MidiKeyboardState& state, coolsynth::ui::InterfaceModel& m, UiMap& names,
                     std::function<void(const juce::MidiMessage&)> send, std::function<float()> range)
        : Section(std::move(c)), model(m), map(names), bendRange(std::move(range))
    {
        auto flat = std::make_unique<FlatKeyboard>(state, skin());
        flat->setWantsKeyboardFocus(false);
        flat->setMouseClickGrabsKeyboardFocus(false);
        flat->setScrollButtonsVisible(false);
        flat->setAvailableRange(firstKey, firstKey + shownKeySpan);
        // the keys inside their ground: 3 round them, less the 1 each white key keeps to its side
        const auto keysArea = groundArea.reduced(2.0f, 3.0f);
        flat->setBounds(keysArea.toNearestInt());
        flat->setKeyWidth(keysArea.getWidth() / 35.0f);
        flat->setBlackNoteLengthProportion(32.0f / 50.0f);
        flat->setBlackNoteWidthProportion((keysArea.getWidth() - 2.0f) * 0.019f / (keysArea.getWidth() / 35.0f));
        flat->setTitle("Keys");
        flat->setAccessible(false); // WP12: a blind player plays from a controller or the DAW
        flat->setHelpText("Keys" + dot + "click: play");
        keys = std::move(flat);
        addAndMakeVisible(*keys);
        map.add("keysRow", *this);
        map.add("keyboard", *keys, [this] { return "keys, " + says(); });
        for (int i = 0; i < 2; ++i)
        {
            auto strip = std::make_unique<Strip>(*this, i == 0, send);
            strip->setBounds(juce::Rectangle<float>(i == 0 ? pitchX : modX, 0.0f, stripWidth, stripHeight).toNearestInt());
            addAndMakeVisible(*strip);
            auto& st = *strip;
            map.add(i == 0 ? "keys.pitch" : "keys.mod", st, [&st, i]
            {
                return "strip, " + st.getHelpText() + (i == 0 ? " (springs back when let go; a value from outside stays)" : juce::String());
            });
            strips[static_cast<std::size_t>(i)] = std::move(strip);
        }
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
        // while bent, the hint follows the bend range and the layer in view (D414)
        if (strips[0] != nullptr && strips[0]->value() != 0.0f)
            strips[0]->updateWords();
    }

    void KeysRow::paintStill(juce::Graphics& g)
    {
        paintPanel(g);
        // the strips' names, read upward, centred down the strips (.wlab)
        for (const auto& [x, words] : { std::pair { pitchLabelX, "PITCH" }, std::pair { modLabelX, "MOD" } })
        {
            const juce::Point<float> c { x + stripLabelWidth * 0.5f, stripHeight * 0.5f };
            juce::Graphics::ScopedSaveState s(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, c.x, c.y));
            letterCaps(g, stripFont(), skin().colours.dim, words, c.x - 100.0f, c.y, 200.0f, juce::Justification::centred);
        }
        g.setColour(skin().colours.keysGround);
        g.fillRoundedRectangle(groundArea, 4.0f);
        // The line over the player's keyboard (D192, D218), as far as its notes tell.
        // D431: the line as built, 3 high in the ground's top edge over the keys, in the orange of a held key; without
        // the words "Your keyboard" (there is no room for them under the hint line)
        const int low = model.keyboardLowKey(), high = low + model.keyboardKeySpan();
        if (model.keyboardKeys() > 0 && high >= shownStart && low <= shownStart + shownKeySpan)
        {
            auto& k = *keys;
            const auto first = k.getRectangleForKey(juce::jmax(low, shownStart));
            const auto last = k.getRectangleForKey(juce::jmin(high, shownStart + shownKeySpan));
            const float x0 = static_cast<float>(k.getX()) + first.getX(), x1 = static_cast<float>(k.getX()) + last.getRight();
            g.setColour(skin().colours.source.withAlpha(0.85f));
            g.fillRoundedRectangle(juce::Rectangle<float>(x0 + 1.0f, 0.0f, x1 - x0 - 2.0f, 3.0f), 1.5f);
        }
    }
}
