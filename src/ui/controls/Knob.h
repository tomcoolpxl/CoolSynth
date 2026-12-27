#pragma once

#include <optional>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/Binding.h"
#include "interface/ControlRules.h"
#include "ui/controls/FocusOutline.h"
#include "ui/controls/Repaints.h"
#include "ui/controls/SettingValue.h"
#include "ui/kit/Draw.h"

namespace coolsynth::ui { class InterfaceModel; }

/*
    The knob (D375, WP04): a real component that paints only what moves, with the kit's drawKnobMoving (the value
    band, its rings, the pointer) and its number. Its still part (tick marks, pale line, shadow, body) and its name
    are drawn by its section into the section's kept image.

    The mouse: drag up and down, 180 design pixels for the whole range, 800 with Shift; a double-click resets it,
    anywhere on it (WP15 bundle 6, as Vital, Surge XT, Phase Plant and Bitwig); Ctrl-click (Cmd-click on a Mac, as
    Bitwig) opens a small text box on its number, as Return and the menu's Enter value… do (Return sets, Escape
    leaves; a text that says no value is refused with words and the box stays open); the wheel nudges by a fiftieth.
    All of it goes through InterfaceModel's gestures, so a drag is one undo step. It repaints straight from its mouse
    events, and from a frame only when its Binding says the value changed. Message thread.
*/
namespace coolsynth::controls
{
    /** A control the one knob menu serves (WP11, D448): a knob, and since WP15 bundle 6 the lid's Balance, Detune and
        Spread. Its setting, its reset (the double-click's), its typing (Enter value…) and the name a MIDI learn shows. */
    class SettingControl
    {
    public:
        virtual ~SettingControl() = default;
        [[nodiscard]] virtual juce::RangedAudioParameter* parameter() const noexcept = 0;
        virtual void reset() = 0;
        [[nodiscard]] virtual bool canType() const noexcept = 0;
        virtual void startTyping() = 0;
        /** `text` typed into its box and Return pressed, as Enter value… then the keys (the MCP's click with a choice):
            true when it set the value; refused, false, the box left open and the words on the hint line. */
        virtual bool typeValue(const juce::String& text) = 0;
        [[nodiscard]] virtual juce::String settingName() const = 0;
    };

    class Knob final : public juce::Component, public HasFocusOutline, public SettingControl
    {
    public:
        /** size: 58 on the Play strip's macro strip, 44 elsewhere (the drawing's knob(s, ...)); 18 the small knob of a
            very narrow effect card, 18 by 18 with no name or number (WP06 effects row: no typed value, no rings). */
        Knob(const coolsynth::kit::Skin& skin, coolsynth::ui::InterfaceModel& model, Repaints& repaints, float size, bool macro);
        ~Knob() override;

        /** The setting it shows, or none: a knob without a setting is drawn faint and does nothing. */
        void bind(juce::RangedAudioParameter* parameter);
        [[nodiscard]] juce::RangedAudioParameter* parameter() const noexcept override { return binding.parameter; }
        [[nodiscard]] juce::String settingName() const override { return name; }

        /** Reads its parameter (a frame, after the parameter epoch moved); repaints when the value changed. */
        bool refresh();
        /** The live dot (WP08, D382): the value the engine really uses, 0 to 1 of its travel, or none. Shown only where it
            differs from the knob's own by more than a pixel of travel (the user's pick, D387); a small knob's too (D431).
            True, with a repaint, when the dot came, went or moved by half a pixel or more. */
        bool setLive(std::optional<float> live);
        [[nodiscard]] std::optional<float> liveShown() const noexcept { return shownLive; }
        /** Sets it from outside as a drag would, one undo step (the MCP's click with a value, a typed value). */
        void setFromOutside(float normalised);
        /** A typed value, read as the parameter shows its values; a bare number on a percentage is a percentage. A text
            that says no value ("abc", a name the setting never shows) sets nothing: false, and the hint line says so
            (refusalOf, WP15 bundle 6). */
        bool setTypedText(const juce::String& text);
        /** A typed text's place on `p`'s travel (0 to 1), as a knob reads it: a bare number on a setting shown in per
            cent is a percentage; none when it says no value: neither a number (with its unit, "off", "-inf") nor a
            text the setting shows somewhere on its travel (WP15 bundle 6). */
        [[nodiscard]] static std::optional<float> valueOfTyped(juce::RangedAudioParameter& p, const juce::String& typed);
        /** The hint line's words for a typed text refused: "Cutoff: \"abc\" is not a value". */
        [[nodiscard]] static juce::String refusalOf(const juce::String& settingName, const juce::String& typed);
        /** A wheel's notches (D193): a notch is a step, a smooth wheel's deltas add up in `sum`; the knobs' and the
            lid's Balance, Detune and Spread (WP15 bundle 6). */
        static int wheelNotches(const juce::MouseWheelDetails& wheel, float& sum);

