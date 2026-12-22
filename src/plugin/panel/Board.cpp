#include "plugin/panel/Board.h"
#include "plugin/panel/Screens.h"

#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/TopLayout.h"
#include "presets/MySounds.h"
#include "plugin/OwnFiles.h"
#include "interface/PartNames.h"
#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/HintPopup.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/ComputerKeys.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/Trace.h"
#include "ui/controls/Knob.h"

namespace coolsynth::panel
{
    namespace
    {
        /** WP31's pin badge on a pinned setting's own knob, wherever it shows (the cards, the Amp and Voices cards, the
            modulators' panels, Always): a 13 square at the knob's top left (22 left of its middle, 25 over it), a 1.5
            ink edge, radius 2, the knob's number in Plex 9 in the ink. Over the sections, clicks pass through; the
            strip's own eight knobs never wear one (their setting is the macro). */
        class PinBadges final : public juce::Component
        {
        public:
            PinBadges(const kit::Skin& s, coolsynth::ui::InterfaceModel& m) : skin(s), model(m)
            {
                setInterceptsMouseClicks(false, false);
                setAccessible(false);
            }

            /** The knobs that wear a badge now and where, found again each catch-up while any setting is pinned (a pin
                made or let go, a tab or a card laid out again); repainted only when that changed. */
            void follow(juce::Component& board)
            {
                bool any = false;
                for (int k = 1; k <= 8 && ! any; ++k)
                    any = model.pinTargetOf(k) != nullptr;
                if (! any && worn.empty() && pinned.empty())
                    return;
                std::vector<Worn> now;
                std::vector<coolsynth::controls::Knob*> pinnedNow;
                std::function<void(juce::Component&)> walk = [&](juce::Component& c)
                {
                    for (auto* child : c.getChildren())
                    {
                        if (child == this || ! child->isVisible())
                            continue;
                        if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(child))
                            if (auto* p = knob->parameter(); p != nullptr)
                                if (const int n = any ? model.pinnedKnobOf(p->getParameterID()) : 0; n > 0)
                                {
                                    // WP36: a knob's number on its own cap (inverted while lit); a fader keeps its square
                                    if (! knob->fader)
                                    {
                                        knob->setPin(n, n == litNumber);
                                        pinnedNow.push_back(knob);
                                        continue;
                                    }
                                    // WP33: the square filled with its ground, the top strip's plate or a card's
                                    const bool onStrip = knob->findParentComponentOfClass<PlayStrip>() != nullptr;
                                    const auto centre = getLocalPoint(knob, knob->centre());
                                    // a knob's at its top left (22 left of its middle, 25 over it); a fader's (WP33, 0.11.0
                                    // bundle 4) on its marks' left at the strip's 68, beside the fader's top
                                    const auto badge = knob->fader && knob->getParentComponent() != nullptr
                                                           ? juce::Rectangle<float>(centre.x - 26.0f, getLocalPoint(knob->getParentComponent(), juce::Point<float>(0.0f, 68.0f)).y, 13.0f, 13.0f)
                                                           : juce::Rectangle<float>(centre.x - 22.0f, centre.y - 25.0f, 13.0f, 13.0f);
                                    now.push_back({ knob, n, badge, onStrip ? skin.colours.strip : skin.colours.plate });
                                }
                        walk(*child);
                    }
                };
                walk(board);
                for (auto& k : pinned)
                    if (k != nullptr && std::find(pinnedNow.begin(), pinnedNow.end(), k.getComponent()) == pinnedNow.end())
                        k->setPin(0, false);
                pinned.clear();
                for (auto* k : pinnedNow)
                    pinned.emplace_back(k);
                if (now != worn)
                {
                    worn = std::move(now);
                    repaint();
                }
            }

            /** WP36: the knob number the pointer is on (a pinned knob or its strip knob); its knobs' numbers inverted. */
            void setLitNumber(int number)
            {
                if (number == litNumber)
                    return;
                litNumber = number;
                for (auto& k : pinned)
                    if (k != nullptr)
                        k->setPin(k->pinShown(), k->pinShown() == litNumber);
            }

            /** For the MCP and the tests: "Cutoff 1" for each pin that shows, a knob's on its cap ("Cutoff 1 lit" while
                lit) and a fader's square. */
            [[nodiscard]] juce::StringArray shown() const
            {
                juce::StringArray said;
                for (const auto& k : pinned)
                    if (k != nullptr && focus::shownWithin(k, getParentComponent()))
                        said.add(k->name + " " + juce::String(k->pinShown()) + (k->pinLit() ? " lit" : ""));
                for (const auto& w : worn)
                    if (w.knob != nullptr)
                        said.add(w.knob->name + " " + juce::String(w.number));
                return said;
            }

            /** WP33's hover ring: the card's parts as a drag lights them and the strip knob's ring, in the ink, under the
                badges; none clears them. */
            void setRings(std::vector<DragLayer::Lit> parts, std::optional<juce::Rectangle<float>> strip)
            {
                const auto same = [&]
                {
                    if (parts.size() != rings.size() || strip != stripRing)
                        return false;
                    for (std::size_t i = 0; i < parts.size(); ++i)
                        if (parts[i].kind != rings[i].kind || parts[i].area != rings[i].area)
                            return false;
                    return true;
                };
                if (same())
                    return;
                askRings();
                rings = std::move(parts);
                stripRing = strip;
                askRings();
            }

            [[nodiscard]] bool ringsShown() const noexcept { return ! rings.empty() || stripRing.has_value() || ! ways.empty(); }

            void paint(juce::Graphics& g) override
            {
                // the hover ring first (WP33): a filled square over it stops it at the square's edge
                g.setColour(skin.colours.ink);
                for (const auto& l : rings)
                    switch (l.kind)
                    {
                        case DragLayer::Lit::Kind::ring:
                        {
                            const auto c = l.area.getCentre();
                            const float r = l.area.getWidth() * 0.5f;
                            juce::Path arc;
                            arc.addCentredArc(c.x, c.y, r, r, 0.0f, juce::degreesToRadians(-135.0f), juce::degreesToRadians(135.0f), true);
                            g.strokePath(arc, juce::PathStrokeType(ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                            kit::noteDrawn("hover ring", l.area, "card");
                            break;
                        }
                        case DragLayer::Lit::Kind::bar:
                            g.drawRoundedRectangle(l.area.reduced(0.5f), 2.5f, 1.0f); // the bar's own edge, as a drag's
                            kit::noteDrawn("hover ring", l.area, "bar");
                            break;
                        case DragLayer::Lit::Kind::card:
                            g.drawRoundedRectangle(l.area.reduced(0.5f), 5.5f, 1.0f); // the card's own edge, as a drag's
                            kit::noteDrawn("hover ring", l.area, "plate");
                            break;
                    }
                paintWays(g); // q2b A (WP34 bundle 4)
                for (const auto& w : worn) // WP36: a fader's square; a knob's number is on its cap
                {
                    if (w.knob == nullptr)
                        continue;
                    const auto badge = w.badge;
                    kit::noteDrawn("pin badge", badge, juce::String(w.number));
                    g.setColour(w.ground);
                    g.fillRoundedRectangle(badge, 2.0f);
                    g.setColour(skin.colours.ink);
                    g.drawRoundedRectangle(badge.reduced(0.75f), 2.0f, 1.5f);
                    kit::wordInk(g, skin.colours.ink);
                    g.setFont(kit::cssFont(kit::Face::monoBold, 9.0f));
                    kit::shapedText(g, juce::String(w.number), badge.reduced(1.5f), juce::Justification::centred, false);
                }
            }

        private:
            struct Worn
            {
                juce::Component::SafePointer<coolsynth::controls::Knob> knob;
                int number = 0;
                juce::Rectangle<float> badge;
                juce::Colour ground;
                bool operator==(const Worn& o) const { return knob == o.knob && number == o.number && badge == o.badge && ground == o.ground; }
            };
            static constexpr float ringWidth = 2.0f;
            void askRings()
            {
                for (const auto& l : rings)
                    repaint(l.area.expanded(ringWidth + 1.0f).getSmallestIntegerContainer());
                for (const auto& w : ways)
                    repaint(w.area.expanded(ringWidth + 1.0f).getSmallestIntegerContainer());
                if (stripRing.has_value())
                    repaint(stripRing->expanded(ringWidth + 1.0f).getSmallestIntegerContainer());
            }
            const kit::Skin& skin;
            coolsynth::ui::InterfaceModel& model;
            std::vector<Worn> worn;
            std::vector<juce::Component::SafePointer<coolsynth::controls::Knob>> pinned; // WP36: the knobs wearing a number
            int litNumber = 0;
            std::vector<DragLayer::Lit> rings;
            std::optional<juce::Rectangle<float>> stripRing;

        public:
            /** q2b A (WP34 bundle 4): the way to a pinned setting that does not show, each part ringed inside its own
                edge in the ink, 2 wide: a chain chip ("chip"), the other layer's tab ("tab"), a card's side tab ("side
                tab") or a compact card's arrow ("arrow"); and the combine block holding it ("block"). */
            struct Way
            {
                juce::Rectangle<float> area;
                juce::String kind;
                float radius = 4.0f;
                bool operator==(const Way& o) const { return area == o.area && kind == o.kind && radius == o.radius; }
            };
            void setWays(std::vector<Way> now)
            {
                if (now == ways)
                    return;
                askRings();
                ways = std::move(now);
                askRings();
            }
            void paintWays(juce::Graphics& g) const
            {
                for (const auto& w : ways)
                {
                    // q2b: in the hover ring's ink; on a chip, a well, in the well's ink (Ice's ink is as dark as the well)
                    g.setColour(w.kind == "chip" ? skin.colours.wellInk : skin.colours.ink);
                    g.drawRoundedRectangle(w.area.reduced(ringWidth * 0.5f), juce::jmax(0.0f, w.radius - ringWidth * 0.5f), ringWidth);
                    kit::noteDrawn("hover ring", w.area, w.kind);
                }
            }

        private:
            std::vector<Way> ways;
        };
    }

    /** Pick mode's cover (0.11.0, WP34 bundle 4, q1 A): over every section and the drag, under the dialogs and the menus,
        shown only while picking. It draws the place lit and a dashed ring on every pinnable setting on screen, and takes
        every click but those pick mode passes (the layer tabs, the lid's button, the side tabs, the free place): the
        click is the pick's, the control under it never turns. */
    class Board::PickCover final : public juce::Component
    {
    public:
        explicit PickCover(Board& b) : board(b)
        {
            setAccessible(false); // read_screen's pick line says it (pickSays)
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
        }

        bool probing = false; // set while the board looks for what lies under it

        bool hitTest(int x, int y) override
        {
            if (probing || board.pickKnob <= 0)
                return false;
            return ! board.pickPasses(under({ x, y }));
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            auto* part = under(e.getPosition());
            if (e.mods.isPopupMenu()) // a right click ends it, nothing pinned
            {
                (void) board.endPick();
                return;
            }
            (void) board.pickClick(part);
        }

        /** The rings drawn again when the settings on screen moved (a tab, the lid, a card opened). */
        void follow()
        {
            std::vector<juce::Rectangle<float>> now;
            std::vector<coolsynth::controls::Knob*> knobs; // WP36: a knob's empty track dashed, no ring
            for (const auto& t : board.pickTargets())
            {
                now.push_back(t.area);
                if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(t.part); k != nullptr && t.round)
                    knobs.push_back(k);
            }
            board.cards->dashKnobs(coolsynth::controls::Knob::dashPick, knobs);
            now.push_back(placeArea());
            if (now != shown)
            {
                shown = std::move(now);
                repaint();
            }
        }

        /** The place lit: knob N's plate place, the knob's x - 4, the plate's top + 3, 148 by 58 (q1's drawing). */
        [[nodiscard]] juce::Rectangle<float> placeArea() const
        {
            const auto strip = board.play->knobs();
            const int k = juce::jlimit(1, 8, board.pickKnob);
            auto* knob = strip[static_cast<std::size_t>(k - 1)];
            if (knob == nullptr || ! focus::shownWithin(knob, &board))
                return {};
            return board.getLocalArea(knob, juce::Rectangle<float>(-4.0f, 11.0f, 148.0f, 58.0f));
        }

        void paint(juce::Graphics& g) override
        {
            if (board.pickKnob <= 0)
                return;
            const auto& p = board.look.colours;
            // the place lit is the Pinned strip's own (0.11.0 repair: PlayStrip::lightPlace, the same when a free "+" is
            // pointed at); every pinnable setting a dashed ring in the ink, 2 wide, dashes 3 and 2.6: a knob's round it 1 out from a
            // drag's, a bar's, a fader's or a word's round its box
            const float dashes[] { 3.0f, 2.6f };
            const juce::PathStrokeType stroke(2.0f);
            g.setColour(p.ink);
            for (const auto& t : board.pickTargets())
            {
                if (t.round)
                    continue; // WP36: a knob dashes its own empty track
                juce::Path shape, dashed;
                if (t.round)
                    shape.addEllipse(t.area);
                else
                    shape.addRoundedRectangle(t.area, 3.0f);
                stroke.createDashedStroke(dashed, shape, dashes, 2);
                g.fillPath(dashed);
                kit::noteDrawn("pick ring", t.area, t.name);
            }
        }

    private:
        juce::Component* under(juce::Point<int> local)
        {
            const juce::ScopedValueSetter<bool> guard(probing, true);
            return board.getComponentAt(board.getLocalPoint(this, local));
        }

        Board& board;
        std::vector<juce::Rectangle<float>> shown;
    };

    /** An armed macro's cover (WP35, q14 C): over every section, under the dialogs and the menus, shown only while armed.
        It draws a dashed ring in the macro's colour on every knob and bar that can take it (the drag's lighting) and
        takes every press but those the armed state passes (armPasses): a drag on a setting sets the macro's amount
        there and never turns it, a double-click removes it, a press elsewhere ends the state; the wheel goes through. */
    class Board::ArmCover final : public juce::Component
    {
    public:
        explicit ArmCover(Board& b) : board(b)
        {
            setAccessible(false); // read_screen's armed line says it (armedSays)
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
        }

        bool probing = false; // set while the board looks through it (what lies under, what shows uncovered)

        bool hitTest(int x, int y) override
        {
            if (probing || board.armKnob <= 0)
                return false;
            return ! board.armPasses(under({ x, y }));
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            control = nullptr;
            dragging = refused = false;
            downY = lastY = e.position.y;
            if (e.mods.isPopupMenu()) // a right click ends it, as Escape
            {
                (void) board.endArm();
                return;
            }
            auto* part = under(e.getPosition());
            juce::Component* found = nullptr;
            if (board.armSettingOf(part, found) != nullptr)
            {
                control = found; // a drag sets its amount; a click alone says why where it cannot take it
                return;
            }
            (void) board.armPress(part);
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (control == nullptr || refused)
                return;
            if (! dragging)
            {
                if (std::abs(e.position.y - downY) < startPixels)
                    return;
                dragging = true;
                lastY = downY;
                if (! board.armDragStart(control.getComponent()))
                {
                    refused = true; // said once, the rest of the drag does nothing
                    return;
                }
            }
            const float dy = lastY - e.position.y;
            lastY = e.position.y;
            if (dy != 0.0f)
                board.armDragBy(dy, e.mods.isShiftDown());
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (control != nullptr)
            {
                if (dragging && ! refused)
                    (void) board.armDragEnd();
                else if (! dragging)
                    (void) board.armPress(control.getComponent());
            }
            control = nullptr;
            dragging = refused = false;
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            juce::Component* found = nullptr;
            if (board.armKnob > 0 && board.armSettingOf(under(e.getPosition()), found) != nullptr && board.armAmountOn(found).has_value())
                (void) board.armRemove(found);
        }

        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            // scrolling goes through, a setting's own wheel never turns it while armed: the first part under the
            // pointer that is no setting control takes it (a lane, a list)
            juce::Component* found = nullptr;
            auto* part = under(e.getPosition());
            if (board.armSettingOf(part, found) != nullptr && found != nullptr)
                part = found->getParentComponent();
            if (part != nullptr && part != this && part != &board)
                part->mouseWheelMove(e.getEventRelativeTo(part), wheel);
        }

