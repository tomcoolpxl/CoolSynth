#include "RemoteControlPages.h"

#include <algorithm>

#include "interface/InterfaceModel.h"

namespace coolsynth::plugin
{
    namespace
    {
        using coolsynth::ui::InterfaceModel;
    }

    std::vector<RemotePage> remotePages(const InterfaceModel& model)
    {
        std::vector<RemotePage> pages;

        auto add = [&pages](const juce::String& section, const InterfaceModel::KnobPage& page)
        {
            RemotePage remote;
            remote.section = section;
            remote.name = page.name;
            remote.parameterIds = page.ids; // a blank stays empty: nullptr to the host (remoteControlsPageFill)
            // An id from the page's place on the panel, so a host keeps its place when the list is rebuilt; another
            // page that happens to hash alike takes the next free number.
            auto id = static_cast<std::uint32_t>(juce::String(section + "/" + page.name).hashCode()) & 0x7fffffffu;
            for (bool taken = true; taken;)
            {
                taken = std::any_of(pages.begin(), pages.end(), [id](const RemotePage& p) { return p.id == id; });
                if (taken)
                    id = (id + 1) & 0x7fffffffu;
            }
            remote.id = id;
            pages.push_back(std::move(remote));
        };
        auto addCard = [&](const InterfaceModel::KnobsCard& card)
        {
            const auto where = model.cardWhere(card);
            for (const auto& page : model.knobPagesOf(card))
                add(where, page);
        };

        addCard({}); // the Macros page first (D447)
        for (int layer = 0; layer < 2; ++layer)
            for (const auto& card : model.cardsOf(layer))
                addCard(card);
        for (const auto& card : model.masterCards())
            addCard(card);
        return pages;
    }

    int openRemotePage(const InterfaceModel& model, const std::vector<RemotePage>& pages)
    {
        // the card a controller's knobs follow and its page (the Macros page with the lid closed)
        const auto section = model.cardWhere(model.controllerCard());
        const auto name = model.controllerPage().name;
        for (std::size_t i = 0; i < pages.size(); ++i)
            if (pages[i].section == section && pages[i].name == name)
                return static_cast<int>(i);
        return -1;
    }

    bool samePages(const std::vector<RemotePage>& a, const std::vector<RemotePage>& b)
    {
        if (a.size() != b.size())
            return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (a[i].id != b[i].id || a[i].name != b[i].name || a[i].section != b[i].section || a[i].parameterIds != b[i].parameterIds)
                return false;
        return true;
    }
}
