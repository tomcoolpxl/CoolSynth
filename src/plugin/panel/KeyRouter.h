#pragma once

#include <functional>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    Key presses sent to the panel as the window's peer sends them (WP12), with no window: to the focused control
    (focus::current()), then up its parents until one takes the key (juce::ComponentPeer::handleKeyPress, JUCE 9.0.5
    windows/juce_ComponentPeer.cpp 219-248). The editor itself moves the focus on Tab, F6 and the rest, so nothing here
    walks the focus. Used by the tests and the MCP's `keys` tool; never sends a key to the system. Message thread.
*/
namespace coolsynth::panel
{
    class KeyRouter
    {
    public:
        /** `top`: the editor. `menuKey`: what the Menu key does (it reaches JUCE's window only as a key going down). */
        KeyRouter(juce::Component& top, std::function<bool()> menuKey = {});

        /** One key, by its words: "Tab", "Shift+Tab", "F6", "Return", "Space", "Escape", "Up", "Page Down", "Home",
            "Delete", "Backspace", "Shift+F10", "Menu", "Ctrl+Z", "a". False when it is not a key. */
        bool press(const juce::String& words);
        /** One key: true when a component took it. */
        bool press(const juce::KeyPress& key);
        /** A key by its words, or none. "Menu" is none: press() takes it by its words. */
        [[nodiscard]] static std::optional<juce::KeyPress> parse(const juce::String& words);

    private:
        juce::Component& top;
        std::function<bool()> menu;
    };
}
