#include "plugin/panel/Controller.h"
#include "plugin/panel/FloatShadow.h"

#include <map>

#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Menu.h"

/*
    Layout: coolsynth-etched-controller.html at one CSS pixel on one device pixel, on whole pixels (D406). The plate 760
    wide, its 1 px edge, 16 above and 20 at the sides inside it, 14 under the columns; the head 26 high, 16 above the
    columns; two columns 345 and 346 wide, 28 apart with a 1 px line at the right one's left edge, as Preferences. A row:
    its name, 16 under its top its caps (26 high, 6 apart) or none, 6 under them its words (11.5 px, lines of 15, at most
    330 wide); rows 16 apart. A step: "Step 1 of 17" 48 under the head's top, its place (22 px) under it, what to do
    (13 px, lines of 18.2, 560 wide), the current mapping and what was heard, a line, and Back, Skip, the steps' dots,
    Done.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace cm = coolsynth::midi;

        // 0.17.0 (WP41): the designer's measures, as Preferences: the head and the buttons 28 high, the plate 10 round,
        // the title Inter 12 SemiBold, the lines Inter 11 Regular, buttons sized from Inter
        constexpr float plateWidth = 760.0f, edge = 1.0f, padTop = 16.0f, padSide = 20.0f, padBottom = 16.0f;
        constexpr float headHeight = screen::control, headGap = 16.0f, contentX = edge + padSide, contentTop = edge + padTop, contentWidth = 718.0f;
        constexpr float columnWidth[2] { 345.0f, 346.0f }, columnGap = 28.0f;
        constexpr float capsDown = 16.0f, capHeight = screen::control, capGap = 6.0f, saysGap = 6.0f, saysLine = 15.0f, saysWidth = 330.0f, rowGap = 16.0f;
        constexpr float labelMiddle = 4.75f;
        // a step
        constexpr float stepNumberMiddle = 70.0f, placeTop = 84.0f, placeHeight = 24.0f, howTop = 118.0f, howLine = 18.2f, howWidth = 560.0f;
        constexpr float currentMiddle = 171.0f, heardTop = 181.0f, heardHeight = 16.0f, footLine = 215.0f, footCaps = 228.0f;
        constexpr float dotSize = 5.0f, dotGap = 4.0f, dotsAfter = 8.0f;

        juce::Font titleFont() { return screen::title(); }
        juce::Font saysFont() { return screen::sentence(); }
        juce::Font dropFont() { return kit::cssFont(kit::Face::mono, 11.0f); }              // .drop: the well's face at 11
        juce::Font placeFont() { return kit::cssFont(kit::Face::labelBold, 22.0f, 0.0f); }  // .place
        juce::Font howFont() { return kit::cssFont(kit::Face::body, 13.0f); }               // .how
        juce::Font heardFont() { return kit::cssFont(kit::Face::body, 12.5f); }             // .heard: system-ui

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** A button's width from Inter (WP41): the words and 12 each side; a switch's the words and 34; the × 28 square. */
        float capWidth(const CapButton& b)
        {
            if (b.square)
                return screen::control;
            return b.switchDot ? screen::switchWidth(b.text()) : screen::buttonWidth(b.text());
        }

        /** Words broken into lines no wider than `width`, at spaces. */
        juce::StringArray linesOf(const juce::Font& font, const juce::String& text, float width)
        {
            juce::StringArray lines;
            juce::String line;
            for (const auto& word : juce::StringArray::fromTokens(text, " ", ""))
            {
                const auto tried = line.isEmpty() ? word : line + " " + word;
                if (line.isNotEmpty() && widthOf(font, tried) > width)
                {
                    lines.add(line);
                    line = word;
                }
                else
                    line = tried;
            }
            if (line.isNotEmpty())
                lines.add(line);
            return lines;
        }

        /** A control as WP11 writes it: "CC 74 ch 1". */
        juce::String shortControl(const cm::ControlId& control) { return control.describe().replace(", channel ", " ch "); }

        /** A step's place as the page names it. */
        juce::String stepName(cm::Place place)
        {
            using cm::Place;
            if (place >= Place::knob1 && place <= Place::knob8)
                return "Knob " + juce::String(cm::knobOf(place)); // the card's settings, eight a page (WP11 bundle 4)
            switch (place)
            {
                case Place::mainTurn:  return "Browse knob";
                case Place::mainLeft:  return "Browse left";
                case Place::mainRight: return "Browse right";
                case Place::mainPress: return "Browse knob press";
                case Place::page:      return "Page button";
                case Place::fader1:    return "Layer A";
                case Place::fader2:    return "Layer B";
                case Place::fader3:    return "FX Mix"; // WP37: the panel's fader's name; 0.34.0 (D664): FX Mix
                case Place::fader4:    return "Volume";
                case Place::shift:     return "Shift";
                case Place::back:      return "Back";
                default:               return cm::placeName(place);
            }
        }

        /** What a step asks, in the page's words. */
        juce::String stepHow(cm::Place place)
        {
            using cm::Place;
            switch (place)
            {
                case Place::mainTurn:
                    return "Turn the knob for browsing sounds a little right, then left, and release. No spare knob? Press a button instead: it "
                           "steps left, and the next step asks for the button that steps right.";
                case Place::mainRight: return "Press the button that steps right.";
                case Place::mainPress: return "Press the control that opens and loads: the browse knob's push, a button or a pad.";
                case Place::page:      return "Press the button for the next page of a card's settings. None spare? Press Skip: Shift with the browse knob changes pages too.";
                case Place::shift:     return "Press the button to hold for fine adjustment.";
                case Place::back:      return "Press the button for Back.";
                default:               break;
            }
            if (place >= Place::fader1 && place <= Place::fader4)
                return "Move the fader or knob for this volume up and down.";
            return "Turn the knob a little right, then left, and release.";
        }

        /** A learn's progress in the page's words (ControllerSetup's own, read by their fixed starts). */
        juce::String progressWords(const juce::String& progress)
        {
            if (progress.startsWith("Heard "))
            {
                const auto control = progress.fromFirstOccurrenceOf("Heard ", false, false).upToFirstOccurrenceOf(". ", false, false).replace(", channel ", " ch ");
                if (progress.contains("Now the other way"))
                    return control + " received. Turn the other way, then release.";
                if (progress.contains("a little more"))
                    return control + " received. Turn a bit more, right then left.";
            }
            return progress;
        }
    }

    std::vector<cm::Place> guidedSteps()
    {
        // D411's steps with pages of 8 (WP11 bundle 4, D448): the Page button in the page knob's place, skippable as
        // every step is; knobs 1 to 8; no pads, as they do nothing in CoolSynth (D404). Knob 1 first, the browse knob
        // after the knobs (K14, 0.9.6): the knobs are what most controllers have
        using cm::Place;
        return { Place::knob1, Place::knob2, Place::knob3, Place::knob4, Place::knob5, Place::knob6, Place::knob7, Place::knob8,
                 Place::mainTurn, Place::mainPress, Place::page, Place::fader1, Place::fader2, Place::fader3,
                 Place::fader4, Place::shift, Place::back };
    }

    juce::StringArray guidedStepLines(cm::Place place) { return { stepName(place), stepHow(place) }; }

    /** The list of known controllers (.well.drop): the chosen one's name, a click opens the menu of them. */
    class ControllerDrop final : public juce::Component, public Clickable
    {
    public:
        ControllerDrop()
        {
            setWantsKeyboardFocus(true); // WP12: a chooser on the keys
            setMouseClickGrabsKeyboardFocus(false);
        }

        std::function<void()> onClick;
        std::function<juce::String()> valueText; // the chosen controller's name
        void click() override { if (onClick) onClick(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        /** Return, Space and Alt+Down open the list (WP12, a chooser). */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! focus::isPressKey(key) && key != juce::KeyPress(juce::KeyPress::downKey, juce::ModifierKeys::altModifier, 0))
                return false;
            click();
            return true;
        }

        /** A chooser to a screen reader (WP12): "Controller presets", its value the chosen one's name. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            struct Text final : juce::AccessibilityTextValueInterface
            {
                explicit Text(ControllerDrop& d) : drop(d) {}
                bool isReadOnly() const override { return true; }
                juce::String getCurrentValueAsString() const override { return drop.valueText ? drop.valueText() : juce::String(); }
                void setValueAsString(const juce::String&) override {}
                ControllerDrop& drop;
            };
            const auto press = [this] { click(); };
            return std::make_unique<focus::StateHandler>(*this, juce::AccessibilityRole::comboBox,
                                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press)
                                                                                     .addAction(juce::AccessibilityActionType::showMenu, press),
                                                         [](juce::AccessibleState s) { return s.withExpandable().withCollapsed(); },
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Text>(*this) });
        }
    };

    class ControllerCard::Plate final : public Section
    {
    public:
        Plate(Context c, ControllerCard& o) : Section(std::move(c)), owner(o), synth(o.synth),
              close(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xc3\x97")), false),
              load(skin(), repaints(), "Load", false),
              start(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Start\xe2\x80\xa6")), false),
              driverOn(skin(), repaints(), "On", false),
              driverOff(skin(), repaints(), "Off", false),
              removeAll(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Remove all mappings\xe2\x80\xa6")), false),
              removeYes(skin(), repaints(), "Remove", false),
              removeNo(skin(), repaints(), "Cancel", false),
              back(skin(), repaints(), "Back", false),
              skip(skin(), repaints(), "Skip", false),
              done(skin(), repaints(), "Done", false),
              cancel(skin(), repaints(), "Cancel", false)
        {
            makeSeeThrough();
            close.square = true;
            close.centred = true;
            driverOn.switchDot = driverOff.switchDot = true; // WP41: the designer's switches, the chosen one on
            close.onClick = [this] { owner.hide(); };
            // the MiniLab's driver on or off (D211): off, the MiniLab is a controller like any other
            driverOn.lit = [] { return cm::ControllerSetup::instance().miniLabDriverOn(); };
            driverOff.lit = [] { return ! cm::ControllerSetup::instance().miniLabDriverOn(); };
            driverOn.onClick = [this] { cm::ControllerSetup::instance().setMiniLabDriverOn(true); layOut(); };
            driverOff.onClick = [this] { cm::ControllerSetup::instance().setMiniLabDriverOn(false); layOut(); };
            load.onClick = [this]
            {
                if (const auto* p = chosenProfile())
                    cm::ControllerSetup::instance().setMap(p->map);
                layOut();
            };
            start.onClick = [this] { beginSteps(); };
            // Reset asks first, in the card (D211)
            removeAll.onClick = [this] { confirming = true; layOut(); };
            removeNo.onClick = [this] { confirming = false; layOut(); };
            removeYes.onClick = [this]
            {
                confirming = false;
                cm::ControllerSetup::instance().setMap({});
                layOut();
            };
            back.onClick = [this] { goToStep(step - 1); };
            skip.onClick = [this] { goToStep(step + 1); };
            done.onClick = [this] { endSteps(); };
            // K14 (0.9.6): the setup as it was before Start, the map and whether it was found or the player's own
            cancel.onClick = [this]
            {
                cm::ControllerSetup::instance().putBack(before);
                endSteps();
            };
            drop.onClick = [this] { openList(); };
            drop.valueText = [this] { const auto* p = chosenProfile(); return p != nullptr ? p->name : juce::String("none chosen"); };
            drop.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            drop.setTitle("Controller presets");
            drop.setHelpText("Controller presets: choose a controller");
            for (auto* b : allCaps())
            {
                b->small = true; // 0.13.2: on the box, the designer's small button
                addChildComponent(*b);
            }
            addChildComponent(drop);
            for (auto& line : stepLines)
                addChildComponent(line);
            // two rows a tool reads and never clicks (WP11 bundle 5): Single control's words, the MiniLab driver's state
            for (auto* spot : { &singleSpot, &driverSpot })
            {
                spot->setInterceptsMouseClicks(false, false);
                spot->setAccessible(false); // a screen reader hears the row's group and its words (TODO 56)
                addChildComponent(*spot);
            }
        }

        ~Plate() override { listenNoMore(); }

        std::vector<CapButton*> allCaps() { return { &close, &load, &start, &driverOn, &driverOff, &removeAll, &removeYes, &removeNo, &back, &skip, &done, &cancel }; }

        /** A row: its name, its caps or the list, its lines of words, its column. */
        struct Item
        {
            juce::String label;
            std::vector<CapButton*> caps;
            bool list = false;
            juce::StringArray says;
            int column = 0;
            float top = 0.0f;
        };

        [[nodiscard]] static float columnX(int c) { return c == 0 ? contentX : contentX + columnWidth[0] + columnGap - 1.0f; }
        [[nodiscard]] static float contentXOf(int c) { return c == 0 ? contentX : columnX(1) + 1.0f + columnGap; }
        [[nodiscard]] static float contentWidthOf(int c) { return c == 0 ? columnWidth[0] : columnWidth[1] - columnGap - 1.0f; }

        const cm::ReadyProfile* chosenProfile() const
        {
            const auto& all = cm::readyProfiles();
            return chosen >= 0 && chosen < static_cast<int>(all.size()) ? &all[static_cast<std::size_t>(chosen)] : nullptr;
        }

        juce::String status() const
        {
            // the page's words: who is set up, then that it is shared, then the MiniLab
            const auto& setup = cm::ControllerSetup::instance();
            const auto& links = setup.map();
            juce::String text;
            const int controls = static_cast<int>(links.places.size() + links.settings.size());
            // The MiniLab on its driver is set up and mapped: "None" said otherwise while it drove the panel (0.9.2).
            const bool miniLab = synth.getInterfaceModel().hardwareConnected();
            switch (setup.origin())
            {
                case cm::ControllerSetup::Origin::found: text = links.name + " (detected)."; break;
                case cm::ControllerSetup::Origin::saved: text = "Custom mapping: " + juce::String(controls) + (controls == 1 ? " control." : " controls."); break;
                case cm::ControllerSetup::Origin::none:
                default:
                    text = miniLab ? juce::String() : juce::String("None. Keys play notes; knobs and faders are not mapped.");
                    break;
            }
            if (miniLab)
                text += juce::String(text.isEmpty() ? "" : " ") + "MiniLab 3 on its driver: knobs, faders and browse knob mapped; MIDI learn hears it too.";
            text += " Shared by the app and the plugin, in every project.";
            return text;
        }

        std::vector<Item> items() const
        {
            const auto says = [](const juce::String& words, float width) { return linesOf(saysFont(), words, std::min(saysWidth, width)); };
            std::vector<Item> all;
            all.push_back({ "Status", {}, false, says(status(), contentWidthOf(0)), 0 });
            const auto* p = chosenProfile();
            all.push_back({ "Controller presets", { const_cast<CapButton*>(&load) }, true,
                            says(p != nullptr ? p->note : juce::String("Pick your keyboard and click Load."), contentWidthOf(0)), 0 });
            all.push_back({ "Guided setup", { const_cast<CapButton*>(&start) }, false,
                            says("Maps the browse knob, the knobs, the faders, Shift and Back one by one. Skip what your keyboard lacks.", contentWidthOf(0)), 0 });
            const bool on = cm::ControllerSetup::instance().miniLabDriverOn();
            all.push_back({ "MiniLab 3 driver", { const_cast<CapButton*>(&driverOn), const_cast<CapButton*>(&driverOff) }, false,
                            says(on ? "On: CoolSynth drives the MiniLab's screen and knobs." : "Off: the MiniLab 3 works like any other keyboard.", contentWidthOf(1)), 1 });
            all.push_back({ "Single control", {}, false, says("Right-click a knob on the panel and choose MIDI learn.", contentWidthOf(1)), 1 });
            if (confirming)
                all.push_back({ "Reset", { const_cast<CapButton*>(&removeYes), const_cast<CapButton*>(&removeNo) }, false,
                                says("Removes every mapping on this computer. Continue?", contentWidthOf(1)), 1 });
            else
                all.push_back({ "Reset", { const_cast<CapButton*>(&removeAll) }, false, {}, 1 });
            return all;
        }

        /** Places everything for what shows; its height follows. */
        void layOut()
        {
            for (auto* b : allCaps())
                b->setVisible(false);
            drop.setVisible(false);
            singleSpot.setVisible(false);
            driverSpot.setVisible(false);
            capAreas.clear();
            const auto place = [this](CapButton& b, juce::Rectangle<float> area)
            {
                b.setBounds(whole(area));
                capAreas[&b] = area;
                b.setVisible(true);
                (void) b.refresh(); // its lens as it is now, before the first frame
            };
            const float closeWidth = capWidth(close);
            place(close, { contentX + contentWidth - closeWidth, contentTop, closeWidth, headHeight });
            for (auto& g : groups)
                g->box.setVisible(false);
            showStepLines();
            if (stepping)
            {
                // Back and Skip from the left, Done at the right, under the line
                float x = contentX;
                for (auto* b : { &back, &skip })
                {
                    place(*b, { x, footCaps, capWidth(*b), capHeight });
                    x += capWidth(*b) + 8.0f;
                }
                dotsX = x - 8.0f + dotsAfter;
                place(done, { contentX + contentWidth - capWidth(done), footCaps, capWidth(done), capHeight });
                place(cancel, { contentX + contentWidth - capWidth(done) - 8.0f - capWidth(cancel), footCaps, capWidth(cancel), capHeight });
                height = footCaps + capHeight + 15.0f + edge;
                remake();
                return;
            }
            shown = items();
            const float colsTop = contentTop + headHeight + headGap;
            std::array<float, 2> y { colsTop, colsTop };
            // each row a group named by its label to a screen reader (WP12, TODO 56): its list, caps and words inside it
            while (groups.size() < shown.size())
            {
                groups.push_back(std::make_unique<Group>());
                addChildComponent(groups.back()->box);
            }
            for (std::size_t i = 0; i < shown.size(); ++i)
            {
                auto& item = shown[i];
                auto& at = y[static_cast<std::size_t>(item.column)];
                item.top = at;
                float x = contentXOf(item.column), bottom = at + capsDown;
                // the row's height first: the group holds it all
                if (item.list || ! item.caps.empty())
                    bottom = at + capsDown + capHeight;
                if (! item.says.isEmpty())
                    bottom += saysGap + saysLine * static_cast<float>(item.says.size());
                auto& group = *groups[i];
                group.box.setTitle(item.label);
                group.box.setBounds(whole({ contentXOf(item.column), at, contentWidthOf(item.column), bottom - at }));
                group.box.setVisible(true);
                const auto origin = group.box.getPosition();
                if (item.list)
                {
                    // the list takes the row's room before its Load
                    const float listWidth = contentWidthOf(item.column) - capGap - capWidth(load);
                    dropArea = { x, at + capsDown, listWidth, capHeight };
                    group.box.addChildComponent(drop);
                    drop.setBounds(whole(dropArea) - origin);
                    drop.setVisible(true);
                    x += listWidth + capGap;
                }
                for (auto* b : item.caps)
                {
                    place(*b, { x, at + capsDown, capWidth(*b), capHeight });
                    group.box.addChildComponent(*b);
                    b->setBounds(b->getBounds() - origin);
                    x += capWidth(*b) + capGap;
                }
                const bool hasControl = item.list || ! item.caps.empty();
                const float saysTop = at + capsDown + (hasControl ? capHeight : 0.0f) + saysGap;
                group.says.say(item.says.joinIntoString(" "));
                group.says.setBounds(whole({ contentXOf(item.column), saysTop, contentWidthOf(item.column), saysLine * static_cast<float>(item.says.size()) }) - origin);
                if (item.label == "Single control" || item.label == "MiniLab 3 driver")
                {
                    auto& spot = item.label == "Single control" ? singleSpot : driverSpot;
                    spot.setBounds(whole({ contentXOf(item.column), item.top, contentWidthOf(item.column), bottom - item.top }));
                    spot.setVisible(true);
                }
                at = bottom + rowGap;
            }
            colsBottom = juce::jmax(y[0], y[1]) - rowGap;
            height = colsBottom + padBottom + edge;
            remake();
        }

        void paintStill(juce::Graphics& g) override
        {
            const auto& p = skin().colours;
            const juce::Rectangle<float> outline { 0.0f, 0.0f, plateWidth, height };
            kit::drawFloatingBox(g, skin(), outline, std::nullopt, kit::BoxShadow::none, kit::dialogCorner); // D421; WP41; 0.18.0: the soft shadow a FloatShadow draws behind it
            const float middle = contentTop + headHeight * 0.5f;
            letterCaps(g, titleFont(), p.ink, stepping ? juce::String(juce::CharPointer_UTF8("MIDI controller \xc2\xb7 Guided setup")) : juce::String("MIDI controller"),
                       contentX, middle);
            close.paintStill(g, capAreas[&close]);
            if (stepping)
            {
                paintStep(g);
                return;
            }
            for (const auto& item : shown)
            {
                const float x = contentXOf(item.column);
                letter(g, type::silk(), p.ink, item.label, x, item.top + labelMiddle);
                if (item.list)
                {
                    // .well.drop: the chosen controller or "Choose a controller", ▾ at its right
                    kit::drawWell(g, skin(), dropArea, screen::wellCorner);
                    const auto* chosenOne = chosenProfile();
                    juce::Graphics::ScopedSaveState s(g);
                    g.reduceClipRegion(whole(dropArea.reduced(1.0f)));
                    letterCaps(g, dropFont(), p.wellInk, chosenOne != nullptr ? chosenOne->name : juce::String("Choose a controller"), dropArea.getX() + 10.0f,
                               dropArea.getCentreY(), dropArea.getWidth() - 30.0f);
                    triangle(g, p.wellUnit, { dropArea.getRight() - 10.0f - 2.0f, dropArea.getCentreY() }, 10.0f, true);
                }
                for (auto* b : item.caps)
                    b->paintStill(g, capAreas[b]);
                const bool hasControl = item.list || ! item.caps.empty();
                const float saysTop = item.top + capsDown + (hasControl ? capHeight : 0.0f) + saysGap;
                for (int i = 0; i < item.says.size(); ++i)
                    letter(g, saysFont(), p.dim, item.says[i], x, saysTop + saysLine * (static_cast<float>(i) + 0.5f));
            }
            // the right column's line, as high as the columns
            const float colsTop = contentTop + headHeight + headGap;
            g.setColour(p.line);
            g.fillRect(columnX(1), colsTop, 1.0f, colsBottom - colsTop);
        }

        void paintStep(juce::Graphics& g)
        {
            const auto& p = skin().colours;
            const auto words = stepTexts();
            letter(g, type::silk(), p.dim, words[0], contentX, stepNumberMiddle);
            letterCaps(g, placeFont(), p.ink, words[1], contentX, placeTop + placeHeight * 0.5f);
            const auto how = linesOf(howFont(), words[2], howWidth);
            for (int i = 0; i < how.size(); ++i)
                letter(g, howFont(), p.ink, how[i], contentX, howTop + howLine * (static_cast<float>(i) + 0.5f));
            letter(g, type::silk(), p.dim, words[3], contentX, currentMiddle);
            letter(g, heardFont(), heard.isNotEmpty() ? p.source : p.dim, words[4], contentX, heardTop + heardHeight * 0.5f);
            g.setColour(p.line);
            g.fillRect(contentX, footLine, contentWidth, 1.0f);
            for (auto* b : { &back, &skip, &cancel, &done })
                b->paintStill(g, capAreas[b]);
            // the steps as dots: done in the lettering's ink, this one in the sound's colour with its ring, the rest faint
            for (int i = 0; i < static_cast<int>(steps.size()); ++i)
            {
                const juce::Rectangle<float> dot { dotsX + (dotSize + dotGap) * static_cast<float>(i), footCaps + (capHeight - dotSize) * 0.5f, dotSize, dotSize };
                if (i == step)
                {
                    g.setColour(p.source.withAlpha(0.3f));
                    g.fillEllipse(dot.expanded(2.0f));
                }
                g.setColour(i < step ? p.ink : i == step ? p.source : p.dash);
                g.fillEllipse(dot);
            }
        }

        /** The guided setup's painted lines as text elements over them (WP12, TODO 56), shown while it steps. */
        void showStepLines()
        {
            const auto words = stepTexts();
            const int lines = linesOf(howFont(), words[2], howWidth).size();
            const juce::Rectangle<float> areas[] {
                { contentX, stepNumberMiddle - 5.0f, contentWidth, 10.0f },
                { contentX, placeTop, contentWidth, placeHeight },
                { contentX, howTop, howWidth, howLine * static_cast<float>(juce::jmax(1, lines)) },
                { contentX, currentMiddle - 5.0f, contentWidth, 10.0f },
                { contentX, heardTop, contentWidth, heardHeight } };
            for (std::size_t i = 0; i < stepLines.size(); ++i)
            {
                stepLines[i].say(stepping ? words[static_cast<int>(i)] : juce::String());
                stepLines[i].setBounds(whole(areas[i]));
            }
        }

        /** What was heard, on the page, on its text element, and said (WP12, TODO 56). */
        void setHeard(const juce::String& words)
        {
            heard = words;
            remake();
            showStepLines();
            if (words.isNotEmpty())
                if (auto* board = findParentComponentOfClass<Board>())
                    board->sayLater("setup.heard", [words] { return words; }, 0);
        }

        juce::StringArray stepTexts() const
        {
            if (steps.empty())
                return { {}, {}, {}, {}, {} };
            const auto place = steps[static_cast<std::size_t>(step)];
            const auto* link = cm::ControllerSetup::instance().map().linkOf(place);
            return { "Step " + juce::String(step + 1) + " of " + juce::String(static_cast<int>(steps.size())), stepName(place), stepHow(place),
                     "Current: " + (link != nullptr ? shortControl(link->control) : juce::String("not mapped")),
                     heard.isNotEmpty() ? heard : juce::String(juce::CharPointer_UTF8("Waiting for input\xe2\x80\xa6")) };
        }

        void openList()
        {
            Menu::Spec spec;
            spec.choice = true;
            spec.mapName = "controller.preset"; // D443: its rows by their names, controller.preset.<name> (WP11 bundle 5)
            spec.columns.push_back({});
            int id = 0;
            for (const auto& profile : cm::readyProfiles())
            {
                ++id;
                spec.columns.front().items.push_back({ Menu::Item::Kind::row, profile.name, {}, id, true, id - 1 == chosen });
            }
            juce::Component::SafePointer<Plate> self(this);
            Menu::showFor(drop, std::move(spec), [self](int picked)
            {
                if (self == nullptr || picked == 0)
                    return;
                self->chosen = picked - 1;
                self->layOut();
            });
        }

        // ---- the guided setup (D211, its steps D404, D411) ----
        void beginSteps()
        {
            using cm::Place;
            steps = guidedSteps();
            before = cm::ControllerSetup::instance().keep();
            stepping = true;
            confirming = false;
            goToStep(0);
        }

        void endSteps()
        {
            listenNoMore();
            stepping = false;
            layOut();
            owner.resized();
        }

        void goToStep(int next)
        {
            next = std::max(0, next);
            if (next >= static_cast<int>(steps.size()))
            {
                endSteps();
                return;
            }
            step = next;
            heard = {};
            advanceAt = 0;
            back.setEnabled(step > 0);
            layOut();
            owner.resized();
            listen();
            // the step said (WP12, TODO 56): "Step 4 of 17. Knob 1: Turn the knob a little right, then left, and release."
            if (auto* board = findParentComponentOfClass<Board>())
            {
                const auto words = stepTexts();
                board->sayLater("setup.heard", {}, 0); // what the last step heard is no longer news
                board->sayLater("setup", [words] { return words[0] + ". " + words[1] + ": " + words[2]; }, 0);
            }
        }

        void listen()
        {
            const auto place = steps[static_cast<std::size_t>(step)];
            auto& setup = cm::ControllerSetup::instance();
            juce::Component::SafePointer<Plate> self(this);
            listening = true;
            waitingForOther = false;
            learnToken = setup.learn(&synth.getControllerInput(),
                                     cm::isButtonPlace(place) ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
                                     [self, place](const cm::ControllerSetup::Heard& h)
                                     {
                                         if (self != nullptr)
                                             self->heardControl(place, h);
                                     },
                                     [self](const juce::String& progress)
                                     {
                                         if (self != nullptr)
                                             self->setHeard(progressWords(progress));
                                     });
        }

        void listenNoMore()
        {
            if (listening)
                cm::ControllerSetup::instance().stopLearning(learnToken);
            listening = false;
            waitingForOther = false;
        }

        void heardControl(cm::Place place, const cm::ControllerSetup::Heard& h)
        {
            listening = false;
            auto& setup = cm::ControllerSetup::instance();
            auto next = setup.map();
            using cm::Place;
            if (h.button && ! cm::isButtonPlace(place))
            {
                if (place != Place::mainTurn)
                {
                    setHeard("That was a button, but this needs a knob. Turn a knob, or press Skip.");
                    listen();
                    return;
                }
                // no knob for browsing: two buttons, left and right
                next.forget(Place::mainTurn);
                next.link(Place::mainLeft, h.control, cm::Encoding::absolute);
                if (step + 1 >= static_cast<int>(steps.size()) || steps[static_cast<std::size_t>(step + 1)] != Place::mainRight)
                    steps.insert(steps.begin() + step + 1, Place::mainRight);
                place = Place::mainLeft;
            }
            else
                next.link(place, h.control, h.encoding);
            if (next.name.isEmpty() || setup.origin() == cm::ControllerSetup::Origin::none)
                next.name = "Your controller";
            setup.setMap(std::move(next));
            advanceAt = juce::Time::getMillisecondCounter() + 900; // a moment to read it, then the next step
            setHeard("Got it: " + shortControl(h.control) + ".");
        }

        void tick()
        {
            // another CoolSynth window started learning meanwhile: this step waits until it is done, then listens again
            auto& setup = cm::ControllerSetup::instance();
            if (listening && ! setup.learningWith(learnToken))
            {
                listening = false;
                waitingForOther = true;
                setHeard("Another CoolSynth window is learning: this step waits for it.");
            }
            if (waitingForOther && stepping && ! setup.isLearning())
            {
                waitingForOther = false;
                setHeard({});
                listen();
            }
            if (advanceAt != 0 && static_cast<juce::int32>(juce::Time::getMillisecondCounter() - advanceAt) >= 0)
            {
                advanceAt = 0;
                goToStep(step + 1);
            }
            bool moved = false; // a switch's state is in the kept image (WP41): made again when one moved
            for (auto* b : allCaps())
                if (b->isVisible())
                    moved = b->refresh() || moved;
            if (moved)
                remake();
            // a controller plugged in or out, another program's save: the words again
            if (! stepping && setup.revision() != shownSerial)
            {
                shownSerial = setup.revision();
                layOut();
                owner.resized();
            }
        }

        /** A row to a screen reader: its group, its words as one text element. */
        struct Group
        {
            Group() { box.addChildComponent(says); }
            RowGroup box;
            TextLine says;
        };

        ControllerCard& owner;
        SynthAudioProcessor& synth;
        CapButton close, load, start, driverOn, driverOff, removeAll, removeYes, removeNo, back, skip, done, cancel;
        ControllerDrop drop;
        std::vector<std::unique_ptr<Group>> groups;  // pooled, one a row shown
        std::array<TextLine, 5> stepLines;           // the guided setup's step, place, how, Current, what was heard
        juce::Component singleSpot, driverSpot; // read by name, never clicked (WP11 bundle 5)
        std::map<const CapButton*, juce::Rectangle<float>> capAreas;
        std::vector<Item> shown;
        juce::Rectangle<float> dropArea;
        float height = 300.0f, colsBottom = 0.0f, dotsX = 0.0f;
        bool confirming = false, stepping = false, listening = false, waitingForOther = false;
        int chosen = -1, learnToken = 0, step = 0;
        std::vector<cm::Place> steps;
        cm::ControllerSetup::Kept before; // the setup as it was at Start, for Cancel (K14)
        juce::String heard;
        juce::uint32 advanceAt = 0;
        int shownSerial = -1;
    };

    ControllerCard::ControllerCard(Section::Context context, SynthAudioProcessor& s, UiMap& names) : synth(s), map(names)
    {
        setVisible(false);
        setMouseClickGrabsKeyboardFocus(false);
        plate = std::make_unique<Plate>(std::move(context), *this);
        addChildComponent(*plate);
        plateShadow = std::make_unique<FloatShadow>(plate->skin(), *plate, 12.0f, kit::dialogCorner); // 0.18.0: the menus' soft shadow
    }

    ControllerCard::~ControllerCard()
    {
        forgetNames();
    }

    void ControllerCard::forgetNames()
    {
        for (auto* b : plate->allCaps())
            map.remove(*b);
        map.remove(plate->drop);
        map.remove(plate->singleSpot);
        map.remove(plate->driverSpot);
        for (auto& line : plate->stepLines)
            map.remove(line);
        for (auto& group : plate->groups)
            map.remove(group->box);
    }

    Section& ControllerCard::plateSection() noexcept { return *plate; }
    bool ControllerCard::stepping() const noexcept { return plate->stepping; }

    void ControllerCard::show()
    {
        plate->confirming = false;
        plate->stepping = false;
        const auto& setup = cm::ControllerSetup::instance();
        plate->chosen = -1;
        if (const auto* p = cm::readyProfile(setup.map().profileId))
            for (std::size_t i = 0; i < cm::readyProfiles().size(); ++i)
                if (cm::readyProfiles()[i].id == p->id)
                    plate->chosen = static_cast<int>(i);
        plate->shownSerial = setup.revision();
        plate->layOut();
        setVisible(true);
        plate->setVisible(true);
        resized();
        toFront(false);
        startTimerHz(10);
        // its parts in the board's map while it shows (WP04, WP11 bundle 5, D443): a tool loads a preset, starts and steps
        // the guided setup and removes the mappings as a click does; the MiniLab driver's row is read, never clicked (a
        // tool does not take the MiniLab from its driver); a step listens for the real controller, or the controller tool
        auto* p = plate.get();
        const auto button = [](const juce::String& does) { return [does] { return "button, " + does; }; };
        map.add("controller.close", p->close, button("closes the controller setup"));
        map.add("controller.presets", p->drop, [p] { return "list, the controller presets: " + (p->chosenProfile() != nullptr ? p->chosenProfile()->name : juce::String("none chosen"))
                                                           + "; a click opens them, controller.preset.<name> picks one"; });
        map.add("controller.load", p->load, button("loads the chosen preset as this computer's mapping"));
        map.add("controller.guided", p->start, button("starts the guided setup"));
        map.add("controller.step.back", p->back, button("the guided setup's step before"));
        map.add("controller.step.skip", p->skip, button("skips this step of the guided setup"));
        map.add("controller.step.done", p->done, button("ends the guided setup"));
        map.add("controller.step.cancel", p->cancel, button("ends the guided setup and puts back the mapping as it was before Start"));
        map.add("controller.single", p->singleSpot, [] { return juce::String("words, Single control: right-click a knob on the panel and choose MIDI learn"); });
        map.add("controller.reset", p->removeAll, button("asks to remove every mapping on this computer"));
        map.add("controller.reset.remove", p->removeYes, button("removes every mapping on this computer"));
        map.add("controller.reset.cancel", p->removeNo, button("keeps the mappings"));
        map.add("controller.driver", p->driverSpot, []
        {
            return "read only, the MiniLab 3 driver: " + juce::String(cm::ControllerSetup::instance().miniLabDriverOn() ? "On" : "Off")
                   + " (a tool does not switch it)";
        });
        // its rows as a screen reader's groups (TODO 56): controller.row.<label>
        for (std::size_t i = 0; i < p->shown.size() && i < p->groups.size(); ++i)
        {
            auto& group = p->groups[i]->box;
            map.add("controller.row." + p->shown[i].label, group, [&group] { return "group, " + group.getTitle() + (group.isVisible() ? "" : " (not shown)"); });
        }
        // the guided setup's lines as a screen reader hears them (TODO 56): its step, place, what to move, Current, what was heard
        static const char* const lineNames[] { "number", "place", "how", "current", "heard" };
        for (std::size_t i = 0; i < p->stepLines.size(); ++i)
        {
            auto& line = p->stepLines[i];
            map.add("controller.step." + juce::String(lineNames[i]), line,
                    [&line] { return "text, " + (line.isVisible() ? "\"" + line.getTitle() + "\"" : juce::String("not shown")); });
        }
        repaint();
    }

    void ControllerCard::hide()
    {
        plate->listenNoMore();
        plate->stepping = false;
        plate->confirming = false;
        stopTimer();
        setVisible(false);
        plate->setVisible(false);
        forgetNames();
    }

    void ControllerCard::startSteps() { plate->beginSteps(); }

    void ControllerCard::endSteps() { plate->endSteps(); }

    void ControllerCard::timerCallback() { plate->tick(); }

    void ControllerCard::resized()
    {
        // centred in the board, on whole pixels; never drawn smaller (it fits the closed window, 546 with the keys hidden)
        const float x = std::round((static_cast<float>(getWidth()) - plateWidth) * 0.5f);
        const float y = std::round((static_cast<float>(getHeight()) - plate->height) * 0.5f);
        plate->setBounds(whole({ x, y, plateWidth, plate->height + 12.0f }));
    }

    void ControllerCard::remake() { plate->remake(); }

    void ControllerCard::paint(juce::Graphics& g) { g.fillAll(juce::Colours::black.withAlpha(0.5f)); } // the window behind, dimmed

    void ControllerCard::mouseDown(const juce::MouseEvent& e)
    {
        // a click beside the card closes it (not while a step listens: a click is too easy then)
        if (! plate->stepping && ! plateArea().contains(e.getEventRelativeTo(getParentComponent()).position))
            hide();
    }

    juce::Rectangle<float> ControllerCard::plateArea() const
    {
        return juce::Rectangle<float>(plateWidth, plate->height).withPosition(plate->getPosition().toFloat()) + getPosition().toFloat();
    }

    juce::Rectangle<float> ControllerCard::columnArea(int c) const
    {
        const float colsTop = contentTop + headHeight + headGap;
        return juce::Rectangle<float>(Plate::columnX(c), colsTop, columnWidth[c == 0 ? 0 : 1], plate->colsBottom - colsTop) + plateArea().getPosition();
    }

    std::vector<ControllerCard::Row> ControllerCard::rows() const
    {
        std::vector<Row> out;
        if (plate->stepping)
            return out;
        const auto origin = plateArea().getPosition();
        for (const auto& item : plate->shown)
        {
            Row r;
            r.label = item.label;
            r.column = item.column;
            r.says = item.says;
            const bool hasControl = item.list || ! item.caps.empty();
            float right = Plate::contentXOf(item.column);
            for (const auto& line : item.says)
                right = std::max(right, Plate::contentXOf(item.column) + widthOf(saysFont(), line));
            for (auto* b : item.caps)
                right = std::max(right, plate->capAreas.at(b).getRight());
            const float bottom = item.top + capsDown + (hasControl ? capHeight : 0.0f) + (item.says.isEmpty() ? 0.0f : saysGap + saysLine * static_cast<float>(item.says.size()));
            r.area = juce::Rectangle<float>(Plate::contentXOf(item.column), item.top, right - Plate::contentXOf(item.column), bottom - item.top) + origin;
            out.push_back(r);
        }
        return out;
    }

    juce::StringArray ControllerCard::stepWords() const
    {
        if (! plate->stepping)
            return {};
        auto words = plate->stepTexts();
        juce::StringArray out { words[0], words[1] };
        out.addArray(linesOf(howFont(), words[2], howWidth));
        out.add(words[3]);
        out.add(words[4]);
        return out;
    }

    CapButton* ControllerCard::capCalled(const juce::String& text) const
    {
        for (auto* b : plate->allCaps())
            if (b->isVisible() && b->text() == text)
                return b;
        return nullptr;
    }

    juce::String ControllerCard::chosenController() const
    {
        const auto* p = plate->chosenProfile();
        return p != nullptr ? p->name : juce::String();
    }

    bool ControllerCard::chooseController(const juce::String& name)
    {
        const auto& all = cm::readyProfiles();
        for (std::size_t i = 0; i < all.size(); ++i)
            if (all[i].name == name)
            {
                plate->chosen = static_cast<int>(i);
                plate->layOut();
                resized();
                return true;
            }
        return false;
    }

    void ControllerCard::hearForTesting(const juce::String& progress)
    {
        plate->setHeard(progressWords(progress)); // as the learning's progress does: shown, on its text element, said
    }
}
