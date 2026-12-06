#pragma once

#include <map>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The panel as a screen reader gets it (WP12), with no window: JUCE gives a component's handler only with a window
    (Component::getAccessibilityHandler), but createAccessibilityHandler() is public and needs none. This walks a
    component as JUCE's AccessibilityHandler::getChildren does (JUCE 9.0.5, accessibility/juce_AccessibilityHandler.cpp
    198-274): a focus container's children through juce::FocusTraverser's getAllComponents, each one's handler (its own,
    or its nearest accessible parent's), dropped when its state is not focusable, an ignored or hidden one replaced by its
    first unignored child. Where JUCE asks the window whether a part is on the screen, this asks only its parents.

    Each element prints as one line: its depth, role, name, value text, range, states, actions and description. The
    tests, the MCP's read_access and read_screen's FOCUS line read it. Message thread.
*/
namespace coolsynth::panel
{
    class AccessTree
    {
    public:
        struct Element
        {
            int depth = 0;
            juce::Component* component = nullptr;
            juce::AccessibilityRole role = juce::AccessibilityRole::unspecified;
            juce::String name, value, description, help;
            bool hasValue = false, readOnly = false, hasRange = false;
            double minimum = 0.0, maximum = 0.0, interval = 0.0, number = 0.0;
            juce::AccessibleState state;
            bool enabled = true;
            juce::StringArray actions;
        };

        /** The tree under `root` (the editor, a section, a card). */
        explicit AccessTree(juce::Component& root);

        [[nodiscard]] const std::vector<Element>& elements() const noexcept { return all; }
        /** The element of `c`, or null when it is not in the tree. */
        [[nodiscard]] const Element* find(const juce::Component* c) const;
        /** Every element, one line each, indented by depth. */
        [[nodiscard]] juce::String print() const;
        /** One element's line. */
        [[nodiscard]] static juce::String line(const Element&);
        [[nodiscard]] static juce::String roleName(juce::AccessibilityRole);
        /** One element of `c` alone, its own handler made now (the FOCUS line): role, name, value, states. */
        [[nodiscard]] static Element elementOf(juce::Component& c, int depth = 0);
        /** Runs one of an element's actions, through a handler made now (a test pressing as Narrator's Invoke does). */
        static bool act(juce::Component& c, juce::AccessibilityActionType);

    private:
        juce::AccessibilityHandler* handlerOf(juce::Component* c);
        juce::AccessibilityHandler* enclosing(juce::Component* c);
        bool ignoredOrHidden(juce::AccessibilityHandler&);
        juce::AccessibilityHandler* firstUnignored(juce::AccessibilityHandler*);
        std::vector<juce::AccessibilityHandler*> childrenOf(juce::AccessibilityHandler&);
        void walk(juce::AccessibilityHandler&, int depth);
        static void fill(Element&, juce::AccessibilityHandler&);

        juce::Component& top;
        std::map<juce::Component*, std::unique_ptr<juce::AccessibilityHandler>> made;
        std::vector<Element> all;
    };
}
