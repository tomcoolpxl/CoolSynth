#include "plugin/panel/Editor.h"

#include "interface/SlotClipboard.h"
#include "plugin/SynthAudioProcessor.h"

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/TopLayout.h"
#include "ui/kit/BarDraw.h"

/*
    Layout (0.33.0, D652, D653; the drawing docs/design/mockups/title-bar-2026-12-22, its .tbnav): the buttons stand in
    the top bar (the Play strip hosts them, hostIn), after the logo: each group in a recess 38 high (topLayout::barTop, 5
    to 43), the first from 201 (topLayout::navLeft), 12 apart; in each the buttons 5 in, 28 high, in Inter SemiBold 12.
    A joined group's segment (Layer A | Layer B, Play | Synth | Matrix since 0.35.1): its words and 12 each side, no
    lamp; Layer B's half as wide as "+ Layer B" in either state. A button with a lamp (Controls, Keys): 9 in, the lamp 7
    across, 6, its words, 11.
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        namespace tl = topLayout;
        constexpr float plateTop = tl::barTop, buttonTop = tl::buttonTop;
        constexpr float rowHeight = tl::buttonHeight, pairGap = 1.0f, apartGap = 8.0f;
        constexpr float lampLeft = 9.0f, lampRoom = 7.0f, lampGap = 6.0f, wordsRight = 11.0f, plainPad = 12.0f;
        juce::Font navWords() { return type::capBig(); }
        const char* const buttonWords[] { "Layer A", "Layer B", "Matrix", "Play", "Synth", "Controls", "Keys" }; // the Editor view reads Synth (0.35.1)
        const char* const buttonNames[] { "tab.layerA", "tab.layerB", "tab.matrix", "view.play", "view.editor", "view.controls", "view.keys" };
        const juce::String addWords("+ Layer B");
        // Solo and Muted (D406): a small tag 7 after the words, 12 high on its middle, its words 4 in each side
        juce::Font tagWords() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.0f); }
        constexpr float tagHeight = 12.0f, tagPad = 4.0f, tagAfter = 7.0f;
        float tagWidth(const juce::String& tag) { return tag.isEmpty() ? 0.0f : std::ceil(widthOf(tagWords(), tag) + 2.0f * tagPad); }
        /** The groups: the buttons on each plate, and whether they are joined. */
        struct Group
        {
            std::vector<Editor::Button> buttons;
            bool joined;
        };
        // 0.35.1 (the owner): the Matrix the third of the view switch, Play | Synth | Matrix; its own recess gone
        const std::array<Group, 3> groups { { { { Editor::layerA, Editor::layerB }, true },
                                              { { Editor::play, Editor::editor, Editor::matrix }, true },
                                              { { Editor::controls, Editor::keys }, false } } };
    }

    /** A button of the row (the drawing's .withlamp): its own fill, light and words, since they follow the state; its
        shadow is in the section's kept image. A joined pair's inner corners are square. */
    class Editor::NavButton final : public juce::Component, public Clickable
    {
    public:
        NavButton(Editor& o, Button b) : owner(o), which(b)
        {
            setTitle(buttonWords[b]);
            setMouseClickGrabsKeyboardFocus(false); // see Board::mouseDown
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus(b >= matrix);
        }

        bool first = true, last = true; // its rounded ends
        juce::String tag;               // "Solo", "Muted" or none (D406)

        void click() override
        {
            auto& v = owner.views;
            switch (which)
            {
                case layerA: owner.pickLayer(0); break;
                case layerB:
                    if (owner.hasLayerB())
                        owner.pickLayer(1);
                    else if (v.addLayerB)
                        v.addLayerB();
                    break;
                // 0.35.1 (the owner): Play | Editor | Matrix, one switch; a lit segment does nothing. Editor shows the
                // cards of the layer the Matrix was opened from; Matrix opens the Editor view on the Matrix
                case matrix:   if (! owner.lampOn(matrix) && owner.showTab) owner.showTab(2); break;
                case play:     if (v.showPair) v.showPair(false); break;
                case editor:
                    if (owner.view.tab == 2)
                    {
                        if (owner.showTab)
                            owner.showTab(owner.view.lastLayerTab == 1 ? 1 : 0);
                    }
                    else if (v.showPair)
                        v.showPair(true);
                    break;
                case controls: if (v.toggleControls) v.toggleControls(); break;
                case keys:     if (v.toggleKeys) v.toggleKeys(); break;
                case buttonCount: break;
            }
        }

        void paint(juce::Graphics& g) override
        {
            // 0.33.0 (D652, D653): the top bar's dark buttons; the picked layer's half filled pale blue (the strip's plate's
            // colour), the chosen view's in the bar's light ink, "+ Layer B" paler; the lamps cyan-white when lit
            const auto& skin = owner.skin();
            const auto& p = skin.colours;
            const auto area = getLocalBounds().toFloat();
            const auto shape = kit::bar::part(area, first, last);
            const auto words = owner.wordsOf(which);
            kit::noteDrawn("cap", area, words);
            const bool pair = which <= layerB || which == play || which == editor || which == matrix;
            const bool on = owner.lampOn(which);
            auto fill = kit::bar::colour::navButton(), ink = p.topInk;
            if (pair && on && which <= layerB)
            {
                fill = p.picked;
                ink = kit::bar::colour::pickedInk(p);
            }
            else if (pair && on)
            {
                fill = p.topInk;
                ink = kit::bar::colour::chosenInk();
            }
            else if (which == layerB && ! owner.hasLayerB())
                ink = p.topDim;
            g.setColour(fill);
            g.fillPath(shape);
            const float middle = area.getHeight() * 0.5f;
            float x = plainPad;
            if (owner.hasLamp(which))
            {
                kit::bar::navLamp(g, { lampLeft + lampRoom * 0.5f, middle }, on);
                x = lampLeft + lampRoom + lampGap;
            }
            if (pair)
                x = std::round((area.getWidth() - widthOf(navWords(), words) - (tag.isEmpty() ? 0.0f : tagAfter + tagWidth(tag))) * 0.5f);
            letterCaps(g, navWords(), ink, words, x, middle);
            if (tag.isNotEmpty())
            {
                const juce::Rectangle<float> tagArea { std::round(x + widthOf(navWords(), words) + tagAfter), std::round(middle - tagHeight * 0.5f),
                                                       tagWidth(tag), tagHeight };
                kit::noteDrawn("tag", tagArea, tag);
                const bool isSolo = tag == "Solo";
                if (isSolo)
                {
                    g.setColour(soloGround(p, false));
                    g.fillRoundedRectangle(tagArea, 2.0f);
                }
                else
                {
                    g.setColour(ink.withMultipliedAlpha(0.6f));
                    g.drawRoundedRectangle(tagArea.reduced(0.5f), 1.5f, 1.0f);
                }
                letterCaps(g, tagWords(), isSolo ? soloWord(p, false) : ink, tag, tagArea.getX() + tagPad, tagArea.getCentreY());
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            // a layer's actions (D404): on Layer A, and on Layer B while there is one
            if (e.mods.isPopupMenu() && (which == layerA || (which == layerB && owner.hasLayerB())))
                owner.showLayerMenu(which == layerA ? 0 : 1);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** The layers as a radio group (WP12): the arrows show the other one (the Matrix joined the view switch, 0.35.1). */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (focus::isPressKey(key))
            {
                click();
                return true;
            }
            if (which > layerB || key.getModifiers().isAnyModifierKeyDown())
                return false;
            const int code = key.getKeyCode();
            int to = -1;
            if (code == juce::KeyPress::leftKey || code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey || code == juce::KeyPress::downKey)
                to = 1 - which;
            else if (code == juce::KeyPress::homeKey)
                to = 0;
            else if (code == juce::KeyPress::endKey)
                to = 1;
            if (to < 0)
                return false;
            if (to == 1 && ! owner.hasLayerB())
                to = 0;
            owner.pickLayer(to);
            focus::moveTo(*owner.buttons[static_cast<std::size_t>(to)], focus::How::keys);
            return true;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            setDescription(tag);
            auto actions = juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); });
            if (which <= layerB)
                actions.addAction(juce::AccessibilityActionType::showMenu, [this] { owner.showLayerMenu(which == layerA ? 0 : 1); });
            const auto role = which >= controls ? juce::AccessibilityRole::toggleButton : juce::AccessibilityRole::radioButton;
            return std::make_unique<focus::StateHandler>(*this, role, std::move(actions),
                                                         [this](juce::AccessibleState s) { return owner.lampOn(which) ? s.withChecked() : s; });
        }

    private:
        Editor& owner;
        const Button which;
    };

    Editor::Editor(Context c, coolsynth::ui::ViewState& v, coolsynth::ui::InterfaceModel& m, juce::AudioProcessorValueTreeState& s, UiMap& names,
                   std::function<void(int)> show, Views viewActions, std::function<void()> onChange)
        : Section(std::move(c)), view(v), model(m), state(s), map(names), showTab(std::move(show)), views(std::move(viewActions)), changed(std::move(onChange))
    {
        for (int i = 0; i < buttonCount; ++i)
        {
            auto button = std::make_unique<NavButton>(*this, static_cast<Button>(i));
            addAndMakeVisible(*button);
            auto& b = *button;
            const auto which = static_cast<Button>(i);
            map.add(buttonNames[i], b, [this, which]
            {
                const auto words = wordsOf(which);
                if (which == layerB && ! hasLayerB())
                    return "button, " + words + " in the title bar, paler (no layer B: a click adds an empty one and shows it)";
                juce::String said = "button, " + words + " in the title bar";
                if (which <= layerB)
                    said << (lampOn(which) ? ", picked: filled pale blue" : ", not picked") << " (a right click opens its menu, " << buttonNames[which] << ".menu)";
                else if (which == play || which == editor || which == matrix)
                    said << (lampOn(which) ? ", chosen: filled light" : ", not chosen") << " (Play, Synth and Matrix are one switch: exactly one is on)";
                else
                    said << (lampOn(which) ? ", its lamp lit (on)" : ", its lamp dark (off)");
                return said;
            });
            buttons[static_cast<std::size_t>(i)] = std::move(button);
        }
        // 0.25.0's names lead to the view buttons still (the tests and MCP users click "lid")
        map.addAlias("lid", "view.editor");
        map.addAlias("view.synth", "view.editor"); // the button's word since 0.35.1
        map.addAlias("pinned", "view.controls");
        map.addAlias("macros", "view.controls");
        map.addAlias("layer.add", "tab.layerB");
        layOutRow();
        map.add("editor", *this);
        lookAgain();
    }

    Editor::~Editor() = default;

    bool Editor::hasLayerB() const { return ! model.layerEmpty(1); }

    juce::String Editor::tagOf(int layer) const
    {
        const int soloLayer = model.soloLayer();
        return soloLayer < 0 || layer > 1 ? juce::String() : soloLayer == layer ? juce::String("Solo") : juce::String("Muted");
    }

    juce::String Editor::wordsOf(Button b) const
    {
        if (b == layerB && ! shownB)
            return addWords;
        return buttonWords[b];
    }

    bool Editor::hasLamp(Button b) const { return b == controls || b == keys; }

    void Editor::pickLayer(int layer)
    {
        // the Matrix stays shown and lists the picked layer's routings; elsewhere the layer's cards show
        if (view.lidOpen && view.tab == 2 && views.pickLayer)
            views.pickLayer(layer);
        else if (showTab)
            showTab(layer);
    }

    bool Editor::lampOn(Button b) const
    {
        switch (b)
        {
            // the picked layer: on the Matrix the one whose routings it lists
            case layerA:   return (view.tab == 2 ? view.lastLayerTab : view.tab) != 1;
            case layerB:   return shownB && (view.tab == 2 ? view.lastLayerTab : view.tab) == 1;
            case matrix:   return view.lidOpen && view.tab == 2;
            case play:     return view.playOpen;
            case editor:   return view.lidOpen && view.tab != 2;
            case controls: return view.macrosShown();
            case keys:     return ! view.keysFolded;
            case buttonCount: break;
        }
        return false;
    }

    juce::Rectangle<float> Editor::buttonArea(Button b) const { return buttons[static_cast<std::size_t>(b)]->getBounds().toFloat(); }

    juce::Rectangle<float> Editor::plateArea() const
    {
        if (plateList.empty())
            return {};
        return plateList.front().getUnion(plateList.back());
    }

    void Editor::layOutRow()
    {
        shownSolo = model.soloLayer();
        shownB = hasLayerB();
        plateList.clear();
        float plateX = tl::navLeft;
        for (const auto& group : groups)
        {
            float x = plateX + tl::barPad;
            for (std::size_t k = 0; k < group.buttons.size(); ++k)
            {
                const auto which = group.buttons[k];
                auto& b = *buttons[static_cast<std::size_t>(which)];
                b.tag = which <= layerB && (which == layerA || shownB) ? tagOf(which) : juce::String();
                const auto words = wordsOf(which);
                // Layer B's half as wide as "+ Layer B" whichever it reads, so the bar's parts after it keep their places
                const float wordsWidth = which == layerB ? std::max(widthOf(navWords(), buttonWords[layerB]), widthOf(navWords(), addWords)) : widthOf(navWords(), words);
                const float width = std::ceil(wordsWidth + (hasLamp(which) ? lampLeft + lampRoom + lampGap + wordsRight : 2.0f * plainPad)
                                              + (b.tag.isEmpty() ? 0.0f : tagAfter + tagWidth(b.tag)));
                b.first = ! group.joined || k == 0;
                b.last = ! group.joined || k + 1 == group.buttons.size();
                b.setBounds(juce::Rectangle<float>(x, buttonTop, width, rowHeight).toNearestInt());
                b.setTitle(words);
                repaints().ask(b);
                x += width + (k + 1 < group.buttons.size() ? (group.joined ? pairGap : apartGap) : 0.0f);
            }
            plateList.push_back({ plateX, plateTop, x + tl::barPad - plateX, tl::barPlateHeight });
            plateX = x + tl::barPad + tl::navGroupGap;
        }
        if (laidOut)
        {
            std::vector<juce::Rectangle<float>> areas;
            for (const auto& b : buttons)
                areas.push_back(b->getBounds().toFloat());
            laidOut(plateList, areas);
        }
        for (int i = 0; i < buttonCount; ++i)
            buttons[static_cast<std::size_t>(i)]->setHelpText(juce::String(wordsOf(static_cast<Button>(i))) + dot + "click"
                                                              + (i == layerA || (i == layerB && shownB) ? dot + "right-click: menu" : juce::String()));
    }

    void Editor::showLayerMenu(int layer)
    {
        namespace clip = coolsynth::ui::clip;
        layer = juce::jlimit(0, 1, layer);
        const int across = 1 - layer;
        const bool hasB = hasLayerB();
        const juce::String name = layer == 0 ? "Layer A" : "Layer B", to = across == 1 ? "B" : "A";
        using Item = Menu::Item;
        Menu::Spec spec;
        spec.head = name;
        spec.mapName = layer == 0 ? "tab.layerA.menu" : "tab.layerB.menu"; // WP11: read, clicked and pictured by name (D443)
        spec.columns.push_back({});
        auto* synth = dynamic_cast<SynthAudioProcessor*>(&state.processor);
        {
            auto& items = spec.columns.back().items;
            // 0.32.0 (D647): the two the direction names first; a single layer is always A, so the only layer stays
            items.push_back({ Item::Kind::row, "Copy to Layer " + to, model.layerEmpty(across) ? juce::String() : "over Layer " + to, copyToOther });
            items.push_back({ Item::Kind::row, "Delete layer", {}, deleteIt, hasB });
            items.push_back({ Item::Kind::separator });
            items.push_back({ Item::Kind::row, "Swap A and B", {}, swap, hasB });
            items.push_back({ Item::Kind::row, "Double", {}, doubleLayer });
            items.push_back({ Item::Kind::row, "Other layer: octave down", {}, octaveDown });
            items.push_back({ Item::Kind::row, "Other layer: octave up", {}, octaveUp });
            items.push_back({ Item::Kind::separator });
            items.push_back({ Item::Kind::row, "Solo", {}, solo, hasB, model.soloLayer() == layer, true });
            // a layer through the clipboard, into this CoolSynth or another (D235, D448)
            const bool layerOnClipboard = clip::familyOf(clip::text()) == "layer";
            items.push_back({ Item::Kind::separator });
            items.push_back({ Item::Kind::row, "Copy layer", {}, copyLayer, synth != nullptr });
            items.push_back({ Item::Kind::row, "Paste into layer A", {}, pasteIntoA, synth != nullptr && layerOnClipboard });
            items.push_back({ Item::Kind::row, "Paste into layer B", {}, pasteIntoB, synth != nullptr && layerOnClipboard });
        }
        // the Copy to B button's menu before 0.32.0 (0.16.0): one card of the layer into the other's same place
        std::vector<clip::Spot> cards;
        std::vector<bool> taken;
        {
            spec.columns.push_back({});
            auto& column = spec.columns.back();
            column.head = "Copy one card to Layer " + to;
            for (const int section : { 0, 1, 3 })
            {
                const auto there = model.slotsOf(section, across);
                const auto here = model.slotsOf(section, layer);
                for (std::size_t i = 0; i < here.size(); ++i)
                    if (const auto spot = clip::Spot::ofCard(here[i].code, layer); spot.has_value() && spot->kind != clip::Spot::Kind::master && ! here[i].empty)
                    {
                        const bool full = i < there.size() && ! there[i].empty;
                        column.items.push_back({ Item::Kind::row, coolsynth::ui::names::nameOf(state, spot->prefix()),
                                                 full ? "over " + coolsynth::ui::names::nameOf(state, clip::acrossOf(*spot).prefix()) : juce::String("as a new card"),
                                                 copyFirstCard + static_cast<int>(cards.size()), synth != nullptr });
                        cards.push_back(*spot);
                        taken.push_back(full);
                    }
            }
            column.items.push_back({ Item::Kind::separator });
            column.items.push_back({ Item::Kind::row, "Routes and pins stay behind", {}, copyNote, false });
        }
        auto& near = *buttons[static_cast<std::size_t>(layer == 0 ? layerA : layerB)];
        juce::Component::SafePointer<Editor> self(this);
        Menu::showFor(near, std::move(spec), [self, layer, across, synth, cards, taken](int chosen)
        {
            if (self == nullptr || chosen == 0)
                return;
            auto& m = self->model;
            juce::String said;
            if (chosen >= copyFirstCard)
            {
                const auto at = static_cast<std::size_t>(chosen - copyFirstCard);
                bool replaced = false;
                if (at < cards.size() && synth != nullptr && clip::copyAcross(*synth, cards[at], said))
                    replaced = taken[at];
                if (said.isNotEmpty() && self->notice)
                    self->notice(replaced ? undoNotice::of(said) : said);
                if (self->changed)
                    self->changed();
                return;
            }
            if (synth != nullptr && (chosen == copyLayer || chosen == pasteIntoA || chosen == pasteIntoB))
            {
                if (chosen == copyLayer)
                {
                    clip::setText(clip::copyLayer(*synth, layer));
                    said = "Copied layer " + juce::String(layer == 0 ? "A" : "B");
                }
                else
                    (void) clip::pasteLayer(*synth, clip::text(), chosen == pasteIntoA ? 0 : 1, said);
                if (self->notice)
                    self->notice(said);
                if (self->changed)
                    self->changed();
                return;
            }
            if (chosen == deleteIt)
            {
                if (self->views.deleteLayer)
                    self->views.deleteLayer(layer);
                return;
            }
            // the model's actions of the Layers page (D196), for this layer
            int action = -1;
            switch (chosen)
            {
                case copyToOther: action = 0; break;
                case swap:        action = 2; break;
                case doubleLayer: action = 3; break;
                case octaveDown:  action = 4; break;
                case octaveUp:    action = 5; break;
                case solo:        action = 6; break;
                default:          return;
            }
            const bool replaced = action == 0 && ! m.layerEmpty(across);
            m.doLayerAction(action, layer);
            // what it did and to which layer, on the hint line and said (WP15 bundle 7): the other layer is out of sight
            if (const auto words = m.layerActionNotice(action, layer); words.isNotEmpty() && self->notice)
                self->notice(replaced ? undoNotice::of(words) : words);
            if (self->changed)
                self->changed();
        });
    }

    juce::String Editor::says() const
    {
        juce::StringArray parts;
        for (const auto& group : groups) // left to right as drawn
            for (const auto b : group.buttons)
                parts.add(wordsOf(b) + (lampOn(b) ? (hasLamp(b) ? " (lit)" : b <= layerB ? " (picked)" : " (chosen)") : juce::String()));
        return juce::String(buttonWords[juce::jlimit(0, 2, view.tab)]) + (view.lidOpen ? juce::String() : juce::String(" (the Synth view hidden)"))
               + "; the title bar: " + parts.joinIntoString(", ");
    }

    void Editor::lookAgain() { poll(); }

    void Editor::hostIn(juce::Component& bar, std::function<void(const std::vector<juce::Rectangle<float>>&, const std::vector<juce::Rectangle<float>>&)> onLaidOut)
    {
        for (auto& b : buttons)
            bar.addAndMakeVisible(*b);
        laidOut = std::move(onLaidOut);
        layOutRow();
    }

    void Editor::poll()
    {
        if (model.soloLayer() != shownSolo || hasLayerB() != shownB)
        {
            // a tag came or went (D406), or layer B came or went ("+ Layer B"): the buttons move, the recesses follow
            layOutRow();
            for (auto& b : buttons)
                repaints().ask(*b);
        }
        for (int i = 0; i < buttonCount; ++i)
        {
            const auto b = static_cast<Button>(i);
            if (const bool on = lampOn(b); on != litShown[static_cast<std::size_t>(i)])
            {
                litShown[static_cast<std::size_t>(i)] = on;
                repaints().ask(*buttons[static_cast<std::size_t>(i)]);
                if (i <= layerB)
                    buttons[static_cast<std::size_t>(i)]->setWantsKeyboardFocus(on); // the tabs are one stop of the keys, the shown one (WP12)
            }
        }
    }

    void Editor::paintStill(juce::Graphics& g)
    {
        // 0.33.0: the ground from the strip's foot to the hint line; the navigation's recesses are the top bar's
        paintPanel(g);
    }
}
