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
    Layout (0.25.0, D604): the designer's page "Consolidate master stuff" (docs/design/mockups/simplified-layout-4/
    Consolidate.dc.html), the bar under the strip. The section starts at the strip's foot (topLayout::stripHeight, 232);
    the left plate 10 under it (topLayout::barTop), 38 high, from 20 (topLayout::left); in it the buttons 5 in, 28 high: Layer A and Layer B
    joined (his .seg, 1 apart, the outer corners 6 round), Matrix 8 after them, Copy to B 8 after that, 94 wide.
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        namespace tl = topLayout;
        // the plate and its buttons in the section's coordinates (the section starts at the strip's foot)
        constexpr float plateTop = tl::barTop - static_cast<float>(tl::stripHeight), buttonTop = plateTop + tl::barPad;
        constexpr float rowHeight = tl::buttonHeight, pairGap = 1.0f, groupGap = 8.0f;
        const char* const tabWords[] { "Layer A", "Layer B", "Matrix" };
        // Solo and Muted (D406): a small tag 7 after the tab's words, 12 high on its middle, its words 4 in each side
        juce::Font tagWords() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.0f); }
        constexpr float tagHeight = 12.0f, tagPad = 4.0f, tagAfter = 7.0f;
        // WP40: measured in the lettering it is drawn in, Inter (the designer's .b: its words and 12 each side)
        float tagWidth(const juce::String& tag) { return tag.isEmpty() ? 0.0f : std::ceil(widthOf(tagWords(), tag) + 2.0f * tagPad); }
        float tabWidth(int i, const juce::String& tag)
        {
            return std::ceil(widthOf(type::cap(), juce::String(tabWords[i])) + 24.0f + (tag.isEmpty() ? 0.0f : tagAfter + tagWidth(tag)));
        }
        // Copy to B (his line 144): 94 wide, his copy glyph 11 by 12, 6 before its words, both centred
        constexpr float copyWidth = 94.0f, glyphWidth = 11.0f, glyphGap = 6.0f;
        /** His copy glyph (an svg 11 by 12, stroke 1.5): a card's outline at 0.75, 0.75, 6.5 by 7.5, 1.5 round, and a
            second over it 3 lower and 3 to the right, filled in the button's colour. */
        void drawCopyGlyph(juce::Graphics& g, juce::Colour ink, juce::Colour fill, juce::Point<float> topLeft)
        {
            const juce::Rectangle<float> back { topLeft.x + 0.75f, topLeft.y + 0.75f, 6.5f, 7.5f };
            const auto front = back.translated(3.0f, 3.0f);
            g.setColour(ink);
            g.drawRoundedRectangle(back, 1.5f, 1.5f);
            g.setColour(fill);
            g.fillRoundedRectangle(front, 1.5f);
            g.setColour(ink);
            g.drawRoundedRectangle(front, 1.5f, 1.5f);
        }
        /** The layer whose Copy button the row shows: the tab's, on the Matrix the layer last open. */
        int layerInView(const coolsynth::ui::ViewState& v) { return (v.tab == 2 ? v.lastLayerTab : v.tab) == 1 ? 1 : 0; }
        const char* const tabNames[] { "tab.layerA", "tab.layerB", "tab.matrix" };
    }

    /** A tab (his .b; chosen: the tab colours): it paints its own fill and words, since its look follows the choice; its
        shadow is in the section's kept image. Layer A's right corners and Layer B's left ones are square (his .seg). */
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
            const auto& p = skin.colours;
            const auto area = getLocalBounds().toFloat();
            // D604: his .b, 6 round; Layer A round on the left only, Layer B on the right only
            const auto shape = kit::bar::part(area, index != 1, index != 0);
            kit::noteDrawn("cap", area, tabWords[index]);
            g.setColour(chosen ? p.tabOn : p.capTop);
            g.fillPath(shape);
            if (! chosen && ! p.plateLine.isTransparent())
            {
                // his inset 0 1px 0: the light line inside the button's top
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(shape);
                g.setColour(p.plateLine);
                g.fillRect(area.withHeight(1.0f));
            }
            const auto words = juce::String(tabWords[index]);
            const float middle = area.getHeight() * 0.5f;
            const float content = widthOf(type::cap(), words) + (tag.isEmpty() ? 0.0f : tagAfter + tagWidth(tag));
            const float x = std::round((area.getWidth() - content) * 0.5f);
            letterCaps(g, type::cap(), chosen ? p.tabOnInk : p.capInk, words, x, middle);
            if (tag.isNotEmpty())
            {
                // Solo in the lettering's ink with the panel's colour on it, and on the chosen tab dark with a light word
                // (D414); Muted dim in a faint ring, on the chosen tab in the tab's own lettering with its ring at half
                const juce::Rectangle<float> tagArea { std::round(x + widthOf(type::cap(), words) + tagAfter), std::round(middle - tagHeight * 0.5f),
                                                       tagWidth(tag), tagHeight };
                kit::noteDrawn("tag", tagArea, tag);
                const bool isSolo = tag == "Solo";
                if (isSolo)
                {
                    g.setColour(soloGround(p, chosen));
                    g.fillRoundedRectangle(tagArea, 2.0f);
                }
                else
                {
                    g.setColour(chosen ? p.hotInk.withAlpha(0.5f) : p.dash);
                    g.drawRoundedRectangle(tagArea.reduced(0.5f), 1.5f, 1.0f);
                }
                letterCaps(g, tagWords(), isSolo ? soloWord(p, chosen) : chosen ? p.hotInk : p.dim, tag, tagArea.getX() + tagPad, tagArea.getCentreY());
            }
        }

        juce::String tag; // "Solo", "Muted" or none (D406)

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

        /** The tabs as a radio group (WP12, the APG's tabs with automatic choice): the arrows show the tab before or after,
            round, Home and End the ends; Return and Space show it. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (focus::isPressKey(key))
            {
                click();
                return true;
            }
            if (key.getModifiers().isAnyModifierKeyDown())
                return false;
            const int code = key.getKeyCode();
            int to = -1;
            if (code == juce::KeyPress::leftKey || code == juce::KeyPress::upKey)
                to = (index + 2) % 3;
            else if (code == juce::KeyPress::rightKey || code == juce::KeyPress::downKey)
                to = (index + 1) % 3;
            else if (code == juce::KeyPress::homeKey)
                to = 0;
            else if (code == juce::KeyPress::endKey)
                to = 2;
            if (to < 0)
                return false;
            if (owner.showTab)
                owner.showTab(to);
            focus::moveTo(*owner.tabs[static_cast<std::size_t>(to)], focus::How::keys);
            return true;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            // a radio button (WP12), its tag (Solo, Muted) its description
            setDescription(tag);
            auto actions = juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); });
            if (index < 2)
                actions.addAction(juce::AccessibilityActionType::showMenu, [this] { owner.showLayerMenu(index); });
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::radioButton, std::move(actions),
                                                         [this](juce::AccessibleState s) { return chosen ? s.withChecked() : s; });
        }

    private:
        Editor& owner;
        const int index;
    };

    Editor::Editor(Context c, coolsynth::ui::ViewState& v, coolsynth::ui::InterfaceModel& m, juce::AudioProcessorValueTreeState& s, UiMap& names,
                   std::function<void(int)> show, std::function<void()> onChange)
        : Section(std::move(c)), view(v), model(m), state(s), map(names), showTab(std::move(show)), changed(std::move(onChange))
    {
        for (int i = 0; i < 3; ++i)
        {
            auto tab = std::make_unique<Tab>(*this, i);
            addAndMakeVisible(*tab);
            auto& t = *tab;
            map.add(tabNames[i], t, [&t, i] { return juce::String("tab, ") + tabWords[i] + (t.chosen ? " (shown)" : ""); });
            tabs[static_cast<std::size_t>(i)] = std::move(tab);
        }
        // Copy to B or Copy to A (0.16.0): the designer's button after the tabs; its menu, the whole layer or a card
        copy = std::make_unique<CapButton>(skin(), repaints(), copyWords(), false);
        copy->onClick = [this] { showCopyMenu(); };
        addAndMakeVisible(*copy);
        shownCopy = copyWords();
        copy->setHelpText(shownCopy + ": the whole layer or one card into Layer " + shownCopy.getLastCharacters(1) + dot + "click: menu");
        map.add("tab.copy", *copy, [this]
        {
            const auto to = copyWords().getLastCharacters(1);
            return "button, " + copyWords() + " (a click opens its menu, tab.copy.menu: the whole layer, or one card of Layer "
                   + juce::String(to == "B" ? "A" : "B") + ", into the same place in Layer " + to + ")";
        });
        layOutRow();
        map.add("editor", *this);
        lookAgain();
    }

    Editor::~Editor() = default;

    juce::String Editor::tagOf(int layer) const
    {
        const int soloLayer = model.soloLayer();
        return soloLayer < 0 || layer > 1 ? juce::String() : soloLayer == layer ? juce::String("Solo") : juce::String("Muted");
    }

    void Editor::layOutRow()
    {
        shownSolo = model.soloLayer();
        float x = tl::left + tl::barPad;
        for (int i = 0; i < 3; ++i)
        {
            auto& tab = *tabs[static_cast<std::size_t>(i)];
            tab.tag = tagOf(i);
            const juce::Rectangle<float> area { x, buttonTop, tabWidth(i, tab.tag), rowHeight };
            tab.setBounds(area.toNearestInt());
            repaints().ask(tab);
            x = area.getRight() + (i == 0 ? pairGap : groupGap);
        }
        copyArea = { x, buttonTop, copyWidth, rowHeight };
        copy->setBounds(copyArea.toNearestInt());
        plate = { tl::left, plateTop, copyArea.getRight() + tl::barPad - tl::left, tl::barPlateHeight };
    }

    void Editor::showLayerMenu(int layer)
    {
        layer = juce::jlimit(0, 1, layer);
        const juce::String name = layer == 0 ? "Layer A" : "Layer B", otherLayer = layer == 0 ? "B" : "A";
        // the panel's menu look (D402); the words are D404's. Solo's lens shows unlit while it is off, as a cap's lens does
        // (settled as built); the tabs carry Solo and Muted as small tags (D406)
        using Item = Menu::Item;
        Menu::Spec spec;
        spec.head = name;
        spec.mapName = layer == 0 ? "tab.layerA.menu" : "tab.layerB.menu"; // WP11: read, clicked and pictured by name (D443)
        spec.columns.push_back({});
        auto& items = spec.columns.front().items;
        items.push_back({ Item::Kind::row, "Copy to layer " + otherLayer, {}, copyToOther });
        items.push_back({ Item::Kind::row, "Swap A and B", {}, swap });
        items.push_back({ Item::Kind::row, "Double", {}, doubleLayer });
        items.push_back({ Item::Kind::row, "Other layer: octave down", {}, octaveDown });
        items.push_back({ Item::Kind::row, "Other layer: octave up", {}, octaveUp });
        items.push_back({ Item::Kind::separator });
        items.push_back({ Item::Kind::row, "Solo", {}, solo, true, model.soloLayer() == layer, true });
        items.push_back({ Item::Kind::row, "Clear", {}, clear });
        // a layer through the clipboard, into this CoolSynth or another (D235, D448)
        auto* synth = dynamic_cast<SynthAudioProcessor*>(&state.processor);
        const bool layerOnClipboard = coolsynth::ui::clip::familyOf(coolsynth::ui::clip::text()) == "layer";
        items.push_back({ Item::Kind::separator });
        items.push_back({ Item::Kind::row, "Copy layer", {}, copyLayer, synth != nullptr });
        items.push_back({ Item::Kind::row, "Paste into layer A", {}, pasteIntoA, synth != nullptr && layerOnClipboard });
        items.push_back({ Item::Kind::row, "Paste into layer B", {}, pasteIntoB, synth != nullptr && layerOnClipboard });
        auto& near = *tabs[static_cast<std::size_t>(layer)];
        juce::Component::SafePointer<Editor> self(this);
        Menu::showFor(near, std::move(spec), [self, layer, synth](int chosen)
        {
            if (self == nullptr || chosen == 0)
                return;
            if (synth != nullptr && (chosen == copyLayer || chosen == pasteIntoA || chosen == pasteIntoB))
            {
                namespace clip = coolsynth::ui::clip;
                juce::String said;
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
            auto& m = self->model;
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
                case clear:       m.clearLayer(layer); break;
                default:          return;
            }
            if (action >= 0)
            {
                m.doLayerAction(action, layer);
                // what it did and to which layer, on the hint line and said (WP15 bundle 7): the other layer is out of sight
                if (const auto said = m.layerActionNotice(action, layer); said.isNotEmpty() && self->notice)
                    self->notice(said);
            }
            if (self->changed)
                self->changed();
        });
    }

    juce::String Editor::copyWords() const { return layerInView(view) == 1 ? "Copy to A" : "Copy to B"; }

    void Editor::showCopyMenu()
    {
        namespace clip = coolsynth::ui::clip;
        auto* synth = dynamic_cast<SynthAudioProcessor*>(&state.processor);
        const int layer = layerInView(view), across = layer == 1 ? 0 : 1;
        const juce::String to = across == 1 ? "B" : "A";
        // the designer's menu (his board's #copy-menu): its head, a row a card with where it goes on the right; the whole
        // layer first, as the layer's own menu's "Copy to layer B" does it
        using Item = Menu::Item;
        Menu::Spec spec;
        spec.head = "Copy into Layer " + to;
        spec.mapName = "tab.copy.menu";
        spec.columns.push_back({});
        auto& items = spec.columns.front().items;
        items.push_back({ Item::Kind::row, "Whole layer", model.layerEmpty(across) ? "into Layer " + to : "over Layer " + to, copyWholeLayer });
        std::vector<clip::Spot> cards;
        std::vector<bool> taken; // the other layer's place holds a card: it is replaced
        for (const int section : { 0, 1, 3 })
        {
            const auto there = model.slotsOf(section, across);
            const auto here = model.slotsOf(section, layer);
            for (std::size_t i = 0; i < here.size(); ++i)
                if (const auto spot = clip::Spot::ofCard(here[i].code, layer); spot.has_value() && spot->kind != clip::Spot::Kind::master && ! here[i].empty)
                {
                    const bool full = i < there.size() && ! there[i].empty;
                    items.push_back({ Item::Kind::row, coolsynth::ui::names::nameOf(state, spot->prefix()),
                                      full ? "over " + coolsynth::ui::names::nameOf(state, clip::acrossOf(*spot).prefix()) : juce::String("as a new card"),
                                      copyFirstCard + static_cast<int>(cards.size()), synth != nullptr });
                    cards.push_back(*spot);
                    taken.push_back(full);
                }
        }
        items.push_back({ Item::Kind::separator });
        items.push_back({ Item::Kind::row, "A card: only settings and on or off, not routes or pins", {}, copyNote, false });
        juce::Component::SafePointer<Editor> self(this);
        Menu::showFor(*copy, std::move(spec), [self, layer, across, synth, cards, taken](int chosen)
        {
            if (self == nullptr || chosen == 0)
                return;
            auto& m = self->model;
            juce::String said;
            bool replaced = false;
            if (chosen == copyWholeLayer)
            {
                replaced = ! m.layerEmpty(across);
                m.doLayerAction(0, layer); // the layer's menu's "Copy to layer B", one undo step
                said = m.layerActionNotice(0, layer);
            }
            else if (const auto at = static_cast<std::size_t>(chosen - copyFirstCard); chosen >= copyFirstCard && at < cards.size() && synth != nullptr)
            {
                if (clip::copyAcross(*synth, cards[at], said))
                    replaced = taken[at];
            }
            else
                return;
            // what it did, on the hint line and said; where it replaced something, with the line's Undo
            if (said.isNotEmpty() && self->notice)
                self->notice(replaced ? undoNotice::of(said) : said);
            if (self->changed)
                self->changed();
        });
    }

    juce::String Editor::says() const
    {
        return juce::String(tabWords[juce::jlimit(0, 2, view.tab)]) + (view.lidOpen ? juce::String() : juce::String(" (the Editor view hidden)"));
    }

    void Editor::lookAgain() { poll(); }

    juce::String Editor::stillLook() const
    {
        return copyWords() + "|" + juce::String(shownTab) + "|" + plate.toString();
    }

    void Editor::showLook()
    {
        // a picture per Copy words, chosen tab and plate width (D577): six at most, about 10 MB each on the graphics card at 175 %
        showLayout(stillLook(), 6);
    }

    void Editor::poll()
    {
        if (const auto words = copyWords(); words != shownCopy)
        {
            // another layer in view: "Copy to A" for "Copy to B"; its words are in the kept image
            shownCopy = words;
            copy->setText(words);
            copy->setHelpText(words + ": the whole layer or one card into Layer " + words.getLastCharacters(1) + dot + "click: menu");
            showLook();
        }
        if (model.soloLayer() != shownSolo)
        {
            // a tab's Solo or Muted came or went (D406): the tabs and what follows them move, the plate grows
            layOutRow();
            showLook();
        }
        if (view.tab == shownTab)
            return;
        shownTab = view.tab;
        for (int i = 0; i < 3; ++i)
        {
            auto& t = *tabs[static_cast<std::size_t>(i)];
            if (t.chosen != (i == shownTab))
            {
                t.chosen = i == shownTab;
                repaints().ask(t);
            }
            t.setWantsKeyboardFocus(t.chosen); // the tabs are one stop of the keys, the shown one (WP12)
        }
        showLook(); // the Matrix tab's shadow is in the kept image
    }

    void Editor::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        paintPanel(g);
        // D604: the bar's left plate, sunken; under the buttons their shadows (his .b: 0 1px 2px), the joined pair's one
        // shadow in both states as his page draws it, the Matrix tab's only while it is not chosen
        kit::bar::sunkenPlate(g, skin(), plate);
        const auto a = tabs[0]->getBounds().toFloat(), b = tabs[1]->getBounds().toFloat(), m = tabs[2]->getBounds().toFloat();
        kit::bar::groupShadow(g, skin(), a.getUnion(b));
        if (view.tab != 2)
            kit::bar::groupShadow(g, skin(), m);
        // Copy to B or A: a plain button with its own shadow, the designer's glyph 6 before its words, both centred
        {
            kit::drawCap(g, skin(), copyArea, false);
            const auto words = copyWords();
            const float content = glyphWidth + glyphGap + widthOf(type::cap(), words);
            const float x = std::round(copyArea.getCentreX() - content * 0.5f), middle = copyArea.getCentreY();
            const juce::Rectangle<float> glyph { x, std::round(middle - 6.0f), glyphWidth, 12.0f };
            kit::noteDrawn("glyph", glyph);
            drawCopyGlyph(g, p.capInk, p.capTop, glyph.getPosition());
            letterCaps(g, type::cap(), p.capInk, words, x + glyphWidth + glyphGap, middle);
        }
        // 0.25.0 (D604): no light rule over the hint line (the line at 912 in the main view): his face ends on the
        // footer's dark ground with nothing between
    }
}
