#include "plugin/panel/Editor.h"

#include "interface/SlotClipboard.h"
#include "plugin/SynthAudioProcessor.h"

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "ui/controls/Knob.h"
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
        // 0.10.0 (WP29's tab row): the row at 172 on the board, 8 under the top strip; the other layer's box ends 10
        // before the Macros button, which the Play strip lays at the row's right end with the lid's button
        // (WP29's tabRow(): the tabs from the margin, 16)
        constexpr float rowTop = 8.0f, rowHeight = 26.0f, tabsX = 16.0f, tabGap = 8.0f, boxGap = 16.0f;
        float rowEnd() { return PlayStrip::macrosButtonArea().getX() - 10.0f; }
        const char* const tabWords[] { "Layer A", "Layer B", "Matrix" };
        // Solo and Muted (D406): a small tag 7 after the tab's words, 12 high on its middle, its words 4 in each side
        juce::Font tagWords() { return kit::cssFont(kit::Face::labelBold, 8.0f, 0.0f); }
        constexpr float tagHeight = 12.0f, tagPad = 4.0f, tagAfter = 7.0f;
        float tagWidth(const juce::String& tag) { return tag.isEmpty() ? 0.0f : std::ceil(widthOf(tagWords(), tag) + 2.0f * tagPad); }
        float tabWidth(int i, const juce::String& tag)
        {
            return std::ceil(widthOf(type::cap(), juce::String(tabWords[i])) + 24.0f + (tag.isEmpty() ? 0.0f : tagAfter + tagWidth(tag)));
        }
        // Balance, Detune and Spread (D406, the additions page's "way 2"; WP29's tabRow()): 20 after the tabs (the row's 8
        // and 12), each its name in the dim ink, 6, a dark well 22 high on the row's middle (58, 58 and 50 wide, 4 round),
        // the next 14 on; the value in Plex 11 in the well's ink, a line 2 high 4 in from its sides at its foot in wellDim
        // from where the setting starts to where it stands (from the middle for Balance)
        constexpr float settingsAfter = 20.0f, settingGap = 14.0f, nameToWell = 6.0f, wellHeight = 22.0f;
        // WP34 (q5 A): Mode, Voices, Glide and Bend after them, the layer in view's own (48, 28, 50 and 28 wide), a hair
        // between the two groups; then the Own arp switch; the other layer's box takes the rest (about 98)
        constexpr float wellWidths[] { 58.0f, 58.0f, 50.0f, 48.0f, 28.0f, 50.0f, 28.0f };
        constexpr int sharedSettings = 3, settingCount = 7;
        /** Own arp: the panel's switch as Latch and New patterns are (WP30's capW(label, true)): its dot 9 in, its words
            25 in and 9 or so before its right edge (0.11.0 repair: a fixed 64 left 3 after the words). */
        float ownArpWidth() { return CapButton::switchWidth("Own arp"); }
        juce::Font settingValueFont() { return kit::cssFont(kit::Face::mono, 11.0f); }
        /** A percentage with a space, as the panel writes them (WP11): "40 %", "B 20 %". */
        juce::String spaced(const juce::String& text) { return text.endsWith("%") && ! text.endsWith(" %") ? text.dropLastCharacters(1) + " %" : text; }
        const char* const settingWords[] { "Balance", "Detune", "Spread", "Mode", "Voices", "Glide", "Bend" };
        const char* const settingIds[] { coolsynth::parameters::v3::layerBalanceParameterId, coolsynth::parameters::v3::layerDetuneParameterId,
                                         coolsynth::parameters::v3::layerSpreadParameterId };
        const char* const settingNames[] { "tab.balance", "tab.detune", "tab.spread", "tab.mode", "tab.voices", "tab.glide", "tab.bend" };
        /** A setting's parameter: Balance, Detune and Spread are between the layers; Mode, Voices, Glide and Bend the layer's. */
        juce::String settingIdOf(int i, int layer)
        {
            namespace pv = coolsynth::parameters::v3;
            const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
            switch (i)
            {
                case 3: return pv::playParameterId(part, "mode");
                case 4: return pv::playParameterId(part, "voices");
                case 5: return pv::voiceParameterId(part, "glide");
                case 6: return pv::playParameterId(part, "bendRange");
                default: return settingIds[juce::jlimit(0, sharedSettings - 1, i)];
            }
        }
        /** The layer whose settings the row shows: the tab's, on the Matrix the layer last open. */
        int layerInView(const coolsynth::ui::ViewState& v) { return (v.tab == 2 ? v.lastLayerTab : v.tab) == 1 ? 1 : 0; }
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
            const auto words = juce::String(tabWords[index]);
            const float middle = static_cast<float>(getHeight()) * 0.5f;
            letterCaps(g, type::cap(), chosen ? skin.colours.tabOnInk : skin.colours.capInk, words, 12.0f, middle); // WP29: tabOnInk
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
                letterCaps(g, tagWords(), solo ? soloWord(skin.colours, chosen) : chosen ? skin.colours.hotInk : skin.colours.dim, tag,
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

    /** Balance, Detune or Spread (D406, way 2): its name, then its value in a bar where the well was, its place and size
        kept. Since WP15 bundle 6 it is worked and drawn as the panel's other values: a compact card's bar (its ground, the
        fill in the panel's orange at 30 % from where the setting starts to where it stands, from the middle for Balance,
        the value in the knobs' ink), not a display's amber well. Dragged left or right as the Matrix's amounts are, the
        bar's 180 for the whole travel, Shift a quarter as fast, one undo step a drag; a double-click resets it; the wheel
        as a knob's (its notches, a smooth wheel adding up); Ctrl-click, Return and the menu's Enter value… type a value;
        a right click opens the knob menu (Reset, Enter value…, MIDI learn, Lock through sound changes); locked, a padlock
        beside its value. It paints all of itself: it is small, and its value moves. */
    class Editor::LayerSetting final : public juce::Component, public Settable, public controls::SettingControl
    {
    public:
        LayerSetting(Editor& o, int i) : owner(o), index(i), setting(o.state.getParameter(settingIdOf(i, layerInView(o.view))))
        {
            shownLayer = layerInView(o.view);
            setTitle(settingWords[i]);
            setWantsKeyboardFocus(true); // WP12: a setting's keys
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        [[nodiscard]] float nameWidth() const { return std::ceil(widthOf(type::silk(), juce::String(settingWords[index]))); }
        [[nodiscard]] float wellWidth() const { return wellWidths[index]; }
        [[nodiscard]] float fullWidth() const { return nameWidth() + nameToWell + wellWidth(); }
        [[nodiscard]] juce::Rectangle<float> wellArea() const
        {
            return { nameWidth() + nameToWell, std::round((static_cast<float>(getHeight()) - wellHeight) * 0.5f), wellWidth(), wellHeight };
        }
        [[nodiscard]] const juce::String& valueText() const noexcept { return shownText; }
        [[nodiscard]] float value() const noexcept { return shownValue < 0.0f ? 0.0f : shownValue; }
        [[nodiscard]] bool locked() const noexcept { return shownLocked; }
        /** MIDI learn waits for a control for it (0.10.1, TODO 66): the well ringed in amber, "Learn" in its value's place. */
        [[nodiscard]] bool learning() const noexcept { return shownLearning; }

        // the knob menu's (WP15 bundle 6)
        [[nodiscard]] juce::RangedAudioParameter* parameter() const noexcept override { return setting; }
        void reset() override
        {
            if (setting == nullptr)
                return;
            events.byPlayer();
            owner.model.resetToDefault(*setting);
            (void) refresh();
        }
        [[nodiscard]] bool canType() const noexcept override { return setting != nullptr; }
        void startTyping() override { openTyping(); }
        bool typeValue(const juce::String& text) override
        {
            if (text.trim().isEmpty())
                return false;
            openTyping();
            if (typingBox == nullptr)
                return false;
            typingBox->setText(text, false);
            placeTyping();
            if (typingBox->onReturnKey)
                typingBox->onReturnKey();
            return typingBox == nullptr; // closed: set; open: refused
        }
        [[nodiscard]] juce::String settingName() const override { return settingWords[index]; }

        /** Mode, Voices, Glide and Bend follow the layer in view (WP34): its setting again, read afresh. */
        void follow(int layer)
        {
            if (index < sharedSettings || layer == shownLayer)
                return;
            shownLayer = layer;
            closeTyping();
            setting = owner.state.getParameter(settingIdOf(index, layer));
            shownValue = -1.0f;
            (void) refresh();
        }
        /** Its idle words (WP34: "Mode Kit", the panel's idle rules), empty while it acts. */
        [[nodiscard]] const juce::String& idleWords() const noexcept { return shownIdle; }

        /** Reads its setting and its lock; repaints when either moved. */
        bool refresh()
        {
            if (setting == nullptr)
                return false;
            const float v = setting->getValue();
            const bool lockNow = owner.model.isLocked(*setting);
            const bool learnNow = owner.model.learnTargetId() == setting->getParameterID();
            // the layer's own read-outs: their idle rules (Voices outside Poly, Glide in Kit), as the knobs read them
            const auto idleNow = index < sharedSettings ? juce::String() : owner.model.idleReason(setting->getParameterID());
            events.changed(*this, v != shownValue);
            if (v == shownValue && lockNow == shownLocked && learnNow == shownLearning && idleNow == shownIdle)
                return false;
            shownValue = v;
            shownLocked = lockNow;
            shownLearning = learnNow;
            shownIdle = idleNow;
            shownText = spaced(setting->getCurrentValueAsText());
            // name and value, then the knob's tail (WP11), its menu since WP15 bundle 6; the layer's own lead with the
            // layer (WP34: "Layer A · Mode: Poly · drag · ..."), idle words after the value
            const auto head = index < sharedSettings ? juce::String() : juce::String(shownLayer == 1 ? "Layer B" : "Layer A") + dot;
            setHelpText(head + juce::String(settingWords[index]) + ": " + shownText + (shownIdle.isNotEmpty() ? dot + "idle: " + shownIdle : juce::String())
                        + (shownLocked ? dot + "locked" : juce::String()) + dot + "drag" + dot
                        + "Shift: fine" + dot + "double-click: reset" + dot + "right-click: menu");
            setDescription(shownLearning ? juce::String("Learning") : shownLocked ? juce::String("Locked") : juce::String());
            owner.repaints().ask(*this);
            return true;
        }

        bool setFromOutside(float travel, juce::String& said) override
        {
            if (setting == nullptr)
            {
                said = "it has no setting";
                return false;
            }
            setTo(travel);
            said = shownText;
            return true;
        }

        /** To `travel` (0 to 1), one undo step: the MCP's click, the screen reader's value, Home and End, a typed value. */
        void setTo(float travel)
        {
            if (setting == nullptr)
                return;
            events.byPlayer();
            owner.model.beginDrag(*setting);
            owner.model.dragTo(*setting, juce::jlimit(0.0f, 1.0f, travel));
            owner.model.endDrag(*setting);
            (void) refresh();
        }

        /** A typed value, read as a knob reads it (Knob::valueOfTyped); a text that says no value is refused on the hint
            line and sets nothing. */
        bool setTyped(const juce::String& text)
        {
            if (setting == nullptr)
                return false;
            const auto at = controls::Knob::valueOfTyped(*setting, text);
            if (! at.has_value())
            {
                owner.model.refuse(controls::Knob::refusalOf(settingWords[index], text));
                return false;
            }
            setTo(*at);
            return true;
        }

        /** A setting's keys (WP12): the arrows, Page keys, Home, End, Delete; Return types a value, as on a knob. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (setting == nullptr)
                return false;
            if (key == juce::KeyPress::escapeKey && typingBox != nullptr) // its box open, the keys still on the setting
            {
                closeTyping();
                return true;
            }
            if (key == juce::KeyPress::returnKey)
            {
                openTyping();
                return true;
            }
            const auto step = controls::keyStep(key);
            using K = controls::KeyStep::Kind;
            switch (step.kind)
            {
                case K::none: return false;
                case K::by:
                    events.byPlayer();
                    owner.model.nudge(*setting, step.by);
                    (void) refresh();
                    return true;
                case K::minimum: setTo(0.0f); return true;
                case K::maximum: setTo(1.0f); return true;
                case K::reset: reset(); return true;
            }
            return false;
        }

        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        void paint(juce::Graphics& g) override
        {
            const auto& p = owner.skin().colours;
            const float middle = static_cast<float>(getHeight()) * 0.5f;
            letterCaps(g, type::silk(), p.dim, juce::String(settingWords[index]), 0.0f, middle);
            // WP29's well: dark, 4 round; its fill line 2 high, 4 in from each side and 1 over its foot, in wellDim
            const auto well = wellArea();
            kit::noteDrawn("well", well);
            g.setColour(p.well);
            g.fillRoundedRectangle(well, 4.0f);
            {
                // from the middle for Balance, from its start for the others
                const float n = value(), from = index == 0 ? std::min(0.5f, n) : 0.0f, length = index == 0 ? std::abs(n - 0.5f) : n;
                const float lineWidth = well.getWidth() - 8.0f;
                g.setColour(p.wellDim);
                g.fillRect(well.getX() + 4.0f + lineWidth * from, well.getBottom() - 3.0f, lineWidth * length, 2.0f);
            }
            if (typingBox != nullptr)
                return;
            if (shownLearning)
            {
                // MIDI learn waits for it (WP29's knob: the amber ring and the Learn tag): the well's edge ringed, 2 wide
                // just inside it (the well ends at the setting's right edge, which would cut a ring outside), the tag in
                // the value's place
                const auto ring = well.reduced(controls::Knob::markRingWidth * 0.5f);
                kit::noteDrawn("learn ring", ring);
                g.setColour(p.amber);
                g.drawRoundedRectangle(ring, 3.0f, controls::Knob::markRingWidth);
                const auto tag = juce::Rectangle<float>(controls::Knob::learnTagWidth, controls::Knob::learnTagHeight).withCentre(well.getCentre());
                kit::noteDrawn("tag", tag, "Learn");
                g.fillRoundedRectangle(tag, 2.0f);
                kit::wordInk(g, p.amberInk);
                g.setFont(kit::cssFont(kit::Face::labelBold, 9.0f));
                kit::shapedText(g, "Learn", tag, juce::Justification::centred, false);
                return;
            }
            // the value in the well's ink on the row's middle; locked, the padlock 3 in from the left and the value centred
            // in the rest, 3 after it, in Plex 10 where Plex 11 does not fit beside it
            auto room = well.reduced(3.0f, 0.0f);
            auto font = settingValueFont();
            if (shownLocked)
            {
                controls::Knob::drawPadlock(g, juce::Rectangle<float>(controls::Knob::padlockWidth, 9.0f)
                                                   .withCentre({ room.getX() + controls::Knob::padlockWidth * 0.5f, middle }), p.wellInk);
                room = room.withTrimmedLeft(controls::Knob::padlockWidth + controls::Knob::padlockGap);
                if (widthOf(font, shownText) > room.getWidth())
                    font = kit::cssFont(kit::Face::mono, 10.0f);
            }
            // idle (WP34: Voices outside Poly, Glide in Kit), pale as an idle knob
            letterCaps(g, font, shownIdle.isNotEmpty() ? p.wellInk.withMultipliedAlpha(0.45f) : p.wellInk, shownText, room.getX(), middle, room.getWidth(),
                       juce::Justification::centred);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            menuClick = e.mods.isPopupMenu();
            if (menuClick)
            {
                // the knob menu (WP15 bundle 6), its head the setting's name
                if (owner.knobMenu)
                    owner.knobMenu(*this, settingWords[index]);
                return;
            }
            lastX = e.position.x;
            dragValue = value();
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (setting == nullptr || menuClick || e.mods.isPopupMenu())
                return;
            const float dx = e.position.x - lastX;
            lastX = e.position.x;
            if (dx == 0.0f)
                return;
            if (! dragging)
            {
                owner.model.beginDrag(*setting); // at the first movement: a click alone is no undo step
                dragging = true;
            }
            dragValue = juce::jlimit(0.0f, 1.0f, dragValue + dx / (e.mods.isShiftDown() ? 720.0f : 180.0f));
            owner.model.dragTo(*setting, dragValue);
            events.byPlayer();
            (void) refresh();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (dragging && setting != nullptr)
                owner.model.endDrag(*setting);
            const bool clicked = ! dragging && ! menuClick && getLocalBounds().contains(e.getPosition());
            dragging = false;
            menuClick = false;
            if (clicked && e.mods.isCommandDown())
                openTyping(); // Ctrl-click (Cmd-click on a Mac) types, as on a knob
            else if (clicked && index == 3)
                showModeList(); // WP34: Mode's click opens its list of five
        }

        /** Mode's list (WP34): Poly, Mono, Legato, Unison, Kit, the one in use ticked; one undo step. */
        void showModeList()
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(setting);
            if (choice == nullptr)
                return;
            Menu::Spec spec;
            spec.head = juce::String(shownLayer == 1 ? "Layer B" : "Layer A") + " Mode";
            spec.mapName = "tab.mode.list";
            spec.columns.push_back({});
            auto& items = spec.columns.front().items;
            for (int i = 0; i < choice->choices.size(); ++i)
            {
                Menu::Item item;
                item.text = choice->choices[i];
                item.id = i + 1;
                item.ticked = choice->getIndex() == i;
                items.push_back(item);
            }
            juce::Component::SafePointer<LayerSetting> self(this);
            Menu::showFor(*this, std::move(spec), [self, count = choice->choices.size()](int chosen)
            {
                if (self != nullptr && chosen > 0 && count > 1)
                    self->setTo(static_cast<float>(chosen - 1) / static_cast<float>(count - 1));
            });
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            if (setting == nullptr || e.mods.isPopupMenu())
                return;
            reset();
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            // a knob's wheel (WP15 bundle 6): a notch a step, a smooth wheel's deltas adding up; before, a step an event
            if (setting == nullptr)
                return;
            if (const int notches = controls::Knob::wheelNotches(wheel, wheelSum); notches != 0)
            {
                events.byPlayer();
                owner.model.nudge(*setting, static_cast<float>(notches) * controls::Knob::wheelStep);
                (void) refresh();
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            controls::SettingValue::Source source;
            source.text = [this] { return shownText; };
            source.number = [this] { return static_cast<double>(value()); };
            source.set = [this](double v) { setTo(static_cast<float>(v)); };
            source.type = [this](const juce::String& t) { return setTyped(t); };
            source.readOnly = [this] { return setting == nullptr; };
            juce::AccessibilityActions actions;
            actions.addAction(juce::AccessibilityActionType::showMenu, [safe = juce::Component::SafePointer<LayerSetting>(this)]
            {
                if (safe != nullptr && safe->owner.knobMenu)
                    safe->owner.knobMenu(*safe, settingWords[safe->index]);
            });
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, std::move(actions),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
        }

    private:
        /** The knob's typing box (D394) on the bar's middle, as wide as its text needs, inside the bar. */
        void openTyping()
        {
            if (setting == nullptr || typingBox != nullptr)
                return;
            retiredBox.reset();
            typingBox = controls::Knob::makeTypingBox(owner.skin());
            auto& box = *typingBox;
            box.setTitle(juce::String(settingWords[index]) + " value"); // its name to a screen reader (WP12)
            box.setText(shownText, false);
            box.onTextChange = [this] { placeTyping(); };
            box.setSelectAllWhenFocused(true);
            box.onReturnKey = [this]
            {
                const auto text = typingBox->getText();
                if (text.trim().isEmpty())
                {
                    closeTyping();
                    return;
                }
                if (! setTyped(text)) // refused: the box stays open, its text selected to type over
                {
                    if (typingBox != nullptr)
                        typingBox->selectAll();
                    return;
                }
                closeTyping();
            };
            box.onEscapeKey = [this] { closeTyping(); };
            box.onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<LayerSetting>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
            addAndMakeVisible(box);
            placeTyping();
            box.grabKeyboardFocus();
            owner.repaints().ask(*this);
        }

        void placeTyping()
        {
            if (typingBox == nullptr)
                return;
            const auto bar = wellArea();
            const float w = juce::jmin(bar.getWidth() - 2.0f, kit::shapedWidth(controls::Knob::numberFont(), typingBox->getText()) + 10.0f);
            typingBox->setBounds(juce::Rectangle<float>(w, 15.0f).withCentre(bar.getCentre()).toNearestInt());
        }

        void closeTyping()
        {
            if (typingBox == nullptr)
                return;
            const bool hadKeys = typingBox->hasKeyboardFocus(true);
            retiredBox = std::move(typingBox); // kept until the next box: this is called from the box's own key handling
            removeChildComponent(retiredBox.get());
            if (hadKeys)
                grabKeyboardFocus();
            owner.repaints().ask(*this);
        }

        Editor& owner;
        const int index;
        juce::RangedAudioParameter* setting;
        int shownLayer = 0;
        float shownValue = -1.0f, dragValue = 0.0f, lastX = 0.0f, wheelSum = 0.0f;
        juce::String shownText, shownIdle;
        bool shownLearning = false, dragging = false, menuClick = false, shownLocked = false;
        controls::ValueEvents events;
        std::unique_ptr<juce::TextEditor> typingBox, retiredBox;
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
        for (int i = 0; i < settingCount; ++i)
        {
            auto setting = std::make_unique<LayerSetting>(*this, i);
            addAndMakeVisible(*setting);
            auto& sv = *setting;
            // its menu by ".menu", the knob's (WP15 bundle 6); locked, its padlock beside its value
            map.add(settingNames[i], sv, [&sv, i]
            {
                return juce::String("setting, ") + settingWords[i] + " = " + sv.valueText()
                       + (sv.idleWords().isNotEmpty() ? ", idle: " + sv.idleWords() : juce::String())
                       + (sv.locked() ? juce::String(", locked (a padlock beside its value)") : juce::String())
                       + (sv.learning() ? juce::String(", learning (MIDI learn waits for a control: the amber ring and the Learn tag)") : juce::String())
                       + " (drag, or click with a value, or with a choice typed as text; .menu: the knob menu, with Lock and MIDI learn)";
            });
            settings[static_cast<std::size_t>(i)] = std::move(setting);
        }
        // Own arp (WP34, q5 A): the layer in view's switch, drawn as the panel's other switches (0.11.0 repair: Latch's
        // dot and padding, filled while on; was a lens cap whose words ran into its right edge); all of it in the kept
        // image, made again when it switches
        ownArp = std::make_unique<CapButton>(skin(), repaints(), "Own arp", false);
        ownArp->switchDot = true;
        ownArp->kind = CapButton::Kind::toggle;
        ownArp->lit = [this] { return ownArpOn(); };
        ownArp->onClick = [this]
        {
            const int layer = layerInView(view);
            auto* synth = dynamic_cast<SynthAudioProcessor*>(&state.processor);
            if (auto* own = state.getParameter(coolsynth::parameters::ids::ownArpOf(layer)); own != nullptr && synth != nullptr)
                synth->performUndoableEdit("Own arp", [own, on = own->getValue() < 0.5f]
                {
                    own->beginChangeGesture();
                    own->setValueNotifyingHost(on ? 1.0f : 0.0f);
                    own->endChangeGesture();
                });
            ownArpWords();
            remake(); // its fill and dot are in the kept image
            if (changed)
                changed();
        };
        addAndMakeVisible(*ownArp);
        ownArp->refresh();
        ownArpWords();
        map.add("tab.ownArp", *ownArp, [this]
        {
            return juce::String("switch, Own arp ") + (ownArpOn() ? "on" : "off") + " (Layer " + (layerInView(view) == 1 ? "B" : "A")
                   + "'s own arp and chord; off: the sound's; a click switches it)";
        });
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
        for (int i = 0; i < settingCount; ++i)
        {
            auto& setting = settings[static_cast<std::size_t>(i)];
            if (i == sharedSettings)
            {
                hairX = x; // WP34: a hair between the layers' three and the layer's own, the gap on each side
                x += settingGap;
            }
            setting->setBounds(juce::Rectangle<float>(x, rowTop, setting->fullWidth(), rowHeight).toNearestInt());
            x += setting->fullWidth() + settingGap;
        }
        ownArpArea = { x, rowTop, ownArpWidth(), rowHeight };
        ownArp->setBounds(ownArpArea.toNearestInt());
        x = ownArpArea.getRight();
        otherArea = { x + boxGap, rowTop, rowEnd() - (x + boxGap), rowHeight };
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
                        blocks.add(coolsynth::ui::names::shownType(section, slot.typeName)); // "Saturator" (0.11.0, WP34 bundle 3)
            blocks.add("Amp");
        }
        return juce::String(layer == 0 ? "Layer A" : "Layer B") + "\n" + (blocks.isEmpty() ? juce::String("empty") : blocks.joinIntoString(arrow));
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

    juce::String Editor::says() const
    {
        const int tab = juce::jlimit(0, 2, view.tab);
        // WP34: the layer's own read-outs, "Mode Poly, Voices 16, Glide 0.0 ms, Bend 2, Own arp off"
        juce::StringArray own;
        for (int i = sharedSettings; i < settingCount; ++i)
        {
            const auto& s = *settings[static_cast<std::size_t>(i)];
            own.add(juce::String(settingWords[i]) + " " + s.valueText() + (s.idleWords().isNotEmpty() ? " (idle: " + s.idleWords() + ")" : juce::String()));
        }
        own.add(juce::String("Own arp ") + (ownArpOn() ? "on" : "off"));
        return juce::String(tabWords[tab]) + "; Layer " + (layerInView(view) == 1 ? "B" : "A") + ": " + own.joinIntoString(", ")
               + (tab < 2 ? "; the other layer's box: " + shownOther.replace("\n", ", ") + ", click to edit (tab.other)" : juce::String());
    }

    bool Editor::ownArpOn() const
    {
        const auto* own = state.getParameter(coolsynth::parameters::ids::ownArpOf(layerInView(view)));
        return own != nullptr && own->getValue() >= 0.5f;
    }

    void Editor::ownArpWords()
    {
        const auto layer = juce::String(layerInView(view) == 1 ? "Layer B" : "Layer A");
        ownArp->setHelpText(layer + dot + (ownArpOn() ? "Own arp: on" + dot + "click: off" : "Own arp: off (uses the sound's arp)" + dot + "click: on"));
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
        // a MIDI learn waiting for Balance, Detune or Spread, or done (0.10.1): not a change of value, so read here
        const int layer = layerInView(view);
        for (auto& setting : settings)
        {
            setting->follow(layer); // WP34: the layer's own follow the tab
            (void) setting->refresh();
        }
        if (ownArp->refresh())
        {
            ownArpWords();
            remake(); // switched from elsewhere (undo, the other layer's tab, the MCP): its fill and dot again
        }
        if (layer != shownOwnLayer)
        {
            shownOwnLayer = layer;
            ownArpWords();
        }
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
        // WP34: the hair between the layers' three settings and the layer's own; the Own arp switch, all of it
        g.setColour(p.hair);
        g.fillRect(hairX, rowTop + 4.0f, 1.0f, rowHeight - 8.0f);
        ownArp->paintStill(g, ownArpArea);
        if (view.tab < 2)
        {
            // the other layer's box (WP29's tabRow(), q5 A's tabRow5): a solid 1 px hairline, 6 round; its name in F.top in
            // ink 10 in, "Edit" in F.small dim ending 10 in from the right. Its chain ("Empty" for an empty layer) 10 after
            // the name only where it fits whole in more than 20 (never cut, D522): in q5's box of 112 it does not, so the
            // box reads "Layer B" and "Edit"; the chain stays in its hint and read_screen
            g.setColour(p.hair);
            g.drawRoundedRectangle(otherArea.reduced(0.5f), 5.5f, 1.0f);
            const auto lines = juce::StringArray::fromLines(shownOther);
            const auto nameFont = type::cap(), font = type::silk();
            const float middle = otherArea.getCentreY(), x = otherArea.getX() + 10.0f;
            const auto name = lines[0];
            kit::noteDrawn("box", otherArea);
            // a box too narrow for its name and 10 a side (Solo's row with the widest values: about 27 wide) letters
            // nothing: the outline stays, the hint and read_screen still name the layer
            if (otherArea.getWidth() < 10.0f + widthOf(nameFont, name) + 10.0f)
            {
                paintRule(g, static_cast<float>(getHeight()) - 1.0f);
                return;
            }
            letterCaps(g, nameFont, p.ink, name, x, middle);
            const float chainX = x + widthOf(nameFont, name) + 10.0f;
            const juce::String end("Edit");
            const float endX = otherArea.getRight() - 10.0f - widthOf(font, end);
            if (endX > chainX) // q5: Edit where the box is wider than the name, Edit and 30
                letterCaps(g, font, p.dim, end, endX, middle);
            const auto chain = lines[1] == "empty" ? juce::String("Empty") : lines[1];
            if (const float room = endX - 10.0f - chainX; room > 20.0f && widthOf(font, chain) <= room)
                letterCaps(g, font, p.dim, chain, chainX, middle);
        }
        paintRule(g, static_cast<float>(getHeight()) - 1.0f);
    }
}
