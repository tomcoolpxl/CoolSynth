#pragma once

#include <cmath>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/panel/Parts.h"
#include "ui/controls/Knob.h"
#include "ui/controls/SettingValue.h"

/*
    The top bar's tempo (0.9.5, D474 A; WP19 Part 2, U7): in the app a value that works as a knob does, beside TAP; in a
    host the host's tempo, read only. Drag up and down (Shift: fine, a knob's 180 and 800 pixels for the whole range),
    the wheel 1 BPM a notch (Shift 0.1), a double-click back to 120.0, Enter or Ctrl-click to type, the arrows 1 BPM
    (Shift 0.1), Page Up and Down 10, Home and End 40 and 240, Delete 120. Each change sets the app's tempo at once; it
    is no setting of the sound, so no undo step.
*/
namespace coolsynth::panel
{
    class TempoWell final : public juce::Component, public Settable, public coolsynth::controls::HasFocusOutline
    {
    public:
        static constexpr double lowest = coolsynth::ui::controlRules::tempo::lowest, highest = coolsynth::ui::controlRules::tempo::highest,
                                reset = coolsynth::ui::controlRules::tempo::reset;
        static constexpr double wheelStep = coolsynth::ui::controlRules::tempo::wheelStep, fineWheelStep = coolsynth::ui::controlRules::tempo::fineWheelStep;

        struct Source
        {
            std::function<double()> bpm;          // what it shows: the app's tempo, or the host's
            std::function<bool()> settable;       // the app's own (not in a host)
            std::function<void(double)> set;      // the app's tempo chosen
        };

        TempoWell(const kit::Skin& s, Repaints& r, Source from, std::function<void(juce::Graphics&, const juce::String&)> draw)
            : skin(s), repaints(r), source(std::move(from)), painter(std::move(draw))
        {
            setMouseClickGrabsKeyboardFocus(false); // the board gives the keys to the editor (Board::mouseDown)
            setInterceptsMouseClicks(true, false);
            follow();
        }

        /** Read on a frame: its text and whether it takes input; repainted only when the text changed. */
        bool refresh()
        {
            if (settableNow() != wasSettable)
                follow();
            auto now = juce::String(bpm(), 1);
            if (now == shown)
                return false;
            shown = std::move(now);
            setTitle("Tempo");
            setHelpText(hint());
            if (auto* h = getAccessibilityHandler())
                h->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
            repaints.ask(*this);
            return true;
        }

        [[nodiscard]] const juce::String& text() const noexcept { return shown; }
        /** Its text read now, not as last painted (the MCP's and read_screen's reading). */
        [[nodiscard]] juce::String textNow() const { return juce::String(bpm(), 1); }
        [[nodiscard]] bool settableNow() const { return source.settable && source.settable(); }

        /** The hint line's words: what it does in the app; whose tempo it is in a host. */
        [[nodiscard]] juce::String hint() const
        {
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            if (! settableNow())
                return "Tempo: " + juce::String(bpm(), 1) + " BPM, the host's";
            return "Tempo: " + juce::String(bpm(), 1) + " BPM" + dot + "drag, Shift: fine" + dot + "double-click: 120" + dot + "Enter: type";
        }

        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override { return { getLocalBounds().toFloat(), 2.0f, false }; }