        /** The rings drawn again when what shows moved (a tab, the lid, a card opened) or a routing came or went. */
        void follow()
        {
            const juce::ScopedValueSetter<bool> guard(probing, true); // what shows uncovered, under it
            juce::StringArray found;
            std::vector<coolsynth::controls::Knob*> knobs; // WP36: their empty track dashed, the macro's spans solid on them
            auto now = board.armKnob > 0 ? board.cards->lightFor(board.armSource(), found, &knobs) : std::vector<DragLayer::Lit> {};
            board.cards->armSpans(board.armKnob > 0 ? board.armSource() : 0);
            // the knobs it moves already take its drag too: their empty track dashed, its span solid over the dashes
            if (board.armKnob > 0)
                for (auto* k : board.cards->knobsShowingSpanOf(board.armSource()))
                    if (std::find(knobs.begin(), knobs.end(), k) == knobs.end())
                        knobs.push_back(k);
            board.cards->dashKnobs(coolsynth::controls::Knob::dashArmed, knobs);
            std::vector<juce::Rectangle<float>> areas;
            for (const auto& l : now)
                areas.push_back(l.area);
            if (areas != shownAreas || found != ringedNames)
            {
                shownAreas = std::move(areas);
                lights = std::move(now);
                ringedNames = std::move(found);
                repaint();
            }
        }

        [[nodiscard]] const juce::StringArray& ringed() const noexcept { return ringedNames; }
        void clear()
        {
            lights.clear();
            shownAreas.clear();
            ringedNames.clear();
            board.cards->dashKnobs(coolsynth::controls::Knob::dashArmed, {});
            board.cards->armSpans(0);
        }

        void paint(juce::Graphics& g) override
        {
            if (board.armKnob <= 0)
                return;
            // a dashed ring in the macro's colour, 2 wide, dashes 3 and 2.6 (q14 B and C): a knob's 1 out from a drag's
            // ring, a bar's and a narrow card's round its box
            const auto& p = board.look.colours;
            g.setColour(p.macro[static_cast<std::size_t>(juce::jlimit(0, 7, board.armKnob - 1))]);
            const float dashes[] { 3.0f, 2.6f };
            const juce::PathStrokeType stroke(2.0f);
            for (std::size_t i = 0; i < lights.size(); ++i)
            {
                const auto& l = lights[i];
                juce::Path shape, dashed;
                juce::Rectangle<float> area;
                if (l.kind == DragLayer::Lit::Kind::ring)
                {
                    area = l.area.expanded(1.0f);
                    shape.addEllipse(area);
                }
                else
                {
                    area = l.area.expanded(2.0f);
                    shape.addRoundedRectangle(area, 4.0f);
                }
                stroke.createDashedStroke(dashed, shape, dashes, 2);
                g.fillPath(dashed);
                kit::noteDrawn("arm ring", area); // a bar's or a narrow card's box; a knob dashes its own track (WP36)
            }
        }

    private:
        static constexpr float startPixels = 3.0f;

        juce::Component* under(juce::Point<int> local)
        {
            const juce::ScopedValueSetter<bool> guard(probing, true);
            return board.getComponentAt(board.getLocalPoint(this, local));
        }