        /** The design's measures: the box is the drawing's .kb (the knob, its name and its number). */
        [[nodiscard]] static juce::Rectangle<float> boxOf(juce::Point<float> knobTopLeftInDrawing, float size);
        /** A knob that wears rings (WP09): its component has room around its box for what is drawn past it, the second
            ring and the lit third (r + 13.5, 2.6 wide: 4 over a 44 knob's top, 2 past a 48 box's sides) and a small
            knob's ring (10.5, 1.5 wide: 3 round its 18). Call once, before place(). */
        void wearRings();
        /** Puts it in its parent: `box` is its box (boxOf, or a card's wider one); the component is the box and its room. */
        void place(juce::Rectangle<int> box);
        /** Its box in its parent: its bounds less its room. */
        [[nodiscard]] juce::Rectangle<int> box() const noexcept { return getBounds().withTrimmedLeft(roomSide).withTrimmedRight(roomSide).withTrimmedTop(roomAbove).withTrimmedBottom(roomBelow); }
        /** Only its box takes the mouse (its room lies over its neighbours). */
        bool hitTest(int x, int y) override;
        [[nodiscard]] juce::Point<float> centre() const noexcept;
        /** The keys' focus mark goes round its dial with the tick marks, not its name and value (WP12); a small knob's
            inside it, its neighbours 2 apart. */
        [[nodiscard]] FocusOutline focusOutline() const override;
        [[nodiscard]] juce::Rectangle<float> nameArea() const noexcept;
        [[nodiscard]] juce::Rectangle<float> numberArea() const noexcept;
        [[nodiscard]] coolsynth::kit::KnobLook look() const noexcept;
        [[nodiscard]] static juce::Font nameFont();
        [[nodiscard]] static juce::Font numberFont();
        /** Their sizes at the design size, CSS pixels: the name's bold capitals and the number's mono. The names raised
            from the drawing's 9 px at 0.03 em (WP15 bundle 7) as far as every card's names hold: at 9.5 px FM4's
            Algorithm meets the card's screen. The numbers stay at 10 px: the widest that fit, "12.00 kHz", fill 54 of
            their 56 line, which starts at the screen's edge (docs/design/REVISIT.md). */
        static constexpr float nameSize = 10.0f, numberSize = 10.0f, nameTracking = 0.0f; // WP29 F.knob and F.val; 0.13.0 (D560): Inter at 9.5, -0.02 em; 0.25.0 (D604): his .kl, Inter 10 Medium, no spacing
        /** The typing box of D394 (look A of coolsynth-etched-states.html): the well, the number in the lettering's ink,
            selected in the panel's orange at 50 %, the caret after it. Its text, place and keys are the caller's; the
            Matrix's amounts type in it too. */
        [[nodiscard]] static std::unique_ptr<juce::TextEditor> makeTypingBox(const coolsynth::kit::Skin& skin);

        /** What the hint line says while the mouse is on it; on its number the same since a double-click means reset
            all over it (WP15 bundle 6). */
        [[nodiscard]] juce::String hint(bool overNumber = false) const;
        /** hint()'s line from its parts, for a page that says the same (the web trial's link): the setting's words
            (name and value, or a describe's), its idle words (empty when not idle), "locked" or where a lock waits
            (empty for neither), and whether a right-click opens its menu. A switch, which a click moves rather than a drag,
            gives the position a click goes to (`clickTo`, "LP12"): its line says that click in place of the drag's words. */
        [[nodiscard]] static juce::String hintLine(const juce::String& says, const juce::String& idleWords, bool locked,
                                                   const juce::String& waiting, bool menu, const juce::String& clickTo = {});
        /** What the hint line says with the mouse at `local` (its own coordinates): a ring's line on a drawn ring and
            while one is dragged, else hint(). */
        [[nodiscard]] juce::String hintAt(juce::Point<float> local) const;

