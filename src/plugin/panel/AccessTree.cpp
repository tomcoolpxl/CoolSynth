#include "plugin/panel/AccessTree.h"

#include <algorithm>

namespace coolsynth::panel
{
    namespace
    {
        /** JUCE asks the window whether a part is on the screen; with none, its parents only. */
        bool visibleUpTo(const juce::Component& c, const juce::Component& top)
        {
            for (auto* at = &c; at != nullptr && at != &top; at = at->getParentComponent())
            {
                if (! at->isVisible())
                    return false;
                if (auto* parent = at->getParentComponent(); parent != nullptr && at->getBoundsInParent().getIntersection(parent->getLocalBounds()).isEmpty())
                    return false;
            }
            return true;
        }
    }

    AccessTree::AccessTree(juce::Component& root) : top(root)
    {
        if (auto* h = handlerOf(&root))
        {
            Element e;
            e.depth = 0;
            fill(e, *h);
            all.push_back(std::move(e));
            for (auto* child : childrenOf(*h))
                walk(*child, 1);
        }
    }

    juce::AccessibilityHandler* AccessTree::handlerOf(juce::Component* c)
    {
        if (c == nullptr || ! c->isAccessible())
            return nullptr;
        auto& kept = made[c];
        if (kept == nullptr)
            kept = c->createAccessibilityHandler();
        return kept.get();
    }

    juce::AccessibilityHandler* AccessTree::enclosing(juce::Component* c)
    {
        for (auto* at = c; at != nullptr; at = at->getParentComponent())
        {
            if (auto* h = handlerOf(at))
                return h;
            if (at == &top)
                break;
        }
        return nullptr;
    }

    bool AccessTree::ignoredOrHidden(juce::AccessibilityHandler& h)
    {
        return h.isIgnored() || (! h.getCurrentState().isAccessibleOffscreen() && ! visibleUpTo(h.getComponent(), top));
    }

    juce::AccessibilityHandler* AccessTree::firstUnignored(juce::AccessibilityHandler* h)
    {
        if (h == nullptr || ! ignoredOrHidden(*h))
            return h;
        const auto children = childrenOf(*h);
        for (auto* c : children)
            if (! ignoredOrHidden(*c))
                return c;
        for (auto* c : children)
            if (auto* found = firstUnignored(c); found != nullptr && found != c)
                return found;
        return nullptr;
    }

    std::vector<juce::AccessibilityHandler*> AccessTree::childrenOf(juce::AccessibilityHandler& h)
    {
        auto& component = h.getComponent();
        std::vector<juce::AccessibilityHandler*> children;
        if (! component.isFocusContainer() && &component != &top)
            return children;
        const auto add = [&](juce::Component* focusable)
        {
            if (focusable == nullptr)
                return;
            auto* handler = enclosing(focusable);
            if (handler == nullptr || ! handler->getCurrentState().isFocusable() || ! component.isParentOf(&handler->getComponent()))
                return;
            if (auto* unignored = firstUnignored(handler))
                if (std::find(children.begin(), children.end(), unignored) == children.end())
                    children.push_back(unignored);
        };
        if (auto traverser = component.createFocusTraverser())
        {
            add(traverser->getDefaultComponent(&component));
            for (auto* c : traverser->getAllComponents(&component))
                add(c);
        }
        return children;
    }

    void AccessTree::walk(juce::AccessibilityHandler& h, int depth)
    {
        Element e;
        e.depth = depth;
        fill(e, h);
        all.push_back(std::move(e));
        if (depth > 40)
            return;
        for (auto* child : childrenOf(h))
            walk(*child, depth + 1);
    }

