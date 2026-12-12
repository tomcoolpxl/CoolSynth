#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

#include <algorithm>
#include <vector>

/*
    A raised box's soft shadow (0.11.0 repair, q12's floatShadow 0 8px 24px), for a box whose own component has no room
    round it for one: the opened card, a knob's box, the Matrix's box. A component of its own beside the box, drawn from
    kit::drawSoftShadow's kept picture. It takes no mouse at all, is no part of the screen reader's tree or the UiMap,
    never changes the box's bounds, names or hit areas, and moves and repaints only when the box moves, changes size,
    shows or hides.
*/
namespace coolsynth::panel
{
    class FloatShadow final : public juce::Component, private juce::ComponentListener
    {
    public:
        /** `box`'s shadow: its plate the box's bounds less `roomBelow` at its foot, `corner` round. `levelsUp` 1: the box
            is a child of the component that holds the shadow, and the shadow lies just behind it. 2: the box lies inside
            a child of it (the Matrix's box in the Matrix), and the shadow lies just in front of that child, the plate
            cut out of it, so it is not clipped by that child's bounds. */
        FloatShadow(const kit::Skin& s, juce::Component& b, float room, float c = 6.0f, int up = 1)
            : skin(s), box(&b), roomBelow(room), corner(c), levelsUp(juce::jmax(1, up))
        {
            setInterceptsMouseClicks(false, false);
            setAccessible(false);
            setWantsKeyboardFocus(false);
            setMouseClickGrabsKeyboardFocus(false);
            setVisible(false);
            watch();
        }

        ~FloatShadow() override
        {
            for (auto& w : watched)
                if (auto* c = w.getComponent())
                    c->removeComponentListener(this);
        }

        void paint(juce::Graphics& g) override
        {
            if (! plateHere.isEmpty())
                kit::drawSoftShadow(g, skin, plateHere, corner, &kept);
        }

        /** The plate it is drawn round, in its holder's pixels; empty while hidden (for tests). */
        [[nodiscard]] juce::Rectangle<float> plate() const { return isVisible() ? plateHere + getPosition().toFloat() : juce::Rectangle<float>(); }

    private:
        /** The component that holds it: the box's parent, or its parent's parent. */
        juce::Component* holder() const
        {
            auto* at = box.getComponent();
            for (int i = 0; at != nullptr && i < levelsUp; ++i)
                at = at->getParentComponent();
            return at;
        }

        /** Listens to the box and the components between it and the holder; only what changed is added or taken off, so
            this is safe inside their own calls. */
        void watch()
        {
            std::vector<juce::Component*> now;
            auto* at = box.getComponent();
            for (int i = 0; at != nullptr && i < levelsUp; ++i)
            {
                now.push_back(at);
                at = at->getParentComponent();
            }
            for (auto it = watched.begin(); it != watched.end();)
            {
                auto* c = it->getComponent();
                if (c == nullptr || std::find(now.begin(), now.end(), c) == now.end())
                {
                    if (c != nullptr)
                        c->removeComponentListener(this);
                    it = watched.erase(it);
                }
                else
                    ++it;
            }
            for (auto* c : now)
            {
                bool known = false;
                for (auto& w : watched)
                    known = known || w.getComponent() == c;
                if (! known)
                {
                    c->addComponentListener(this);
                    watched.emplace_back(c);
                }
            }
            place();
        }

        void place()
        {
            auto* b = box.getComponent();
            auto* h = holder();
            if (b == nullptr || h == nullptr)
            {
                setVisible(false);
                return;
            }
            if (getParentComponent() != h)
                h->addChildComponent(*this);
            restack(*h, *b);
            bool shown = true;
            for (auto* at = b; at != nullptr && at != h; at = at->getParentComponent())
                shown = shown && at->isVisible();
            const auto plateInHolder = h->getLocalArea(b, b->getLocalBounds().toFloat().withTrimmedBottom(roomBelow));
            const auto area = kit::softShadowArea(plateInHolder).getSmallestIntegerContainer();
            const auto plateNow = plateInHolder - area.getPosition().toFloat();
            if (plateNow != plateHere && shown)
                repaint(); // the same bounds, the plate moved inside them
            plateHere = plateNow;
            setBounds(area);
            setVisible(shown);
        }

        /** Just behind the box (a child of the holder), or just in front of the holder's child the box lies in. */
        void restack(juce::Component& h, juce::Component& b)
        {
            juce::Component* top = &b;
            while (top->getParentComponent() != nullptr && top->getParentComponent() != &h)
                top = top->getParentComponent();
            if (top == &b)
            {
                toBehind(&b);
                return;
            }
            auto* next = h.getChildComponent(h.getIndexOfChildComponent(top) + 1);
            if (next == this)
                return;
            if (next == nullptr)
                toFront(false);
            else
                toBehind(next);
        }

        void componentMovedOrResized(juce::Component&, bool, bool) override { place(); }
        void componentVisibilityChanged(juce::Component&) override { place(); }
        void componentBroughtToFront(juce::Component&) override { place(); }
        void componentParentHierarchyChanged(juce::Component&) override { watch(); }
        void componentBeingDeleted(juce::Component& c) override
        {
            c.removeComponentListener(this);
            for (auto it = watched.begin(); it != watched.end();)
                it = it->getComponent() == &c || it->getComponent() == nullptr ? watched.erase(it) : it + 1;
            if (&c == box.getComponent())
            {
                box = nullptr;
                setVisible(false);
            }
        }

        const kit::Skin& skin;
        juce::Component::SafePointer<juce::Component> box;
        std::vector<juce::Component::SafePointer<juce::Component>> watched;
        float roomBelow, corner;
        int levelsUp;
        juce::Rectangle<float> plateHere; // in its own pixels
        juce::Image kept;                  // its picture, held while it lives
    };
}