        /** A drawn ring dragged sets its modulation's amount (WP09: D389, D425): up toward +100 %, down through 0 to
            -100 %, 180 design pixels for 100 %, 800 with Shift; one undo step a drag. A double-click removes the
            modulation, with Shift sets it to 0 (WP15 E13). Its section fills these; without them no ring takes the
            mouse. A ring that is not draggable (a fixed connection) takes the press and does nothing. */
        struct RingHandler
        {
            std::function<bool(int ring)> draggable;
            std::function<float(int ring)> amountOf;
            std::function<void(int ring)> begin, end, zero, remove;
            /** The drag's gesture closed and nothing else (no refresh): a press let go while its knob is bound anew. */
            std::function<void(int ring)> letGo;
            std::function<void(int ring, float amount)> set;
            std::function<juce::String(int ring)> hint;
        };
        RingHandler ringHandler;
        /** The modulation under `local` (its own coordinates) that a drag takes, an index into `rings`, or -1 (WP36): the
            span of the source shown with `draggable` (selected or armed), on the ring from the cap's edge to 2 past it,
            ringSlackDegrees past each end (WP15 E12: the rest turns the knob); on the 18 knob only where no neighbouring
            small knob's middle is nearer. */
        [[nodiscard]] int ringAt(juce::Point<float> local) const;
        /** How far past a ring's drawn ends a press still takes it: its round end (1.3 of a 2.6 ring, 4 degrees at the
            44 knob's first track) and a little more. */
        static constexpr float ringSlackDegrees = 6.0f;
        /** The ring a press holds now, or -1. */
        [[nodiscard]] int ringHeld() const noexcept { return heldRing; }
        /** Where a press on the body ends and a ring's track starts, from the middle; and the zones' outer edges. */
        static constexpr float ringFrom = 5.3f, secondRingFrom = 9.0f, ringsTo = 12.0f; // past the body's radius
        static constexpr float smallRingFrom = 8.9f, smallRingTo = 12.0f;             // from the 18 knob's middle
        [[nodiscard]] const juce::String& valueText() const noexcept { return binding.text; }
        /** The value line's words as drawn: the parameter's own text, or where it is wider than the value line a shorter
            one, the number with fewer decimals (0.10.0: never cut). */
        [[nodiscard]] juce::String shownValue() const;
        [[nodiscard]] float value() const noexcept { return binding.shown < 0.0f ? 0.0f : binding.shown; }
        [[nodiscard]] bool hasSetting() const noexcept { return binding.parameter != nullptr; }
        [[nodiscard]] bool typing() const noexcept { return typingBox != nullptr; }
        /** The typing box while it is open (it lies on the knob's section, D394): for tests. */
        [[nodiscard]] juce::TextEditor* typingEditor() const noexcept { return typingBox.get(); }

        juce::String name;                         // printed under it, by its section
        juce::String lettered;                     // printed in place of the name when set (D383: a card's short name)
        juce::StringPairArray shortValues;         // a value word printed short (WP30: "Random Walk" as "Rnd walk"); the hint
                                                   // line, the menu and read_screen keep the whole word
        std::function<juce::String(const juce::String&)> printShort; // a value printed its own way under the knob (WP30:
                                                                    // Strum in whole ms from 100); empty: as it is
        juce::Colour band;                         // its value band's colour
        float bandFrom = 0.0f;                     // 0.5 for a setting with a middle
        float dial = 0.0f;                         // WP36: its ring's outer diameter, 0 for its size's (kit::knobGeometry)
        enum class Ground { plate, strip, floating };
        Ground ground = Ground::plate;              // WP36: the plate under it (the dashed track's gaps): a card's, a strip's, the menus'
        bool raisedCap = false;                    // 0.25.0 (D604): the designer's small raised cap off the strip (the modulation knobs); look() ors it in
        /** What moves it (WP06: a card's knob, ModRoutings::movers; WP36: every modulation not at 0 %, largest first, each
            with its source and whether it moves it now). None is drawn as a ring any more: the rest dot says it is
            modulated, a span shows one on demand (spansShown). */
        std::vector<coolsynth::kit::Ring> rings;
        int count = 0;                             // WP09's "+2" count: WP36 draws none, its section keeps it 0