    void AccessTree::fill(Element& e, juce::AccessibilityHandler& h)
    {
        e.component = &h.getComponent();
        e.role = h.getRole();
        e.name = h.getTitle();
        e.description = h.getDescription();
        e.help = h.getHelp();
        e.state = h.getCurrentState();
        e.enabled = h.getComponent().isEnabled();
        if (auto* value = h.getValueInterface())
        {
            e.hasValue = true;
            e.value = value->getCurrentValueAsString();
            e.readOnly = value->isReadOnly();
            const auto range = value->getRange();
            if (range.isValid())
            {
                e.hasRange = true;
                e.minimum = range.getMinimumValue();
                e.maximum = range.getMaximumValue();
                e.interval = range.getInterval();
                e.number = value->getCurrentValue();
            }
        }
        using A = juce::AccessibilityActionType;
        const auto& actions = h.getActions();
        struct Named
        {
            A type;
            const char* word;
        };
        static const Named named[] { { A::press, "press" }, { A::toggle, "toggle" }, { A::focus, "focus" },
                                     { A::showMenu, "showMenu" } };
        for (const auto& n : named)
            if (actions.contains(n.type))
                e.actions.add(n.word);
    }

    AccessTree::Element AccessTree::elementOf(juce::Component& c, int depth)
    {
        Element e;
        e.depth = depth;
        if (auto h = c.createAccessibilityHandler())
            fill(e, *h);
        e.component = &c;
        return e;
    }

    bool AccessTree::act(juce::Component& c, juce::AccessibilityActionType type)
    {
        auto h = c.createAccessibilityHandler();
        return h != nullptr && h->getActions().invoke(type);
    }

    const AccessTree::Element* AccessTree::find(const juce::Component* c) const
    {
        for (const auto& e : all)
            if (e.component == c)
                return &e;
        return nullptr;
    }

    juce::String AccessTree::roleName(juce::AccessibilityRole role)
    {
        using R = juce::AccessibilityRole;
        switch (role)
        {
            case R::button: return "button";
            case R::toggleButton: return "toggleButton";
            case R::radioButton: return "radioButton";
            case R::comboBox: return "comboBox";
            case R::image: return "image";
            case R::slider: return "slider";
            case R::label: return "label";
            case R::staticText: return "staticText";
            case R::editableText: return "editableText";
            case R::menuItem: return "menuItem";
            case R::menuBar: return "menuBar";
            case R::popupMenu: return "popupMenu";
            case R::table: return "table";
            case R::tableHeader: return "tableHeader";
            case R::column: return "column";
            case R::row: return "row";
            case R::cell: return "cell";
            case R::hyperlink: return "hyperlink";
            case R::list: return "list";
            case R::listItem: return "listItem";
            case R::tree: return "tree";
            case R::treeItem: return "treeItem";
            case R::progressBar: return "progressBar";
            case R::group: return "group";
            case R::dialogWindow: return "dialogWindow";
            case R::window: return "window";
            case R::scrollBar: return "scrollBar";
            case R::tooltip: return "tooltip";
            case R::splashScreen: return "splashScreen";
            case R::ignored: return "ignored";
            case R::unspecified: return "unspecified";
        }
        return "unspecified";
    }

    juce::String AccessTree::line(const Element& e)
    {
        juce::String out = juce::String::repeatedString("  ", e.depth) + roleName(e.role) + " \"" + e.name + "\"";
        if (e.hasValue)
            out << " = \"" << e.value << "\"" << (e.readOnly ? " (read only)" : "");
        if (e.hasRange)
            out << " [" << juce::String(e.minimum, 3) << " to " << juce::String(e.maximum, 3) << " by " << juce::String(e.interval, 4) << ", at "
                << juce::String(e.number, 4) << "]";
        juce::StringArray states;
        const auto& s = e.state;
        if (! e.enabled)
            states.add("unavailable");
        if (s.isCheckable())
            states.add("checkable");
        if (s.isChecked())
            states.add("checked");
        if (s.isExpandable())
            states.add(s.isExpanded() ? "expanded" : "collapsed");
        if (s.isSelectable())
            states.add("selectable");
        if (s.isSelected())
            states.add("selected");
        if (! s.isFocusable())
            states.add("not focusable");
        if (! states.isEmpty())
            out << " {" << states.joinIntoString(", ") << "}";
        if (! e.actions.isEmpty())
            out << " <" << e.actions.joinIntoString(", ") << ">";
        if (e.description.isNotEmpty())
            out << " (" << e.description << ")";
        return out;
    }

    juce::String AccessTree::print() const
    {
        juce::StringArray lines;
        for (const auto& e : all)
            lines.add(line(e));
        return lines.joinIntoString("\n");
    }
}
