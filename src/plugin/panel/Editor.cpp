#include "plugin/panel/Editor.h"

#include "interface/SlotClipboard.h"
#include "plugin/SynthAudioProcessor.h"

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/panel/Menu.h"
#include "ui/controls/SettingValue.h"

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
        // Solo and Muted (D406): a small tag 7 after the tab's words, 12 high on its middle, its words 4 in each side
        juce::Font tagWords() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.06f); }
        constexpr float tagHeight = 12.0f, tagPad = 4.0f, tagAfter = 7.0f;
        float tagWidth(const juce::String& tag) { return tag.isEmpty() ? 0.0f : std::ceil(widthOf(tagWords(), tag.toUpperCase()) + 2.0f * tagPad); }
        float tabWidth(int i, const juce::String& tag)
        {
            return std::ceil(widthOf(type::cap(), juce::String(tabWords[i]).toUpperCase()) + 24.0f + (tag.isEmpty() ? 0.0f : tagAfter + tagWidth(tag)));
        }
        // Balance, Detune and Spread (D406, the additions page's "way 2"): 20 after the tabs (the row's 8 and 12), each
        // its name, 6, a well 22 high on the row's middle, the next 14 on; a value in the well's face, a line 2 high at its
        // foot in the sound's colour from where the setting starts to where it stands (from the middle for Balance)
        constexpr float settingsAfter = 20.0f, settingGap = 14.0f, nameToWell = 6.0f, wellHeight = 22.0f, wellPad = 7.0f;
        juce::Font settingValueFont() { return kit::cssFont(kit::Face::mono, 11.0f); }
        /** A percentage with a space, as the panel writes them (WP11): "40 %", "B 20 %". */
        juce::String spaced(const juce::String& text) { return text.endsWith("%") && ! text.endsWith(" %") ? text.dropLastCharacters(1) + " %" : text; }
        const char* const settingWords[] { "Balance", "Detune", "Spread" };
        const char* const settingIds[] { coolsynth::parameters::v3::layerBalanceParameterId, coolsynth::parameters::v3::layerDetuneParameterId,
                                         coolsynth::parameters::v3::layerSpreadParameterId };
        const char* const settingNames[] { "tab.balance", "tab.detune", "tab.spread" };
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
            const auto words = juce::String(tabWords[index]).toUpperCase();
            const float middle = static_cast<float>(getHeight()) * 0.5f;
            letterCaps(g, type::cap(), chosen ? skin.colours.hotInk : skin.colours.capInk, words, 12.0f, middle);
            if (tag.isNotEmpty())
            {
                // Solo in the lettering's ink with the panel's colour on it, and on the chosen (orange) tab dark with a light
                // word (D414: the questions page's way A, #1d0f05 and #f1ebde); Muted dim in a faint ring (the page's
                // .badge), on the chosen tab in the tab's own lettering with its ring at half strength (as built, D414)
                const juce::Rectangle<float> area { std::round(12.0f + widthOf(type::cap(), words) + tagAfter), std::round(middle - tagHeight * 0.5f),
                                                    tagWidth(tag), tagHeight };
                kit::noteDrawn("tag", area, tag);
                const bool solo = tag == "Solo";
                if (solo)
                {
                    g.setColour(soloGround(skin.colours, chosen));
                    g.fillRoundedRectangle(area, 2.0f);
                }
                else
                {
                    g.setColour(chosen ? skin.colours.hotInk.withAlpha(0.5f) : skin.colours.dash);
                    g.drawRoundedRectangle(area.reduced(0.5f), 1.5f, 1.0f);
                }
                letterCaps(g, tagWords(), solo ? soloWord(skin.colours, chosen) : chosen ? skin.colours.hotInk : skin.colours.dim, tag.toUpperCase(),
                           area.getX() + tagPad, area.getCentreY());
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

    /** Balance, Detune or Spread (D406, way 2): its name, then its value in a small well with a line at the well's foot
        showing where it stands. Dragged left or right as the Matrix's amounts are, the well's 180 for the whole travel,
        Shift a quarter as fast, one undo step a drag; a double-click resets it; the wheel nudges. It paints all of
        itself: it is small, and its value moves. */
    class Editor::LayerSetting final : public juce::Component, public Settable
    {
    public:
        LayerSetting(Editor& o, int i) : owner(o), index(i), parameter(o.state.getParameter(settingIds[i]))
        {
            setTitle(settingWords[i]);
            setWantsKeyboardFocus(true); // WP12: a setting's keys
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
            if (parameter != nullptr) // as wide as its widest value over its travel, so the row never moves
                for (int k = 0; k <= 20; ++k)
                    valueWidth = std::max(valueWidth, std::ceil(widthOf(settingValueFont(), spaced(parameter->getText(static_cast<float>(k) / 20.0f, 64)))));
        }

        [[nodiscard]] float nameWidth() const { return std::ceil(widthOf(type::silk(), juce::String(settingWords[index]).toUpperCase())); }
        [[nodiscard]] float wellWidth() const { return valueWidth + 2.0f * wellPad + 2.0f; }
        [[nodiscard]] float fullWidth() const { return nameWidth() + nameToWell + wellWidth(); }
        [[nodiscard]] juce::Rectangle<float> wellArea() const
        {
            return { nameWidth() + nameToWell, std::round((static_cast<float>(getHeight()) - wellHeight) * 0.5f), wellWidth(), wellHeight };
        }
        [[nodiscard]] const juce::String& valueText() const noexcept { return shownText; }
        [[nodiscard]] float value() const noexcept { return shownValue < 0.0f ? 0.0f : shownValue; }

        /** Reads its setting; repaints when it moved. */
        bool refresh()
        {
            if (parameter == nullptr)
                return false;
            const float v = parameter->getValue();
            events.changed(*this, v != shownValue);
            if (v == shownValue)
                return false;
            shownValue = v;
            shownText = spaced(parameter->getCurrentValueAsText());
            // name and value, then the knob's tail (WP11)
            setHelpText(juce::String(settingWords[index]) + ": " + shownText + dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset");
            owner.repaints().ask(*this);
            return true;
        }

        bool setFromOutside(float travel, juce::String& said) override
        {
            if (parameter == nullptr)
            {
                said = "it has no setting";
                return false;
            }
            setTo(travel);
            said = shownText;
            return true;
        }

        /** To `travel` (0 to 1), one undo step: the MCP's click, the screen reader's value, Home and End. */
        void setTo(float travel)
        {
            if (parameter == nullptr)
                return;
            events.byPlayer();
            owner.model.beginDrag(*parameter);
            owner.model.dragTo(*parameter, juce::jlimit(0.0f, 1.0f, travel));
            owner.model.endDrag(*parameter);
            (void) refresh();
        }

        /** A setting's keys (WP12): the arrows, Page keys, Home, End, Delete. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (parameter == nullptr)
                return false;
            const auto step = controls::keyStep(key);
            using K = controls::KeyStep::Kind;
            switch (step.kind)
            {
                case K::none: return false;
                case K::by:
                    events.byPlayer();
                    owner.model.nudge(*parameter, step.by);
                    (void) refresh();
                    return true;
                case K::minimum: setTo(0.0f); return true;
                case K::maximum: setTo(1.0f); return true;
                case K::reset:
                    events.byPlayer();
                    owner.model.resetToDefault(*parameter);
                    (void) refresh();
                    return true;
            }
            return false;
        }

        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const float middle = static_cast<float>(getHeight()) * 0.5f;
            letterCaps(g, type::silk(), p.ink, juce::String(settingWords[index]).toUpperCase(), 0.0f, middle);
            const auto well = wellArea();
            kit::drawWell(g, owner.skin(), well);
            {
                // the line at its foot: from the middle for Balance, from its start for the others
                const auto inside = well.reduced(1.0f);
                const float n = value(), from = index == 0 ? std::min(0.5f, n) : 0.0f, length = index == 0 ? std::abs(n - 0.5f) : n;
                juce::Graphics::ScopedSaveState s(g);
                juce::Path round;
                round.addRoundedRectangle(inside, 2.0f);
                g.reduceClipRegion(round);
                g.setColour(p.source);
                g.fillRect(inside.getX() + inside.getWidth() * from, inside.getBottom() - 2.0f, inside.getWidth() * length, 2.0f);
            }
            letterCaps(g, settingValueFont(), p.wellInk, shownText, well.getX(), well.getCentreY(), well.getWidth(), juce::Justification::centred);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            lastX = e.position.x;
            dragValue = value();
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (parameter == nullptr || e.mods.isPopupMenu())
                return;
            const float dx = e.position.x - lastX;
            lastX = e.position.x;
            if (dx == 0.0f)
                return;
            if (! dragging)
            {
                owner.model.beginDrag(*parameter); // at the first movement: a click alone is no undo step
                dragging = true;
            }
            dragValue = juce::jlimit(0.0f, 1.0f, dragValue + dx / (e.mods.isShiftDown() ? 720.0f : 180.0f));
            owner.model.dragTo(*parameter, dragValue);
            events.byPlayer();
            (void) refresh();
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (dragging && parameter != nullptr)
                owner.model.endDrag(*parameter);
            dragging = false;
        }

        void mouseDoubleClick(const juce::MouseEvent&) override
        {
            if (parameter == nullptr)
                return;
            events.byPlayer();
            owner.model.resetToDefault(*parameter);
            (void) refresh();
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            if (parameter == nullptr || wheel.deltaY == 0.0f)
                return;
            events.byPlayer();
            owner.model.nudge(*parameter, (wheel.deltaY > 0.0f ? 1.0f : -1.0f) / 50.0f);
            (void) refresh();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            controls::SettingValue::Source source;
            source.text = [this] { return shownText; };
            source.number = [this] { return static_cast<double>(value()); };
            source.set = [this](double v) { setTo(static_cast<float>(v)); };
            source.readOnly = [this] { return parameter == nullptr; };
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
        }

    private:
        Editor& owner;
        const int index;
        juce::RangedAudioParameter* parameter;
        float valueWidth = 0.0f, shownValue = -1.0f, dragValue = 0.0f, lastX = 0.0f;
        juce::String shownText;
        bool dragging = false;
        controls::ValueEvents events;
    };

    /** The other layer as a thin box (.other): its name, its blocks, "click to edit". Drawn into the section's kept
        image; a click shows that layer's tab, as the two-faces mock-up does. */
    class Editor::Other final : public juce::Component, public Clickable
    {
    public:
        explicit Other(Editor& o) : owner(o)
        {
            setWantsKeyboardFocus(true); // WP12: Return and Space show the other layer
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void click() override
        {
            if (owner.showTab && owner.view.tab < 2)
                owner.showTab(owner.view.tab == 1 ? 0 : 1);
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }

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
        for (int i = 0; i < 3; ++i)
        {
            auto setting = std::make_unique<LayerSetting>(*this, i);
            addAndMakeVisible(*setting);
            auto& sv = *setting;
            map.add(settingNames[i], sv, [&sv, i] { return juce::String("setting, ") + settingWords[i] + " = " + sv.valueText() + " (drag, or click with a value)"; });
            settings[static_cast<std::size_t>(i)] = std::move(setting);
        }
        other = std::make_unique<Other>(*this);
        addChildComponent(*other);
        layOutRow();
        readValues();
        map.add("editor", *this);
        map.add("tab.other", *other, [this] { return "button, " + shownOther + " (a click shows that layer)"; });
        lookAgain();
    }

    Editor::~Editor() = default;

    juce::String Editor::tagOf(int layer) const
    {
        const int solo = model.soloLayer();
        return solo < 0 || layer > 1 ? juce::String() : solo == layer ? juce::String("Solo") : juce::String("Muted");
    }

    void Editor::layOutRow()
    {
        shownSolo = model.soloLayer();
        float x = tabsX;
        for (int i = 0; i < 3; ++i)
        {
            auto& tab = *tabs[static_cast<std::size_t>(i)];
            tab.tag = tagOf(i);
            const juce::Rectangle<float> area { x, rowTop, tabWidth(i, tab.tag), rowHeight };
            tab.setBounds(area.toNearestInt());
            repaints().ask(tab);
            x = area.getRight() + tabGap;
        }
        x += settingsAfter - tabGap;
        for (auto& setting : settings)
        {
            setting->setBounds(juce::Rectangle<float>(x, rowTop, setting->fullWidth(), rowHeight).toNearestInt());
            x += setting->fullWidth() + settingGap;
        }
        x -= settingGap;
        otherArea = { x + boxGap, rowTop, rowEnd - (x + boxGap), rowHeight };
        other->setBounds(otherArea.toNearestInt());
    }

    void Editor::readValues()
    {
        for (auto& setting : settings)
            (void) setting->refresh();
    }

    juce::String Editor::otherNow() const
    {
        // The other layer and what makes its sound, as the two-faces mock-up writes it: its sources and filters in
        // order, then the amp. An empty layer has no blocks: "Layer B: empty · click: edit" (WP11, D401)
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
        // the panel's menu look (D402); the words are D404's. Solo's lens shows unlit while it is off, as a cap's lens does
        // (settled as built); the tabs carry Solo and Muted as small tags (D406)
        using Item = Menu::Item;
        Menu::Spec spec;
        spec.head = name;
        spec.mapName = layer == 0 ? "tab.layerA.menu" : "tab.layerB.menu"; // WP11: read, clicked and pictured by name (D443)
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
        if (model.soloLayer() != shownSolo)
        {
            // a tab's Solo or Muted came or went (D406): the tabs and what follows them move
            layOutRow();
            remake();
        }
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
            t.setWantsKeyboardFocus(t.chosen); // the tabs are one stop of the keys, the shown one (WP12)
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
