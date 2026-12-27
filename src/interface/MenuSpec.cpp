#include "interface/MenuSpec.h"

namespace coolsynth::ui::menu
{
    juce::PopupMenu popupOf(const Spec& spec)
    {
        std::function<void(juce::PopupMenu&, const std::vector<Item>&)> add = [&add](juce::PopupMenu& into, const std::vector<Item>& items)
        {
            for (const auto& item : items)
            {
                if (item.kind == Item::Kind::separator)
                    into.addSeparator();
                else if (item.kind == Item::Kind::head || (item.id == 0 && item.children.empty()))
                    into.addSectionHeader(item.text);
                else
                {
                    juce::PopupMenu::Item row(item.text);
                    row.itemID = item.id;
                    row.isEnabled = item.enabled;
                    row.isTicked = item.ticked;
                    row.shortcutKeyDescription = item.children.empty() ? item.right : juce::String();
                    if (! item.children.empty())
                    {
                        juce::PopupMenu sub;
                        add(sub, item.children);
                        row.subMenu = std::make_unique<juce::PopupMenu>(std::move(sub));
                    }
                    into.addItem(std::move(row));
                }
            }
        };
        juce::PopupMenu menu;
        if (spec.head.isNotEmpty())
            menu.addSectionHeader(spec.head);
        add(menu, spec.above);
        for (const auto& column : spec.columns)
        {
            if (column.head.isNotEmpty())
                menu.addSectionHeader(column.head);
            add(menu, column.items);
        }
        return menu;
    }
}