        Board& board;
        std::vector<DragLayer::Lit> lights;
        std::vector<juce::Rectangle<float>> shownAreas;
        juce::StringArray ringedNames;
        juce::Component::SafePointer<juce::Component> control; // the setting a press landed on
        float downY = 0.0f, lastY = 0.0f;
        bool dragging = false, refused = false;
    };

    Board::Board(SynthAudioProcessor& s, Host h)
        : synth(s), model(s.getInterfaceModel()), host(std::move(h)),
          frameClock(*this, [this](double now) { frame(now); })
    {
        setOpaque(true);
        look.colours = kit::paletteFor(synth.panelTheme()); // a saved Graphite opens as Fresh, Silver as Ice (WP29)
        look.valueMarks = synth.panelValueMarks();
        const Section::Context context { look, ledger, [this] { return getLocalBounds().toFloat(); }, [this] { return resizing(); } };
        const auto changed = [this] { catchUp(); };
        // the strip's actions by name (D604: the view switch's Play and Keys came last)
        PlayStrip::Actions stripActions;
        stripActions.showPrefs = [this] { if (host.showPrefs) host.showPrefs(); };
        stripActions.learnMenu = [this](int place, juce::Component& near)
        {
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(&near); k != nullptr && host.knobMenu)
                host.knobMenu(near, k->name, place);
        };
        stripActions.changed = changed;
        // the view switch (D604): Editor, Controls, Play, Keys
        stripActions.toggleLid = [this] { toggleLid(); };
        stripActions.toggleMacros = [this] { toggleMacros(); };
        stripActions.togglePlay = [this] { togglePlay(); };
        stripActions.toggleKeys = [this] { toggleKeys(); };
        const auto pickLayer = [this](int layer)
        {
            // 0.32.0 (D647): a click on a strip row picks its layer; the view stays (the Matrix too, its layer follows)
            auto& view = synth.getViewState();
            if (model.layerEmpty(layer))
                return;
            if (view.lidOpen && view.tab != 2)
            {
                showTab(layer);
                return;
            }
            view.lastLayerTab = layer;
            if (view.tab != 2)
                view.tab = layer;
            model.followTab(layer);
            lidFace->poll();
            layOut();
            catchUp();
        };
        stripActions.pickLayer = pickLayer;
        stripActions.learnSettingMenu = [this](const juce::String&, const juce::String& head, juce::Component& near)
        {
            if (host.knobMenu)
                host.knobMenu(near, head, 0);
        };
        stripActions.openCard = [this](int layer, const juce::String& card) { openCard(layer, card); };
        stripActions.openBrowser = [this] { openBrowser(); }; // D604: the sound list's popup
        // a macro's name dragged onto a knob (WP09): the rack runs it
        stripActions.startDrag = [this](int source, const juce::Component& from) { cards->startDrag(source, from); };
        stripActions.moveDrag = [this](const juce::MouseEvent& e) { cards->moveDrag(e); };
        stripActions.dropDrag = [this](const juce::MouseEvent& e) { (void) cards->dropDrag(e); };
        // Undo and Redo on the top bar (WP15, TODO 53)
        stripActions.undoStep = [this](bool redo) { undoStep(redo); };
        stripActions.stepWords = [this](bool redo) { return stepWords(redo); };
        play = std::make_unique<PlayStrip>(context, synth, model, names, std::move(stripActions));
        play->onSave = [this] { saveSound().show(); }; // the top bar's Save (K12, 0.9.5): the box Prefs' row opens
        // 0.34.0 (the owner's correction): the one-layer low row's › More opens the layer's whole big screen under the strip
        play->onLayerMore = [this] { if (cards != nullptr) (void) cards->openLayerMore(); };
        // 0.34.0: the strip took one layer's form or two layers' (216 or 248 high): the panel laid out again, the window
        // its new height, the Layer lane with it
        play->onFormChanged = [this]
        {
            if (cards != nullptr)
            {
                (void) designHeight(); // the view's twoLayers from the strip's form
                viewChanged();
            }
        };
        // a free knob's "+" (0.11.0, WP34 bundle 4): its click pick mode, its drag the rack's pin drag
        play->onPick = [this](int knob) { startPick(knob); };
        // 0.16.1: a pinned place's x in the open Pinned bar unpins, as the knob menu's Unpin: one undo step, the same notice
        play->onUnpin = [this](int knob)
        {
            // 0.29.0 (the designer's note of 20 December, item 5): a macro's place has the x too: its menu's Clear
            if (model.knobKind(knob) == coolsynth::ui::InterfaceModel::KnobKind::macro)
            {
                if (host.clearMacro)
                    host.clearMacro(knob);
                return;
            }
            const auto name = model.knobName(knob);
            synth.unpinKnob(knob - 1);
            setNotice(undoNotice::of(name + " unpinned from knob " + juce::String(knob)), 4000);
            catchUp();
        };
        play->onSelectMacro = [this](int knob) { (void) selectMacro(knob); };
        // q14 A: a drag from a macro's handle with the lid closed opens it first, as pick mode does: the knobs to drop on
        play->onHandleDrag = [this]
        {
            (void) endArm(); // WP35: the handle's drag assigns one knob, the armed state ended first
            openLidForDrag();
        };
        // WP35: a handle's click (a press let go without a move, Return or Space on it) arms its macro, again ends it
        play->onArmMacro = [this](int knob) { (void) armMacro(knob); };
        play->onPinDrag = [this](int knob, const juce::Component& from)
        {
            (void) endArm();
            (void) endPick();
            cards->startPinDrag(knob, from);
        };
        list = std::make_unique<SoundList>(context, model, names, changed);
        // D604: the popup's head line, its Browse… and its Escape
        list->roomLine = [this] { return roomLine(); };
        list->onBrowse = [this] { openFullBrowser(); };
        list->onInit = [this]
        {
            synth.loadInit(); // 0.32.0 (D647): the Init sound, one undo step; the list stays open as a row's load leaves it
            setNotice("Init loaded", 4000);
            catchUp();
        };
        list->onClose = [this] { (void) closeSoundList(); };
        names.add("sound.list", *list, [this]
        {
            return juce::String("popup, the sound list, ") + (soundListOpen() ? "open under the sound's name (Escape, a click outside or the name's click closes it)"
                                                                               : "closed (a click on sound.name opens it)");
        });
        // 0.32.0 (D647): the navigation row's view and layer buttons
        Editor::Views navigation;
        navigation.showPair = [this](bool editor) { showPair(editor); };
        navigation.toggleControls = [this] { toggleMacros(); };
        navigation.toggleKeys = [this] { toggleKeys(); };
        navigation.addLayerB = [this] { addLayerB(); };
        navigation.deleteLayer = [this](int layer) { deleteLayer(layer); };
        navigation.pickLayer = pickLayer; // 0.35.1: Layer A and B pick the Matrix's layer while it shows
        lidFace = std::make_unique<Editor>(context, synth.getViewState(), model, synth.getValueTreeState(), names, [this](int tab) { showTab(tab); },
                                           std::move(navigation), changed);
        lidFace->notice = [this](const juce::String& text) { setNotice(text, 5000); };
        // 0.33.0 (D653): the navigation's buttons stand in the top bar, the strip draws their recesses
        lidFace->hostIn(*play, [this](const std::vector<juce::Rectangle<float>>& recesses, const std::vector<juce::Rectangle<float>>& buttonAreas)
        {
            play->setNavigation(recesses, buttonAreas);
        });
        routings = std::make_unique<Matrix>(context, synth, names, changed);
        routings->onNotice = [this](const juce::String& text) { setNotice(text, 5000); };
        cards = std::make_unique<Rack>(context, synth, names,
                                       Rack::Actions { [this] { viewChanged(); }, changed,
                                                       [this](const std::optional<coolsynth::ui::RoutingRow>& row)
                                                       {
                                                           // "Show in the matrix": the Matrix tab, with that routing selected
                                                           showTab(2);
                                                           routings->lookAgain();
                                                           if (! row.has_value())
                                                               return;
                                                           const auto& lines = routings->lines();
                                                           for (std::size_t i = 0; i < lines.size(); ++i)
                                                           {
                                                               const auto& r = lines[i].row;
                                                               if (r.kind == row->kind && r.layer == row->layer && r.index == row->index && r.source == row->source
                                                                   && r.targetId == row->targetId && r.targetName == row->targetName)
                                                               {
                                                                   routings->select(static_cast<int>(i));
                                                                   return;
                                                               }
                                                           }
                                                       },
                                                       [this](int layer, int slot) { openSamples(layer, slot); },
                                                       [this](const juce::String& text) { setNotice(text, 5000); },
                                                       [this](juce::Component& knob, const juce::String& head) { if (host.knobMenu) host.knobMenu(knob, head, 0); },
                                                       [this](const juce::String& text) { setNotice(text, 5000, true); },
                                                       // 0.28.0 (D630): the modulator card's lit button, back to the layer
                                                       [this] { showTab(synth.getViewState().lastLayerTab); } });
        cards->noteFilled();
        cards->setPinnedBar(&play->macroStrip()); // 0.22.0 (D591): where a tile lands on the Matrix tab
        hint = std::make_unique<HintLine>(context, names);
        saying = std::make_unique<Announcer>(*this);
        hint->onNotice = [this](const juce::String& words, bool important) { saying->say(words, important); }; // WP12: every notice said
        // q13 A (after 0.11.0): the notice's Undo button is the top bar's Undo; a new undo step ends it
        hint->onUndo = [this] { undoStep(false); };
        hint->undoRevision = [this] { return synth.undoRevision(); };
        hint->settingMoves = [this] { return synth.settingMoves(); };
        // U2: the app with no sound output says it where the eye rests, and where it is put right
        hint->resting = [this]() -> juce::String
        {
            if (synth.soundOutputProblem && synth.soundOutputProblem().isNotEmpty())
                return "No audio output: choose a device in Prefs, Audio and MIDI settings.";
            // the opening (0.9.5, D474, WP19 Part 3): the app's first start, until the first note
            if (synth.openingShows())
                return "Play: " + typingKeys->homeRow() + " on your computer keys, or a MIDI keyboard" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "))
                       + "More sounds: " + juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9 \xe2\x80\xba")) + " or the list";
            return {};
        };
        saidSound = synth.getPatchName();
        keys = std::make_unique<KeysRow>(context, synth.getKeyboardState(), model, names,
                                         [this](const juce::MidiMessage& m) { (void) synth.pushPanelMidi(m); }, // the message thread's own queue (L13)
                                         [this]
                                         {
                                             // the bend range of the layer in view (D414): the tab's, or the layer tab last in view
                                             const auto& view = synth.getViewState();
                                             const auto part = (view.tab == 2 ? view.lastLayerTab : view.tab) == 1 ? coolsynth::parameters::v3::Part::b
                                                                                                                  : coolsynth::parameters::v3::Part::a;
                                             const auto* range = synth.getValueTreeState().getRawParameterValue(
                                                 coolsynth::parameters::v3::playParameterId(part, "bendRange"));
                                             return range != nullptr ? range->load() : 2.0f;
                                         });
        typingKeys = std::make_unique<ComputerKeys>(synth.getKeyboardState(), model);
        // the Pitch and Mod strips follow a keyboard's wheels as the sound hears them (0.9.5, TODO 41)
        keys->wheels = [this]
        {
            const auto w = synth.wheelsHeard();
            return std::array<int, 4> { w.bend, w.mod, static_cast<int>(w.bends), static_cast<int>(w.mods) };
        };
        // the Play view's Arp, Chord and Voices lanes (D604; WP10 chunk 7's box, WP30's lanes)
        arps = std::make_unique<ArpBox>(context, synth, model, names,
                                        ArpBox::Actions { [this](const juce::String&, const juce::String& head, juce::Component& near)
                                                          { if (host.knobMenu) host.knobMenu(near, head, 0); },
                                                          changed,
                                                          [this](const juce::String& said)
                                                          {
                                                              // 0.33.0 (D655): the window's height follows the Arp's row
                                                              synth.getViewState().arpEnhanced = arps->arpViewShown() == ArpBox::ArpView::enhanced;
                                                              viewsMoved(said);
                                                          } });
        synth.getViewState().arpEnhanced = arps->arpViewShown() == ArpBox::ArpView::enhanced;
        for (auto* section : sections())
            addChildComponent(*section);
        // the regions a screen reader hears (WP12): each section a named group; the rack's rows name themselves
        play->nameRegion("Play strip");
        list->nameRegion("Sound list");
        lidFace->nameRegion("Tabs");
        routings->nameRegion("Matrix");
        arps->nameRegion("Play");
        hint->nameRegion("Hint line");
        keys->nameRegion("Keys");
        pinBadges = std::make_unique<PinBadges>(look, model);
        addAndMakeVisible(*pinBadges);
        // a source dragged onto a knob (WP09): its copy, line and lit targets over every section, under the boxes; the
        // mouse's alone, left out of the screen reader's tree (WP12)
        addAndMakeVisible(cards->dragLayer());
        cards->dragLayer().setAccessible(false);
        // pick mode's cover (WP34 bundle 4): over the drag, under the dialogs and the menus, shown while picking
        pickCover = std::make_unique<PickCover>(*this);
        addChildComponent(*pickCover);
        // an armed macro's cover (WP35): with pick mode's, over the drag, under the dialogs and the menus
        armCover = std::make_unique<ArmCover>(*this);
        addChildComponent(*armCover);
        // D604: the sound list's popup over every section and cover, under the dialogs and the menus added after it
        list->toFront(false);
        preferences =std::make_unique<Prefs>(context, synth, names); // last: over everything when shown (D399)
        addChildComponent(*preferences);
        // the sound browser (WP10 chunks 8 to 10), over Preferences, under the small boxes it opens and the menus
        sounds = std::make_unique<Browser>(context, synth, names);
        sounds->actions.changed = changed;
        sounds->actions.takeKeys = [this] { if (host.takeKeys) host.takeKeys(); };
        sounds->actions.preview = [this](int sound, const juce::String& kind)
        {
            // the sound in work kept once, the row's sound loaded with no undo step left behind, its kind's phrase (D390)
            synth.stopPhrase();
            synth.keepSoundForPreview();
            model.loadSoundTargeted(sound); // as a click would load it: whole, or into Load into's layer (WP14)
            seenModelNotice = model.noticeSerial(); // an audition replaces nothing: no "A and B replaced" (WP14)
            synth.playPhrase(kind);
            catchUp();
        };
        sounds->actions.endPreview = [this] { if (synth.endPreview()) catchUp(); };
        sounds->actions.playPhrase = [this](const juce::String& kind) { synth.playPhrase(kind); };
        sounds->actions.stopPhrase = [this] { synth.stopPhrase(); };
        sounds->actions.phrasePlaying = [this] { return synth.phrasePlaying(); };
        // the Samples tab's preview (WP10 chunk 11): the sound in work kept once, the sample put in the slot with no undo
        // step left behind (the preview's own is dropped with the rest when the sound comes back), C3 for a second
        sounds->actions.previewSample = [this](const coolsynth::samples::Target& target, const coolsynth::samples::Choice& choice)
        {
            synth.stopPhrase();
            synth.keepSoundForPreview();
            (void) coolsynth::samples::apply(synth, target, choice, false);
            synth.playSampleNote();
            catchUp();
        };
        sounds->actions.playSampleNote = [this] { synth.playSampleNote(); };
        // 0.26.0: Add files, the system's open window (several files, WAV, AIFF, FLAC) on the player's click only
        sounds->actions.addFiles = [this]
        {
            static juce::File lastFolder; // the folder it last opened in this run; the system's own choice the first time
            addChooser = std::make_unique<juce::FileChooser>("Add files to your files", lastFolder, "*.wav;*.aif;*.aiff;*.flac", true);
            juce::Component::SafePointer<Board> safe(this);
            addChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                        | juce::FileBrowserComponent::canSelectMultipleItems,
                                    [safe](const juce::FileChooser& chooser)
                                    {
                                        juce::StringArray paths;
                                        for (const auto& f : chooser.getResults())
                                            paths.add(f.getFullPathName());
                                        if (paths.isEmpty())
                                            return; // Cancel adds nothing
                                        lastFolder = chooser.getResult().getParentDirectory();
                                        if (auto* b = safe.getComponent())
                                            (void) b->addFiles(paths);
                                    });
        };
        sounds->actions.showFolder = []
        {
            const auto folder = coolsynth::presets::MySounds::folder();
            (void) folder.createDirectory();
            (void) folder.startAsProcess(); // the computer's file window on the folder
        };
        addChildComponent(*sounds);
        saving = std::make_unique<SaveSound>(context, synth, names); // over the browser
        saving->actions.notice = [this](const juce::String& text) { setNotice(text, 6000); };
        saving->actions.changed = changed;
        saving->actions.takeKeys = [this] { if (host.takeKeys) host.takeKeys(); };
        addChildComponent(*saving);
        controllerSetup = std::make_unique<ControllerCard>(context, synth, names); // over Preferences (D411)
        addChildComponent(*controllerSetup);
        boxes = std::make_unique<SmallBox>(look, ledger, names); // Rename and Delete (WP10 chunk 6), under the menus
        boxes->changed = changed;
        boxes->takeKeys = [this] { if (host.takeKeys) host.takeKeys(); };
        addChildComponent(*boxes);
        // the dialogs to a screen reader (WP12): named, and each a keyboard focus container, so Tab stays inside it
        preferences->setTitle("Preferences");
        sounds->setTitle("Sound browser");
        saving->setTitle("Save sound");
        controllerSetup->setTitle("MIDI controller setup");
        boxes->setTitle("Rename sound");
        for (juce::Component* d : { static_cast<juce::Component*>(preferences.get()), static_cast<juce::Component*>(sounds.get()),
                                    static_cast<juce::Component*>(saving.get()), static_cast<juce::Component*>(controllerSetup.get()),
                                    static_cast<juce::Component*>(boxes.get()) })
            d->setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        mark = std::make_unique<focus::Mark>(look); // the keys' focus mark (WP12): over the sections and boxes, under the menus
        addChildComponent(*mark);
        names.add("focus.mark", *mark, [this]
        {
            if (! mark->isVisible() || marked == nullptr)
                return juce::String("the keys' focus mark, hidden (it shows after a key moves the focus)");
            const auto at = mark->outline().area;
            return "the keys' focus mark round " + (names.nameOf(*marked).isNotEmpty() ? names.nameOf(*marked) : marked->getTitle()) + " at "
                   + juce::String(at.getX(), 1) + "," + juce::String(at.getY(), 1) + " " + juce::String(at.getWidth(), 1) + " x "
                   + juce::String(at.getHeight(), 1) + (mark->outline().inside ? ", inside it" : "");
        });
        // 0.35.0 (D672): the pop-up hint at the pointer, over the dialogs and the mark, under the menus; switched by the
        // hint line's "?" (kept on this computer)
        pops = std::make_unique<HintPopup>(*this, look);
        pops->allowed = [this] { return synth.getViewState().popupHints && (menus == nullptr || ! menus->showing()) && ! cards->dragOn(); };
        addChildComponent(*pops);
        names.add("hint.popup", *pops, [this] { return "pop-up hint, " + pops->says(); });
        hint->popupsOn = [this] { return synth.getViewState().popupHints; };
        hint->togglePopups = [this]
        {
            auto& view = synth.getViewState();
            view.popupHints = ! view.popupHints;
            synth.rememberViewState();
            if (! view.popupHints)
                pops->dismiss();
        };
        menus = std::make_unique<Menu>(look); // over everything while open (D402)
        addChildComponent(*menus);
        play->setVisible(true);
        hint->setVisible(true);
        layOut();
        seenStructure = synth.structureEpoch();
        seenParameters = synth.parameterEpoch();
        seenModelNotice = model.noticeSerial();
        addMouseListener(this, true); // what is under the mouse, for the hint line
        ledger.onAsked = [this] { frameClock.repaintAsked(); };
        ledger.onArrived = [this]
        {
            frameClock.paintArrived();
            // the lid's first paint at its new size (the green flash, after 0.11.0): how long after the click, in the
            // panel's trace, so the real app tells
            if (lidClickedAt > 0.0)
            {
                const double ms = juce::Time::getMillisecondCounterHiRes() - std::exchange(lidClickedAt, 0.0);
                auto* top = getTopLevelComponent();
                trace("lid's first paint at the new size " + juce::String(ms, 1) + " ms after the click, the window "
                      + (top != nullptr ? juce::String(top->getWidth()) + " x " + juce::String(top->getHeight()) : juce::String("none")));
            }
        };
    }

    Board::~Board()
    {
        setWanted(false);
        removeMouseListener(this);
        names.remove(*mark);
        names.remove(*list); // "sound.list", the board's name for the popup
        menus = nullptr;
        boxes = nullptr;
        controllerSetup = nullptr;
        saving = nullptr;
        sounds = nullptr;
        preferences = nullptr; // its names leave the map first
    }

    int Board::designHeight() const
    {
        // 0.34.0 (D665, the owner's correction): the sound's layers decide the strip's height and the Layer lane
        auto& view = synth.getViewState();
        // (the strip's form, so the strip, the stack and the Layer lane change together: PlayStrip::onFormChanged)
        view.twoLayers = play != nullptr ? play->twoLayerForm() : ! model.layerEmpty(1);
        return view.designHeight();
    }

    std::vector<Section*> Board::sections() const
    {
        // in the order they lie on each other: the rack's unfolded card and the knob's box over its rows
        // the lid's row (the lid's button, and the Macros button at the tab row's end) and the Macros strip over the
        // editor's face (0.10.0)
        // D604: the editor's section (the bar's left plate and the ground to the hint line) under the bar's middle and
        // right plates (the strip's lid row), the pinned row and the Play lanes; the sound list's popup over all (the
        // constructor brings it to the front)
        std::vector<Section*> all { play.get(), lidFace.get(), routings.get(), &play->lidRow(), &play->macroStrip() };
        for (auto* s : cards->sections())
            all.push_back(s);
        all.push_back(hint.get());
        all.push_back(keys.get());
        all.push_back(arps.get());
        all.push_back(list.get());
        return all;
    }

    void Board::layOut()
    {
        // 0.25.0 (D604, TopLayout.h): the top bar and the top card 0 to 232 (the strip); the bar 10 under it, its plates
        // 38 high; then each view shown 10 under what is above it: Controls (the pinned row, 76), Play (the Arp, Chord and
        // Voices lanes, 192), Editor (the layer tabs' lanes or the Matrix); the hint line 13 under the last, 26; the keys,
        // 69, or the frame's edge alone with Keys hidden. 0.25.1 (the designer's page): the bar 9 under the strip's foot
        // (10 under the card), the hint line 12 under the last, 26; the keys 68, or 6 of band with Keys hidden. The editor's section is the ground from the strip to the hint
        // line in every view, its top 48 the bar's left plate; the rest of the bar, the pinned row and the lanes lie over it.
        const auto& view = synth.getViewState();
        const bool folded = view.keysFolded, open = view.lidOpen;
        setSize(designWidth, designHeight());
        // 0.25.1: the hint line 12 under the last section, the keys 68 (56 and 12) or, hidden, the band's 6 under the line
        const int hintTop = designHeight() - HintLine::height - (folded ? HintLine::bandBelow : KeysRow::height);
        int y = 0;
        // 0.34.0 (the owner's correction): the strip 216 with two layers, 248 with one (its low row holds the layer's
        // settings, TopLayout::stripHeightFor)
        const int stripHeight = play->heightNow();
        play->setBounds(0, y, designWidth, stripHeight);
        y += stripHeight;
        // 0.33.0 (D653): the editor's section from the strip's foot to the hint line (the navigation is in the top bar)
        const int groundTop = stripHeight;
        auto& lidRow = play->lidRow();
        auto& macroStrip = play->macroStrip();
        const bool macrosShown = view.macrosShown();
        // the bar's middle and right plates (the sound's name, Save and Revert; the eye and the view switch): the strip's
        lidRow.setBounds(PlayStrip::barRowBounds());
        y += topLayout::barHeight;
        // Controls: the pinned row's section (its 10 and 76)
        if (macrosShown)
        {
            macroStrip.setBounds(0, y, designWidth, topLayout::sectionGap + topLayout::pinnedLaneHeight);
            y = macroStrip.getBottom();
        }
        // Play: the lanes 10 under what is above
        if (view.playOpen)
        {
            arps->setLanesTop(y + topLayout::sectionGap);
            y += topLayout::sectionGap + topLayout::playLanesHeight;
            if (arps->arpViewShown() == ArpBox::ArpView::enhanced) // 0.33.0 (D655): the Arp row a row and a gap taller
                y += juce::roundToInt(ArpBox::enhancedExtra());
        }
        // Editor: the rack's first lane 10 under what is above (Rack::measures), the Matrix from here; the hint line 13
        // under the effects' lane
        const int editorTop = y;
        lidFace->setBounds(0, groundTop, designWidth, hintTop - groundTop);
        cards->setEditorBottom(hintTop);
        cards->setBodyTop(groundTop); // 0.34.0: a big screen raised over the hint line stops at the strip's foot
        // 0.34.0 (D665): the Layer lane first, with the layer tabs' lanes or under the Play view's lanes
        cards->layOut(editorTop, open && view.tab < 2, open && view.tab == 2, view.playOpen);
        // 0.22.0 (D591): on the Matrix tab the modulation lane lies at the editor's foot; the Matrix takes the height over
        // it, its lane's foot 13 in, so 9 of ground between the two lanes as between the layer tab's; 0.34.0: under the
        // Layer lane while the Play view shows it
        const int matrixBottom = open && view.tab == 2 ? cards->strip().getY() : hintTop;
        auto& layerLane = cards->layerLane();
        const int matrixTop = layerLane.isVisible() ? layerLane.getBottom() : editorTop;
        routings->setBounds(0, matrixTop, designWidth, std::max(0, matrixBottom - matrixTop));
        routings->setFootRule(! (open && view.tab == 2)); // the lanes apart by their gap alone, no rule between them
        lidFace->covered.clear();
        if (macrosShown)
            lidFace->covered.add(macroStrip.getBounds().translated(0, -groundTop));
        if (layerLane.isVisible()) // 0.34.0: the Layer lane over the ground, the lid open or not
            lidFace->covered.add(layerLane.getBounds().translated(0, -groundTop));
        if (open)
        {
            for (int r = 0; r < 3; ++r)
                if (cards->row(r).isVisible())
                    lidFace->covered.add(cards->row(r).getBounds().translated(0, -groundTop)); // the rows lie over the editor's ground
            lidFace->covered.add(cards->strip().getBounds().translated(0, -groundTop)); // 0.22.0: on the Matrix tab too
            lidFace->covered.add(cards->modulatorRow().getBounds().translated(0, -groundTop));
        }
        y = hintTop;
        // WP29: Ice's pale face from under the top bar (48, 0.15.0) to 4 above the hint line; 0.25.0 (D604): 10 in from
        // each side, his margin 0 10px (was 6); 0.25.1: to 2 above it, his face's foot 10 under the last section
        if (const juce::Rectangle<float> face { topLayout::faceMargin, 48.0f, static_cast<float>(designWidth) - 2.0f * topLayout::faceMargin,
                                                static_cast<float>(y) - 2.0f - 48.0f };
            face != look.face)
        {
            look.face = face;
            for (auto* s : sections())
                s->remake();
        }
        hint->setBounds(0, y, designWidth, HintLine::height + (folded ? HintLine::bandBelow : 0)); // folded, it carries the band's foot
        y += HintLine::height;
        keys->setBounds(0, y, designWidth, KeysRow::height);
        // a section coming into view looks again: while hidden it skipped the frames
        const auto show = [](Section& s, bool shown)
        {
            if (s.isVisible() == shown)
                return;
            s.setVisible(shown);
            if (shown)
                s.lookAgain();
        };
        show(lidRow, true);
        show(macroStrip, macrosShown);
        show(*arps, view.playOpen);
        show(*lidFace, true); // the bar's left plate and the ground, in every view (D604)
        show(*routings, open && view.tab == 2);
        // the sound list's popup keeps its place under the name, inside the board as tall as it is now: fewer rows, which
        // scroll, on a short board (D604, SoundList::rowsOn)
        list->fitTo(designHeight());
        show(*keys, ! folded);
        cards->dragLayer().setBounds(getLocalBounds());
        pinBadges->setBounds(getLocalBounds());
        pickCover->setBounds(getLocalBounds());
        armCover->setBounds(getLocalBounds());
        preferences->setBounds(getLocalBounds());
        controllerSetup->setBounds(getLocalBounds());
        sounds->setBounds(getLocalBounds()); // 16 in from the window's edges, at whatever height it has (D417)
        saving->setBounds(getLocalBounds());
        boxes->setBounds(getLocalBounds());
        boxes->placeAgain(); // a small box stays, centred over the list again (WP10 chunk 6)
        menus->close(0); // a menu stands where it opened: the board laid out anew, it closes
        menus->setBounds(getLocalBounds());
        // WP29: the modulation lane's chips took a second line, or gave it up, as the rack looked again: the height
        // follows at once
        if (designHeight() != getHeight())
            viewChanged();
    }

    void Board::setWanted(bool now)
    {
        if (now == wanted)
            return;
        wanted = now;
        // the live tap fills its record only while a window shows (WP02); nothing reads it in this package
        if (now)
            synth.getLiveState().windowShown();
        else
            synth.getLiveState().windowHidden();
    }

    void Board::frame(double secondsNow)
    {
        // 1. A window that is not showing, or shows but gets no paints (the clock's check): the tap is not wanted
        const bool showing = showingForTesting || isShowing();
        setWanted(showing && ! frameClock.asleep());
        if (! showing)
            return;
        // 2 and 3. The structure epoch, then the parameter epoch
        catchUp();
        // 4. The live pass (WP08): every 1/30 s, read the tap; with a new record, move the marks, the live dots and the
        //    meter, each repainting only when it moved
        if (secondsNow - lastLivePass >= 1.0 / 30.0 - 1.0e-4)
        {
            lastLivePass = secondsNow;
            // the meter's peaks and clip from every block since the last pass, not the newest block's alone (0.9.7, WP23)
            const auto held = synth.getLiveState().takeOutput();
            if (synth.getLiveState().read(live))
            {
                live.outputPeakLeft = std::max(live.outputPeakLeft, held.left);
                live.outputPeakRight = std::max(live.outputPeakRight, held.right);
                live.outputClipped = live.outputClipped != 0 || held.clipped ? 1 : 0;
                lastFrameAt = secondsNow;
                showLive(live, secondsNow);
            }
            else if (secondsNow - lastFrameAt >= PlayStrip::restAfterSeconds)
            {
                play->rest(secondsNow); // no record (the host stopped calling): the meter falls, the glass goes flat
                cards->restLive(secondsNow); // a compressor's dot falls (0.10.2)
                // 0.29.0: the Play view has no pattern screen any more, so nothing of it rests
            }
        }
        // 5. The fades of controls that asked for one: none in this package.
    }

    void Board::showLive(const coolsynth::synth::v3::LiveFrame& frame, double secondsNow)
    {
        cards->showLive(frame, secondsNow);
        play->showLive(frame, secondsNow);
        if (arps->isVisible())
            arps->showLive(frame); // 0.33.0: the enhanced Arp's step grid
        // 0.29.0 (the designer's note item 1): the pattern screen left the Play view, and with it its live feed
    }

    void Board::catchUp()
    {
        // where the pointer rests, before anything is laid out again: no effect card moves under it (WP15 bundle 7)
        cards->pointerOn(hovered.getComponent());
        play->pointerOn(hovered.getComponent()); // 0.16.1: a pinned place's x
        // 0.33.0 (D655): the Arp card's state comes with the sound: a load, an undo or the host's state moves it
        if (arps->readArpView())
        {
            synth.getViewState().arpEnhanced = arps->arpViewShown() == ArpBox::ArpView::enhanced;
            viewChanged();
        }
        // Only the sections in view: one coming into view looks again then (layOut). A learn or a Remove changes which
        // hardware knob holds which card knob: the cards' numbers follow it at once (K5).
        const int setupRevision = coolsynth::midi::ControllerSetup::instance().revision();
        if (const auto e = synth.structureEpoch(); e != seenStructure || setupRevision != seenControllerSetup || synth.pinChanges() != seenPins)
        {
            seenStructure = e;
            seenControllerSetup = setupRevision;
            seenPins = synth.pinChanges();
            // 0.32.0 (D647): no layer B, no B cards: layer B's tab goes back to A (the Matrix keeps its tab)
            if (auto& view = synth.getViewState(); model.layerEmpty(1) && (view.tab == 1 || view.lastLayerTab == 1))
            {
                if (view.tab == 1)
                {
                    view.tab = 0;
                    model.followTab(0);
                }
                view.lastLayerTab = 0;
                if (lidFace != nullptr)
                    lidFace->poll();
                layOut();
            }
            // the slots each layer has filled: a compact row's height can follow (WP06)
            cards->noteFilled();
            if (designHeight() != getHeight())
                viewChanged();
            for (auto* s : sections())
                if (s->isVisible())
                    s->lookAgain();
            sounds->lookAgain(); // the browser while it shows: the lists, the cursor, the foot
        }
        bool parametersMoved = false;
        const int reads = screens::readsDone();
        if (const auto e = synth.parameterEpoch(); e != seenParameters || reads != seenScreenReads)
        {
            seenParameters = e;
            seenScreenReads = reads;
            parametersMoved = true;
            for (auto* s : sections())
                if (s->isVisible())
                    s->readValues();
        }
        // an effect's setting changed from outside touches its card; the effects row fits itself again (WP06 effects row)
        cards->noteTouches(parametersMoved);
        for (auto* s : sections())
            if (s->isVisible())
                s->poll();
        preferences->poll();
        sounds->poll();
        if (saving->showing())
            saving->poll();
        // the model's word: a sound of both layers just replaced both (D373)
        if (model.noticeSerial() != seenModelNotice)
        {
            seenModelNotice = model.noticeSerial();
            // said too when the list's cursor loaded the sound (0.9.6, TODO 57): its focused row says only its name, and a
            // load says nothing else, so a notice ("Supersaw uses both layers: A and B replaced.") is news; a refusal
            // (WP15 bundle 6: a typed text that says no value) said over what is being said
            hint->setNotice(model.noticeText(), model.noticeMilliseconds(), model.noticeImportant(), true); // a controller's word 2 s (WP26)
        }
        // a sampled instrument being read in: said until it is ready (D404)
        hint->setLoading(model.loadingInstrumentName());
        // the open browser covers the hint line: its own line shows the notice and "Loading …" too (WP14 F8)
        sounds->setNotice(hint->noticeNow());
        // a project's state refused (D375: saves from before WP07 do not load), said once
        if (const auto refused = synth.takeStateNotice(); refused.isNotEmpty())
            setNotice(refused, 9000);
        if (host.onFrame)
            host.onFrame();
        watchDialogs();
        sayLoadedSound();
        sayKnobsMoved();
        sayFolds();
        sayWaiting(false);
        if (cards->dragOn())
        {
            hintDrag(); // a source in the air (WP09): what a drop does, not what the pressed chip is
            followHoverRing(nullptr); // the drag lights its own (WP33)
        }
        else if (! hintFollowsFocus && (hovered != nullptr || hoverShown.isNotEmpty()))
            hoverOver(hovered.getComponent()); // a value that changed under the mouse; a row made anew under it
        if (pops != nullptr)
            pops->poll(); // 0.35.0: the pop-up hint comes, follows or goes
        placeFocusMark();
        // a selected macro: let go when its knob is no macro any more (a sound loaded, a pin); else its way rings follow
        // what shows when the pointer is not over the board (hoverOver follows them while it is)
        if (macroSelected > 0 && model.knobKind(macroSelected) != coolsynth::ui::InterfaceModel::KnobKind::macro)
            (void) endMacroSelection();
        else if (macroSelected > 0 && ! cards->dragOn() && (hintFollowsFocus || hovered == nullptr))
            followHoverRing(hovered.getComponent());
        followOutline(); // a routing made or gone, a section shown or moved: what the source moves now
        static_cast<PinBadges&>(*pinBadges).follow(*this); // WP31: the pinned settings' knobs wear their number
        if (pickKnob > 0)
        {
            // pick mode (WP34 bundle 4): its knob no longer free (pinned elsewhere, a sound loaded) ends it; else its
            // rings follow what shows
            if (model.knobKind(pickKnob) != coolsynth::ui::InterfaceModel::KnobKind::free)
                (void) endPick();
            else
                pickCover->follow();
        }
        if (armKnob > 0)
        {
            // an armed macro (WP35): a load, the Matrix tab or its knob no longer a macro ends it; else its rings and its
            // knobs' keys follow what shows
            if (model.knobKind(armKnob) != coolsynth::ui::InterfaceModel::KnobKind::macro || synth.loadsMade() != armLoads
                || (synth.getViewState().lidOpen && synth.getViewState().tab == 2))
                (void) endArm();
            else
            {
                armCover->follow();
                followArmKeys();
            }
        }
    }

    juce::StringArray Board::pinBadgesShown() const
    {
        return static_cast<const PinBadges&>(*pinBadges).shown();
    }

    void Board::followOutline()
    {
        const juce::ScopedValueSetter<bool> seeThrough(armCover->probing, true); // what shows under an armed cover
        auto* from = hintFollowsFocus && marked != nullptr ? marked.getComponent() : hovered.getComponent();
        int source = 0;
        for (auto* at = from; at != nullptr && at != this; at = at->getParentComponent())
        {
            if (dynamic_cast<coolsynth::controls::Knob*>(at) != nullptr)
            {
                // a macro's knob lights what it moves, pointed at or turned (U8, 0.9.5); a knob in the modulator row is its own
                if (const auto* v = at->getProperties().getVarPointer(modSourceKey()))
                    source = static_cast<int>(*v);
                break;
            }
            if (const auto* v = at->getProperties().getVarPointer(modSourceKey()))
            {
                source = static_cast<int>(*v);
                break;
            }
        }
        // a selected macro's, while the pointer rests on no other source (after 0.11.0: a click on a macro keeps it)
        if (source == 0 && macroSelected > 0 && pickKnob <= 0)
            source = static_cast<int>(coolsynth::synth::v3::macroSource(macroSelected - 1));
        cards->outlineSource(source);
        cards->pointAt(from); // a row label under it lights as a button (WP15 E15)
    }

    namespace
    {
        /** The hint line's words for a control (WP12: the keys' focus says what the mouse's hover says). */
        juce::String hintWordsOf(juce::Component* c, const juce::Component* board)
        {
            juce::String text;
            for (auto* at = c; at != nullptr && at != board && text.isEmpty(); at = at->getParentComponent())
            {
                if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(at))
                    text = knob->hint();
                else
                    text = at->getHelpText();
            }
            return text;
        }
    }

    void Board::sayLoadedSound()
    {
        const auto name = synth.getPatchName();
        const std::array<juce::String, 2> layers { synth.layerSound(0).name, synth.layerSound(1).name };
        const auto before = std::exchange(saidLayers, layers);
        if (name == saidSound)
            return;
        saidSound = name;
        // the host's program change, a project's state, the window opening: not the player's, not said
        if (! focus::playerActedWithin(2000))
            return;
        // a sound loaded into one layer beside the other's (WP12): "Layer B: Supersaw"
        auto words = name, loaded = name;
        const bool movedA = layers[0] != before[0], movedB = layers[1] != before[1];
        if (movedA != movedB)
        {
            const int l = movedA ? 0 : 1;
            // not a combination loaded whole, whose other half may share the old one's name
            if (layers[static_cast<std::size_t>(l)].isNotEmpty() && layers[static_cast<std::size_t>(1 - l)].isNotEmpty() && ! synth.layerSound(l).combination)
            {
                loaded = layers[static_cast<std::size_t>(l)];
                words = juce::String(l == 0 ? "Layer A: " : "Layer B: ") + loaded;
            }
        }
        if (auto* f = focus::current(); f != nullptr && (f->getTitle() == name || f->getTitle() == loaded))
            return; // its row has the focus and says it
        saying->say(words);
    }

    void Board::sayLater(const juce::String& key, std::function<juce::String()> words, int milliseconds)
    {
        waiting.erase(std::remove_if(waiting.begin(), waiting.end(), [&key](const Waiting& w) { return w.key == key; }), waiting.end());
        waiting.push_back({ key, std::move(words), juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(juce::jmax(0, milliseconds)) });
    }

    void Board::sayWaitingNow() { sayWaiting(true); }

    void Board::sayWaiting(bool all)
    {
        const auto now = juce::Time::getMillisecondCounter();
        for (std::size_t i = 0; i < waiting.size();)
        {
            if (all || static_cast<juce::int32>(now - waiting[i].due) >= 0)
            {
                const auto w = std::move(waiting[i]);
                waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(i));
                if (w.words)
                    saying->say(w.words());
            }
            else
                ++i;
        }
    }

    void Board::sayKnobsMoved()
    {
        // the controller's knobs moving to another card or page (WP12): "Knobs: A · P2 Ladder, page 2 of 3"
        if (! model.controllerSetUp())
        {
            saidKnobs.clear();
            return;
        }
        const int pages = juce::jmax(1, model.controllerPageCount());
        const auto where = model.panelWhere(model.controllerCard()) // "Knobs: A · Ladder, page 2 of 3" (0.11.0, WP34 bundle 3)
                           + (pages > 1 ? ", page " + juce::String(model.controllerPageIndex() + 1) + " of " + juce::String(pages) : juce::String());
        if (saidKnobs.isNotEmpty() && where != saidKnobs)
            saying->say("Knobs: " + where);
        saidKnobs = where;
    }

    void Board::sayFolds()
    {
        // JUCE raises no expand-collapse change, so a fold says itself, as the lid does: each by the words of its
        // place, only when the player acted (a sound or a project restoring the view says nothing)
        const auto& view = synth.getViewState();
        // D604: Keys is a view now; toggleKeys says it with the other three (viewsMoved)
        const juce::StringArray now {
            view.modulatorRowFolded ? "Modulator card hidden" : "Modulator card shown", // 0.29.0: the Mods eye (item 11)
            view.fixedRowsOpen[0] ? "Layer A fixed routings open" : "Layer A fixed routings closed",
            view.fixedRowsOpen[1] ? "Layer B fixed routings open" : "Layer B fixed routings closed" };
        const auto cardNow = cards->unfoldedTitle();
        const bool acted = focus::playerActedWithin(2000);
        if (! foldsSeen.isEmpty() && acted)
        {
            for (int i = 0; i < now.size(); ++i)
                if (now[i] != foldsSeen[i])
                    saying->say(now[i]);
            if (cardNow != cardMoreSeen)
                saying->say(cardNow.isNotEmpty() ? cardNow + " more settings open" : cardMoreSeen + " more settings closed");
        }
        foldsSeen = now;
        cardMoreSeen = cardNow;
    }

    bool Board::passFocusOnAfterLoss(juce::Component* f)
    {
        if (heldStop < 0)
            return false;
        auto* was = held.getComponent();
        const bool gone = was == nullptr || ! focus::shownWithin(was, this);
        // only while the focus is still the lost control, nothing, or a parent JUCE handed it to on this board
        const bool stranded = f == nullptr || f == was || f == this || dynamic_cast<Section*>(f) != nullptr
                              || (getParentComponent() != nullptr && f == getParentComponent());
        if (! gone || ! stranded)
            return false;
        const auto name = heldRegion;
        const int stop = heldStop;
        held = nullptr;
        heldStop = -1;
        for (auto& r : regions())
            if (r.name == name && ! r.controls.empty())
            {
                // the control that took its place (the next one), or the region's last when it was the last
                auto* to = r.controls[static_cast<std::size_t>(std::min(stop, static_cast<int>(r.controls.size()) - 1))];
                focus::moveTo(*to, focus::cameByKeys() ? focus::How::keys : focus::How::program);
                return true;
            }
        return false;
    }

    void Board::placeFocusMark()
    {
        if (passFocusOnAfterLoss(focus::current()))
        {
            placeFocusMark();
            return;
        }
        auto* f = focus::current();
        // a control on this board the keys brought the focus to; not a section's ground, a dialog's ground or a menu
        // (its lit row is its mark)
        const bool control = f != nullptr && f != this && isParentOf(f) && focus::shownWithin(f, this) && dynamic_cast<Section*>(f) == nullptr
                             && f != preferences.get() && f != sounds.get() && f != saving.get() && f != controllerSetup.get()
                             && f != boxes.get() && f != menus.get() && ! menus->isParentOf(f);
        if (control && held.getComponent() != f)
        {
            held = f;
            heldStop = -1;
            for (const auto& r : regions())
                if (const int at = focus::stopOf(r.controls, f); at >= 0)
                {
                    heldRegion = r.name;
                    heldStop = at;
                    break;
                }
        }
        if (! control || ! focus::cameByKeys())
        {
            mark->hideMark();
            if (marked != nullptr && hintFollowsFocus && ! control)
                hintFollowsFocus = false;
            marked = control ? f : nullptr;
            return;
        }
        auto outline = coolsynth::controls::focusOutlineOf(*f);
        outline.area = getLocalArea(f, outline.area);
        const bool moved = marked.getComponent() != f;
        if (moved || ! mark->isVisible() || mark->outline().area != outline.area || mark->outline().inside != outline.inside)
            mark->showAround(outline);
        marked = f;
        // the hint line follows the keys' focus with the words it shows for the mouse
        if (moved)
            hintFollowsFocus = true;
        if (hintFollowsFocus && ! cards->dragOn())
            if (const auto words = hintWordsOf(f, this); words != hoverShown)
            {
                hoverShown = words;
                hint->setHover(words);
            }
    }

    bool Board::modalShowing()
    {
        return boxes->showing() || saving->showing() || controllerSetup->showing() || sounds->showing() || preferences->showing();
    }

    juce::Component* Board::topDialog() const
    {
        if (boxes->showing())
            return boxes.get();
        if (saving->showing())
            return saving.get();
        if (controllerSetup->showing())
            return controllerSetup.get();
        if (sounds->showing())
            return sounds.get();
        if (preferences->showing())
            return preferences.get();
        return nullptr;
    }

    void Board::watchDialogs()
    {
        auto* top = topDialog();
        const auto how = [] { return focus::cameByKeys() ? focus::How::keys : focus::How::program; };
        // those that went, from the top: the focus back to what held it before the lowest of them opened
        juce::Component* back = nullptr;
        bool went = false;
        while (! dialogsOpen.empty() && (dialogsOpen.back().dialog == nullptr || ! dialogsOpen.back().dialog->isVisible()))
        {
            back = dialogsOpen.back().opener.getComponent();
            went = true;
            dialogsOpen.pop_back();
        }
        auto* f = focus::current();
        if (top != nullptr && (dialogsOpen.empty() || dialogsOpen.back().dialog != top))
        {
            // a new one on top: what held the focus kept (a dialog under it, or the panel's control), the focus in unless
            // it took it itself (Save sound's field, the browser's own keys, a small box's field)
            const bool inside = f != nullptr && (f == top || top->isParentOf(f));
            // a dialog that took the focus itself: its opener is where the focus was on the frame before
            auto* before = lastSeenFocus.getComponent();
            const bool beforeOutside = before != nullptr && before != top && ! top->isParentOf(before);
            dialogsOpen.push_back({ top, went ? back : (inside ? (beforeOutside ? before : nullptr) : f) });
            if (! inside)
            {
                if (top == sounds.get())
                    focus::moveTo(sounds->focusTarget(), how()); // the list's cursor row (WP12)
                else if (const auto all = regions(); ! all.empty() && ! all.front().controls.empty())
                    focus::moveTo(*all.front().controls.front(), how());
            }
        }
        else if (went && back != nullptr && focus::shownWithin(back, this) && (top == nullptr || top->isParentOf(back)))
            focus::moveTo(*back, how());
        // while a dialog shows, the sections are out of the screen reader's tree, so its scan mode finds the dialog alone
        if (const bool heard = top == nullptr; heard != sectionsHeard)
        {
            sectionsHeard = heard;
            for (auto* s : sections())
                s->setAccessible(heard);
        }
        lastSeenFocus = focus::current();
    }

    std::vector<focus::Region> Board::regions()
    {
        std::vector<focus::Region> out;
        const auto add = [&](const juce::String& name, std::initializer_list<juce::Component*> roots)
        {
            focus::Region r { name, {} };
            for (auto* root : roots)
                if (root != nullptr && focus::shownWithin(root, this))
                    focus::collect(*root, r.controls);
            if (! r.controls.empty())
                out.push_back(std::move(r));
        };
        // a dialog keeps the keys inside it: the topmost that shows
        if (boxes->showing())
        {
            add(boxes->getTitle(), { boxes.get() });
            return out;
        }
        if (saving->showing())
        {
            add("Save sound", { saving.get() });
            return out;
        }
        if (controllerSetup->showing())
        {
            add("MIDI controller setup", { controllerSetup.get() });
            return out;
        }
        if (sounds->showing())
        {
            add(sounds->getTitle(), { sounds.get() });
            return out;
        }
        if (preferences->showing())
        {
            add("Preferences", { preferences.get() });
            return out;
        }
        // the Play strip's four regions (WP12): its controls sorted by their names in the map
        {
            std::vector<juce::Component*> all;
            focus::collect(*play, all);
            if (focus::shownWithin(&play->lidRow(), this))
                focus::collect(play->lidRow(), all);
            if (focus::shownWithin(&play->macroStrip(), this))
                focus::collect(play->macroStrip(), all);
            static const juce::StringArray global { "brightness", "space" }; // the low row's sliders (0.34.0, D667; six in 0.25.0, D604)
            const auto regionOf = [&](juce::Component* c)
            {
                const auto name = names.nameOf(*c);
                return name.startsWith("chain.") || name == "scope" ? 1 : name.startsWith("macro.") ? 2
                       : global.contains(name) || name.startsWith("fader.") ? 3 : 0;
            };
            static const char* const playRegions[] { "Top bar", "Picture", "Pinned", "Global" };
            // D604, top to bottom: the top bar, the top card, Global; the sound list's popup while open; the bar (the
            // tabs and Copy; the strip's view switch is in the top bar's region); the pinned row with Controls shown;
            // the Play lanes, the Arp's and the Chord's each a region; the editor's lanes
            for (int r : { 0, 1, 3 })
            {
                focus::Region region { playRegions[r], {} };
                for (auto* c : all)
                    if (regionOf(c) == r)
                        region.controls.push_back(c);
                if (! region.controls.empty())
                    out.push_back(std::move(region));
            }
            if (soundListOpen())
                add("Sound list", { list.get() });
            add("Tabs", { lidFace.get() });
            focus::Region pinned { playRegions[2], {} };
            for (auto* c : all)
                if (regionOf(c) == 2)
                    pinned.controls.push_back(c);
            if (! pinned.controls.empty())
                out.push_back(std::move(pinned));
            // the Arp lane's controls (the Voices lane's with them), then the Chord lane's, each a region of its own
            for (int lane = 0; lane < 2; ++lane)
            {
                std::vector<juce::Component*> laneControls;
                if (focus::shownWithin(arps.get(), this))
                    focus::collect(*arps, laneControls);
                focus::Region region { lane == 0 ? "Arp" : "Chord", {} };
                for (auto* c : laneControls)
                    if (names.nameOf(*c).startsWith("chord.") == (lane == 1))
                        region.controls.push_back(c);
                if (! region.controls.empty())
                    out.push_back(std::move(region));
            }
            // 0.34.0 (D665): with two layers the Play view's Layer lane under its lanes, a region of its own (the Editor's
            // lanes add theirs below)
            if (! synth.getViewState().lidOpen)
                add("Layer", { &cards->layerLane() });
        }
        const auto& view = synth.getViewState();
        if (view.lidOpen)
        {
            if (view.tab == 2)
            {
                // the list's cursor row alone, then its own parts; the other rows are reached with the arrows (WP12)
                focus::Region r { "Matrix", {} };
                if (focus::shownWithin(routings.get(), this))
                    focus::collect(*routings, r.controls, [this](juce::Component& c) { return routings->takesTab(c); });
                if (! r.controls.empty())
                    out.push_back(std::move(r));
            }
            else
                for (auto* s : cards->sections())
                    add(s->getTitle(), { s });
        }
        add("Keys", { hint.get(), keys.get() });
        return out;
    }

    bool Board::tabFocus(bool forward)
    {
        std::vector<juce::Component*> stops;
        if (auto& box = cards->box(); box.holdsFocus()) // the knob's box keeps Tab inside while the focus is in it (WP12)
            focus::collect(box, stops);
        else
            for (auto& r : regions())
                stops.insert(stops.end(), r.controls.begin(), r.controls.end());
        if (stops.empty())
            return false;
        const int count = static_cast<int>(stops.size());
        const int at = focus::stopOf(stops, focus::current());
        const int next = at < 0 ? (forward ? 0 : count - 1) : (at + (forward ? 1 : count - 1)) % count;
        focus::moveTo(*stops[static_cast<std::size_t>(next)], focus::How::keys);
        placeFocusMark();
        return true;
    }

    bool Board::jumpRegion(bool forward)
    {
        const auto all = regions();
        if (all.empty())
            return false;
        const int count = static_cast<int>(all.size());
        int at = -1;
        for (int i = 0; i < count && at < 0; ++i)
            if (focus::stopOf(all[static_cast<std::size_t>(i)].controls, focus::current()) >= 0)
                at = i;
        const int next = at < 0 ? (forward ? 0 : count - 1) : (at + (forward ? 1 : count - 1)) % count;
        focus::moveTo(*all[static_cast<std::size_t>(next)].controls.front(), focus::How::keys);
        placeFocusMark();
        return true;
    }

    void Board::setSkin(int theme, bool valueMarks)
    {
        // WP29: Fresh (0, Graphite's number) or Ice (1, Silver's); each look's weights are set by measured contrast, so
        // Silver's heavier lettering is gone (WP27 finding 6)
        look.colours = kit::paletteFor(theme);
        look.valueMarks = valueMarks;
        kit::setLetteringGrade(0.0f);
        ++look.revision;
        play->lookAgain(); // the knobs' bands take the theme's colours
        arps->lookAgain();
        // the rack's cards, the combine blocks' Amount, the opened card and the modulator row bind again, their bands and
        // screens in the new colours (0.11.0 repair: Juno Pad kept Fresh's after Ice was chosen); those hidden do when
        // they come into view. Only here, on a skin change, never on a frame
        for (auto* s : cards->sections())
            if (s->isVisible())
                s->lookAgain();
        for (auto* s : sections())
            s->remake();
        // 0.13.2 (D566): the Matrix's knob box is a section of its own inside the Matrix; it kept the look it was first
        // drawn in (the other look's plate under this look's amount) until its routing's words changed
        for (auto* c : routings->getChildren())
            if (auto* s = dynamic_cast<Section*>(c))
                s->remake();
        preferences->remake();
        controllerSetup->remake();
        sounds->remake();
        saving->remake();
    }

    void Board::scaleChanging() { startTimer(120); }

    int Board::prepareShown(float boardScale)
    {
        // the screen's own factor: a section painted at the board's scale now (the top bar is always shown)
        const auto now = getTransform();
        const float scaleNow = std::sqrt(std::abs(now.mat00 * now.mat11 - now.mat01 * now.mat10));
        if (! prepareBeforeGrowing || play == nullptr || play->scaleKept() <= 0.0f || scaleNow <= 0.0f || boardScale <= 0.0f)
            return 0;
        const float physical = play->scaleKept() / scaleNow * boardScale;
        const double start = juce::Time::getMillisecondCounterHiRes();
        int made = 0;
        std::function<void(juce::Component&)> walk = [&](juce::Component& c)
        {
            for (auto* child : c.getChildren())
            {
                if (! child->isVisible())
                    continue;
                if (auto* s = dynamic_cast<Section*>(child))
                    made += s->prepare(physical) ? 1 : 0;
                walk(*child);
            }
        };
        walk(*this);
        preparedMs = juce::Time::getMillisecondCounterHiRes() - start;
        if (made > 0)
            trace("pictures made before the window grows: " + juce::String(made) + " at " + juce::String(physical, 3) + " in "
                  + juce::String(preparedMs, 1) + " ms");
        return made;
    }

    void Board::timerCallback()
    {
        // 120 ms after the last change of size: every kept image is made again at the new scale
        stopTimer();
        for (auto* s : sections())
            ledger.ask(*s);
        if (preferences->isVisible())
            ledger.ask(preferences->plateSection());
        if (controllerSetup->isVisible())
            ledger.ask(controllerSetup->plateSection());
        if (sounds->showing())
            ledger.ask(sounds->plateSection());
        if (saving->showing())
            ledger.ask(saving->plateSection());
    }

    void Board::setNotice(const juce::String& text, int milliseconds, bool important) { hint->setNotice(text, milliseconds, important); }

    // ---- 0.26.0: files dropped on a Sample or Grain card, Add files (OwnFiles.h) ------------------------------------

    namespace
    {
        /** The card a file hovers over, outlined in the sources' colour; takes no mouse. */
        class DropOutline final : public juce::Component
        {
        public:
            explicit DropOutline(juce::Colour c) : colour(c) { setInterceptsMouseClicks(false, false); }
            void paint(juce::Graphics& g) override
            {
                g.setColour(colour);
                g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 6.0f, 2.0f);
            }
            juce::Colour colour;
        };

        /** Visible with every parent up to the board (isShowing needs a window on the screen; a test has none). */
        bool shownOnBoard(const juce::Component* c)
        {
            for (; c != nullptr; c = c->getParentComponent())
            {
                if (! c->isVisible())
                    return false;
                if (dynamic_cast<const Board*>(c) != nullptr)
                    return true;
            }
            return false;
        }

        juce::String copyingWords() { return juce::String(juce::CharPointer_UTF8("Copying\xe2\x80\xa6")); }
    }

    std::optional<std::pair<int, int>> Board::sourceCardAt(juce::Point<int> at, juce::Rectangle<int>* area)
    {
        for (int layer = 0; layer < 2; ++layer)
            for (int slot = 1; slot <= 3; ++slot)
                if (auto* c = names.find("card." + juce::String(layer == 0 ? "A" : "B") + ".G" + juce::String(slot)); c != nullptr && shownOnBoard(c))
                    if (const auto r = getLocalArea(c, c->getLocalBounds()); r.contains(at))
                    {
                        if (area != nullptr)
                            *area = r;
                        return std::make_pair(layer, slot);
                    }
        return std::nullopt;
    }

    juce::Rectangle<int> Board::dropOutlineShown() const
    {
        return dropOutline != nullptr && dropOutline->isVisible() ? dropOutline->getBounds() : juce::Rectangle<int>();
    }

    void Board::fileDragMove(const juce::StringArray& files, int x, int y)
    {
        namespace s = coolsynth::samples;
        juce::Rectangle<int> area;
        const auto at = sourceCardAt({ x, y }, &area);
        std::optional<s::Card> card;
        juce::String place;
        if (at.has_value())
        {
            card = s::cardOf(synth, { at->first, at->second });
            place = coolsynth::ui::names::placeOf(synth.getValueTreeState(), coolsynth::ui::names::prefixOf(at->first, "G" + juce::String(at->second)));
        }
        const bool takes = card.has_value() && s::own::holdsSound(files);
        if (dropOutline == nullptr)
        {
            dropOutline = std::make_unique<DropOutline>(look.colours.source);
            addChildComponent(*dropOutline);
        }
        dropOutline->setBounds(takes ? area : juce::Rectangle<int>());
        dropOutline->setVisible(takes);
        if (takes)
            dropOutline->toFront(false);
        setNotice(s::own::hoverWords(files, card, place), 2000);
    }

    void Board::fileDragExit(const juce::StringArray&)
    {
        if (dropOutline != nullptr)
            dropOutline->setVisible(false);
    }

    void Board::filesDropped(const juce::StringArray& files, int x, int y)
    {
        namespace s = coolsynth::samples;
        fileDragExit(files);
        const auto at = sourceCardAt({ x, y });
        const auto card = at.has_value() ? s::cardOf(synth, { at->first, at->second }) : std::nullopt;
        if (! card.has_value() || ! s::own::holdsSound(files))
        {
            setNotice(s::own::hoverWords(files, card, {}), 4000);
            return;
        }
        // the copy in the background, so a folder of takes does not hold the panel; then the load, one undo step
        setNotice(copyingWords(), 60000);
        juce::Component::SafePointer<Board> safe(this);
        const s::SlotRef slot { at->first, at->second };
        const auto kind = *card;
        juce::Thread::launch([safe, files, slot, kind]
        {
            auto taken = s::own::take(files, kind);
            juce::MessageManager::callAsync([safe, slot, taken]
            {
                if (auto* b = safe.getComponent())
                {
                    b->setNotice(s::own::load(b->synth, slot, taken), 6000);
                    b->catchUp();
                }
            });
        });
    }

    juce::String Board::dropFilesOn(int layer, int slot, const juce::StringArray& files)
    {
        namespace s = coolsynth::samples;
        const s::SlotRef ref { juce::jlimit(0, 1, layer), juce::jlimit(1, 3, slot) };
        const auto card = s::cardOf(synth, ref);
        const auto words = card.has_value() ? s::own::load(synth, ref, s::own::take(files, *card)) : s::own::hoverWords(files, std::nullopt, {});
        setNotice(words, 6000);
        catchUp();
        return words;
    }

    juce::String Board::addFiles(const juce::StringArray& files)
    {
        juce::String said;
        const auto added = coolsynth::samples::own::add(files, said);
        sounds->lookAgain();
        if (! added.isEmpty())
            sounds->showFile(added[0]);
        setNotice(said, 6000);
        return said + (added.isEmpty() ? juce::String() : " (" + added.joinIntoString(", ") + ")");
    }

    namespace
    {
        /** The layer a step's name belongs to: 0 A, 1 B, -1 none or both ("B · P1 Ladder · Cutoff", "Paste into layer B",
            "Clear B · G1 VA"; "Load Supersaw" and "Swap layers" have none). */
        int layerOfStep(const juce::String& name)
        {
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            bool a = false, b = false;
            for (const auto& [letter, seen] : { std::pair<const char*, bool*> { "A", &a }, std::pair<const char*, bool*> { "B", &b } })
            {
                const juce::String l(letter);
                *seen = name.startsWith(l + dot) || name.contains(" " + l + dot) || name.endsWith("layer " + l) || name.contains("layer " + l + " ");
            }
            return a == b ? -1 : (b ? 1 : 0);
        }
    }

    juce::String Board::stepWords(bool redo) const
    {
        const juce::String verb = redo ? "Redo" : "Undo";
        if (! (redo ? synth.canRedo() : synth.canUndo()))
            return "Nothing to " + verb.toLowerCase();
        const auto name = redo ? synth.getRedoLabel() : synth.getUndoLabel();
        // a step in a layer out of sight changes nothing the player sees: the notice says where (WP15 E9); the tab stays
        const auto& view = synth.getViewState();
        const int layer = layerOfStep(name);
        const bool inView = view.lidOpen && view.tab == layer;
        return verb + ": " + name + (layer >= 0 && ! inView ? " (in layer " + juce::String(layer == 1 ? "B" : "A") + ")" : juce::String());
    }

    void Board::sayHeld() { setNotice("Let go of the mouse first", 3000, true); }

    void Board::undoStep(bool redo)
    {
        if (synth.gestureHeld())
        {
            sayHeld(); // a held drag is one step: the undo waits for it (WP15)
            return;
        }
        const auto words = stepWords(redo);
        if (redo)
            (void) synth.redo();
        else
            (void) synth.undo();
        catchUp();
        setNotice(words, 4000);
    }
    void Board::focusSearch()
    {
        if (sounds->showing())
        {
            sounds->focusSearch(); // Ctrl+F reaches the browser's search while it is open (D429)
            return;
        }
        if (! soundListOpen())
            openBrowser(); // D604: the list's search is in its popup
        list->focusSearch();
    }

    void Board::openBrowser()
    {
        // D604: the sound's name opens the sound list as a popup under it, a second click closes it
        if (closeSoundList())
            return;
        cards->closeAll();
        menus->close(0);
        list->fitTo(getHeight());
        list->setVisible(true);
        list->lookAgain();
        list->toFront(false); // over every section, under the dialogs and the menus that lie over it
        for (juce::Component* over : { static_cast<juce::Component*>(preferences.get()), static_cast<juce::Component*>(sounds.get()),
                                       static_cast<juce::Component*>(saving.get()), static_cast<juce::Component*>(controllerSetup.get()),
                                       static_cast<juce::Component*>(boxes.get()), static_cast<juce::Component*>(mark.get()),
                                       static_cast<juce::Component*>(menus.get()) })
            if (over != nullptr)
                over->toFront(false);
        listClicked = true; // its arrows, Enter and Backspace work at once (PanelEditor::keyPressed)
        saying->say("Sound list open");
        trace("the sound list opened");
    }

    bool Board::closeSoundList()
    {
        if (list == nullptr || ! list->isVisible())
            return false;
        const bool hadKeys = list->hasKeyboardFocus(true);
        list->setVisible(false);
        if (hadKeys && host.takeKeys)
            host.takeKeys(); // the keys back to the editor, not to whatever JUCE finds next
        saying->say("Sound list closed");
        return true;
    }

    bool Board::soundListOpen() const { return list != nullptr && list->isVisible(); }

    void Board::openFullBrowser()
    {
        (void) closeSoundList();
        cards->closeAll();
        menus->close(0);
        sounds->show();
        trace("the browser opened");
    }

    juce::String Board::roomLine() const
    {
        // the room words the top bar no longer letters (D604), the popup's head: "Workshop · Lead", "A Main Stage · B
        // Conservatory", "Loading Glockenspiel…"
        return play != nullptr ? play->roomWords() : juce::String();
    }

    void Board::openSamples(int layer, int slot)
    {
        // the card stays unfolded under the browser, where the player came from (no decision says; OPEN-POINTS.md)
        menus->close(0);
        sounds->showForCard(layer, slot);
        trace("the browser opened from a card");
    }
    void Board::typeSearch(const juce::String& text) { list->typeSearch(text); }

    void Board::viewsMoved(const juce::String& said)
    {
        // D604: kept per computer as the folds are; laid out, every section now in view read before the window changes
        // (its first frame at the new size is the final one, the green flash after 0.11.0); the switch's state said, as
        // JUCE raises no expand-collapse change (WP12)
        synth.rememberViewState();
        trace(said + ", design height " + juce::String(designHeight()));
        saying->say(said);
        // 0.32.0 (D647): the window takes its new size in one step (the host's heightChanged, one setSize) and what
        // stays in view slides inside it from where it stood to its new place, 140 ms; only on the screen (a test's
        // board, never on the desktop, is laid out at once)
        std::vector<std::pair<juce::Component::SafePointer<juce::Component>, juce::Rectangle<int>>> before;
        const bool onScreen = getTopLevelComponent() != nullptr && getTopLevelComponent()->isOnDesktop();
        if (onScreen)
            for (auto* child : getChildren())
                if (child->isVisible())
                    before.emplace_back(child, child->getBounds());
        layOut();
        catchUp();
        lidClickedAt = juce::Time::getMillisecondCounterHiRes();
        if (host.heightChanged)
            host.heightChanged();
        auto& animator = juce::Desktop::getInstance().getAnimator();
        for (auto& [child, was] : before)
            if (child != nullptr && child->isVisible())
                if (const auto now = child->getBounds(); now != was && now.getWidth() == was.getWidth() && now.getHeight() == was.getHeight())
                {
                    child->setBounds(was);
                    animator.animateComponent(child.getComponent(), now, 1.0f, 140, false, 0.4, 0.4);
                }
    }

    void Board::toggleKeys()
    {
        auto& view = synth.getViewState();
        view.keysFolded = ! view.keysFolded;
        hint->remake(); // its bottom edge is the frame's while the keys are hidden
        viewsMoved(view.keysFolded ? "Keys hidden" : "Keys shown");
    }

    void Board::togglePlay()
    {
        // 0.32.0 (D647): Play and Editor are a pair, exactly one on
        auto& view = synth.getViewState();
        showPair(view.playOpen); // Play on: the Editor; Play off: Play
    }

    void Board::showPair(bool editor)
    {
        auto& view = synth.getViewState();
        if (view.lidOpen == editor && view.playOpen == ! editor)
            return;
        cards->closeAll();
        view.lidOpen = editor;
        view.playOpen = ! editor;
        lidFace->poll();
        viewsMoved(editor ? "Synth shown" : "Play shown");
    }

    void Board::addLayerB()
    {
        // "+ Layer B" (0.32.0, D647): the Init layer into layer B, one undo step, and Layer B picked
        synth.addLayer(1);
        setNotice("Layer B added: Init", 5000);
        catchUp();
        showTab(1);
    }

    void Board::deleteLayer(int layer)
    {
        auto& view = synth.getViewState();
        synth.deleteLayer(layer);
        setNotice(undoNotice::of(juce::String("Layer ") + (layer == 1 ? "B" : "A") + " deleted"), 5000);
        // the picked layer follows: layer A after either; the Matrix stays shown
        if (view.tab == 1)
            view.showTab(0);
        view.lastLayerTab = 0;
        model.followTab(0);
        lidFace->poll();
        layOut();
        catchUp();
    }

    void Board::viewChanged()
    {
        layOut();
        if (host.heightChanged)
            host.heightChanged();
    }

    void Board::toggleLid()
    {
        // 0.32.0 (D647): the pair's other one; the Editor opens on the tab it had last, the first time layer A
        showPair(! synth.getViewState().lidOpen);
    }

    void Board::toggleMacros()
    {
        cards->closeAll();
        auto& view = synth.getViewState();
        view.macrosOpen = ! view.macrosOpen; // D604: one Controls view, whatever else shows
        viewsMoved(view.macrosOpen ? "Controls shown" : "Controls hidden");
    }

    void Board::showTab(int tab)
    {
        auto& view = synth.getViewState();
        cards->closeAll();
        const int before = designHeight();
        view.showTab(tab);
        if (tab == 0 || tab == 1)
            model.followTab(tab); // one layer in view (WP15 E10): the card pressed last, a controller's knobs, GLIDE
        // D604: a tab of the bar clicked with the Editor view hidden shows it, on that tab
        if (! view.lidOpen)
        {
            view.lidOpen = true;
            view.playOpen = false; // 0.32.0 (D647): the pair
            lidFace->poll();
            viewsMoved("Synth shown");
            return;
        }
        layOut();
        lidFace->poll();
        if (designHeight() != before && host.heightChanged) // never as built (D377); kept should a layer's own height differ
            host.heightChanged();
    }

    void Board::openCard(int layer, const juce::String& card)
    {
        // A chip of the chain clicked (WP29): the lid open on the layer's tab, the chip's card the card in hand, as a
        // click on the card makes it (Rack::selectSlot: the controller follows it); nothing unfolds. The Amp's card is
        // Home's Amp page; a master effect's is the master slot, opened on the layer in view.
        // D605: a link of the chain ("A.G2.combine") goes to its block: the source card after it is the model's card (its
        // screen holds Combine and Amount), and the rack takes the combine block before it in hand. Nothing is set.
        using Model = coolsynth::ui::InterfaceModel;
        auto& view = synth.getViewState();
        cards->closeAll();
        if (view.tab != layer)
            showTab(layer);
        if (! view.lidOpen)
            toggleLid();
        catchUp();
        const bool link = card.endsWith(".combine");
        const auto code = card.fromFirstOccurrenceOf(".", false, false).upToFirstOccurrenceOf(".", false, false);
        if (code == "AMP")
        {
            if (! (model.view() == Model::View::home && model.part() == layer && model.livePage() == Model::ampPage))
            {
                model.openHomeFor(layer);
                model.clickPage(Model::ampPage);
            }
        }
        else
        {
            bool found = false;
            for (int section = 0; section < Model::sectionCount && ! found; ++section)
            {
                const auto slots = model.slotsOf(section, layer);
                for (int i = 0; i < static_cast<int>(slots.size()) && ! found; ++i)
                    if (slots[static_cast<std::size_t>(i)].code == code && ! slots[static_cast<std::size_t>(i)].empty)
                    {
                        found = true;
                        // a second openSlot on the slot already open would open the type list on the MiniLab's screen
                        if (model.openSlotOf(layer, section) != i || model.part() != layer)
                            model.openSlot(layer, section, i);
                    }
            }
        }
        if (link && code.startsWith("G"))
            cards->takeCombine(layer, code.getTrailingIntValue() - 1);
        catchUp();
        trace("the chain opened card " + card + " as the card in hand");
    }

    void Board::hoverOver(juce::Component* c)
    {
        if (armKnob > 0 && c != nullptr && c == armCover.get())
        {
            // an armed macro's cover (WP35): what lies under it is what the pointer is on
            const juce::ScopedValueSetter<bool> seeThrough(armCover->probing, true);
            c = getComponentAt(getMouseXYRelative());
        }
        hovered = c;
        juce::String text;
        juce::Component* helped = nullptr; // 0.35.0: the control whose help it is, for the pop-up hint
        for (auto* at = c; at != nullptr && at != this && text.isEmpty(); at = at->getParentComponent())
        {
            if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(at))
                text = knob->hintAt(knob->getMouseXYRelative().toFloat()); // a ring's line on a drawn ring (WP09)
            else
                text = at->getHelpText();
            helped = at;
        }
        if (pops != nullptr) // none in pick mode or while a macro is armed: their standing words are the line's
            pops->pointerOn(text.isNotEmpty() && pickKnob <= 0 && armKnob <= 0 ? helped : nullptr, text);
        if (pickKnob > 0) // pick mode's standing words (WP34 bundle 4) wherever the pointer rests
            text = "Knob " + juce::String(pickKnob) + ": click a setting to pin it" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Esc: cancel";
        if (armKnob > 0)
        {
            // an armed macro's standing words (WP35) wherever the pointer rests, but on a setting that cannot take it: why
            juce::Component* control = nullptr;
            juce::String why;
            if (auto* p = armSettingOf(c, control); p != nullptr && control != nullptr)
            {
                juce::String name;
                (void) cards->settingOfPart(*control, name);
                why = armRefusal(*p, name);
            }
            text = why.isNotEmpty() ? why : armStandingWords();
        }
        if (text != hoverShown)
        {
            hoverShown = text;
            hint->setHover(text);
        }
        // q1's lit place (0.11.0 repair): pick mode's knob, else a free "+" the pointer rests on (macro.N.pick), drawn by
        // the Pinned strip from a kept picture
        int pointedPlace = 0;
        if (pickKnob <= 0 && c != nullptr && c->isVisible())
            if (const auto name = names.nameOf(*c); name.startsWith("macro.") && name.endsWith(".pick"))
                pointedPlace = name.fromFirstOccurrenceOf("macro.", false, false).getIntValue();
        if (play != nullptr)
            play->lightPlace(pickKnob > 0 ? pickKnob : pointedPlace);
        followOutline();
        followHoverRing(c);
    }

    void Board::followHoverRing(juce::Component* c)
    {
        const juce::ScopedValueSetter<bool> seeThrough(armCover->probing, true); // what shows under an armed cover
        coolsynth::controls::Knob* knob = nullptr;
        for (auto* at = c; at != nullptr && at != this && knob == nullptr; at = at->getParentComponent())
            knob = dynamic_cast<coolsynth::controls::Knob*>(at);
        // the knob number the setting is pinned on, and the setting
        int number = 0;
        juce::RangedAudioParameter* setting = nullptr;
        if (knob != nullptr && ! cards->dragOn())
        {
            const auto strip = play->knobs();
            for (int i = 0; i < 8; ++i)
                if (strip[static_cast<std::size_t>(i)] == knob)
                    if (auto* target = model.pinTargetOf(i + 1))
                    {
                        number = i + 1;
                        setting = target;
                    }
            if (number == 0 && ! knob->fader)
                if (auto* p = knob->parameter())
                    if (const int n = model.pinnedKnobOf(p->getParameterID()); n > 0)
                    {
                        number = n;
                        setting = p;
                    }
        }
        std::vector<DragLayer::Lit> parts;
        std::optional<juce::Rectangle<float>> stripRing;
        juce::StringArray found;
        juce::StringArray words;
        std::vector<coolsynth::controls::Knob*> knobsShowing; // WP36: the knobs of the setting in view
        if (setting != nullptr)
        {
            // the strip knob while it shows and nothing floats over its middle
            const auto boardChildOf = [this](juce::Component* at) -> juce::Component*
            {
                while (at != nullptr && at->getParentComponent() != this)
                    at = at->getParentComponent();
                return at;
            };
            // WP36: no rings; its place on the Pinned strip lights and the knobs showing it invert their pin number
            auto* stripKnob = play->knobs()[static_cast<std::size_t>(number - 1)];
            if (focus::shownWithin(stripKnob, this))
            {
                const auto middle = getLocalPoint(stripKnob, stripKnob->centre());
                if (boardChildOf(getComponentAt(middle.roundToInt())) == boardChildOf(stripKnob))
                {
                    words.add("knob " + juce::String(number) + " (its place lit)");
                    if (pickKnob <= 0 && play->placeLit() == 0)
                        play->lightPlace(number);
                }
            }
            knobsShowing.clear();
            parts = cards->partsShowing(setting->getParameterID(), found, &knobsShowing);
            if (! parts.empty() || ! knobsShowing.empty())
                words.add(play->placeWordsOf(setting->getParameterID()) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "))
                          + PlayStrip::pinnedSettingName(*setting));
        }
        // q2b A (0.11.0, WP34 bundle 4): the way to the setting while nothing on screen shows it, its chip on the chain,
        // the other layer's tab with the lid open, the card's bigger arrow (WP39); and the combine block
        // that holds it
        std::vector<PinBadges::Way> ways;
        juce::StringArray wayNames;
        const auto add = [&](juce::Component* part, const juce::String& kind, float radius)
        {
            if (part == nullptr || ! focus::shownWithin(part, this))
                return;
            const auto name = names.nameOf(*part);
            if (wayNames.contains(name)) // one ring a part: two of a macro's settings behind one tab
                return;
            ways.push_back({ getLocalArea(part, part->getLocalBounds()).toFloat(), kind, radius });
            wayNames.add(name);
        };
        // the way to a setting nothing on screen shows: its chip on the chain, the other layer's tab with the lid open,
        // the card's bigger arrow (WP39)
        const auto wayTo = [&](const juce::String& id)
        {
            const auto chip = chipNameOf(id);
            if (chip.isNotEmpty())
                add(names.find(chip), "chip", 4.0f);
            const auto& view = synth.getViewState();
            const int layer = id.startsWith("pA.") ? 0 : id.startsWith("pB.") ? 1 : -1;
            if (view.lidOpen && layer >= 0 && view.tab != layer)
                add(names.find(layer == 1 ? "tab.layerB" : "tab.layerA"), "tab", 4.0f);
            // WP39: the way mark rings the card's bigger arrow (its click spot, 14 by 20)
            if (auto* hiding = cards->hiddenOn(id))
                add(hiding, "arrow", 4.0f);
        };
        if (setting != nullptr)
        {
            const auto id = setting->getParameterID();
            if (auto* block = cards->combineShowing(id))
                add(block, "block", 6.0f);
            if (parts.empty() && knobsShowing.empty()) // WP36: a knob in view shows itself, no way to it
                wayTo(id);
        }
        if (! wayNames.isEmpty())
            words.add("way: " + wayNames.joinIntoString(", "));
        hoverRingWords = words.isEmpty() ? juce::String() : "hover ring: " + words.joinIntoString(" and ");
        // a selected macro while no pin's ring shows (after 0.11.0): the way to each setting it moves that does not show,
        // by the pins' own way rings; none while a drag or pick mode is on
        macroWayNames.clear();
        if (setting == nullptr && macroSelected > 0 && pickKnob <= 0 && ! cards->dragOn())
        {
            for (const auto& id : macroTargetIds(macroSelected))
            {
                juce::StringArray showing;
                if (cards->partsShowing(id, showing).empty())
                    wayTo(id);
            }
            macroWayNames = wayNames;
        }
        static_cast<PinBadges&>(*pinBadges).setLitNumber(setting != nullptr ? number : 0);
        static_cast<PinBadges&>(*pinBadges).setRings(std::move(parts), stripRing);
        static_cast<PinBadges&>(*pinBadges).setWays(std::move(ways));
    }

    juce::String Board::chipNameOf(const juce::String& parameterId) const
    {
        // the chain's chip of the slot that holds it (q2b A): "chain.B.G2", "chain.master.F1"
        for (int layer = 0; layer < 2; ++layer)
            for (int section = 0; section < coolsynth::ui::InterfaceModel::sectionCount; ++section)
            {
                const auto slots = model.slotsOf(section, layer);
                for (int i = 0; i < static_cast<int>(slots.size()); ++i)
                {
                    const auto& s = slots[static_cast<std::size_t>(i)];
                    if (s.typeId.isEmpty() || s.empty)
                        continue;
                    const auto prefix = s.typeId.upToLastOccurrenceOf(".", true, false); // "pB.g2."
                    if (! parameterId.startsWith(prefix))
                        continue;
                    const bool master = section == 3 && i >= 6;
                    return "chain." + juce::String(master ? "master" : layer == 1 ? "B" : "A") + "." + s.code;
                }
            }
        // a setting of the Amp EG card (the layer's Level, Pan, Pitch, Env 1): the layer's Amp chip (0.11.0 repair, the
        // real case on Supersaw, whose hidden setting of layer B lies on its Amp EG card)
        for (int layer = 0; layer < 2; ++layer)
        {
            const auto settings = mainKnobs::ampEgSettings(layer);
            bool here = false;
            for (const auto& one : settings.main)
                here = here || (one.id.isNotEmpty() && one.id == parameterId);
            for (const auto& one : settings.rest)
                here = here || one.id == parameterId;
            if (here)
                return "chain." + juce::String(layer == 1 ? "B" : "A") + ".amp";
        }
        return {};
    }

    // ---- A macro selected (after 0.11.0: a click on a macro shows what it moves) -----------------------------------------

    juce::StringArray Board::macroTargetIds(int knob) const
    {
        // as the macro's tag counts them (InterfaceModel::macroSettingCount): its routings that act
        juce::StringArray out;
        if (knob < 1 || knob > 8)
            return out;
        const int source = static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1));
        for (const auto& row : synth.getModRoutings().rows())
            if (row.source == source && ! row.stale && ! row.bypassed && std::abs(row.amount) > 1.0e-6f && row.targetId.isNotEmpty())
                out.addIfNotAlreadyThere(row.targetId);
        return out;
    }

    juce::String Board::macroMovesWords(int knob) const
    {
        const auto name = model.knobName(knob);
        const int n = model.macroSettingCount(knob);
        if (n == 0)
            return name + " moves nothing yet" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drag the handle onto a knob";
        return name + " moves " + juce::String(n) + (n == 1 ? " setting" : " settings");
    }

    juce::String Board::selectMacro(int knob)
    {
        if (knob < 1 || knob > 8 || model.knobKind(knob) != coolsynth::ui::InterfaceModel::KnobKind::macro || pickKnob > 0)
            return {};
        if (armKnob > 0 && armKnob != knob) // another macro's click: the armed one ends first (WP35)
            (void) endArm();
        macroSelected = knob;
        if (play != nullptr)
            play->markMacro(knob);
        followOutline();
        followHoverRing(hovered.getComponent());
        const auto words = macroMovesWords(knob);
        setNotice(words, 5000); // on the hint line and said
        trace("macro " + juce::String(knob) + " selected");
        return words;
    }

    void Board::openLidForDrag()
    {
        if (! synth.getViewState().lidOpen)
        {
            toggleLid();
            catchUp();
        }
    }

    bool Board::endMacroSelection()
    {
        if (macroSelected <= 0)
            return false;
        macroSelected = 0;
        if (play != nullptr)
            play->markMacro(0);
        followOutline();
        followHoverRing(hovered.getComponent());
        macroWayNames.clear();
        return true;
    }

    juce::String Board::selectedMacroSays() const
    {
        if (macroSelected <= 0)
            return {};
        const auto& outlined = cards->outlinedNames();
        return "selected macro: knob " + juce::String(macroSelected) + " " + model.knobName(macroSelected) + " (macro." + juce::String(macroSelected)
               + "), " + macroMovesWords(macroSelected).fromFirstOccurrenceOf(" moves ", true, false).trimStart()
               + "; outlined: " + (outlined.isEmpty() ? juce::String("none in view") : outlined.joinIntoString(", "))
               + "; way: " + (macroWayNames.isEmpty() ? juce::String("none") : macroWayNames.joinIntoString(", "))
               + " (a click elsewhere or Esc lets it go)";
    }

    // ---- Pick mode (0.11.0, WP34 bundle 4, q1 A) ------------------------------------------------------------------------

    void Board::startPick(int knob)
    {
        if (knob < 1 || knob > 8)
            return;
        if (pickKnob == knob) // a second click on the lit place ends it
        {
            (void) endPick();
            return;
        }
        if (host.cancelLearn) // pick mode and a waiting MIDI learn cancel each other
            host.cancelLearn();
        (void) endArm(); // pick mode and an armed macro never together (WP35)
        (void) endMacroSelection(); // pick mode's rings in its place
        cards->cancelDrag();
        // the settings to pick from on screen: the Editor view and Controls (the pinned row with the lit place) shown
        if (! synth.getViewState().lidOpen)
            toggleLid();
        if (! synth.getViewState().macrosShown())
            toggleMacros();
        (void) closeSoundList();
        pickKnob = knob;
        hint->setNotice({}, 0);
        pickCover->setVisible(true);
        catchUp();
        pickCover->repaint();
        hoverOver(hovered.getComponent());
        trace("pick mode for knob " + juce::String(knob));
    }

    void Board::pointAt(juce::Component* c)
    {
        hintFollowsFocus = false;
        if (auto* was = dynamic_cast<coolsynth::controls::Knob*>(mcpPointed.getComponent()); was != nullptr && was != c)
            was->setHovered(false);
        mcpPointed = c;
        if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(c))
            k->setHovered(true); // WP36: its reach shown, as under the mouse
        hoverOver(c);
    }

    bool Board::endPick()
    {
        if (pickKnob <= 0)
            return false;
        pickKnob = 0;
        pickCover->setVisible(false);
        cards->dashKnobs(coolsynth::controls::Knob::dashPick, {}); // WP36
        // the standing words go: the hint line says what lies under the pointer again, nothing when nothing does (WP36
        // repair: with the pointer on nothing the words stayed, hoverOver seeing no change from an empty line)
        hoverShown = {};
        hint->setHover({});
        hoverOver(hovered.getComponent());
        return true;
    }

    bool Board::pickPasses(const juce::Component* part) const
    {
        for (auto* at = part; at != nullptr && at != this; at = at->getParentComponent())
        {
            // the menus and the dialogs over the panel work as ever
            if (at == menus.get() || at == boxes.get() || at == sounds.get() || at == saving.get() || at == preferences.get()
                || at == controllerSetup.get())
                return true;
            // the layer tabs, the view switch (D604: the lid's button before), the side tabs (an opened card's "‹" too)
            // and the free places
            const auto name = names.nameOf(*at);
            if (name == "tab.layerA" || name == "tab.layerB" || name == "lid" || name.startsWith("view.") || name.endsWith(".grow") || name.endsWith(".shrink")
                || (name.startsWith("macro.") && name.endsWith(".pick")))
                return true;
        }
        return false;
    }

    juce::RangedAudioParameter* Board::pickSettingOf(juce::Component* part, juce::String& name, bool& refused) const
    {
        refused = false;
        const auto strip = play->knobs();
        for (auto* at = part; at != nullptr && at != this; at = at->getParentComponent())
        {
            if (auto* p = cards->settingOfPart(*at, name))
            {
                // the eight strip knobs are what is pinned to, never a setting to pin: a click on one only ends it
                if (std::find(strip.begin(), strip.begin() + 8, at) != strip.begin() + 8)
                    return nullptr;
                if (synth.canPin(p->getParameterID()))
                    return p;
                refused = true;
                return nullptr;
            }
            // a choice of its own (a card's type, a sample): a setting that cannot be pinned
            if (auto* chooser = dynamic_cast<Choosable*>(at); chooser != nullptr && ! chooser->choices().isEmpty())
            {
                refused = true;
                name = at->getTitle().isNotEmpty() ? at->getTitle() : juce::String("This");
                return nullptr;
            }
        }
        return nullptr;
    }

    juce::String Board::pickClick(juce::Component* part)
    {
        const int knob = pickKnob;
        if (knob <= 0)
            return {};
        juce::String name;
        bool refused = false;
        auto* setting = part != nullptr ? pickSettingOf(part, name, refused) : nullptr;
        (void) endPick();
        if (setting != nullptr)
        {
            // one undo step, "Pin Fine to knob 3"; its value kept
            synth.pinToKnob(setting->getParameterID(), knob - 1);
            const auto words = name + " pinned to knob " + juce::String(knob);
            setNotice(words, 4000);
            catchUp();
            return words;
        }
        if (refused)
        {
            const auto words = "Knob " + juce::String(knob) + ": " + name + " can't be pinned";
            setNotice(words, 4000, true);
            return words;
        }
        return {};
    }

    std::vector<Board::PickTarget> Board::pickTargets() const
    {
        std::vector<PickTarget> out;
        if (pickKnob <= 0)
            return out;
        const juce::ScopedValueSetter<bool> guard(pickCover->probing, true);
        auto* board = const_cast<Board*>(this);
        const auto strip = play->knobs();
        // the board's own child a part lies in: a part another section floats over at its middle is not ringed
        const auto sectionOf = [this](juce::Component* at) -> juce::Component*
        {
            while (at != nullptr && at->getParentComponent() != this)
                at = at->getParentComponent();
            return at;
        };
        const auto uncovered = [&](juce::Component& c, juce::Point<float> middle)
        {
            return sectionOf(board->getComponentAt(middle.roundToInt())) == sectionOf(&c);
        };
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            for (auto* child : c.getChildren())
            {
                if (! child->isVisible())
                    continue;
                if (&c == this && (child == pickCover.get() || child == pinBadges.get() || child == &cards->dragLayer() || child == menus.get()
                                   || child == boxes.get() || child == sounds.get() || child == saving.get() || child == preferences.get()
                                   || child == controllerSetup.get() || child == mark.get()))
                    continue;
                juce::String name;
                if (auto* p = cards->settingOfPart(*child, name))
                {
                    const bool own = std::find(strip.begin(), strip.begin() + 8, child) != strip.begin() + 8;
                    if (! own && synth.canPin(p->getParameterID()))
                    {
                        PickTarget t;
                        t.part = child;
                        t.name = names.nameOf(*child);
                        auto* k = dynamic_cast<coolsynth::controls::Knob*>(child);
                        juce::Point<float> middle;
                        if (k != nullptr && ! k->fader)
                        {
                            // WP36: its ring (the knob dashes its own empty track)
                            middle = getLocalPoint(k, k->centre());
                            const float r = kit::knobGeometry(k->look()).outer;
                            t.area = juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(middle);
                        }
                        else
                        {
                            t.round = false;
                            t.area = getLocalArea(child, child->getLocalBounds()).toFloat().expanded(2.0f);
                            middle = t.area.getCentre();
                        }
                        if (uncovered(*child, middle))
                            out.push_back(t);
                    }
                    continue; // a knob's parts are the knob's
                }
                visit(*child);
            }
        };
        visit(*board);
        return out;
    }

    juce::String Board::pickSays() const
    {
        if (pickKnob <= 0)
            return {};
        juce::StringArray ringed;
        for (const auto& t : pickTargets())
            ringed.add(t.name.isNotEmpty() ? t.name : t.part->getTitle());
        return "pick mode: knob " + juce::String(pickKnob) + " (Esc cancels), " + juce::String(ringed.size()) + " settings ringed: "
               + (ringed.isEmpty() ? juce::String("none") : ringed.joinIntoString(", "));
    }

    // ---- An armed macro (WP35, q14 C) -----------------------------------------------------------------------------------

    int Board::armSource() const
    {
        return armKnob > 0 ? static_cast<int>(coolsynth::synth::v3::macroSource(armKnob - 1)) : 0;
    }

    juce::String Board::armStandingWords() const
    {
        if (armKnob <= 0)
            return {};
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        return model.knobName(armKnob) + " armed" + dot + "drag on any knob to set how much it moves" + dot + "Esc: done";
    }

    juce::String Board::armMacro(int knob)
    {
        if (knob < 1 || knob > 8 || model.knobKind(knob) != coolsynth::ui::InterfaceModel::KnobKind::macro)
            return {};
        if (armKnob == knob) // the armed handle again ends it
        {
            (void) endArm();
            return {};
        }
        if (host.cancelLearn) // never together with MIDI learn or pick mode
            host.cancelLearn();
        (void) endPick();
        cards->cancelDrag();
        if (armHeld != nullptr)
            (void) armDragEnd();
        dropArmKeys();
        // the knobs to set on screen: the Editor view on a layer, and Controls with the place in view (D604)
        if (! synth.getViewState().lidOpen)
            toggleLid();
        if (synth.getViewState().tab == 2)
            showTab(model.part() == 1 ? 1 : 0);
        if (! synth.getViewState().macrosShown())
            toggleMacros();
        (void) closeSoundList();
        armKnob = knob;
        armLoads = synth.loadsMade();
        macroSelected = knob; // armed is selected too: its outline and its way rings
        if (play != nullptr)
        {
            play->markMacro(knob);
            play->markArmed(knob);
        }
        hint->setNotice({}, 0);
        armCover->setVisible(true);
        catchUp();
        armCover->follow();
        followArmKeys();
        hoverShown = {};
        hoverOver(hovered.getComponent());
        const auto said = model.knobName(knob) + " armed";
        saying->say(said, false);
        trace("macro " + juce::String(knob) + " armed, " + juce::String(armCover->ringed().size()) + " ringed");
        return said;
    }

    bool Board::endArm()
    {
        if (armKnob <= 0)
            return false;
        if (armHeld != nullptr)
            (void) armDragEnd();
        const int knob = armKnob;
        armKnob = 0;
        armCover->setVisible(false);
        armCover->clear();
        dropArmKeys();
        if (play != nullptr)
            play->markArmed(0);
        hoverShown = {};
        hint->setHover({}); // the armed words go even with the pointer on nothing (WP36 repair)
        // left selected, its selected line said (WP35)
        if (model.knobKind(knob) == coolsynth::ui::InterfaceModel::KnobKind::macro)
        {
            macroSelected = knob;
            if (play != nullptr)
                play->markMacro(knob);
            setNotice(macroMovesWords(knob), 5000);
        }
        else
            (void) endMacroSelection();
        hoverOver(hovered.getComponent());
        trace("macro " + juce::String(knob) + " no longer armed");
        return true;
    }

    bool Board::armPasses(const juce::Component* part) const
    {
        for (auto* at = part; at != nullptr && at != this; at = at->getParentComponent())
        {
            // the menus and the dialogs over the panel work as ever; the hint line and the keys
            if (at == menus.get() || at == boxes.get() || at == sounds.get() || at == saving.get() || at == preferences.get()
                || at == controllerSetup.get() || at == hint.get() || at == keys.get())
                return true;
            // the layer tabs and the Matrix's (which ends it), the lid's button, the side tabs and arrows, the chain's
            // chips, the macros' handles (the armed one's click ends it, another's arms that one)
            const auto name = names.nameOf(*at);
            if (name == "tab.layerA" || name == "tab.layerB" || name == "tab.matrix" || name == "lid" || name.startsWith("view.") || name.endsWith(".grow") || name.endsWith(".shrink")
                || name.startsWith("chain.") || (name.startsWith("macro.") && name.endsWith(".handle")))
                return true;
        }
        return false;
    }

    juce::RangedAudioParameter* Board::armSettingOf(juce::Component* part, juce::Component*& control) const
    {
        control = nullptr;
        if (play == nullptr)
            return nullptr;
        const auto strip = play->knobs();
        for (auto* at = part; at != nullptr && at != this; at = at->getParentComponent())
        {
            juce::String name;
            if (auto* p = cards->settingOfPart(*at, name))
            {
                // the eight strip knobs hold the macros and the pins: none is a setting to arm onto
                if (std::find(strip.begin(), strip.begin() + 8, at) != strip.begin() + 8)
                    return nullptr;
                control = at;
                return p;
            }
        }
        return nullptr;
    }

    std::optional<coolsynth::ui::RoutingRow> Board::armRowOn(const juce::String& parameterId)
    {
        const int source = armSource(), l = cards->layer();
        if (source == 0 || parameterId.isEmpty())
            return std::nullopt;
        for (const auto& row : cards->routings().rows())
            if (row.source == source && row.targetId == parameterId && row.kind != coolsynth::ui::RoutingRow::Kind::builtIn
                && (row.layer == l || parameterId.startsWith("f")))
                return row;
        return std::nullopt;
    }

    juce::String Board::armTargetWords(const juce::String& parameterId, const juce::String& name)
    {
        const int l = cards->layer();
        const auto target = cards->routings().targetName(l, parameterId);
        return cards->routings().sourceName(l, armSource()) + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 "))
               + (target.isNotEmpty() ? target : name);
    }

    juce::String Board::armRefusal(juce::RangedAudioParameter& setting, const juce::String& name)
    {
        if (armKnob <= 0)
            return {};
        using Reach = coolsynth::ui::ModRoutings::Reach;
        const int l = cards->layer();
        const auto id = setting.getParameterID();
        auto& mr = cards->routings();
        const auto shown = name.isNotEmpty() ? name : setting.getName(40);
        if (mr.targetName(l, id).isEmpty())
            return shown + " takes no modulation";
        switch (mr.reach(l, armSource(), id))
        {
            case Reach::yes:
                return {};
            case Reach::already:
                return armRowOn(id).has_value() ? juce::String() : shown + ": a fixed connection, set in the Matrix";
            case Reach::full:
            {
                auto kind = coolsynth::ui::RoutingRow::Kind::matrix;
                (void) mr.rowKindFor(l, id, kind);
                return "Layer " + juce::String(l == 1 ? "B" : "A") + ": all "
                       + (kind == coolsynth::ui::RoutingRow::Kind::effectRoute ? juce::String("effect mod slots") : juce::String("24 mod slots")) + " in use.";
            }
            case Reach::cannot:
                break;
        }
        return shown + " takes no modulation";
    }

    juce::String Board::armPress(juce::Component* part)
    {
        if (armKnob <= 0)
            return {};
        juce::Component* control = nullptr;
        if (auto* p = armSettingOf(part, control); p != nullptr && control != nullptr)
        {
            // a setting: one that cannot take it says why; a ringed or outlined one waits for a drag (no box opens)
            juce::String name;
            (void) cards->settingOfPart(*control, name);
            const auto why = armRefusal(*p, name);
            if (why.isNotEmpty())
                setNotice(why, 4000, true);
            return why;
        }
        // empty ground, or a control that is no setting: the state ends, the macro left selected
        (void) endArm();
        return "ended";
    }

    bool Board::armDragStart(juce::Component* control)
    {
        if (armKnob <= 0 || control == nullptr || armHeld != nullptr)
            return false;
        juce::String name;
        auto* p = cards->settingOfPart(*control, name);
        if (p == nullptr)
            return false;
        const auto id = p->getParameterID();
        if (const auto why = armRefusal(*p, name); why.isNotEmpty())
        {
            setNotice(why, 4000, true);
            return false;
        }
        armHeldWords = armTargetWords(id, name);
        if (const auto row = armRowOn(id))
        {
            // its routing there: its amount's gesture opened, the whole drag one undo step (as a ring's drag)
            auto* amount = cards->amountParameterOf(*row);
            if (amount == nullptr)
                return false;
            model.beginDrag(*amount);
            armHeld = amount;
            armHeldAmount = row->amount;
            armHeldMade = false;
        }
        else
        {
            // none yet: made at 0 inside the drag's gesture (as a Matrix socket's drag), the add and the turn one step
            juce::RangedAudioParameter* made = nullptr;
            if (cards->routings().addHeld(cards->layer(), armSource(), id, made) < 0 || made == nullptr)
            {
                setNotice(armHeldWords + ": not added", 4000, true);
                return false;
            }
            armHeld = made;
            armHeldAmount = 0.0f;
            armHeldMade = true;
        }
        armHeldId = id;
        armHeldControl = control;
        hint->setNotice(armHeldWords + ": " + Rack::amountWords(armHeldAmount), 4000, false, false);
        return true;
    }

    void Board::armDragBy(float pixelsUp, bool fine)
    {
        if (armHeld == nullptr)
            return;
        const float travel = fine ? coolsynth::controls::Knob::fineDragPixels : coolsynth::controls::Knob::dragPixels;
        armHeldAmount = juce::jlimit(-1.0f, 1.0f, armHeldAmount + 2.0f * pixelsUp / travel); // -100 to +100 %, as a knob's travel
        if (const auto row = armRowOn(armHeldId))
            cards->routings().setAmount(*row, armHeldAmount);
        if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(armHeldControl.getComponent()))
            if (cards->ringKnob(*k)) // its arc drawn live, as a ring's drag draws it
                k->repaint();
        hint->setNotice(armHeldWords + ": " + Rack::amountWords(armHeldAmount), 4000, false, false);
    }

    juce::String Board::armDragEnd()
    {
        auto* p = std::exchange(armHeld, nullptr);
        if (p == nullptr)
            return {};
        const auto before = synth.undoRevision();
        model.endDrag(*p);
        const bool stepMade = synth.undoRevision() != before;
        const auto id = armHeldId;
        armHeldId = {};
        juce::String said;
        if (std::abs(armHeldAmount) < 0.005f)
        {
            // let go at 0 %: the drag's step taken back, then the routing it found removed as a step of its own, with
            // the notice and Undo (its Undo gives back the amount it had); one the drag made leaves nothing
            if (stepMade)
                (void) synth.undo();
            catchUp();
            if (! armHeldMade)
                if (const auto row = armRowOn(id))
                    said = cards->removeModulations({ *row });
            if (said.isEmpty())
            {
                said = armHeldWords + ": 0 %, nothing added";
                setNotice(said, 4000);
            }
        }
        else
        {
            said = armHeldWords + ": " + Rack::amountWords(armHeldAmount);
            setNotice(said, 4000); // on the hint line and said
        }
        if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(armHeldControl.getComponent()))
            if (cards->ringKnob(*k))
                k->repaint();
        armHeldControl = nullptr;
        catchUp();
        return said;
    }

    juce::String Board::armSet(juce::Component* control, float amount)
    {
        if (! armDragStart(control))
            return hint->says();
        armHeldAmount = juce::jlimit(-1.0f, 1.0f, amount);
        if (const auto row = armRowOn(armHeldId))
            cards->routings().setAmount(*row, armHeldAmount);
        return armDragEnd();
    }

    juce::String Board::armRemove(juce::Component* control)
    {
        if (armKnob <= 0 || control == nullptr)
            return {};
        juce::String name;
        auto* p = cards->settingOfPart(*control, name);
        if (p == nullptr)
            return {};
        if (const auto row = armRowOn(p->getParameterID()))
        {
            auto said = cards->removeModulations({ *row }); // one undo step, the notice with Undo
            catchUp();
            return said;
        }
        const auto words = armTargetWords(p->getParameterID(), name) + ": nothing to remove";
        setNotice(words, 4000);
        return words;
    }

    std::optional<float> Board::armAmountOn(juce::Component* control)
    {
        if (armKnob <= 0 || control == nullptr)
            return std::nullopt;
        juce::String name;
        if (auto* p = cards->settingOfPart(*control, name))
            if (const auto row = armRowOn(p->getParameterID()))
                return row->amount;
        return std::nullopt;
    }

    bool Board::armKey(juce::Component* control, const juce::KeyPress& key)
    {
        if (armKnob <= 0)
            return false;
        juce::Component* found = nullptr;
        if (armSettingOf(control, found) == nullptr || found == nullptr)
            return false;
        if (key.isKeyCode(juce::KeyPress::deleteKey) || key.isKeyCode(juce::KeyPress::backspaceKey))
        {
            (void) armRemove(found);
            return true;
        }
        int way = 0;
        if (key.isKeyCode(juce::KeyPress::upKey) || key.isKeyCode(juce::KeyPress::rightKey))
            way = 1;
        else if (key.isKeyCode(juce::KeyPress::downKey) || key.isKeyCode(juce::KeyPress::leftKey))
            way = -1;
        if (way == 0)
            return false;
        const float step = key.getModifiers().isShiftDown() ? 0.001f : 0.01f;
        const float now = armAmountOn(found).value_or(0.0f);
        (void) armSet(found, juce::jlimit(-1.0f, 1.0f, now + static_cast<float>(way) * step));
        return true;
    }

    void Board::followArmKeys()
    {
        // the ringed and the outlined knobs take their keys here first while armed (the knob's keysFirst)
        if (armKnob <= 0)
            return;
        juce::StringArray all = armCover->ringed();
        all.addArray(cards->outlinedNames());
        for (const auto& n : all)
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(names.find(n)); k != nullptr && ! k->keysFirst)
            {
                k->keysFirst = [this, k](const juce::KeyPress& key) { return armKey(k, key); };
                armKeyed.emplace_back(k);
            }
    }

    void Board::dropArmKeys()
    {
        for (auto& k : armKeyed)
            if (k != nullptr)
                k->keysFirst = nullptr;
        armKeyed.clear();
    }

    juce::StringArray Board::armRingedNames() const
    {
        return armCover != nullptr ? armCover->ringed() : juce::StringArray();
    }

    juce::String Board::armedSays() const
    {
        if (armKnob <= 0)
            return {};
        const auto& ringed = armCover->ringed();
        const auto& outlined = cards->outlinedNames();
        return "armed macro: knob " + juce::String(armKnob) + " " + model.knobName(armKnob) + " (macro." + juce::String(armKnob) + "), "
               + macroMovesWords(armKnob).fromFirstOccurrenceOf(" moves ", true, false).trimStart()
               + "; ringed (" + juce::String(ringed.size()) + "): " + (ringed.isEmpty() ? juce::String("none") : ringed.joinIntoString(", "))
               + "; outlined: " + (outlined.isEmpty() ? juce::String("none in view") : outlined.joinIntoString(", "))
               + "; way: " + (macroWayNames.isEmpty() ? juce::String("none") : macroWayNames.joinIntoString(", "))
               + " (Esc, the handle again or a click on empty ground ends it)";
    }

    bool Board::keepsKeys(const juce::Component* clicked)
    {
        // a knob and a routing's amount take the keys for a typed value, a text field for its text (its caret and so on
        // are its children)
        for (auto* at = clicked; at != nullptr; at = at->getParentComponent())
            if (dynamic_cast<const coolsynth::controls::Knob*>(at) != nullptr || dynamic_cast<const Matrix::AmountBar*>(at) != nullptr
                || dynamic_cast<const Menu*>(at) != nullptr || dynamic_cast<const SmallBox*>(at) != nullptr // a small box keeps its keys
                || dynamic_cast<const Browser*>(at) != nullptr || dynamic_cast<const SaveSound*>(at) != nullptr // and the browser and Save sound theirs
                || dynamic_cast<const juce::TextEditor*>(at) != nullptr)
                return true;
        return false;
    }

    void Board::noteListClick(const juce::Component* clicked)
    {
        listClicked = clicked != nullptr && (clicked == list.get() || list->isParentOf(clicked));
    }

    void Board::mouseDown(const juce::MouseEvent& e)
    {
        trace("mouse down on " + (e.eventComponent != nullptr ? names.nameOf(*e.eventComponent) : juce::String("nothing"))
              + " at " + e.getEventRelativeTo(this).getPosition().toString());
        focus::noteMouse(); // the keys' mark hides until the next key (WP12)
        hintFollowsFocus = false;
        noteListClick(e.eventComponent);
        // a selected macro stays through a press on a macro's knob or name (its release selects that one, its drag turns
        // it); a press anywhere else lets it go
        // (WP35: while a macro is armed its cover decides; a press it passes keeps both)
        if (macroSelected > 0 && armKnob <= 0 && e.eventComponent != armCover.get() && (play == nullptr || ! play->isMacroPart(e.eventComponent)))
            (void) endMacroSelection();
        // the notice's Undo button goes with the player's next press anywhere but on it (q13 A)
        if (hint != nullptr && e.eventComponent != &hint->undoButton() && ! hint->undoButton().isParentOf(e.eventComponent))
            (void) hint->endUndo();
        if (! keepsKeys(e.eventComponent) && host.takeKeys)
            host.takeKeys();
        placeFocusMark();
        // a click outside the knob's box closes it, outside the unfolded card folds it (the two-faces mock-up); a click
        // on an open menu is the menu's
        bool onBox = false; // a click on a small box (WP10 chunk 6) is the box's too
        for (auto* at = e.eventComponent; at != nullptr && ! onBox; at = at->getParentComponent())
            onBox = dynamic_cast<const SmallBox*>(at) != nullptr || dynamic_cast<const Browser*>(at) != nullptr
                    || dynamic_cast<const SaveSound*>(at) != nullptr;
        // pick mode's cover (WP34 bundle 4) took the click as the pick's: nothing under it folds or closes
        // (WP35: nor an armed macro's: a drag there sets an amount, a press on empty ground ends the state only)
        bool onMenu = false;
        for (auto* at = e.eventComponent; at != nullptr && ! onMenu; at = at->getParentComponent())
            onMenu = dynamic_cast<const Menu*>(at) != nullptr;
        // D604: a press outside the sound list's popup closes it; the name's own click toggles it (openBrowser), and a
        // row's menu or the Rename box it opens is the popup's
        if (soundListOpen() && ! onMenu && ! onBox && e.eventComponent != nullptr && e.eventComponent != list.get()
            && ! list->isParentOf(e.eventComponent))
        {
            bool onName = false;
            for (auto* at = e.eventComponent; at != nullptr && ! onName; at = at->getParentComponent())
                onName = names.nameOf(*at) == "sound.name";
            if (! onName)
                (void) closeSoundList();
        }
        if (! onMenu && ! onBox && e.eventComponent != pickCover.get() && e.eventComponent != armCover.get())
            cards->clickedOn(e.eventComponent);
    }

    void Board::mouseMove(const juce::MouseEvent& e)
    {
        hintFollowsFocus = false;
        hoverOver(e.eventComponent);
    }
    void Board::mouseEnter(const juce::MouseEvent& e)
    {
        hintFollowsFocus = false;
        hoverOver(e.eventComponent);
    }
    void Board::mouseDrag(const juce::MouseEvent& e)
    {
        hintFollowsFocus = false;
        // a source dragged onto a knob (WP09): the hint line says what a drop does where the pointer is (WP11)
        if (cards->dragOn())
            hintDrag();
        else
            hoverOver(e.eventComponent);
    }

    void Board::mouseUp(const juce::MouseEvent& e)
    {
        // a drag let go (WP09): the hint line goes back to what lies under the pointer
        if (! dragHinted || cards->dragOn())
            return;
        dragHinted = false;
        hoverOver(getComponentAt(e.getEventRelativeTo(this).getPosition()));
    }

    void Board::hintDrag()
    {
        // a notice from the last action ("Modulation added", the box's x) goes as a new drag starts: its words are
        // the drag's (0.9.6, TODO 62)
        if (! dragHinted && cards->dragOn())
            hint->setNotice({}, 0);
        dragHinted = cards->dragOn();
        hoverShown = dragHinted ? cards->dragLine() : juce::String();
        hint->setHover(hoverShown);
    }

    void Board::mouseExit(const juce::MouseEvent& e)
    {
        if (e.eventComponent == hovered.getComponent() && ! cards->dragOn())
            hoverOver(nullptr);
    }
}
