#include "plugin/panel/Focus.h"

#include <algorithm>
#include <limits>
#include <tuple>

#include "ui/kit/Draw.h"

namespace coolsynth::panel::focus
{
    namespace
    {
        juce::Component::SafePointer<juce::Component>& recorded()
        {
            static juce::Component::SafePointer<juce::Component> kept;
            return kept;
        }

        bool& byKeys()
        {
            static bool keys = false;
            return keys;
        }

        int orderOf(const juce::Component* c)
        {
            const auto order = c->getExplicitFocusOrder();
            return order > 0 ? order : std::numeric_limits<int>::max();
        }
    }

    void moveTo(juce::Component& c, How how)
    {
        recorded() = &c;
        byKeys() = how == How::keys;
        if (c.isShowing())
            c.grabKeyboardFocus();
    }

    juce::Component* current()
    {
        if (auto* focused = juce::Component::getCurrentlyFocusedComponent())
            return focused;
        return recorded().getComponent();
    }

    namespace
    {
        juce::uint32& lastInput()
        {
            static juce::uint32 at = 0;
            return at;
        }
    }

    bool cameByKeys() { return byKeys(); }
    void forgetForTesting()
    {
        recorded() = nullptr;
        byKeys() = false;
        lastInput() = 0;
        spaceIsHold() = false;
    }
    namespace
    {
        std::uint32_t& keyCount()
        {
            static std::uint32_t n = 0;
            return n;
        }
    }
    void countKey() { ++keyCount(); }
    std::uint32_t keysCounted() { return keyCount(); }
    void noteKeys()
    {
        byKeys() = true;
        lastInput() = juce::Time::getMillisecondCounter();
        countKey();
    }
    void noteMouse()
    {
        byKeys() = false;
        lastInput() = juce::Time::getMillisecondCounter();
    }
    bool playerActedWithin(juce::uint32 milliseconds)
    {
        return lastInput() != 0 && juce::Time::getMillisecondCounter() - lastInput() < milliseconds;
    }

    bool shownWithin(const juce::Component* c, const juce::Component* top)
    {
        if (c == nullptr)
            return false;
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return true;
    }

    void collect(juce::Component& root, std::vector<juce::Component*>& out, const std::function<bool(juce::Component&)>& keep)
    {
        // As juce::detail::FocusHelpers::findAllComponents (JUCE 9.0.5): visible and enabled children, sorted by their
        // explicit order, always-on-top first, then top, then left; each added, then its own children unless it is a
        // keyboard focus container
        std::vector<juce::Component*> children;
        for (auto* c : root.getChildren())
            if (c->isVisible() && c->isEnabled())
                children.push_back(c);
        std::stable_sort(children.begin(), children.end(), [](const juce::Component* a, const juce::Component* b)
        {
            return std::make_tuple(orderOf(a), a->isAlwaysOnTop() ? 0 : 1, a->getY(), a->getX())
                   < std::make_tuple(orderOf(b), b->isAlwaysOnTop() ? 0 : 1, b->getY(), b->getX());
        });
        for (auto* c : children)
        {
            if (c->getWantsKeyboardFocus() && (! keep || keep(*c)))
                out.push_back(c);
            if (! c->isKeyboardFocusContainer())
                collect(*c, out, keep);
        }
    }

    void collect(juce::Component& root, std::vector<juce::Component*>& out) { collect(root, out, {}); }

    int stopOf(const std::vector<juce::Component*>& stops, const juce::Component* focused)
    {
        for (auto* at = focused; at != nullptr; at = at->getParentComponent())
            if (const auto found = std::find(stops.begin(), stops.end(), at); found != stops.end())
                return static_cast<int>(found - stops.begin());
        return -1;
    }

    // ---- The mark ----

    Mark::Mark(const coolsynth::kit::Skin& s) : skin(s)
    {
        setInterceptsMouseClicks(false, false);
        setAccessible(false);
        setWantsKeyboardFocus(false);
        setVisible(false);
    }

    juce::Rectangle<float> Mark::lineArea() const noexcept
    {
        // the line's middle: 1 px outside the outline and half the line's width further; inside, 1 px in and half more
        const float middle = gap + width * 0.5f;
        return shown.inside ? shown.area.reduced(middle) : shown.area.expanded(middle);
    }

    void Mark::showAround(const coolsynth::controls::FocusOutline& outline)
    {
        shown = outline;
        const auto bounds = (outline.inside ? outline.area : outline.area.expanded(gap + width)).getSmallestIntegerContainer();
        setBounds(bounds);
        setVisible(true);
        repaint();
    }

    void Mark::hideMark()
    {
        if (isVisible())
            setVisible(false);
    }

    void Mark::paint(juce::Graphics& g)
    {
        const auto line = lineArea().translated(static_cast<float>(-getX()), static_cast<float>(-getY()));
        // its corners: the outline's radius plus 3 at the outer edge, so the line's middle at plus 2; inside, minus 2
        const float radius = juce::jmax(0.0f, shown.inside ? shown.radius - gap - width * 0.5f : shown.radius + gap + width * 0.5f);
        coolsynth::kit::noteDrawn("focus", line.expanded(width * 0.5f));
        g.setColour(skin.colours.number);
        g.drawRoundedRectangle(line, radius, width);
    }
}
