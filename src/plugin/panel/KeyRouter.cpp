#include "plugin/panel/KeyRouter.h"

#include "plugin/panel/Focus.h"
#include "ui/controls/SettingValue.h"

namespace coolsynth::panel
{
    KeyRouter::KeyRouter(juce::Component& t, std::function<bool()> menuKey) : top(t), menu(std::move(menuKey)) {}

    std::optional<juce::KeyPress> KeyRouter::parse(const juce::String& words)
    {
        juce::StringArray parts;
        parts.addTokens(words.trim(), "+", {});
        parts.trim();
        parts.removeEmptyStrings();
        if (parts.isEmpty())
            return std::nullopt;
        // "Ctrl++" or a lone "+": the plus key
        if (words.trim().endsWith("++") || words.trim() == "+")
            parts.add("+");
        int mods = 0;
        for (int i = 0; i < parts.size() - 1; ++i)
        {
            const auto m = parts[i].toLowerCase();
            if (m == "shift")
                mods |= juce::ModifierKeys::shiftModifier;
            else if (m == "ctrl" || m == "control" || m == "cmd" || m == "command")
                mods |= juce::ModifierKeys::commandModifier;
            else if (m == "alt" || m == "option")
                mods |= juce::ModifierKeys::altModifier;
            else
                return std::nullopt;
        }
        const auto name = parts[parts.size() - 1];
        const auto lower = name.toLowerCase().removeCharacters(" ");
        struct Named { const char* word; int code; };
        static const Named named[] {
            { "tab", juce::KeyPress::tabKey }, { "return", juce::KeyPress::returnKey }, { "enter", juce::KeyPress::returnKey },
            { "space", juce::KeyPress::spaceKey }, { "escape", juce::KeyPress::escapeKey }, { "esc", juce::KeyPress::escapeKey },
            { "up", juce::KeyPress::upKey }, { "down", juce::KeyPress::downKey }, { "left", juce::KeyPress::leftKey },
            { "right", juce::KeyPress::rightKey }, { "pageup", juce::KeyPress::pageUpKey }, { "pagedown", juce::KeyPress::pageDownKey },
            { "home", juce::KeyPress::homeKey }, { "end", juce::KeyPress::endKey }, { "delete", juce::KeyPress::deleteKey },
            { "backspace", juce::KeyPress::backspaceKey }, { "f1", juce::KeyPress::F1Key }, { "f2", juce::KeyPress::F2Key },
            { "f3", juce::KeyPress::F3Key }, { "f4", juce::KeyPress::F4Key }, { "f5", juce::KeyPress::F5Key }, { "f6", juce::KeyPress::F6Key },
            { "f7", juce::KeyPress::F7Key }, { "f8", juce::KeyPress::F8Key }, { "f9", juce::KeyPress::F9Key }, { "f10", juce::KeyPress::F10Key },
            { "f11", juce::KeyPress::F11Key }, { "f12", juce::KeyPress::F12Key } };
        for (const auto& n : named)
            if (lower == n.word)
                return juce::KeyPress(n.code, juce::ModifierKeys(mods), 0);
        if (name.length() == 1)
        {
            // a letter as the window gives it: its upper case as the key's code, the character typed as its text
            const auto c = name[0];
            const auto shifted = (mods & juce::ModifierKeys::shiftModifier) != 0;
            const juce::juce_wchar typed = (mods & (juce::ModifierKeys::commandModifier | juce::ModifierKeys::altModifier)) != 0
                                               ? 0
                                               : (shifted ? juce::CharacterFunctions::toUpperCase(c) : c);
            const int code = juce::CharacterFunctions::isLetter(c) ? static_cast<int>(juce::CharacterFunctions::toUpperCase(c)) : static_cast<int>(c);
            return juce::KeyPress(code, juce::ModifierKeys(mods), typed);
        }
        return std::nullopt;
    }

    bool KeyRouter::press(const juce::String& words)
    {
        if (words.trim().equalsIgnoreCase("menu"))
        {
            focus::noteKeys();
            return menu && menu();
        }
        const auto key = parse(words);
        if (! key.has_value())
            return false;
        (void) press(*key);
        return true;
    }

    bool KeyRouter::press(const juce::KeyPress& key)
    {
        focus::noteKeys();
        coolsynth::controls::keyOnlyShowsMark() = false; // the MCP's keys act at once (U5 is for a key after a click)
        auto* target = focus::current();
        // a focus left on something hidden (a closed menu keeps it) does not take the key: the top does (0.10.4)
        if (target == nullptr || (target != &top && (! top.isParentOf(target) || ! focus::shownWithin(target, &top))))
            target = &top;
        for (auto* at = target; at != nullptr; at = at->getParentComponent())
        {
            const juce::Component::SafePointer<juce::Component> safe(at);
            if (at->keyPressed(key))
                return true;
            if (safe == nullptr || at == &top)
                break;
        }
        return false;
    }
}
