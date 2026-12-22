#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/kit/Skin.h"

/*
    The pop-up hints at the pointer (0.35.0, D665, D669, D672; drawings hints-2-2026-12-23 for the hint's layout and
    hints-midi-2026-12-23 part 1 for its rules). The fixed hint line stays; this is its longer form, beside the pointer.

    Its words are the help the panel already has: the hint line's text of the control under the pointer (place, name and
    value, what it does, what modulates it, its gestures), a knob's range from its setting, and "Ctrl-click: type" where
    a knob takes a typed value. Pictures only on Unison and the filter's Mode (D672).

    Rules: the first hint 500 ms after the pointer rests on a control; the next at once while the pointer moves from
    control to control, until it rests 1 s on none. 12 px right of the pointer, under the pointer (20 px) and the control
    (6 px), never over the control; past the panel's right edge to the pointer's left, past its bottom above the control;
    8 px from every edge. Gone on leave, a press, a drag, the wheel, Escape and any key. It takes no clicks.
*/
namespace coolsynth::panel
{
    /** When the hint shows, as a pure clock rule: times in ms, `target` any control (null: none). */
    class HintTiming
    {
    public:
        static constexpr juce::uint32 firstDelay = 500, coolAfter = 1000;

        /** The pointer on a control (null: on none). The same control again changes nothing. */
        void pointerOn(const void* target, juce::uint32 now);
        /** The pointer moved on the same control: before the first hint shows, the rest starts again. */
        void pointerMoved(juce::uint32 now);
        /** A press, a drag, the wheel or a key: hidden until the pointer goes to another control. */
        void dismiss();
        /** True while the hint shows at `now`. */
        [[nodiscard]] bool shows(juce::uint32 now);
        [[nodiscard]] const void* target() const noexcept { return on; }
        [[nodiscard]] bool warm() const noexcept { return hot; }

    private:
        void cool(juce::uint32 now);
        const void* on = nullptr;
        juce::uint32 since = 0, offSince = 0;
        bool hot = false, shown = false, dismissed = false;
    };

    /** The placement rule: the hint `size` for a pointer at `pointer` on a control at `control`, in `panel`. */
    [[nodiscard]] juce::Rectangle<float> placeHint(juce::Point<float> pointer, juce::Rectangle<float> control, juce::Point<float> size,
                                                   juce::Rectangle<float> panel);

    /** What a hint says, from a control and its hint line text. */
    struct HintCard
    {
        juce::String title, place, value, range, gestures;
        juce::StringArray notes;      // what it does, idle, locked: a line each
        juce::StringArray modulators; // "Modulated by" chips
        enum class Picture { none, unison, mode };
        Picture picture = Picture::none;
        int pictureValue = 0, pictureCount = 0; // Unison: the voices and the most; Mode: the choice and the choices' count
        juce::StringArray modes;                // Mode: the choices' names
        juce::String pictureWords;              // Unison: "2 voices now, up to 7"

        [[nodiscard]] bool empty() const { return title.isEmpty(); }
        /** One line for read_screen. */
        [[nodiscard]] juce::String says() const;
        bool operator==(const HintCard&) const = default;
    };

    /** The card for `control` (a knob gives its range and picture) and the hint line's `text`. */
    [[nodiscard]] HintCard hintCardFor(const juce::Component* control, const juce::String& text);

    class HintPopup final : public juce::Component
    {
    public:
        /** `board` the panel it shows over (its mouse events dismiss it), `skin` the panel's look. */
        HintPopup(juce::Component& board, const kit::Skin& skin);
        ~HintPopup() override;

        /** The pointer on `control` (the one whose help `text` is), or on none (null). The board's hover calls it. */
        void pointerOn(juce::Component* control, const juce::String& text);
        /** Hidden until the pointer goes to another control. */
        void dismiss();
        /** On each frame: shows, follows, hides. */
        void poll();

        /** Whether hints may show now (the switch on, no menu, no drag); the board sets it. */
        std::function<bool()> allowed;
        /** The clock in ms (juce::Time::getMillisecondCounter); the tests set their own. */
        std::function<juce::uint32()> clock;

        [[nodiscard]] bool showing() const noexcept { return isVisible(); }
        [[nodiscard]] const HintCard& card() const noexcept { return shownCard; }
        /** "shown: …" or "hidden" for read_screen. */
        [[nodiscard]] juce::String says() const;
        /** The card's area on the board (no shadow), while it shows. */
        [[nodiscard]] juce::Rectangle<float> cardArea() const noexcept { return area; }
        /** What the board's mouse events reach (a press, a drag, the wheel, a move); tests drive it directly. */
        [[nodiscard]] juce::MouseListener& mouseWatch() noexcept;

        void paint(juce::Graphics&) override;

        /** The card's size for `card`, padding included. */
        [[nodiscard]] static juce::Point<float> sizeOf(const HintCard& card);

    private:
        class Watch;
        [[nodiscard]] juce::uint32 now() const { return clock ? clock() : juce::Time::getMillisecondCounter(); }
        void place();
        void hide();

        juce::Component& board;
        const kit::Skin& skin;
        std::unique_ptr<Watch> watch;
        HintTiming timing;
        juce::Component::SafePointer<juce::Component> control;
        juce::String text;
        HintCard shownCard;
        juce::Point<float> pointer;      // the board's last mouse position
        bool pointerKnown = false;
        juce::Point<float> anchor;       // where the pointer was as the hint came
        juce::Rectangle<float> area;     // the card on the board
        std::uint32_t keysSeen = 0;
        static constexpr float margin = 16.0f; // room round the card for its shadow
    };
}