        /** Why its empty track is dashed (WP36: it can take what is held): a source or a macro's handle dragged, a macro
            armed, pick mode. Its owners set and clear their own; one mode at a time in practice. */
        enum Dash { dashDrag = 1, dashArmed = 2, dashPick = 4 };
        void setDashed(Dash why, bool on);
        [[nodiscard]] int dashedFor() const noexcept { return dashedWhy; }
        /** "armed", "pick", "drag", empty for none: read_screen's words. */
        [[nodiscard]] juce::String dashedWords() const;
        /** The source whose span shows (WP36: a selected, hovered or armed source; 0 none): its range on this knob in its
            colour, where it moves it. `draggable`: a drag on the span sets its amount (selected or armed). */
        void showSource(int source, bool draggable);
        [[nodiscard]] int sourceShown() const noexcept { return shownSource; }
        /** The pin number on its cap (WP36: 1 to 8, 0 none); `lit` while the pointer is on it or on its strip knob. */
        void setPin(int number, bool lit);
        [[nodiscard]] int pinShown() const noexcept { return pinNumber; }
        [[nodiscard]] bool pinLit() const noexcept { return pinIsLit; }
        /** The rest dot's colour (WP36): modulated by one source, its colour; by several, the ink (Fresh: #eef3f6); none
            unmodulated (no routing that moves it now). */
        [[nodiscard]] std::optional<juce::Colour> restDot() const;
        /** The spans drawn now (WP36): the shown source's on this knob; else, under the pointer or with the keys' focus,
            the reach of all its modulations together (one source's colour, several #eef3f6). */
        [[nodiscard]] std::vector<coolsynth::kit::Ring> spansShown() const;
        /** Whether the pointer or the keys are on it (its reach shows). */
        [[nodiscard]] bool reachShown() const;
        /** The rest dot's place in its own pixels (a click there opens its box). */
        [[nodiscard]] juce::Rectangle<float> restDotArea() const;
        /** A click on the rest dot (WP36): its section opens the knob's box. */
        std::function<void()> onRestDot;
        /** The pointer on it or off it, as mouseEnter and mouseExit (WP36; the MCP's hover). */
        void setHovered(bool on);
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void focusGained(FocusChangeType) override;
        void focusLost(FocusChangeType) override;
        float nameShift = 0.0f;                    // 0.10.1: its name moved left so the count fits beside it, the two
                                                   // centred under the knob as the drawing's knobWords() (Rack::countArea)
        /** Parts its section names for the MCP, kept with it (WP36: its rest dot, ".mod", the first, kept on the dot). */
        std::vector<std::unique_ptr<juce::Component>> parts;
        void resized() override;
        /** Its menu (WP11, D448): a right click, Shift+F10 or the Menu key over it (its section's), a long press on
            touch. */
        std::function<void()> onMenu;
        /** A press let go without a drag, a ring or the menu (WP16: the Matrix's knob selects its routing); none: nothing. */
        std::function<void()> onClick;
        /** Keys its section reads before its own (WP16: the Matrix's grid moves cell to cell until the knob is taken);
            true when it took the key. */
        std::function<bool(const juce::KeyPress&)> keysFirst;
        /** Its number's place when its section letters it elsewhere (WP16: the Matrix's layer over its cells), in its own
            coordinates: the knob paints no number, and its typing box opens there. */
        std::optional<juce::Rectangle<float>> numberElsewhere;
        /** Its own geometry where it is not the knob's box (0.10.0, WP29): the Macros strip's knob with its value to the
            right, a fader. In its own coordinates: the dial's middle (a fader's track's), its words' lines, what takes
            the mouse, how its number stands in its line, and a fader's track. Set after it is placed. */
        struct Placement
        {
            juce::Point<float> centre;
            juce::Rectangle<float> name, number, hit;
            juce::Justification numberJustification { juce::Justification::centred };
            juce::Rectangle<float> track;
        };
        std::optional<Placement> placement;
        /** A fader (0.10.0, WP29: Layer A, Layer B, Effects, Volume on the top strip): drawn as a track with its fill
            and thumb (kit::drawFaderMoving) on its placement's track; it turns as a knob does, up and down. */
        bool fader = false;
        /** An upright switch (0.15.0, the designer's board: the modulation card's Sync, Retrigger and One shot): a pill
            on its placement's track, 14 by 38, its dot 10 across at its top while on and at its foot while off, "On"
            and "Off" beside it; a click, or Space, flips it as one undo step; a drag, the wheel, the arrows and a
            value from outside as the knob's two stops. It has no ring. */
        bool pill = false;
        /** 0.19.0 (D582, the designer's Target): the stops' words of a pill of three or more, top to bottom, the dot at
            the one in use, a click on a word takes it, elsewhere the next; empty: "On" over "Off" as above. */
        juce::StringArray pillOptions;
        /** Makes it, just placed and bound, an upright switch of its choice's stops in the designer's place (his
            cs-switch variant="pill"): the pill 14 by 38, 3 under its dial's top, its words 4 right of it, the two centred
            on the dial's middle `shift` to the right; its name and value on its own lines. */
        void makeUpright(float shift);
        /** False where the value line keeps its value and the section shows the words elsewhere (the Macros strip's
            tag): K10's words then only in its description. */
        bool valueWordsInLine = true;
        /** Words in the red in place of its number (Volume's "Clip" while the meter's clip is held); empty: its number. */
        void setAlarmWords(const juce::String& words);
        [[nodiscard]] const juce::String& alarmWordsShown() const noexcept { return alarmWords; }
        /** What the menu's Reset does: a double-click's (its travel's place, or its setting's default). */
        void reset() override;
        /** True when its number can be typed (D394): a knob with a setting and a number, not the 18 small one. */
        [[nodiscard]] bool canType() const noexcept override;
        /** The menu's Enter value…, Ctrl-click and Return: its typing box open, its number selected (D394). */
        void startTyping() override;
        bool typeValue(const juce::String& text) override;
        /** How long a touch is held for the menu, as Android's long-press timeout (ViewConfiguration, 500 ms). */
        static constexpr int longPressMilliseconds = 500;
        /** A choice's stops (WP06): with 2 or more, a drag, the wheel and a value from outside land on a stop, and
            its number is the choice's name. 0: a setting without stops. */
        int steps = 0;
        /** The hint line's name and value, in place of "<name>: <value>" (WP06: a card's knob, with its place and what
            modulates it); without a setting the whole line (WP11: "Macro 6: not assigned"). */
        std::function<juce::String()> describe;
        /** A knob on a card or the Play strip (D404): read with its value, the model's reason its setting does nothing
            now and the step that wakes it (InterfaceModel::idleOf, WP26); while there is one its knob is drawn at 40 %,
            its name and value at full strength in the dim ink (D483), still turnable, and its hint line says
            " · idle: <reason>, <step>" right after the value (WP26 pick 1 A). Its section draws the still part so. */
        bool showsIdle = false;
        /** The Pinned strip's free knob 1 to 4 (WP31): its section draws a dashed "+" ring in its place; the knob draws
            nothing but still turns its macro. */
        bool drawsNothing = false;

