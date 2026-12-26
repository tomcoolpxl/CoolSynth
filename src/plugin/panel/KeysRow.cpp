#include "plugin/panel/KeysRow.h"

#include "interface/InterfaceModel.h"
#include "ui/kit/BarDraw.h"
#include "parameters/v3/PartParameters.h"

/*
    Layout: coolsynth-etched-window.html, state "Lid closed": the hint line (.hintline) 26 high, its words at 16 in
    from the edge (0.25.0, D604: "Hide the keys" at its right went to the bar's view switch); the keys (.keys) 1246 wide and 56 high on their dark
    ground, 12 above the frame's edge. Both sit 0.34 higher than the drawing's (see PlayStrip.cpp).
    0.25.1 (D618, D619): the designer's keys, 48 white keys from 108 to 1264, 56 high, 12 above the window's foot (no
    edge under them); the hint line's words 25 under the effects' foot, the keys 38 under it (his page). C0 to A6 since
    0.31.0 (the designer's point 10 of 21 December: one octave lower; C1 to A7 before).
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
        juce::Font stripFont() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.0f); } // .wlab
        // The keys (0.25.1, D618, D619): the designer's key bed, 11 after the strips from 108 to 1264 and 56 high, the
        // keys filling it, white keys 24.08 apart (his 24), 2 apart, the black ones 14 wide and 32.5 long
        const juce::Rectangle<float> groundArea { 108.0f, 0.0f, 1264.0f - 108.0f, 56.0f };
        constexpr int whiteKeys = 48;
        constexpr float whiteGap = 2.0f, blackWidth = 14.0f, blackLength = 32.5f;
        // C0 to A6 (0.31.0, the designer's point 10; C1 to A7 before): his 48 white keys from C0 beside the wheels to his
        // right edge (D619)
        constexpr int firstKey = 12, shownKeySpan = 81;
        // the octave's limits: the keys move by whole octaves, so the first key stays a C (C-1 to C2)
        constexpr int lastStart = (127 - shownKeySpan) / 12 * 12;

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

            /** The computer keys' letter on a key (0.9.5, the drawing's .kl): the silk face at 9.5, in the other key's
                colour, centred; a white key's baseline 9.5 over its foot, a black key's 7.5. */
            std::function<juce::String(int)> letterOf;
            void drawLetter(juce::Graphics& g, int note, juce::Rectangle<float> key, bool white) const
            {
                if (! letterOf)
                    return;
                const auto text = letterOf(note);
                if (text.isEmpty())
                    return;
                const auto font = kit::cssFont(kit::Face::labelBold, 9.5f);
                const float w = widthOf(font, text);
                letterOnBaseline(g, font, white ? skin.colours.blackKey : skin.colours.whiteKeyBottom, text, key.getCentreX() - w * 0.5f,
                                 key.getBottom() - (white ? 9.5f : 7.5f));
            }

            void paint(juce::Graphics& g) override
            {
                g.fillAll(skin.colours.keysGround);
                juce::MidiKeyboardComponent::paint(g);
            }

            void drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour) override
            {
                // .keys .w: 2 apart, a gradient from #fbfaf6 to #e6e2d8, 2 round at the bottom; 0.25.1: the gap at the
                // key's right, as the designer's keys stand from the bed's left
                const auto key = area.withTrimmedRight(whiteGap);
                juce::Path shape;
                shape.addRoundedRectangle(key.getX(), key.getY(), key.getWidth(), key.getHeight(), 2.0f, 2.0f, false, false, true, true);
                // held: in the sources' colour (WP29), a touch lighter at the top as before (D394)
                if (isDown)
                    g.setGradientFill(juce::ColourGradient(skin.colours.source.interpolatedWith(juce::Colours::white, 0.25f), 0.0f, key.getY(), skin.colours.source, 0.0f, key.getBottom(), false));
                else
                    g.setGradientFill(juce::ColourGradient(skin.colours.whiteKeyTop, 0.0f, key.getY(), skin.colours.whiteKeyBottom, 0.0f, key.getBottom(), false));
                g.fillPath(shape);
                if (isOver)
                    footLine(g, shape, key);
                drawLetter(g, note, key, true);
            }

            /** The key under the mouse (D394, look B): a thin orange line at its foot, inside it (inset 0 -3px 0 --gen). */
            void footLine(juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> key) const
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(shape);
                g.setColour(skin.colours.source);
                g.fillRect(key.withTop(key.getBottom() - 3.0f));
            }

            void drawBlackNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override
            {
                // .keys .k: #141416, 2 round at the bottom, 32 high
                // held (D394, look B): the panel's orange, plain; under the mouse the same foot line as a white key's
                juce::Path shape;
                shape.addRoundedRectangle(area.getX(), area.getY(), area.getWidth(), area.getHeight(), 2.0f, 2.0f, false, false, true, true);
                g.setColour(isDown ? skin.colours.source : skin.colours.blackKey);
                g.fillPath(shape);
                if (isOver)
                    footLine(g, shape, area);
                drawLetter(g, note, area, false);
            }

        private:
            const kit::Skin& skin;
        };
    }

    // 0.25.0 (D604): "Hide the keys" at the line's right went; the bar's view switch shows and hides the keys, and the
    // hint line stays when they hide

    /** The computer keys' group (0.9.5, D474; coolsynth-etched-094-picks.html .kgrp): items 16 apart on the hint line's
        middle; a lens 7 before its word (.lens, margin 2 and the item's gap 5), words 5 apart in an item; the words in
        the silk lettering, OCTAVE and VELOCITY dim, the rest in its ink; the values in the knobs' mono face at 10, in the
        ink. Ends at groupEnd. While the keys are off only KEYS shows, unlit. */
    class HintLine::KeysGroup final : public juce::Component
    {
    public:
        enum class Kind { keys, octave, down, up, velocity, hold };

        /** One item: a switch (KEYS, HOLD), the octave's reading with its two arrows over it, the velocity's reading. */
        class Item final : public juce::Component, public Clickable
        {
        public:
            Item(KeysGroup& g, Kind k) : group(g), kind(k)
            {
                const bool presses = kind == Kind::keys || kind == Kind::hold || kind == Kind::down || kind == Kind::up;
                setWantsKeyboardFocus(presses); // WP12: Tab reaches the switches and the arrows
                setMouseClickGrabsKeyboardFocus(false);
                if (presses)
                    setMouseCursor(juce::MouseCursor::PointingHandCursor);
            }

            void click() override { group.press(kind); }
            bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
            void mouseUp(const juce::MouseEvent& e) override
            {
                if ((kind == Kind::keys || kind == Kind::hold || kind == Kind::down || kind == Kind::up) && ! e.mods.isPopupMenu()
                    && getLocalBounds().contains(e.getPosition()))
                    click();
            }
            void paint(juce::Graphics& g) override { group.paintItem(g, *this); }

            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                if (kind == Kind::keys)
                    return focus::switchHandler(*this, [this] { return group.on(); }, [this] { click(); });
                if (kind == Kind::hold)
                    return focus::switchHandler(*this, [this] { return group.holdOn(); }, [this] { click(); });
                if (kind == Kind::down || kind == Kind::up)
                    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                        juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
            }

            KeysGroup& group;
            const Kind kind;
        };

        KeysGroup(HintLine& o, UiMap& map) : owner(o)
        {
            setInterceptsMouseClicks(false, true);
            for (auto k : { Kind::keys, Kind::octave, Kind::velocity, Kind::hold })
                items.push_back(std::make_unique<Item>(*this, k));
            // the arrows lie over the octave's reading, its children
            arrows[0] = std::make_unique<Item>(*this, Kind::down);
            arrows[1] = std::make_unique<Item>(*this, Kind::up);
            for (auto& it : items)
                addAndMakeVisible(*it);
            items[1]->addAndMakeVisible(*arrows[0]);
            items[1]->addAndMakeVisible(*arrows[1]);
            const auto noteName = [](int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 4); };
            map.add("keys.computer", *items[0], [this] { return juce::String("switch, ") + (on() ? "on" : "off") + " (the computer keys play the notes)"; });
            map.add("keys.octave", *items[1], [this, noteName] { return "display, " + noteName(low()) + " to " + noteName(low() + 17); });
            map.add("keys.octave.down", *arrows[0], [] { return juce::String("button, octave down"); });
            map.add("keys.octave.up", *arrows[1], [] { return juce::String("button, octave up"); });
            map.add("keys.velocity", *items[2], [this] { return "display, " + juce::String(velocity()); });
            map.add("keys.hold", *items[3], [this] { return juce::String("switch, ") + (holdOn() ? "on" : "off"); });
            refresh();
        }

        [[nodiscard]] bool on() const { return owner.typing.on && owner.typing.on(); }
        [[nodiscard]] bool holdOn() const { return owner.typing.hold && owner.typing.hold(); }
        [[nodiscard]] int low() const { return owner.typing.lowNote ? owner.typing.lowNote() : 60; }
        [[nodiscard]] int velocity() const { return owner.typing.velocity ? owner.typing.velocity() : 100; }
        [[nodiscard]] juce::String keyLetter(int place, const char* fallback) const
        {
            const auto l = owner.typing.letter ? owner.typing.letter(place) : juce::String();
            return l.isNotEmpty() ? l : juce::String(fallback);
        }

        void press(Kind k)
        {
            const auto& t = owner.typing;
            if (k == Kind::keys && t.toggle) t.toggle();
            else if (k == Kind::hold && t.toggleHold) t.toggleHold();
            else if (k == Kind::down && t.octaveDown) t.octaveDown();
            else if (k == Kind::up && t.octaveUp) t.octaveUp();
            refresh();
        }

        static juce::Font silk() { return type::silk(); }
        static juce::Font value() { return kit::cssFont(kit::Face::mono, 10.0f); } // .kv
        static constexpr float lensRoom = 7.0f + 7.0f, wordGap = 5.0f, itemGap = 16.0f, middle = 13.0f;

        /** Each item's width, the widest values held (C4 is any octave's, 127 the widest velocity in the mono face). */
        [[nodiscard]] std::array<float, 4> widths() const
        {
            const auto w = [](const juce::String& s) { return widthOf(silk(), s); };
            const float arrow = juce::jmax(w(juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9"))), w(juce::String(juce::CharPointer_UTF8("\xe2\x80\xba"))));
            return { lensRoom + w("Keys"),
                     w("Octave") + wordGap + arrow + wordGap + widthOf(value(), "C4") + wordGap + arrow,
                     w("Velocity") + wordGap + widthOf(value(), "127"),
                     lensRoom + w("Hold") };
        }
        [[nodiscard]] float fullWidth() const
        {
            const auto ws = widths();
            return ws[0] + ws[1] + ws[2] + ws[3] + 3.0f * itemGap;
        }

        /** Laid out from the group's left; the items as wide as their words, the whole group's height. */
        void layOut()
        {
            const auto ws = widths();
            float x = 0.0f;
            for (std::size_t i = 0; i < items.size(); ++i)
            {
                items[i]->setBounds(juce::Rectangle<float>(x, 0.0f, ws[i], static_cast<float>(HintLine::height)).getSmallestIntegerContainer());
                x += ws[i] + itemGap;
            }
            // the arrows over ‹ and ›, in the octave item
            const float o = widthOf(silk(), "Octave") + wordGap, arrow = (ws[1] - o - widthOf(value(), "C4") - 2.0f * wordGap) * 0.5f;
            arrows[0]->setBounds(juce::Rectangle<float>(o - 2.0f, 0.0f, arrow + 4.0f, static_cast<float>(HintLine::height)).getSmallestIntegerContainer());
            arrows[1]->setBounds(juce::Rectangle<float>(ws[1] - arrow - 2.0f, 0.0f, arrow + 4.0f, static_cast<float>(HintLine::height)).getSmallestIntegerContainer());
            refresh();
        }

        /** Words, hints and which items show, from the state now. */
        void refresh()
        {
            const bool keysOn = on();
            for (std::size_t i = 1; i < items.size(); ++i)
                items[i]->setVisible(keysOn);
            const auto noteName = [](int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 4); };
            const auto span = noteName(low()) + " to " + noteName(low() + 17);
            const auto zx = keyLetter(0x2C, "Z") + ": down" + dot + keyLetter(0x2D, "X") + ": up";
            const juce::String lt(juce::CharPointer_UTF8("\xe2\x80\xb9 \xe2\x80\xba"));
            set(*items[0], "Keys", keysOn ? "Keys: the computer keys play the notes" + dot + "click: off"
                                          : "Keys: off" + dot + "click: play the notes on the computer keys");
            set(*items[1], "Octave " + span, "Octave: " + span + " on the computer keys" + dot + zx + dot + "click " + lt);
            set(*arrows[0], "Octave down", "Octave down: " + noteName(low() - 12) + " to " + noteName(low() + 5) + dot + keyLetter(0x2C, "Z") + dot + "click");
            set(*arrows[1], "Octave up", "Octave up: " + noteName(low() + 12) + " to " + noteName(low() + 29) + dot + keyLetter(0x2D, "X") + dot + "click");
            set(*items[2], "Velocity " + juce::String(velocity()),
                "Velocity: " + juce::String(velocity()) + " for the computer keys" + dot + keyLetter(0x2E, "C") + ": softer" + dot + keyLetter(0x2F, "V") + ": louder");
            set(*items[3], "Hold", holdOn() ? "Hold: on, the notes keep sounding" + dot + "Space" + dot + "click: off"
                                            : "Hold: the notes keep sounding until Hold is off" + dot + "Space" + dot + "click");
            for (auto& it : items)
                it->repaint();
        }

        void paintItem(juce::Graphics& g, Item& it) const
        {
            const auto& skin = owner.skin();
            const auto f = silk();
            const float baseline = middle - f.getHeight() * 0.5f + f.getAscent(); // the words', lettered on the same middle
            switch (it.kind)
            {
                case Kind::keys:
                case Kind::hold:
                {
                    const bool lit = it.kind == Kind::keys ? on() : holdOn();
                    kit::drawLens(g, skin, { 3.5f, middle }, lit);
                    letter(g, f, skin.colours.topInk, it.kind == Kind::keys ? "Keys" : "Hold", lensRoom, middle);
                    break;
                }
                case Kind::octave:
                {
                    float x = 0.0f;
                    letter(g, f, skin.colours.topDim, "Octave", x, middle);
                    x += widthOf(f, "Octave") + wordGap;
                    const juce::String left(juce::CharPointer_UTF8("\xe2\x80\xb9")), right(juce::CharPointer_UTF8("\xe2\x80\xba"));
                    letter(g, f, skin.colours.topInk, left, x, middle);
                    const float arrow = juce::jmax(widthOf(f, left), widthOf(f, right));
                    x += arrow + wordGap;
                    letterOnBaseline(g, value(), skin.colours.topInk, juce::MidiMessage::getMidiNoteName(low(), true, true, 4), x, baseline);
                    x += widthOf(value(), "C4") + wordGap;
                    letter(g, f, skin.colours.topInk, right, x, middle);
                    break;
                }
                case Kind::velocity:
                    letter(g, f, skin.colours.topDim, "Velocity", 0.0f, middle);
                    letterOnBaseline(g, value(), skin.colours.topInk, juce::String(velocity()), widthOf(f, "Velocity") + wordGap, baseline);
                    break;
                case Kind::down:
                case Kind::up:
                    break; // drawn by the octave's item under it
            }
        }

        /** The state as last drawn, so a frame repaints only on a change. */
        [[nodiscard]] juce::String stateNow() const
        {
            return juce::String(on() ? 1 : 0) + "|" + juce::String(holdOn() ? 1 : 0) + "|" + juce::String(low()) + "|" + juce::String(velocity())
                   + "|" + keyLetter(0x2C, "Z") + keyLetter(0x2D, "X") + keyLetter(0x2E, "C") + keyLetter(0x2F, "V");
        }
        juce::String seen;

    private:
        static void set(juce::Component& c, const juce::String& title, const juce::String& help)
        {
            if (c.getTitle() != title)
                c.setTitle(title);
            if (c.getHelpText() != help)
                c.setHelpText(help);
        }

        HintLine& owner;
        std::vector<std::unique_ptr<Item>> items;
        std::array<std::unique_ptr<Item>, 2> arrows;
    };

    /** The notice's Undo button (after 0.11.0, q13 A): the top bar's button ground and ink on the dark band, 20 high;
        since 0.17.0 (WP41) the designer's top bar button, 6 round, no edge. */
    class HintLine::UndoButton final : public juce::Component, public Clickable
    {
    public:
        explicit UndoButton(HintLine& o) : owner(o)
        {
            setWantsKeyboardFocus(true); // reached by Tab while it shows; it never takes the keys by itself
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setTitle("Undo");
        }

        void click() override
        {
            if (owner.onUndo)
                owner.onUndo();
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const auto area = getLocalBounds().toFloat();
            kit::noteDrawn("undo button", area, "Undo");
            g.setColour(p.topButton); // WP41: the designer's top bar button, 6 round, no edge
            g.fillRoundedRectangle(area, 6.0f);
            const auto font = type::cap();
            letter(g, font, p.topInk, "Undo", (area.getWidth() - widthOf(font, "Undo")) * 0.5f, area.getCentreY());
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

    private:
        HintLine& owner;
    };

    /** The pop-up hints' switch (0.35.0, D665, D672; the drawing's .hm-q): the top bar's dark button ground, 20 square
        and 5 round, "?" 11 bold in its light ink while on (#dfe7eb) and its dim (#9fb0ba) while off; its lamp 4 across
        2 in from the top right, the title bar's cyan-white with its glow while on, the dim dot while off. */
    class HintLine::PopupsButton final : public juce::Component, public Clickable
    {
    public:
        explicit PopupsButton(HintLine& o) : owner(o)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setTitle("Pop-up hints");
        }

        [[nodiscard]] bool on() const { return owner.popupsOn && owner.popupsOn(); }

        void click() override
        {
            if (owner.togglePopups)
                owner.togglePopups();
            owner.poll();
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        void paint(juce::Graphics& g) override
        {
            const bool lit = on();
            const auto area = getLocalBounds().toFloat();
            kit::noteDrawn("popups button", area, lit ? "on" : "off");
            g.setColour(owner.skin().colours.topButton);
            g.fillRoundedRectangle(area, 5.0f);
            const auto font = kit::cssFont(kit::Face::labelBold, 11.0f);
            letterCaps(g, font, lit ? juce::Colour(0xffdfe7eb) : juce::Colour(0xff9fb0ba), "?", 0.0f, area.getCentreY(), area.getWidth(),
                       juce::Justification::centred);
            const auto dot = juce::Rectangle<float>(area.getRight() - 6.0f, 2.0f, 4.0f, 4.0f);
            if (lit)
            {
                juce::Path round;
                round.addEllipse(dot);
                kit::drawPathShadow(g, kit::bar::colour::navLamp(true).withAlpha(0.7f), 3, round);
            }
            g.setColour(kit::bar::colour::navLamp(lit));
            g.fillEllipse(dot);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return focus::switchHandler(*this, [this] { return on(); }, [this] { click(); });
        }

    private:
        HintLine& owner;
    };

    juce::Component& HintLine::popupsButton() noexcept { return *popups; }

    HintLine::HintLine(Context c, UiMap& names)
        : Section(std::move(c)), map(names),
          line(repaints(), [this] { return says(); },
               [this](juce::Graphics& g, const juce::String& text)
               {
                   // D431: a notice (a control learned, a sound that replaced both layers) in the lettering's own
                   // colour, the rest in the drawing's dim
                   // its first ink on the panel's left line, 17, as the logo's and the labels' (D406)
                   // a notice that offers Undo: its words without the ending, cut (never the button) to leave the button
                   // and its gap their room
                   const bool offers = notice.isNotEmpty() && undoNotice::offers(text);
                   const auto words = offers ? fitted(undoNotice::wordsOf(text), type::hint(), room() - undoGap - undoWidth())
                                             : fitted(text, type::hint(), room());
                   letter(g, type::hint(), notice.isNotEmpty() || loading.isNotEmpty() ? skin().colours.topInk : skin().colours.topDim, words,
                          -inkLeftOf(type::hint(), words), hintMiddle, room());
               })
    {
        // 0.25.0 (D604): the words' room to the panel's right line, 1263, with no fold after them; 0.35.0: to the "?"
        // and its gap
        line.setBounds(17, 0, juce::roundToInt(groupEnd) - 17, height);
        addAndMakeVisible(line);
        popups = std::make_unique<PopupsButton>(*this);
        popups->setBounds(juce::Rectangle<float>(lineEnd - popupsSize, (static_cast<float>(height) - popupsSize) * 0.5f, popupsSize, popupsSize).toNearestInt());
        addAndMakeVisible(*popups);
        map.add("hint.popups", *popups, [this] { return juce::String("switch, ") + (popups->on() ? "on" : "off") + " (pop-up hints at the pointer)"; });
        group = std::make_unique<KeysGroup>(*this, map);
        addChildComponent(*group);
        undo = std::make_unique<UndoButton>(*this);
        addChildComponent(*undo);
        map.add("hintLine", *this);
        map.add("hint", line, [this] { return "display, " + line.text(); });
        map.add("hint.undo", *undo, [this]
        {
            return "button, Undo (the top bar's Undo, one step: " + undoNotice::wordsOf(notice) + "), " + juce::String(undoSecondsLeft()) + " s left";
        });
        line.refresh();
    }

    HintLine::~HintLine() = default;

    void HintLine::setTyping(Typing t)
    {
        typing = std::move(t);
        group->seen = {};
        poll();
    }

    float HintLine::groupLeft() const
    {
        return groupShown ? groupEnd - std::ceil(group->fullWidth()) : groupEnd + 8.0f; // 0.35.0: the "?" after them
    }

    void HintLine::placeLine()
    {
        // the hint words' room ends 8 before the group, else at the panel's right line (0.25.0)
        const float left = groupLeft();
        line.setBounds(17, 0, juce::roundToInt(left - 8.0f - 17.0f), height);
        if (groupShown)
        {
            group->setBounds(juce::roundToInt(left), 0, juce::roundToInt(groupEnd - left), height);
            group->layOut();
        }
        line.refresh();
        placeUndo(); // its words' room moved
    }

    void HintLine::setHover(const juce::String& text)
    {
        hover = text;
        line.refresh();
    }

    void HintLine::setNotice(const juce::String& text, int milliseconds, bool important, bool said)
    {
        // a notice that offers Undo stands 8 s with its button (q13 A), from the undo history as it is now
        const bool offers = undoNotice::offers(text);
        if (offers)
        {
            milliseconds = undoMilliseconds;
            undoMark = undoRevision ? undoRevision() : 0;
            movesMark = settingMoves ? settingMoves() : 0;
        }
        notice = text;
        noticeRefusal = important;
        noticeLength = milliseconds;
        noticeUntil = text.isNotEmpty() && milliseconds > 0 ? now() + static_cast<juce::uint32>(milliseconds) : 0;
        noticeUnseen = noticeUntil != 0;
        line.refresh();
        placeUndo();
        // said to a screen reader without the ending, as a live notice: "Cleared A · Ladder: 2 modulations removed. Undo
        // available"
        if (text.isNotEmpty() && said && onNotice)
            onNotice(offers ? undoNotice::wordsOf(text) + ". Undo available" : text, important);
    }

    float HintLine::undoWidth() { return screen::buttonWidth("Undo"); } // WP41: from Inter, 12 each side

    bool HintLine::undoShown() const { return undo != nullptr && undo->isVisible(); }

    int HintLine::undoSecondsLeft() const
    {
        if (! undoShown() || noticeUntil == 0)
            return 0;
        const auto left = static_cast<juce::int32>(noticeUntil - now());
        return left <= 0 ? 0 : (left + 999) / 1000;
    }

    bool HintLine::endUndo()
    {
        if (notice.isEmpty() || ! undoNotice::offers(notice))
            return false;
        setNotice({}, 0);
        return true;
    }

    juce::Component& HintLine::undoButton() noexcept { return *undo; }

    void HintLine::placeUndo()
    {
        if (undo == nullptr)
            return;
        const bool show = notice.isNotEmpty() && undoNotice::offers(notice);
        if (show)
        {
            // 12 after the words as lettered, on the line's middle
            const auto words = fitted(undoNotice::wordsOf(notice), type::hint(), room() - undoGap - undoWidth());
            const float x = static_cast<float>(line.getX()) + std::ceil(widthOf(type::hint(), words) - inkLeftOf(type::hint(), words)) + undoGap;
            undo->setBounds(juce::Rectangle<float>(x, (static_cast<float>(height) - undoHeight) * 0.5f, undoWidth(), undoHeight).toNearestInt());
            undo->setTitle("Undo " + undoNotice::wordsOf(notice));
        }
        if (show != undo->isVisible())
        {
            // the keys stay where they are: a button that goes while it has them hands them back to the board
            if (! show && undo->hasKeyboardFocus(false) && getParentComponent() != nullptr)
                getParentComponent()->grabKeyboardFocus();
            undo->setVisible(show);
        }
        undo->repaint();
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

    juce::String HintLine::saysWhat() const
    {
        if (undoShown())
            return "a notice; Undo button shown, " + juce::String(undoSecondsLeft()) + " s left";
        if (notice.isNotEmpty())
            return juce::String(noticeRefusal ? "a refusal" : "a notice")
                   + (noticeLength > 0 ? " for " + juce::String(noticeLength / 1000.0, noticeLength % 1000 == 0 ? 0 : 1) + " s" : juce::String(", until replaced"));
        if (loading.isNotEmpty())
            return "loading";
        return hover.isNotEmpty() ? "the pointer's words" : "resting";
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
        // The "mod:" list first: its first sources, then how many more; a macro's "moves" list (U8) as well, whose every
        // target has one dot of its own ("A · P2 Ladder Cutoff +40 %"), so its end is the dot after the last one's
        auto mod = juce::String("mod: ");
        int at = -1;
        bool targets = false;
        for (const auto& list : { juce::String("mod: "), juce::String("moves ") })
        {
            if (words.startsWith(list))
                at = 0;
            else if (const int i = words.indexOf(dot + list); i >= 0)
                at = i + dot.length();
            if (at >= 0)
            {
                mod = list;
                targets = list == "moves ";
                break;
            }
        }
        if (at >= 0)
        {
            const int from = at + mod.length();
            int end = words.indexOf(from, dot);
            if (targets) // past each target's own dot: the list ends at the next dot that follows no ", "
            {
                int entry = from;
                end = -1;
                for (int own = words.indexOf(entry, dot); own >= 0; own = words.indexOf(entry, dot))
                {
                    const int after = own + dot.length();
                    const int comma = words.indexOf(after, ", "), next = words.indexOf(after, dot);
                    if (comma >= 0 && (next < 0 || comma < next))
                    {
                        entry = comma + 2;
                        continue;
                    }
                    end = next;
                    break;
                }
            }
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
        // A timed notice stands its whole time from the first frame that shows it, not from the moment it was set: a
        // frame held up by heavy work (a slow machine, a first layout) must not use up its time before anyone sees it
        // (0.23.0's sound runs: a socket's 5 s words gone by the next frame on a slow runner).
        if (noticeUnseen)
        {
            noticeUnseen = false;
            if (noticeUntil != 0)
                noticeUntil = juce::jmax(noticeUntil, now() + static_cast<juce::uint32>(juce::jmax(0, noticeLength)));
        }
        if (undoShown())
        {
            // the pointer on the button keeps it a second past where it leaves; a new undo step (a knob turned, a load,
            // an undo) is the player's next action and ends it, and so does any setting moved, by the host's automation
            // or a controller too, which makes no undo step (0.12.2)
            if (undo->isMouseOver(true))
                noticeUntil = juce::jmax(noticeUntil, now() + 1000u);
            else if ((undoRevision && undoRevision() != undoMark) || (settingMoves && settingMoves() != movesMark))
                (void) endUndo();
        }
        if (noticeUntil != 0 && static_cast<juce::int32>(now() - noticeUntil) >= 0)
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
        // 0.35.0: the pop-up hints' switch, its lamp and its words followed
        if (const int lit = popups->on() ? 1 : 0; lit != popupsSeen)
        {
            popupsSeen = lit;
            popups->setHelpText(lit != 0 ? "Pop-up hints: on" + dot + "click: off" : "Pop-up hints: off" + dot + "click: on");
            popups->repaint();
        }
        // the computer keys' group: shown in the app, its words followed
        const bool show = typing.shown && typing.shown();
        if (show != groupShown)
        {
            groupShown = show;
            group->setVisible(show);
            placeLine();
        }
        if (groupShown)
            if (auto now = group->stateNow(); now != group->seen)
            {
                group->seen = std::move(now);
                group->refresh();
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

    void KeysRow::Strip::follow(float v)
    {
        if (isMouseButtonDown())
            return; // the player's hand has it
        v = pitch ? juce::jlimit(-1.0f, 1.0f, v) : juce::jlimit(0.0f, 1.0f, v);
        if (v == shown)
            return;
        shown = v;
        updateWords();
        owner.repaints().ask(*this);
    }

    int KeysRow::Strip::bendValue() const noexcept { return bendOf(shown); }

    int KeysRow::bendOf(float shown) noexcept { return juce::jlimit(0, 16383, 8192 + juce::roundToInt(shown * 8191.0f)); }

    juce::String KeysRow::wheelWords(bool pitch, float shown, float bendRange)
    {
        // the bend in semitones as the engine bends (the MIDI value from the middle over 8192, times the range), one decimal
        if (! pitch)
            return "Mod wheel: " + juce::String(juce::roundToInt(shown * 100.0f)) + " %";
        const float semitones = static_cast<float>(bendOf(shown) - 8192) / 8192.0f * bendRange;
        const auto tenths = juce::roundToInt(semitones * 10.0f);
        return "Pitch bend: " + (tenths == 0 ? juce::String("0") : (tenths > 0 ? "+" : "") + juce::String(static_cast<float>(tenths) / 10.0f, 1) + " st");
    }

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
        // 0.25.0 (the owner, 2026-12-19): the wheels look the same in both looks, the keys' strip being dark in both:
        // Ice's well (Fresh's was hardly seen on the dark strip), Fresh's handle; only the mod wheel's fill keeps the
        // sound's colour of the look shown
        const auto& skin = owner.skin();
        static const kit::Palette dark = kit::fresh();
        static const kit::Palette light = kit::ice();
        const auto area = getLocalBounds().toFloat();
        kit::drawWell(g, skin, area, 4.0f, light.screen);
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
        g.setColour(dark.capEdge);
        g.fillRoundedRectangle(grip.expanded(1.0f), 3.0f);
        g.setColour(dark.capInk);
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
        const auto words = wheelWords(pitch, shown, pitch && owner.bendRange ? owner.bendRange() : 2.0f);
        if (words != getHelpText())
            setHelpText(words);
    }

    /** The zone lines (0.10.1, WP30 bundle 4): in the 7 under the keys, over the keys' ground's width; drawn from
        KeysRow::zoneLines() in the ink of the band they lie on (Fresh's ink, Ice's top bar ink). */
    class KeysRow::Zones final : public juce::Component
    {
    public:
        explicit Zones(KeysRow& o) : owner(o)
        {
            setInterceptsMouseClicks(false, false);
            setTitle("Zone lines");
        }

        static juce::Font font() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.0f); } // the drawing's '700 8px ASC'

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const float x0 = static_cast<float>(getX());
            for (const auto& line : owner.zoneLines())
            {
                letterCaps(g, font(), p.topInk, line.letter, line.letterX - x0, 3.5f);
                g.setColour(p.topInk);
                g.fillRoundedRectangle(juce::Rectangle<float>(line.left - x0, 2.5f, line.right - line.left, 2.0f), 1.0f);
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
        }

    private:
        KeysRow& owner;
    };

    float KeysRow::keyLeft(int note) const
    {
        auto& k = static_cast<juce::MidiKeyboardComponent&>(*keys);
        return static_cast<float>(k.getX()) + k.getRectangleForKey(note).getX();
    }

    int KeysRow::splitNote() const
    {
        namespace pv3 = coolsynth::parameters::v3;
        if (model.wholeValueOf(pv3::partModeParameterId, 0) != 1) // PartMode::split
            return -1;
        const auto lowOf = [this](pv3::Part part) { return model.wholeValueOf(pv3::mixParameterId(part, "keyLow"), 0); };
        return std::max(lowOf(pv3::Part::a), lowOf(pv3::Part::b));
    }

    std::vector<KeysRow::ZoneLine> KeysRow::zoneLines() const
    {
        namespace pv3 = coolsynth::parameters::v3;
        std::vector<ZoneLine> lines;
        if (splitNote() < 0)
            return lines;
        // WP30: A from the keys' left to the split, B from the split to the right, 2 short of the line between them; a
        // layer's own range as set, so a gap or an overlap shows as it is
        const int first = shownStart, last = shownStart + shownKeySpan;
        for (const auto part : { pv3::Part::a, pv3::Part::b })
        {
            const auto plain = [this, part](const char* field, int otherwise) { return model.wholeValueOf(pv3::mixParameterId(part, field), otherwise); };
            ZoneLine line;
            line.letter = part == pv3::Part::a ? "A" : "B";
            line.low = plain("keyLow", 0);
            line.high = plain("keyHigh", 127);
            if (line.high < line.low || line.high < first || line.low > last)
                continue; // none of its keys in view
            line.letterX = line.low <= first ? groundArea.getX() : keyLeft(line.low) + 2.0f;
            line.left = line.letterX + std::ceil(widthOf(Zones::font(), line.letter)) + 1.0f + 3.0f;
            line.right = line.high >= last ? groundArea.getRight() : keyLeft(line.high + 1) - 2.0f;
            if (line.right > line.left)
                lines.push_back(line);
        }
        return lines;
    }
    KeysRow::KeysRow(Context c, juce::MidiKeyboardState& state, coolsynth::ui::InterfaceModel& m, UiMap& names,
                     std::function<void(const juce::MidiMessage&)> send, std::function<float()> range)
        : Section(std::move(c)), model(m), map(names), keyState(state), bendRange(std::move(range))
    {
        auto flat = std::make_unique<FlatKeyboard>(state, skin());
        flat->setWantsKeyboardFocus(false);
        flat->setMouseClickGrabsKeyboardFocus(false);
        flat->setScrollButtonsVisible(false);
        flat->setAvailableRange(firstKey, firstKey + shownKeySpan);
        // the keys fill their ground (0.25.1: the designer's keys 56 high on a bed of 56)
        const auto keysArea = groundArea;
        flat->setBounds(keysArea.toNearestInt());
        flat->setKeyWidth(keysArea.getWidth() / static_cast<float>(whiteKeys));
        flat->setBlackNoteLengthProportion(blackLength / keysArea.getHeight());
        flat->setBlackNoteWidthProportion(blackWidth / (keysArea.getWidth() / static_cast<float>(whiteKeys)));
        flat->setTitle("Keys");
        flat->setAccessible(false); // WP12: a blind player plays from a controller or the DAW
        // 0.22.0 (U9): JUCE's keyboard takes the velocity from how far down the key is clicked; the hint says so
        flat->setHelpText("Keys" + dot + "click: play" + dot + "lower on a key: louder");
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
        zones = std::make_unique<Zones>(*this);
        zones->setBounds(juce::Rectangle<float>(groundArea.getX(), groundArea.getBottom(), groundArea.getWidth(), 7.0f).toNearestInt());
        addChildComponent(*zones);
        map.add("keys.zones", *zones, [this]
        {
            const auto lines = zoneLines();
            if (lines.empty())
                return juce::String("display, no zone lines (Split off)");
            juce::StringArray each;
            for (const auto& line : lines)
                each.add(line.letter + " " + juce::MidiMessage::getMidiNoteName(line.low, true, true, 4) + " to "
                         + juce::MidiMessage::getMidiNoteName(line.high, true, true, 4));
            return "display, zone lines " + each.joinIntoString(", ") + "; split at "
                   + juce::MidiMessage::getMidiNoteName(splitNote(), true, true, 4);
        });
        poll();
    }

    KeysRow::~KeysRow() = default;

    juce::Component& KeysRow::keyboard() noexcept { return *keys; }

    void KeysRow::setLetters(std::function<juce::String(int)> letterOfNote)
    {
        letters = std::move(letterOfNote);
        static_cast<FlatKeyboard*>(keys.get())->letterOf = [this](int note) { return letterOnKey(note); };
        lettersShown = "-";
        poll();
    }

    juce::String KeysRow::letterOnKey(int note) const
    {
        if (! letters || note < shownStart || note > shownStart + shownKeySpan)
            return {};
        return letters(note);
    }

    juce::String KeysRow::says() const
    {
        juce::String text = juce::MidiMessage::getMidiNoteName(shownStart, true, true, 4) + " to "
                            + juce::MidiMessage::getMidiNoteName(shownStart + shownKeySpan, true, true, 4);
        if (model.keyboardKeys() > 0)
            text << "; the line over your keyboard's " << model.keyboardKeys() << " keys: "
                 << juce::MidiMessage::getMidiNoteName(model.keyboardLowKey(), true, true, 4) << " to "
                 << juce::MidiMessage::getMidiNoteName(model.keyboardLowKey() + model.keyboardKeySpan(), true, true, 4);
        // the keys lit now (0.9.7): the notes played in, as the keys show them
        juce::StringArray lit;
        for (int n = 0; n < 128; ++n)
            if (keyState.isNoteOnForChannels(0xffff, n))
                lit.add(juce::MidiMessage::getMidiNoteName(n, true, true, 4));
        text << "; lit: " << (lit.isEmpty() ? juce::String("none") : lit.joinIntoString(" "));
        return text;
    }

    int KeysRow::shownSpan() noexcept { return shownKeySpan; }

    int KeysRow::firstShown(const coolsynth::ui::InterfaceModel& model)
    {
        // C0 to A6 (0.31.0; C1 to A7 from 0.25.1). Without a MiniLab the octave shifts them; with one they move, by whole octaves, only as far
        // as needed to keep its 25 keys in sight (the old panel's D192); the first key a C, from C-1 to C2
        int start = juce::jlimit(0, lastStart, firstKey + 12 * model.octaveShift());
        if (model.hardwareConnected())
        {
            const int low = model.keyboardLowKey(), high = low + model.keyboardKeySpan();
            start = firstKey;
            while (high > start + shownKeySpan && start + 12 <= lastStart)
                start += 12;
            while (low < start && start >= 12)
                start -= 12;
        }
        return start;
    }

    void KeysRow::poll()
    {
        const int start = firstShown(model);
        if (start != shownStart)
        {
            shownStart = start;
            keys->setAvailableRange(start, start + shownKeySpan);
            keys->setKeyWidth(static_cast<float>(keys->getWidth()) / static_cast<float>(whiteKeys));
            remake();
        }
        if (model.keyboardLowKey() != shownLow || model.keyboardKeys() != shownKeys)
        {
            shownLow = model.keyboardLowKey();
            shownKeys = model.keyboardKeys();
            remake();
        }
        // the computer keys' letters (0.9.5): drawn again when they move or change
        if (letters)
        {
            juce::String now;
            for (int n = shownStart; n <= shownStart + shownKeySpan; ++n)
                if (const auto l = letters(n); l.isNotEmpty())
                    now << n << l << ' ';
            if (now != lettersShown)
            {
                lettersShown = now;
                keys->repaint();
            }
        }
        // the zone lines (WP30 bundle 4): drawn again when Split or a layer's keys change, or the keys move
        if (zones != nullptr)
        {
            juce::String now;
            for (const auto& line : zoneLines())
                now << line.letter << line.letterX << ' ' << line.left << ' ' << line.right << ';';
            if (now != zonesShown)
            {
                zonesShown = now;
                zones->setVisible(now.isNotEmpty());
                zones->repaint();
            }
        }
        // a keyboard's wheels: the strips follow each new move (0.9.5, TODO 41)
        if (wheels && strips[0] != nullptr && strips[1] != nullptr)
        {
            const auto w = wheels();
            if (w[2] != bendsSeen)
            {
                bendsSeen = w[2];
                if (w[0] >= 0)
                    strips[0]->follow(static_cast<float>(w[0] - 8192) / (w[0] >= 8192 ? 8191.0f : 8192.0f));
            }
            if (w[3] != modsSeen)
            {
                modsSeen = w[3];
                if (w[1] >= 0)
                    strips[1]->follow(static_cast<float>(w[1]) / 127.0f);
            }
        }
        // while bent, the hint follows the bend range and the layer in view (D414)
        if (strips[0] != nullptr && strips[0]->value() != 0.0f)
            strips[0]->updateWords();
    }

    void KeysRow::paintStill(juce::Graphics& g)
    {
        paintPanel(g);
        // the strips' names, read upward, centred down the strips (.wlab); 0.25.0 (the owner, 2026-12-19): in Fresh's
        // colour in both looks, as the wheels
        static const kit::Palette dark = kit::fresh();
        for (const auto& [x, words] : { std::pair { pitchLabelX, "Pitch" }, std::pair { modLabelX, "Mod" } })
        {
            const juce::Point<float> c { x + stripLabelWidth * 0.5f, stripHeight * 0.5f };
            juce::Graphics::ScopedSaveState s(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, c.x, c.y));
            letterCaps(g, stripFont(), dark.dim, words, c.x - 100.0f, c.y, 200.0f, juce::Justification::centred);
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
