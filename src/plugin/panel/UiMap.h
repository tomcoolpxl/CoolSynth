#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The map of names (D375, WP04; docs/design/INTERFACE_ARCHITECTURE.md "Reaching every control by name"): every
    control of the new panel registers a name as it is built ("macro.1", "prefs", "list.row.3"). The MCP's read_screen
    prints it with values, click and screenshot find a component by name, and tests find controls through it, never by
    position among siblings. No paint is needed first. Message thread.
*/
namespace coolsynth::panel
{
    class UiMap
    {
    public:
        void add(const juce::String& name, juce::Component& component, std::function<juce::String()> valueText = {})
        {
            remove(name);
            entries.push_back({ name, &component, std::move(valueText) });
        }

        /** A second name for a name already in the map. */
        void addAlias(const juce::String& alias, const juce::String& name)
        {
            // one meaning per second name: a menu opened again names its rows anew (WP31's "menu.pin", "menu.unpin")
            for (auto i = aliases.begin(); i != aliases.end();)
                i = i->alias == alias ? aliases.erase(i) : i + 1;
            aliases.push_back({ alias, name });
        }

        /** Takes a second name out (the opened card's knobs, which the card's names lead to while it is open). */
        void removeAlias(const juce::String& alias)
        {
            for (auto i = aliases.begin(); i != aliases.end();)
                i = i->alias == alias ? aliases.erase(i) : i + 1;
        }

        /** Takes every name of the component out, its aliases with them. */
        void remove(juce::Component& component)
        {
            for (auto i = entries.begin(); i != entries.end();)
                if (i->component == &component)
                {
                    removeAliasesOf(i->name);
                    i = entries.erase(i);
                }
                else
                    ++i;
        }

        [[nodiscard]] juce::Component* find(const juce::String& name) const
        {
            for (const auto& e : entries)
                if (e.name == name)
                    return e.component;
            for (const auto& a : aliases)
                if (a.alias == name)
                    return find(a.name);
            // an alias names its parts too: "volumeB.menu.Reset" is "fader.layerB.menu.Reset" (0.10.0)
            for (const auto& a : aliases)
                if (name.startsWith(a.alias + "."))
                    return find(a.name + name.substring(a.alias.length()));
            return nullptr;
        }

        /** The name a component is known by, or empty. */
        [[nodiscard]] juce::String nameOf(const juce::Component& component) const
        {
            for (const auto& e : entries)
                if (e.component == &component)
                    return e.name;
            return {};
        }

        /** Every name with its value, in the order added, for the MCP's read_screen: one line each, "name: value". */
        [[nodiscard]] juce::String describe() const
        {
            juce::StringArray lines;
            for (const auto& e : entries)
                lines.add(e.name + (e.valueText ? ": " + e.valueText() : juce::String()));
            return lines.joinIntoString("\n");
        }

        struct Entry
        {
            juce::String name;
            juce::Component* component = nullptr;
            std::function<juce::String()> valueText;
        };
        [[nodiscard]] const std::vector<Entry>& all() const noexcept { return entries; }

        struct Alias
        {
            juce::String alias, name;
        };
        [[nodiscard]] const std::vector<Alias>& allAliases() const noexcept { return aliases; }

    private:
        void remove(const juce::String& name)
        {
            for (auto i = entries.begin(); i != entries.end();)
                i = i->name == name ? entries.erase(i) : i + 1;
        }

        void removeAliasesOf(const juce::String& name)
        {
            for (auto i = aliases.begin(); i != aliases.end();)
                i = i->name == name ? aliases.erase(i) : i + 1;
        }

        std::vector<Entry> entries;
        std::vector<Alias> aliases;
    };
}