        /** A knob whose turn is not one setting's travel (D406: Volume runs along the master volume and on through the
            boost above it, 0 dB at four fifths, as the old Master fader did). Set before bind(); its setting stays the
            bound one (the hint, the idle reason, MIDI learn). */
        struct Travel
        {
            std::function<float()> position;                                    // where it stands, 0 to 1 of its turn
            std::function<juce::String()> text;                                 // its number
            std::function<void(float)> moveTo;                                  // inside the gesture below
            std::function<std::optional<float>(const juce::String&)> fromText;  // a typed value's place, or none
            std::vector<juce::RangedAudioParameter*> gesture;                   // opened together: one undo step
            float resetTo = 0.0f;                                               // a double-click's place
            float mark = -1.0f;                                                 // a mark on its ring, or none
        };
        std::optional<Travel> travel;
        [[nodiscard]] bool idle() const noexcept { return idleWhy.isNotEmpty(); }
        /** Locked through sound changes (WP11 bundle 3): a padlock on its cap, as a small knob's, its number lettered
            as unlocked (WP15 bundle 6; before, the padlock in the number's place), on the screen only; its value text
            stays its value, and its description says "Locked" (WP12). Read with its value. */
        [[nodiscard]] bool locked() const noexcept { return lockedNow; }
        /** Where its padlock is drawn, in its own pixels: the middle of its cap, every size. */
        [[nodiscard]] juce::Rectangle<float> padlockArea() const;
        /** The padlock's width; the lid's Balance, Detune and Spread leave the gap between it and their value. */
        static constexpr float padlockWidth = 7.0f, padlockGap = 3.0f;
        /** The padlock (WP11 bundle 3, D447): 7 by 9 in `at`, a shackle over a body, in `ink`; noted as "padlock". The
            lid's Balance, Detune and Spread draw it too. */
        static void drawPadlock(juce::Graphics&, juce::Rectangle<float> at, juce::Colour ink);
        [[nodiscard]] const juce::String& idleReason() const noexcept { return idleWhy; }
        /** The step that wakes it ("turn on Arp"), empty while it acts. */
        [[nodiscard]] const juce::String& idleStep() const noexcept { return idleWake; }
        /** The reason and the step, as the hint line and a screen reader say them after "idle: ": "arp off, turn on Arp". */
        [[nodiscard]] juce::String idleWords() const { return idleWake.isEmpty() ? idleWhy : idleWhy + ", " + idleWake; }
        /** What its section knows of it and paints only (WP12), for its description: what moves it ("Modulated by LFO 1
            25 %, Warmth -10 %"), empty for nothing; and the controller's knob on it, 1 to 8, 0 for none. */
        void setMovedBy(const juce::String& words);
        void setControllerKnob(int number);
        /** K11: every controller mark on it, as InterfaceModel::controllerBadgesOf gives them ("8", "F4", "CC74"): its
            description says each ("Controller knob 8, Controller fader 4, Learned CC 74"). */
        void setControllerMarks(const juce::StringArray& marks);
        [[nodiscard]] const juce::StringArray& controllerMarksShown() const noexcept { return controllerMarks; }
        /** K10: words in its value line instead of its value ("→ Glide": where a controller's knob went), lettered as
            its name, dim and at full strength while the knob is pale; empty for its value. */
        void setValueWords(const juce::String& words);
        [[nodiscard]] const juce::String& valueWordsShown() const noexcept { return valueWords; }
        /** A MIDI learn waits for its setting (WP27 pick 3 A): a LEARN tag in its value line (WP36: no amber ring) until a
            control is heard or Escape, read from the model (InterfaceModel::learnTargetId) with its value. */
        [[nodiscard]] bool learning() const noexcept { return learningNow; }
        /** The Learn tag (WP29, the drawing's knobWords()): 34 by 11 on the value line's middle. */
        static constexpr float learnTagWidth = 34.0f, learnTagHeight = 11.0f;
        /** Its box is open (WP27 pick 4 A; WP36: no ring drawn, a fader's outline only), said in its description. */
        void setBoxOpen(bool open);
        [[nodiscard]] bool boxOpen() const noexcept { return boxOpenNow; }
        /** The marking ring's radius from its middle and its width: on the outer edge of its square, over the ticks. */
        [[nodiscard]] float markRingRadius() const noexcept;
        static constexpr float markRingWidth = 2.0f;
        /** True once after the reason came, went or changed: its section makes its kept image (the still part) again. */
        bool takeIdleChange() noexcept { return std::exchange(idleChanged, false); }
        /** How pale: the unused macro knob's opacity (PlayStrip, the drawing's free knob); 0.38 since 0.13.2, the
            designer's idleOpacity (D566). */
        static constexpr float idleOpacity = 0.38f;
        /** An idle knob's name and value: their ink as pale as the knob (0.31.0, the designer's point 4 of 21 December;
            the dim ink at full strength before, D483). */
        [[nodiscard]] static juce::Colour paleInk(juce::Colour ink) { return ink.withMultipliedAlpha(idleOpacity); }

        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        /** The keys (WP12): Return types a value, the arrows, Page keys, Home, End and Delete step it (keyStep). */
        bool keyPressed(const juce::KeyPress&) override;
        /** One key's step: an arrow or a Page key nudges (one undo step within 300 ms), Home and End its ends, Delete
            its reset. True when it was one. */
        bool stepByKey(const KeyStep& step);
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        /** The value events raised so far (WP12: only after the player's own change): for tests. */
        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        /** The design pixels for the whole range: 180, or 800 with Shift. */
        static constexpr float dragPixels = coolsynth::ui::controlRules::dragPixels, fineDragPixels = coolsynth::ui::controlRules::fineDragPixels;
        static constexpr float wheelStep = coolsynth::ui::controlRules::wheelStep;