        // ---- the mouse ----
        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! settableNow() || e.mods.isPopupMenu())
                return;
            if (e.mods.isCommandDown())
            {
                openTyping();
                return;
            }
            dragFrom = bpm();
            lastY = e.position.y;
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (! settableNow() || e.mods.isCommandDown())
                return;
            const float dy = lastY - e.position.y;
            lastY = e.position.y;
            if (dy == 0.0f)
                return;
            dragFrom = juce::jlimit(lowest, highest, dragFrom + static_cast<double>(dy) * (highest - lowest)
                                                                  / (e.mods.isShiftDown() ? coolsynth::controls::Knob::fineDragPixels
                                                                                          : coolsynth::controls::Knob::dragPixels));
            setTempo(dragFrom);
        }

        void mouseDoubleClick(const juce::MouseEvent&) override
        {
            if (settableNow())
                setTempo(reset);
        }

        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            if (! settableNow())
                return;
            if (const int notches = coolsynth::controls::Knob::wheelNotches(wheel, wheelSum); notches != 0)
                setTempo(bpm() + static_cast<double>(notches) * (e.mods.isShiftDown() ? fineWheelStep : wheelStep));
        }

        // ---- the keys ----
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! settableNow())
                return false;
            const auto mods = key.getModifiers();
            if (mods.isCommandDown() || mods.isAltDown())
                return false;
            const int code = key.getKeyCode();
            const double arrow = mods.isShiftDown() ? 0.1 : 1.0;
            if (code == juce::KeyPress::returnKey)
                openTyping();
            else if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)
                setTempo(bpm() + arrow);
            else if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)
                setTempo(bpm() - arrow);
            else if (code == juce::KeyPress::pageUpKey)
                setTempo(bpm() + 10.0);
            else if (code == juce::KeyPress::pageDownKey)
                setTempo(bpm() - 10.0);
            else if (code == juce::KeyPress::homeKey)
                setTempo(lowest);
            else if (code == juce::KeyPress::endKey)
                setTempo(highest);
            else if (code == juce::KeyPress::deleteKey)
                setTempo(reset);
            else
                return false;
            return true;
        }

        // ---- the MCP's click with a value: its travel, 40 to 240 ----
        bool setFromOutside(float travel, juce::String& said) override
        {
            if (! settableNow())
            {
                said = "the host's tempo, read only";
                return false;
            }
            setTempo(lowest + static_cast<double>(juce::jlimit(0.0f, 1.0f, travel)) * (highest - lowest));
            said = juce::String(bpm(), 1) + " BPM";
            return true;
        }

        /** A typed tempo: a number from 40 to 240, "BPM" after it or not; false for a text that says none. */
        bool typeTempo(const juce::String& typed)
        {
            const auto text = typed.trim().toLowerCase().upToFirstOccurrenceOf("bpm", false, false).trim();
            if (text.isEmpty() || ! text.containsOnly("0123456789.") || text.retainCharacters("0123456789").isEmpty())
                return false;
            setTempo(text.getDoubleValue());
            return true;
        }

        /** The typing box (D394's, as a knob's): over the well's number, its text selected; Return sets, Escape or a click
            away leaves the tempo as it was. */
        void openTyping()
        {
            if (box != nullptr || ! settableNow())
                return;
            box = coolsynth::controls::Knob::makeTypingBox(skin);
            box->setTitle("Tempo value");
            box->setText(juce::String(bpm(), 1), false);
            box->setSelectAllWhenFocused(true);
            box->onReturnKey = [this]
            {
                if (box == nullptr)
                    return;
                if (box->getText().trim().isNotEmpty() && ! typeTempo(box->getText()))
                {
                    box->selectAll();
                    return;
                }
                closeTyping();
            };
            box->onEscapeKey = [this] { closeTyping(); };
            box->onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<TempoWell>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
            auto* parent = getParentComponent() != nullptr ? getParentComponent() : this;
            parent->addAndMakeVisible(*box);
            box->setBounds(getParentComponent() != nullptr ? getBounds().reduced(6, 5) : getLocalBounds().reduced(6, 5));
            box->toFront(false);
            box->grabKeyboardFocus();
            repaints.ask(*this);
        }

        void closeTyping()
        {
            if (box == nullptr)
                return;
            const bool hadKeys = box->hasKeyboardFocus(true);
            retired = std::move(box); // kept until the next box: this is called from the box's own key handling
            if (auto* parent = retired->getParentComponent())
                parent->removeChildComponent(retired.get());
            if (hadKeys)
                grabKeyboardFocus();
            repaints.ask(*this);
        }

        /** The box while it is open (tests). */
        [[nodiscard]] juce::TextEditor* typingBox() const noexcept { return box.get(); }

        void paint(juce::Graphics& g) override
        {
            if (painter && box == nullptr)
                painter(g, shown);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            // a slider in the app with its value as text and its place (WP12), read only in a host
            coolsynth::controls::SettingValue::Source value;
            value.text = [this] { return juce::String(bpm(), 1) + " BPM"; };
            value.number = [this] { return bpm(); };
            value.set = [this](double v) { setTempo(v); };
            value.type = [this](const juce::String& t) { return typeTempo(t); };
            value.readOnly = [this] { return ! settableNow(); };
            value.minimum = lowest;
            value.maximum = highest;
            value.interval = 1.0;
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<coolsynth::controls::SettingValue>(std::move(value)) });
        }

    private:
        [[nodiscard]] double bpm() const { return source.bpm ? source.bpm() : reset; }

        void setTempo(double to)
        {
            if (source.set)
                source.set(juce::jlimit(lowest, highest, std::round(to * 10.0) / 10.0));
            refresh();
        }

        void follow()
        {
            wasSettable = settableNow();
            setWantsKeyboardFocus(wasSettable);
            setMouseCursor(wasSettable ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
            setHelpText(hint());
            if (! wasSettable)
                closeTyping();
        }

        const kit::Skin& skin;
        Repaints& repaints;
        Source source;
        std::function<void(juce::Graphics&, const juce::String&)> painter;
        juce::String shown { "\x01" }; // never a real text: the first refresh paints
        double dragFrom = reset;
        float lastY = 0.0f, wheelSum = 0.0f;
        bool wasSettable = false;
        std::unique_ptr<juce::TextEditor> box, retired;
    };
}
