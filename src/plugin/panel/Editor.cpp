#include "plugin/panel/Editor.h"

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/panel/Menu.h"

/*
    Layout: coolsynth-etched-window.html, states "Lid open" and "Matrix, list", width 1280, measured with one CSS pixel
    on one device pixel (build/wp05-measure/). The section is the drawing's .sec under the knobs (324.34 to 979.64 with
    the lid open on layer A), here at 324, 0.34 higher, as the sound list (see PlayStrip.cpp); in its own coordinates
    everything is where the drawing has it. Its 1 px bottom line in --line is the .sec's.
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        // The tabs (.cap2, the chosen one .cap2.hot): their words and 12 each side (a 1 px edge and 11), on whole pixels and
        // 8 apart (D406); the other layer's box (.other) 16 after them to the row's end, 1263
        constexpr float rowTop = 10.0f, rowHeight = 26.0f, tabsX = 17.0f, tabGap = 8.0f, boxGap = 16.0f, rowEnd = 1263.0f;
        const char* const tabWords[] { "Layer A", "Layer B", "Matrix" };
        float tabWidth(int i) { return std::ceil(widthOf(type::cap(), juce::String(tabWords[i]).toUpperCase()) + 24.0f); }
        const char* const tabNames[] { "tab.layerA", "tab.layerB", "tab.matrix" };
    }

    /** A tab (.cap2, .cap2.hot when chosen): it paints all of itself, since its look follows the choice. */
    class Editor::Tab final : public juce::Component, public Clickable
    {
    public:
        Tab(Editor& o, int i) : owner(o), index(i)
        {
            setTitle(tabWords[i]);
            setMouseClickGrabsKeyboardFocus(false); // see Board::mouseDown
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setHelpText(juce::String(i == 2 ? "Matrix: all modulation in this sound" : tabWords[i]) + dot + "click"
                        + (i < 2 ? dot + "right-click: menu" : juce::String()));
        }

        bool chosen = false;

        void click() override
        {
            if (owner.showTab)
                owner.showTab(index);
        }

        void paint(juce::Graphics& g) override
        {
            const auto& skin = owner.skin();
            kit::drawCap(g, skin, getLocalBounds().toFloat(), chosen);
            letterCaps(g, type::cap(), chosen ? skin.colours.hotInk : skin.colours.capInk, juce::String(tabWords[index]).toUpperCase(), 12.0f,
                       static_cast<float>(getHeight()) * 0.5f);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && index < 2)
                owner.showLayerMenu(index); // the layer's actions (D404)
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            auto actions = juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); });
            if (index < 2)
                actions.addAction(juce::AccessibilityActionType::showMenu, [this] { owner.showLayerMenu(index); });
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button, std::move(actions));
        }

    private:
        Editor& owner;
        const int index;
    };

    /** The other layer as a thin box (.other): its name, its blocks, "click to edit". Drawn into the section's kept
        image; a click shows that layer's tab, as the two-faces mock-up does. */
    class Editor::Other final : public juce::Component, public Clickable
    {
    public:
        explicit Other(Editor& o) : owner(o)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void click() override
        {
            if (owner.showTab && owner.view.tab < 2)
                owner.showTab(owner.view.tab == 1 ? 0 : 1);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        Editor& owner;
    };

    Editor::Editor(Context c, coolsynth::ui::ViewState& v, coolsynth::ui::InterfaceModel& m, UiMap& names, std::function<void(int)> show,
                   std::function<void()> onChange)
        : Section(std::move(c)), view(v), model(m), map(names), showTab(std::move(show)), changed(std::move(onChange))
    {
        for (int i = 0; i < 3; ++i)
        {
            auto tab = std::make_unique<Tab>(*this, i);
            addAndMakeVisible(*tab);
            auto& t = *tab;
            map.add(tabNames[i], t, [&t, i] { return juce::String("tab, ") + tabWords[i] + (t.chosen ? " (shown)" : ""); });
            tabs[static_cast<std::size_t>(i)] = std::move(tab);
        }
        other = std::make_unique<Other>(*this);
        addChildComponent(*other);
        layOutRow();
        map.add("editor", *this);
        map.add("tab.other", *other, [this] { return "button, " + shownOther + " (a click shows that layer)"; });
        lookAgain();
    }

    Editor::~Editor() = default;

    void Editor::layOutRow()
    {
        float x = tabsX;
        for (int i = 0; i < 3; ++i)
        {
            const juce::Rectangle<float> area { x, rowTop, tabWidth(i), rowHeight };
            tabs[static_cast<std::size_t>(i)]->setBounds(area.toNearestInt());
            x = area.getRight() + tabGap;
        }
        otherArea = { x - tabGap + boxGap, rowTop, rowEnd - (x - tabGap + boxGap), rowHeight };
        other->setBounds(otherArea.toNearestInt());
    }

    juce::String Editor::otherNow() const
    {
        // The other layer and what makes its sound, as the two-faces mock-up writes it: its sources and filters in
        // order, then the amp. GAP (WP05 question): an empty layer has no blocks; here it reads "empty"
        const int layer = view.tab == 1 ? 0 : 1;
        juce::StringArray blocks;
        if (! model.layerEmpty(layer))
        {
            for (int section = 0; section < 2; ++section)
                for (const auto& slot : model.slotsOf(section, layer))
                    if (! slot.empty)
                        blocks.add(slot.typeName);
            blocks.add("Amp");
        }
        return juce::String(layer == 0 ? "Layer A" : "Layer B") + "\n" + (blocks.isEmpty() ? juce::String("empty") : blocks.joinIntoString(arrow));
    }

    void Editor::showLayerMenu(int layer)
    {
        layer = juce::jlimit(0, 1, layer);
        const juce::String name = layer == 0 ? "Layer A" : "Layer B", other = layer == 0 ? "B" : "A";
        // the panel's menu look (D402); the words are D404's. GAP (D404 question): Solo's lens shows unlit while it is
        // off, as a cap's lens does; and the tab carries no mark of Solo yet (it waits for a drawing)
        using Item = Menu::Item;
        Menu::Spec spec;
        spec.head = name;
        spec.columns.push_back({});
        auto& items = spec.columns.front().items;
        items.push_back({ Item::Kind::row, "Copy to layer " + other, {}, copyToOther });
        items.push_back({ Item::Kind::row, "Swap A and B", {}, swap });
        items.push_back({ Item::Kind::row, "Double", {}, doubleLayer });
        items.push_back({ Item::Kind::row, "Other layer: octave down", {}, octaveDown });
        items.push_back({ Item::Kind::row, "Other layer: octave up", {}, octaveUp });
        items.push_back({ Item::Kind::separator });
        items.push_back({ Item::Kind::row, "Solo", {}, solo, true, model.soloLayer() == layer, true });
        items.push_back({ Item::Kind::row, "Clear", {}, clear });
        auto& near = *tabs[static_cast<std::size_t>(layer)];
        juce::Component::SafePointer<Editor> self(this);
        Menu::showFor(near, std::move(spec), [self, layer](int chosen)
        {
            if (self == nullptr || chosen == 0)
                return;
            auto& m = self->model;
            // the model's actions of the Layers page (D196), for this layer
            switch (chosen)
            {
                case copyToOther: m.doLayerAction(0, layer); break;
                case swap:        m.doLayerAction(2, layer); break;
                case doubleLayer: m.doLayerAction(3, layer); break;
                case octaveDown:  m.doLayerAction(4, layer); break;
                case octaveUp:    m.doLayerAction(5, layer); break;
                case solo:        m.doLayerAction(6, layer); break;
                case clear:       m.clearLayer(layer); break;
                default:          return;
            }
            if (self->changed)
                self->changed();
        });
    }

    juce::String Editor::says() const
    {
        const int tab = juce::jlimit(0, 2, view.tab);
        return juce::String(tabWords[tab]) + (tab < 2 ? "; the other layer's box: " + shownOther.replace("\n", ", ") + ", click to edit (tab.other)" : juce::String());
    }

    void Editor::lookAgain()
    {
        if (auto now = otherNow(); now != shownOther)
        {
            shownOther = std::move(now);
            const auto lines = juce::StringArray::fromLines(shownOther);
            other->setTitle(lines[0] + ", " + lines[1]);
            other->setHelpText(lines[0] + ": " + lines[1] + dot + "click: edit");
            remake();
        }
        poll();
    }

    void Editor::poll()
    {
        if (view.tab == shownTab)
            return;
        const bool boxBefore = shownTab >= 0 && shownTab < 2;
        shownTab = view.tab;
        for (int i = 0; i < 3; ++i)
        {
            auto& t = *tabs[static_cast<std::size_t>(i)];
            if (t.chosen != (i == shownTab))
            {
                t.chosen = i == shownTab;
                repaints().ask(t);
            }
        }
        other->setVisible(shownTab < 2);
        if (boxBefore != (shownTab < 2))
            remake(); // the box is in the kept image
        if (shownTab < 2)
            lookAgain(); // the other layer is another one now
    }

    void Editor::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        if (view.tab < 2)
        {
            // .other: 3 round, a dashed 1 px edge in --dash, padding 10, its words 10 apart
            juce::Path edge, dashed;
            edge.addRoundedRectangle(otherArea.reduced(0.5f), 2.5f);
            const float dashes[] { 3.0f, 3.0f };
            juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
            g.setColour(p.dash);
            g.fillPath(dashed);
            const auto lines = juce::StringArray::fromLines(shownOther);
            const auto font = type::silk();
            const float middle = otherArea.getCentreY(), x = otherArea.getX() + 11.0f;
            const auto name = lines[0].toUpperCase();
            kit::noteDrawn("box", otherArea);
            letterCaps(g, font, p.ink, name, x, middle);
            letterCaps(g, font, p.dim, lines[1].toUpperCase(), x + widthOf(font, name) + 10.0f, middle);
            const auto end = juce::String("click to edit").toUpperCase();
            letterCaps(g, font, p.dim, end, otherArea.getRight() - 11.0f - widthOf(font, end), middle);
        }
        paintRule(g, static_cast<float>(getHeight()) - 1.0f);
    }
}
