#pragma once

#include <cmath>
#include <functional>
#include <utility>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    Every setting from the keys and to a screen reader (WP12 bundle 2, D451). Message thread.

    keyStep: what a key does to a setting, by "The measures": an arrow 1/50 of its travel (the wheel's notch), Shift
    1/500, Page Up and Page Down 1/10, Home and End its ends, Delete its default; a choice one stop an arrow (Shift
    alike) and a tenth of its stops a Page key; an amount 1 % an arrow, 0.1 % with Shift, 10 % a Page key, -100 % and
    +100 % on Home and End. Up and Right raise, Down and Left lower (the APG's slider).

    SettingValue: one value interface for every setting: the text as shown, the number its place, the range by the
    arrow's step, so UI Automation gets Value and RangeValue and VoiceOver steps it as the keys do.

    ValueEvents: the one value event, raised only after a change by the keys, typing, the mouse or UI Automation, never
    by a host, a controller, a sound load or modulation (Microsoft: Narrator speaks only for the element it is on).
*/
namespace coolsynth::controls
{
    struct KeyStep
    {
        enum class Kind { none, by, minimum, maximum, reset };
        Kind kind = Kind::none;
        float by = 0.0f; // in the setting's own units: its travel (0 to 1), or an amount (-1 to 1)
    };

    /** U5 (WP15, 0.9.5): a setting clicked with the mouse shows no focus mark, so the first key on it only shows the mark
        and the second works it. Set by the editor for the key going down while the focus came by the mouse; a knob or
        an amount takes that key and does nothing else. */
    inline bool& keyOnlyShowsMark()
    {
        static bool gate = false;
        return gate;
    }

    /** The arrow's step of a setting: 1/50 of its travel, a choice's one stop, an amount's 1 %. */
    [[nodiscard]] inline float arrowStep(int stops, bool amount)
    {
        if (amount)
            return 0.01f;
        return stops >= 2 ? 1.0f / static_cast<float>(stops - 1) : 1.0f / 50.0f;
    }

    [[nodiscard]] inline KeyStep keyStep(const juce::KeyPress& key, int stops = 0, bool amount = false)
    {
        const auto mods = key.getModifiers();
        if (mods.isCommandDown() || mods.isAltDown())
            return {};
        const int code = key.getKeyCode();
        const bool fine = mods.isShiftDown();
        const bool choice = ! amount && stops >= 2;
        const float arrow = choice ? arrowStep(stops, false) : (amount ? (fine ? 0.001f : 0.01f) : (fine ? 1.0f / 500.0f : 1.0f / 50.0f));
        const float page = choice ? static_cast<float>(juce::jmax(1, juce::roundToInt(static_cast<float>(stops) / 10.0f))) * arrowStep(stops, false)
                                  : (amount ? 0.1f : 0.1f);
        using K = KeyStep::Kind;
        if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)
            return { K::by, arrow };
        if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)
            return { K::by, -arrow };
        if (code == juce::KeyPress::pageUpKey && ! fine)
            return { K::by, page };
        if (code == juce::KeyPress::pageDownKey && ! fine)
            return { K::by, -page };
        if (code == juce::KeyPress::homeKey && ! fine)
            return { K::minimum, 0.0f };
        if (code == juce::KeyPress::endKey && ! fine)
            return { K::maximum, 0.0f };
        if (code == juce::KeyPress::deleteKey && ! fine)
            return { K::reset, 0.0f };
        return {};
    }

    /** A setting's value for a screen reader: its text, its place, its range by the arrow's step. */
    class SettingValue final : public juce::AccessibilityValueInterface
    {
    public:
        struct Source
        {
            std::function<juce::String()> text;            // as shown
            std::function<double()> number;                // its place in the range
            std::function<void(double)> set;               // UI Automation's SetValue, as one undo step
            std::function<bool(const juce::String&)> type; // a typed value; none: not typed
            std::function<bool()> readOnly;                // while unbound
            std::function<double()> step;                  // the arrow's step where it changes with the setting (a choice's stops)
            double minimum = 0.0, maximum = 1.0, interval = 1.0 / 50.0;
        };

        explicit SettingValue(Source s) : source(std::move(s)) {}

        bool isReadOnly() const override { return source.readOnly && source.readOnly(); }
        double getCurrentValue() const override { return source.number ? source.number() : 0.0; }
        void setValue(double v) override
        {
            if (! isReadOnly() && source.set)
                source.set(juce::jlimit(source.minimum, source.maximum, v));
        }
        juce::String getCurrentValueAsString() const override { return source.text ? source.text() : juce::String(); }
        void setValueAsString(const juce::String& t) override
        {
            if (! isReadOnly() && source.type)
                (void) source.type(t);
        }
        AccessibleValueRange getRange() const override { return { { source.minimum, source.maximum }, source.step ? source.step() : source.interval }; }

    private:
        Source source;
    };

    /** The one value event (WP12): raised after a change the player made, once; counted for the tests. */
    struct ValueEvents
    {
        /** A change by the keys, typing, the mouse or UI Automation comes next. */
        void byPlayer() noexcept { pending = true; }
        /** The control's value changed (`moved`) or was read: the event when the player made it. */
        void changed(juce::Component& c, bool moved)
        {
            if (! std::exchange(pending, false) || ! moved)
                return;
            ++raised;
            if (auto* h = c.getAccessibilityHandler())
                h->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
        }
        bool pending = false;
        int raised = 0;
    };
}
