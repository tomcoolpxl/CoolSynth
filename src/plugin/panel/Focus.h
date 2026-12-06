#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/controls/FocusOutline.h"
#include "ui/kit/Skin.h"

/*
    The keys' focus (WP12, D451): where it is, how it came, the panel's order of regions and controls, and its mark.

    moveTo gives a control the keyboard focus when it shows, and records it in every case, so a test (no window, no
    peer, where JUCE's grabKeyboardFocus does nothing) reads where the focus went through current(). The mark shows only
    while the focus came by the keys (Tab, F6, an arrow, a menu or box closing back to its opener); a mouse press hides it
    until the next key. Message thread.
*/
namespace coolsynth::panel::focus
{
    enum class How { keys, mouse, program };

    /** Gives `c` the keyboard focus when it shows; records it as the focus asked for. */
    void moveTo(juce::Component& c, How how = How::keys);
    /** JUCE's focused component when there is one, else the one recorded by moveTo. */
    [[nodiscard]] juce::Component* current();
    /** True after a key moved the focus or was pressed, false after a mouse press. */
    [[nodiscard]] bool cameByKeys();
    /** A key went down (the editor's keyStateChanged, the KeyRouter): the mark may show. */
    void noteKeys();
    /** A mouse press: the mark hides until the next key. */
    void noteMouse();

    /** Return and Space press a button (the APG's button), unmodified. */
    [[nodiscard]] inline bool isPressKey(const juce::KeyPress& key)
    {
        return (key.getKeyCode() == juce::KeyPress::returnKey || key.getKeyCode() == juce::KeyPress::spaceKey)
               && ! key.getModifiers().isAnyModifierKeyDown();
    }

    /** A region of the panel (WP12 "The focus order and the regions"): its name, as the screen reader hears it, and its
        controls in the keys' order. F6 goes to a region's first control. */
    struct Region
    {
        juce::String name;
        std::vector<juce::Component*> controls;
    };

    /** The controls under `root` that take the keys, as JUCE's KeyboardFocusTraverser orders them (explicit order, then
        top, then left, depth first, a keyboard focus container's insides left out): shown, enabled, wanting the keys. */
    void collect(juce::Component& root, std::vector<juce::Component*>& out);
    /** The same, only for the controls `keep` keeps (a section holding several regions). */
    void collect(juce::Component& root, std::vector<juce::Component*>& out, const std::function<bool(juce::Component&)>& keep);
    /** True when `c` and its parents up to `top` are visible. */
    [[nodiscard]] bool shownWithin(const juce::Component* c, const juce::Component* top);

    /** The stop of `regions` that holds the focus (the focused control, or the control the focus is inside), or -1. */
    [[nodiscard]] int stopOf(const std::vector<juce::Component*>& stops, const juce::Component* focused);

    /** The keys' focus mark (WP12 "The measures"): a line 2 px wide in the skin's `number` amber, 1 px outside the
        control's outline, its corners the outline's radius plus 3; inside, inset 1 px, where the next control is nearer
        than 4 px. One component on the board, over the sections and under the menus; it takes no mouse and is not in the
        accessibility tree. */
    class Mark final : public juce::Component
    {
    public:
        explicit Mark(const coolsynth::kit::Skin& s);
        /** Around `outline`, given in the board's pixels. */
        void showAround(const coolsynth::controls::FocusOutline& outline);
        void hideMark();
        [[nodiscard]] const coolsynth::controls::FocusOutline& outline() const noexcept { return shown; }
        /** The line's own rectangle, in the board's pixels (its middle): for the alignment test and the MCP. */
        [[nodiscard]] juce::Rectangle<float> lineArea() const noexcept;
        void paint(juce::Graphics&) override;

        static constexpr float width = 2.0f, gap = 1.0f;

    private:
        const coolsynth::kit::Skin& skin;
        coolsynth::controls::FocusOutline shown;
    };
}