        /** A switch's flip (0.15.0): to its other stop, one undo step, as the player's change. */
        void flip();
        /** Where a switch letters "On" and "Off", in its own coordinates. */
        [[nodiscard]] juce::Rectangle<float> pillWordsArea() const;
        /** Their lettering: Inter 600 9. */
        [[nodiscard]] static juce::Font pillFont();

    private:
        void paintPill(juce::Graphics&) const;
        void changed();
        /** Reads its value: the setting's, or its travel's; true when it moved. */
        bool readValue();
        /** Opens and closes the gesture of a drag, a value from outside or a reset: the setting's, or its travel's. */
        void beginGesture();
        void endGesture();
        /** A press whose knob is bound to another setting in its middle (a tab changed under a drag, WP15): the gesture
            it opened is closed, the ring's too, and the rest of the press does nothing. */
        void letGoOfPress();
        std::vector<juce::RangedAudioParameter*> gestureOpen; // the settings whose gesture this knob holds open
        /** Puts it at `normalised` of its turn inside an open gesture. */
        void moveTo(float normalised);
        /** Reads the reason its setting does nothing now; true when it changed. */
        bool readIdle();
        /** Reads whether its setting is locked; true when that changed. */
        bool readLocked();
        /** Reads whether a MIDI learn waits for its setting; true when that changed. */
        bool readLearning();
        bool learningNow = false, boxOpenNow = false;
        /** Its description to a screen reader (WP12): the idle reason and "Locked", as they apply. */
        void describeState();
        void openTyping();
        void closeTyping();
        void placeTyping();

