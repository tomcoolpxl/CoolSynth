#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    A menu as data: its rows, columns and heads, what every menu of the interface is built as (a setting's, a slot's, a
    route's field, a sound's row). The panel draws it in its own look (panel/Menu.h); the web editor opens it as JUCE's
    PopupMenu over the page (popupOf). No drawing here.
*/
namespace coolsynth::ui::menu
{
    struct Item
    {
        enum class Kind { row, separator, head }; // head (0.35.0): a group's name inside a column, 18 high
        Kind kind = Kind::row;
        juce::String text, right; // right: a shortcut or a submenu's arrow
        int id = 0;               // handed back when picked; 0 is never a row's
        bool enabled = true, ticked = false;
        bool lens = false;        // a lens before its words, lit while ticked, in a menu that is not a choice (D404: Solo)
        std::vector<Item> children; // rows of its own, opened beside it (its right-hand words "›" when it has none)
        bool choice = false;        // its rows a choice: each with a lens, the ticked one lit (Change type ›)
        juce::String group;         // a submenu's row: the group it sits in for a screen reader, its rules drawn as
                                    // they are (0.9.6, TODO 57: Modulate with's Envelopes, LFOs and random...)
        juce::String name;          // a second name in the map beside its words (WP31: "pin", "unpin", a submenu's "3")
        // 0.35.0 (D672): a small picture before its words (the Arp's Pattern menu), `pictureWidth` wide and 18 high,
        // drawn into the rectangle given, its ink at the row's alpha
        std::function<void(juce::Graphics&, juce::Rectangle<float>)> picture;
        float pictureWidth = 0.0f;
    };

    struct Column
    {
        juce::String head; // empty: none
        std::vector<Item> items;
    };

    struct Spec
    {
        juce::String head;          // the menu's head line, empty for none (a column's own heads stand instead)
        bool choice = false;        // every row with a lens, the ticked one lit
        std::vector<Column> columns; // one, or a group each side by side
        std::vector<Item> above;     // rows across the whole menu above its groups (D405: Scaled by's "None")
        // its name in the board's map while it is open (D443, WP10 chunk 6), and each row's as "<name>.<its words>",
        // so the MCP reads, clicks and pictures it; empty: none
        juce::String mapName;
    };

    /** A row picked by its id, with its words, its right-hand words and whether it can be picked. */
    [[nodiscard]] inline Item row(int id, const juce::String& text, const juce::String& right = {}, bool enabled = true)
    {
        Item i;
        i.text = text;
        i.right = right;
        i.id = id;
        i.enabled = enabled;
        return i;
    }

    /** A thin rule between rows. */
    [[nodiscard]] inline Item rule()
    {
        Item i;
        i.kind = Item::Kind::separator;
        return i;
    }

    /** The menu as JUCE's PopupMenu, for a place with no panel (the web editor, LinkBridge): the head and the columns'
        heads as section heads, a row's own rows a submenu, its right-hand words its shortcut's place, a dim row with no
        id (words only) a section head. */
    [[nodiscard]] juce::PopupMenu popupOf(const Spec&);
}