        const coolsynth::kit::Skin& skin;
        coolsynth::ui::InterfaceModel& model;
        Repaints& repaints;
        const float size;
        const bool macro;
        coolsynth::ui::Binding binding;
        std::optional<float> shownLive;
        bool menuClick = false, dragging = false, bound = false, idleChanged = false, ringMoved = false, lockedNow = false;
        int heldRing = -1;
        int pressSerial = 0; // a long press's: moved on by every press, let go and drag
        int dashedWhy = 0, shownSource = 0, pinNumber = 0;
        bool sourceDraggable = false, pinIsLit = false, hovering = false, pressOnDot = false;
        /** The marks it draws besides its value (WP36). */
        [[nodiscard]] coolsynth::kit::KnobMarks marks() const;
        float ringAmount = 0.0f;
        juce::String idleWhy, idleWake;
        juce::String movedBy;    // its description's "Modulated by …" (WP12)
        juce::StringArray controllerMarks; // its description's "Controller knob 3" (WP12), "Controller fader 4" (K11)
        juce::String valueWords;           // K10
        juce::String alarmWords;           // "Clip" (0.10.0)
        float lastY = 0.0f, dragValue = 0.0f, wheelSum = 0.0f;
        int roomAbove = 0, roomSide = 0, roomBelow = 0;
        bool wearsRings = false;
        std::unique_ptr<juce::TextEditor> typingBox, retiredBox;
        ValueEvents events;
    };
}
