#include "plugin/panel/ArpBox.h"

#include <cmath>
#include <tuple>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Rack.h"
#include "synth/v3/LiveTap.h"

/*
    Layout (WP30 "The measures", docs/design/mockups/coolsynth-redesign-r2.html arpCard and chordCard; WP38, the layout
    draft's q5 and q6), in the section's own coordinates: the section from the Arp lane's left to the right line (1264),
    the lanes' top (172) to their foot (364). The Arp lane 400 wide while it plays (422 to 822), its card 24 in and 372
    wide: its head's switches 20 high at the card's y 3 from its x 9, 6 apart, whose arp it is at the right 9 in before
    the side tab; the pattern screen 188 by 141 at (9, 35); the six knobs from x 224 at the cards' 54 pitch, three a row,
    their lines at the card's y 58 and 130; the side tab 14 wide at the card's right. Off, the lane is 120 wide (702 to
    822), its card 92 wide with the Off switch alone. Open, the whole Arp is raised over the lanes, 638 by 184 ending on
    the card's right (180 to 818): the head, the screen 244 wide at (9, 35), the fourteen knobs from x 279, seven a row,
    the side tab at its right. The Voices lane 244 wide (830 to 1074), its card 216 wide: "Voices" and the A | B switch
    in its head, Mode, Voices, Glide and Bend 54 apart from the card's x 27 on the Arp's upper knob line (58). The Chord
    lane under the two buttons, from y 34 (the board's 206), its card: On at the left of its head as the Arp's (0.13.2),
    Learn at the right of its head, the keys at (9,
    32), Chord and Strum 54 apart about the card's middle on the line y 96.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace ids = coolsynth::parameters::ids;
        namespace pv = coolsynth::parameters::v3;
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        constexpr float knobSize = 44.0f;
        constexpr float headTop = 4.0f, headHeight = 20.0f, headGap = 6.0f, headLeft = 8.0f; // WP42: the designer's 4 down, 8 in
        constexpr float screenX = 9.0f, screenY = 35.0f, screenW = 244.0f, screenH = 141.0f;
        constexpr float knobX0 = 279.0f, pitch = 54.0f, row1 = 58.0f, row2 = 130.0f; // WP36: the cards' 54 pitch, from 279 so the seventh ring (19.4) ends inside the 624 card
        constexpr int perRow = 7;
        constexpr float keysX = 9.0f, keysY = 32.0f, keysH = 38.0f, chordKnobY = row2; // WP42: the Chord card on the Arp's top, its knobs on the Arp's second row (was 96, 34 lower)
        // WP38: the narrow Arp's screen (16 steps of 11) and its six knobs, three a row from 224 so the third ring ends
        // 6.6 before the side tab; the open Arp the full card (624) and its tab; the Voices card's four from 27
        constexpr float narrowScreenW = 188.0f, narrowKnobX0 = 224.0f;
        constexpr int narrowPerRow = 3;
        constexpr float tabWidth = 14.0f, fullCardWidth = 624.0f, openedWidth = fullCardWidth + tabWidth;
        // WP39: the side column's two arrows as the rack's cards' (the bigger at 50, the smaller at 66, their click
        // spots 20 high from 38), the one that cannot go further dimmed to 0.28
        constexpr float growY = 50.0f, shrinkY = 66.0f, arrowSpotTop = 38.0f, arrowSpotHeight = 20.0f, dimmedArrow = 0.28f;
        constexpr float voicesKnobX0 = 27.0f;
        // 0.20.0 (D588): the second row, Accent and its Threshold, then Slide under Glide
        const char* const voicesNames[] { "Mode", "Voices", "Glide", "Bend", "Accent", "Threshold", "Slide" };
        const char* const voicesWhole[] { "Mode", "Voices", "Glide", "Bend", "Accent", "Accent Threshold", "Slide" };
        const char* const voicesMcp[] { "mode", "voices", "glide", "bend", "accent", "threshold", "slide" };

        /** A switch cap's width (WP30's capW with a dot): the words, 25 before them and 9 after. */
        float capWidth(const juce::String& text) { return CapButton::switchWidth(text); }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** The Arp's fourteen knobs in the engine's order (D392). Their whole names on the hint line and in the host,
            three lettered short on the panel (D395); their MCP names the bank's; `place` their place in the two rows of
            seven (WP30: Ratchet and Ratch Prob end row 1, so the ratchet's pair sits together; Chance to Rotation make
            row 2). */
        struct ArpSetting
        {
            const char* id;       // layer A's; arpOfLayer gives the sound's and layer B's
            const char* name;
            const char* lettered; // printed in place of the name, or empty
            const char* mcp;
            int place;            // 0 to 6 row 1, 7 to 13 row 2
        };
        const std::array<ArpSetting, ArpBox::arpKnobCount> arpSettings {{
            { ids::arpRateDivision, "Rate", "", "rate", 0 },
            { ids::arpPattern, "Pattern", "", "pattern", 1 },
            { ids::arpOctaveRange, "Octaves", "", "octaves", 2 },
            { ids::arpGate, "Gate", "", "gate", 3 },
            { ids::arpSwing, "Swing", "", "swing", 4 },
            { ids::arpChance, "Chance", "", "chance", 7 },
            { ids::arpRatchetCount, "Ratchet", "", "ratchet", 5 },
            { ids::arpRatchetChance, "Ratchet Chance", "Ratch Prob", "ratchetChance", 6 },
            { ids::arpAccentEvery, "Accent Every", "Acc Every", "accentEvery", 8 },
            { ids::arpAccentAmount, "Accent Amount", "Accent", "accent", 9 },
            { ids::arpRhythm, "Rhythm", "", "rhythm", 10 },
            { ids::arpEuclideanPulses, "Pulses", "", "pulses", 11 },
            { ids::arpEuclideanSteps, "Steps", "", "steps", 12 },
            { ids::arpEuclideanRotation, "Rotation", "", "rotation", 13 },
        }};

        /** A choice's, a switch's or a whole number's stops (as the rack's knobs have them, WP06). */
        int stopsOf(const juce::RangedAudioParameter& p)
        {
            if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&p))
                return choice->choices.size();
            if (dynamic_cast<const juce::AudioParameterBool*>(&p) != nullptr)
                return 2;
            if (auto* integer = dynamic_cast<const juce::AudioParameterInt*>(&p))
                return integer->getRange().getLength() + 1;
            return 0;
        }

        /** A setting that runs as far below 0 as above (Strum) starts its band at its 0, as the rack's knobs (D406). */
        float bandFromOf(const juce::RangedAudioParameter& p)
        {
            const auto range = p.getNormalisableRange();
            const bool even = range.start < 0.0f && range.end > 0.0f && std::abs(range.start + range.end) <= 1.0e-4f * (range.end - range.start);
            return even ? range.convertTo0to1(0.0f) : 0.0f;
        }

        bool isOn(const juce::RangedAudioParameter* p) { return p != nullptr && p->getValue() >= 0.5f; }

        /** A switch's setting flipped, one undo step named as the host names it (as a card's lamp, WP10). */
        void flip(SynthAudioProcessor& synth, juce::RangedAudioParameter* p)
        {
            if (p != nullptr)
                synth.performUndoableEdit(p->getName(64), [p, value = isOn(p) ? 0.0f : 1.0f]
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost(value);
                    p->endChangeGesture();
                });
        }

        juce::RangedAudioParameter* arpParameter(SynthAudioProcessor& synth, int arp, const char* layerAId)
        {
            return synth.getValueTreeState().getParameter(ids::arpOfLayer(arp, layerAId));
        }

        /** "on · click: off" or "off · click: on" (WP11). */
        juce::String switchTail(bool on) { return on ? juce::String("on" + dot + "click: off") : juce::String("off" + dot + "click: on"); }

        /** WP38: a setting's place among the narrow Arp's six, or -1 behind the side tab. */
        int narrowPlaceOf(int index)
        {
            for (std::size_t n = 0; n < ArpBox::narrowSix.size(); ++n)
                if (ArpBox::narrowSix[n] == index)
                    return static_cast<int>(n);
            return -1;
        }

        /** The Voices lane's settings (WP38, before WP34's tab row read-outs): the layer's Mode, Voices, Glide, Bend;
            0.20.0 (D588) under them its Accent, Accent Threshold and Slide. */
        juce::String voicesIdOf(int i, int layer)
        {
            const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
            switch (i)
            {
                case 0: return pv::playParameterId(part, "mode");
                case 1: return pv::playParameterId(part, "voices");
                case 2: return pv::voiceParameterId(part, "glide");
                case 4: return pv::voiceParameterId(part, "accent");
                case 5: return pv::voiceParameterId(part, "accentThreshold");
                case 6: return pv::voiceParameterId(part, "slide");
                default: return pv::playParameterId(part, "bendRange");
            }
        }

        /** The bigger arrow's click spot in the side column `tab` (WP39), and the smaller's under it. */
        juce::Rectangle<float> growSpotOf(juce::Rectangle<float> tab) { return { tab.getX(), tab.getY() + arrowSpotTop, tab.getWidth(), arrowSpotHeight }; }
        juce::Rectangle<float> shrinkSpotOf(juce::Rectangle<float> tab) { return growSpotOf(tab).translated(0.0f, arrowSpotHeight); }

        /** The Arp card's side column (WP39, as the rack's cards', D545): no band, no border, no number; the bigger
            arrow "›" over the smaller "‹", the one that cannot go further dimmed (open: the bigger; six: the smaller). */
        void paintArpTab(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> tab, bool open)
        {
            kit::noteDrawn("side column", tab, juce::String("arp, ") + (open ? "bigger dimmed, smaller" : "bigger, smaller dimmed"));
            const auto arrow = [&g, &skin](juce::Point<float> c, bool right, bool dimmed)
            {
                juce::Path sign;
                const float l = c.x - 1.7f, r = c.x + 1.7f, t = c.y - 3.7f, b = c.y + 3.7f;
                sign.startNewSubPath(right ? l : r, t);
                sign.lineTo(right ? r : l, c.y);
                sign.lineTo(right ? l : r, b);
                g.setColour(skin.colours.ink.withMultipliedAlpha(dimmed ? dimmedArrow : 1.0f));
                g.strokePath(sign, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            };
            arrow({ tab.getCentreX(), tab.getY() + growY }, true, open);
            kit::noteDrawn("bigger arrow", growSpotOf(tab), open ? "arp, dimmed" : "arp");
            arrow({ tab.getCentreX(), tab.getY() + shrinkY }, false, ! open);
            kit::noteDrawn("smaller arrow", shrinkSpotOf(tab), open ? "arp" : "arp, dimmed");
        }
    }

    int arpInView(SynthAudioProcessor& synth)
    {
        // the layer tab last in view, as Into A / B reads it (D415); its own arp while its Own arp is on (D404)
        const int layer = synth.getInterfaceModel().loadLayer();
        const auto* own = synth.getValueTreeState().getRawParameterValue(ids::ownArpOf(layer));
        return own != nullptr && own->load() >= 0.5f ? layer : ids::soundArp;
    }

    juce::String arpHeadOf(int arp)
    {
        return arp == ids::soundArp ? juce::String("Arp") : "Arp" + dot + "layer " + (arp == 1 ? "B" : "A");
    }

    juce::String chordHeadOf(int arp)
    {
        return arp == ids::soundArp ? juce::String("Chord") : "Chord" + dot + "layer " + (arp == 1 ? "B" : "A");
    }

    namespace
    {
        /** A head as the panel letters it (WP29, sentence case): "Arp · Layer A"; the hint line's and the screen
            reader's words keep "layer A" (arpHeadOf, chordHeadOf). */
        juce::String letteredHead(const juce::String& head) { return head.replace("layer ", "Layer "); }

        /** Whose arp the head's right says (WP30): "Sets both layers" on the sound's, "Layer A's own arp" on a layer's. */
        juce::String whoseArp(int arp) { return arp == ids::soundArp ? juce::String("Sets both layers") : juce::String("Layer ") + (arp == 1 ? "B" : "A") + "'s own arp"; }
    }

    bool arpIsOn(SynthAudioProcessor& synth, int arp) { return isOn(arpParameter(synth, arp, ids::arpEnabled)); }

    void toggleArpInView(SynthAudioProcessor& synth) { flip(synth, arpParameter(synth, arpInView(synth), ids::arpEnabled)); }

    juce::String arpSwitchWords(SynthAudioProcessor& synth)
    {
        const int arp = arpInView(synth);
        return arpHeadOf(arp) + ": " + switchTail(arpIsOn(synth, arp));
    }

    /** A spot with no drawing of its own: the Arp card's ground for its hint line, and the two lanes for the MCP's names
        (lane.arp, lane.chord). It takes no keys. */
    class ArpBox::Spot final : public juce::Component
    {
    public:
        explicit Spot(bool mouse)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
            setInterceptsMouseClicks(mouse, false);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return createIgnoredAccessibilityHandler(*this); }
    };

    /** The Arp card's side column's arrows (WP39; WP38's side tab): the bigger opens the whole Arp, the smaller closes
        it; the one that cannot go further does nothing. Drawn in the section's kept image. */
    class ArpBox::MoreTab final : public juce::Component, public Clickable
    {
    public:
        MoreTab(ArpBox& o, bool g) : owner(o), grow(g)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setTitle(grow ? "All Arp settings" : "Fewer Arp settings");
        }

        const bool grow;

        void click() override
        {
            if (grow != owner.isOpened())
                owner.setOpened(grow);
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
        ArpBox& owner;
    };

    ArpBox::ArpBox(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          onSwitch(skin(), repaints(), "Off", false),
          latch(skin(), repaints(), "Latch", false),
          newPatterns(skin(), repaints(), "New patterns", false),
          learn(skin(), repaints(), "Learn", false),
          chordOn(skin(), repaints(), "Off", false),
          layerA(skin(), repaints(), "A", false),
          layerB(skin(), repaints(), "B", false)
    {
        // it lies over the lanes' ground, the list's section; only its lanes are its own
        makeSeeThrough();
        arpLaneSpot = std::make_unique<Spot>(false);
        chordLaneSpot = std::make_unique<Spot>(false);
        voicesLaneSpot = std::make_unique<Spot>(false);
        arpSpot = std::make_unique<Spot>(true);
        voicesSpot = std::make_unique<Spot>(true);
        addAndMakeVisible(*arpLaneSpot);
        addAndMakeVisible(*chordLaneSpot);
        addAndMakeVisible(*voicesLaneSpot);
        addAndMakeVisible(*arpSpot); // under the knobs and caps
        addAndMakeVisible(*voicesSpot);
        moreTab = std::make_unique<MoreTab>(*this, true);
        lessTab = std::make_unique<MoreTab>(*this, false);
        addChildComponent(*moreTab);
        addChildComponent(*lessTab);
        screen = std::make_unique<ArpScreen>(skin());
        screen->useRepaints(context.repaints);
        addAndMakeVisible(*screen);
        chordKeys = std::make_unique<ChordKeys>(skin());
        addAndMakeVisible(*chordKeys);

        const auto clicked = [this]
        {
            if (actions.changed)
                actions.changed();
        };
        // the switch reads "On" lit, "Off" unlit (D415); it switches the arp the top bar's cap does
        onSwitch.lit = [this] { return arpIsOn(synth, shownArp); };
        onSwitch.onClick = [this, clicked] { toggleArpInView(synth); clicked(); };
        latch.lit = [this] { return isOn(arpParameter(synth, shownArp, ids::arpLatch)); };
        latch.onClick = [this, clicked] { flip(synth, arpParameter(synth, shownArp, ids::arpLatch)); clicked(); };
        newPatterns.lit = [this] { return isOn(arpParameter(synth, shownArp, ids::arpNewPatterns)); };
        newPatterns.onClick = [this, clicked] { flip(synth, arpParameter(synth, shownArp, ids::arpNewPatterns)); clicked(); };
        // Learn: lit only while it listens; the chord played sets Chord to "Learned" and Learn off (D392, D395)
        learn.lit = [this] { return isOn(chordSetting("learn")); };
        learn.onClick = [this, clicked] { flip(synth, chordSetting("learn")); clicked(); };
        // 0.13.2 (D566): the Chord's On switch, lit while the chord's type is not Off, so it and the Chord knob agree
        chordOn.lit = [this] { return chordTypeNow() != 0; };
        chordOn.onClick = [this, clicked] { switchChord(); clicked(); };
        // WP12: switches for the screen reader, the On/Off cap spoken as "Arp" (the Chord's as "Chord")
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn, &chordOn })
        {
            b->kind = CapButton::Kind::toggle;
            b->switchDot = true; // WP30's switch: filled with a dot on, a hollow ring off
            b->small = true;     // 0.13.2: on a card, the designer's small button
            b->refresh();
            addAndMakeVisible(*b);
        }
        chordOn.setText(chordOn.isLit() ? "On" : "Off");
        onSwitch.speakAs("Arp");
        chordOn.speakAs("Chord");
        newPatterns.speakAs("New Patterns");
        learn.speakAs("Chord learn");
        // WP38: the Voices card's A | B, which layer's four the lane shows; the open lid's tab stays as it is
        for (auto* b : { &layerA, &layerB })
        {
            const int layer = b == &layerA ? 0 : 1;
            b->kind = CapButton::Kind::radio;
            b->fillWhenLit = true; // the chosen one filled in the tab's ink, as By room and By kind
            b->small = true;       // 0.13.2: on a card, the designer's small button
            b->lit = [this, layer] { return voicesShown == layer; };
            b->onClick = [this, layer, clicked]
            {
                if (voicesShown == layer)
                    return;
                voicesShown = layer;
                bindVoices();
                remake();
                clicked();
            };
            b->setHelpText(juce::String("Voices") + dot + "show Layer " + (layer == 1 ? "B" : "A") + "'s Mode, Voices, Glide and Bend" + dot + "click");
            b->speakAs(juce::String("Voices of layer ") + (layer == 1 ? "B" : "A"));
            b->refresh();
            addAndMakeVisible(*b);
        }

        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true; // D404: pale while the arp is off, Pulses to Rotation while Rhythm is Straight
            const int at = static_cast<int>(i);
            if (at < arpKnobCount)
            {
                knob->name = arpSettings[i].name;
                knob->lettered = arpSettings[i].lettered;
                // WP30: a value over 8 letters printed short under the knob; the hint line keeps the whole word
                knob->shortValues.set("As Played", "Played");
                knob->shortValues.set("Random Walk", "Rnd walk");
                knob->shortValues.set("Euclidean", "Euclid");
            }
            else
            {
                knob->name = at == arpKnobCount ? "Chord" : "Strum";
                knob->shortValues.set("Dominant 7", "Dom 7");
                // Strum: whole ms from 100 ("-200 ms"), so its value keeps to 8 characters (WP30)
                knob->printShort = [](const juce::String& whole)
                {
                    if (! whole.endsWith(" ms"))
                        return juce::String();
                    const double ms = whole.upToFirstOccurrenceOf(" ", false, false).getDoubleValue();
                    return std::abs(ms) >= 99.95 ? juce::String(juce::roundToInt(ms)) + " ms" : juce::String();
                };
            }
            // WP11: the place as printed, the setting by its whole name, "Arp · Rate: 1/16", "Chord: Minor 7"
            knob->describe = [this, at] { return knobPlace(at) + ": " + pool[static_cast<std::size_t>(at)]->valueText(); };
            // D429: a right click learns the setting, as macros 5 to 8 do (D380)
            knob->onMenu = [this, at]
            {
                auto& k = *pool[static_cast<std::size_t>(at)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), knobPlace(at), k);
            };
            addAndMakeVisible(*knob);
            pool[i] = std::move(knob);
        }

        // WP38: the Voices lane's four, the master's colour, as every panel knob (drag, wheel, double-click, the hint
        // line, the knob menu: Reset, Enter value, MIDI learn, Lock, Pin to knob)
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true; // WP34's idle rules: Voices outside Poly, Glide in Kit
            knob->name = voicesNames[i];
            const int at = static_cast<int>(i);
            knob->describe = [this, at]
            {
                auto& k = *voices[static_cast<std::size_t>(at)];
                return juce::String("Layer ") + (voicesShown == 1 ? "B" : "A") + dot + voicesWhole[at] + ": " + k.valueText();
            };
            knob->onMenu = [this, at]
            {
                auto& k = *voices[static_cast<std::size_t>(at)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), juce::String("Layer ") + (voicesShown == 1 ? "B" : "A") + dot + voicesWhole[at], k);
            };
            addAndMakeVisible(*knob);
            voices[i] = std::move(knob);
        }

        bindKnobs();
        seenTabLayer = juce::jlimit(0, 1, model.loadLayer());
        voicesShown = seenTabLayer;
        bindVoices();
        shownOn = arpIsOn(synth, shownArp);
        placeAll();

        map.add("arpBox", *this, [this]
        {
            return juce::String("the Arp, Voices and Chord lanes; the Arp ")
                   + (! shownOn ? "off, narrow" : opened ? "open, all fourteen settings raised over the lanes" : "on, six settings in view, the bigger arrow opens all fourteen");
        });
        map.add("lane.arp", *arpLaneSpot, [this]
        {
            return "lane, " + letteredHead(arpHeadOf(shownArp)) + " (" + whoseArp(shownArp) + ")"
                   + (! shownOn ? juce::String(", narrow (120): the arp is off, its card only the Off switch")
                      : opened ? juce::String(": open, raised over the lanes: its switches, the pattern screen and all fourteen knobs in two rows of seven")
                               : juce::String(": its switches, the pattern screen and six knobs in two rows of three; the bigger arrow (closed.arp.grow) opens all fourteen"));
        });
        // WP39: the side column's arrows; "closed.arp.more" answers as the bigger (WP38's side tab)
        map.add("closed.arp.grow", *moreTab, [this]
        {
            return juce::String("button, the Arp's bigger arrow") + (opened ? ", dimmed: all fourteen settings shown" : ": six of fourteen (a click opens all fourteen settings)");
        });
        map.addAlias("closed.arp.more", "closed.arp.grow");
        map.add("closed.arp.shrink", *lessTab, [this]
        {
            return juce::String("button, the Arp's smaller arrow") + (opened ? ": all fourteen (a click, Escape or a click outside closes it)" : ", dimmed: six of fourteen shown");
        });
        map.add("lane.voices", *voicesLaneSpot, [this]
        {
            return juce::String("lane, Voices · Layer ") + (voicesShown == 1 ? "B" : "A")
                   + ": Mode, Voices, Glide and Bend of that layer, under them Accent, Threshold and Slide; A | B chooses the layer";
        });
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            auto& k = *voices[i];
            map.add("closed.voices." + juce::String(voicesMcp[i]), k, [this, &k, i]
            {
                return "knob, Layer " + juce::String(voicesShown == 1 ? "B" : "A") + " " + voicesWhole[i] + " = " + k.valueText()
                       + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String())
                       + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
            });
        }
        for (auto* b : { &layerA, &layerB })
            map.add(b == &layerA ? "closed.voices.layerA" : "closed.voices.layerB", *b, [this, b]
            {
                return juce::String("switch, ") + (b == &layerA ? "A" : "B") + (b->isLit() ? ": lit, the lane shows this layer" : ": unlit (a click shows this layer)");
            });
        map.add("arp.screen", *screen, [this]
        {
            return screen->says() + (screen->pages() > 1 ? juce::String() : juce::String(" (one page)"));
        });
        map.add("chord.keys", *chordKeys, [this] { return "display, " + chordKeys->says(); });
        map.add("lane.chord", *chordLaneSpot, [] { return juce::String("lane, Chord: On or Off, Learn, the chord's keys, Chord and Strum"); });
        map.add("arp.on", onSwitch, [this]
        {
            return "switch, " + arpHeadOf(shownArp) + " " + (shownOn ? "On, filled (a click switches the arp off)" : "Off, a hollow ring (a click switches the arp on)");
        });
        map.add("arp.latch", latch, [this] { return juce::String("switch, Latch ") + (latch.isLit() ? "on, filled (a click switches it off)" : "off (a click switches it on)"); });
        map.add("arp.newPatterns", newPatterns, [this]
        {
            return juce::String("switch, New patterns ") + (newPatterns.isLit() ? "on, filled (a click switches it off)" : "off (a click switches it on)");
        });
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            const auto name = i < arpSettings.size() ? "arp." + juce::String(arpSettings[i].mcp) : juce::String(i == arpSettings.size() ? "chord.type" : "chord.strum");
            map.add(name, k, [&k]
            {
                return "knob, " + k.name + (k.lettered.isNotEmpty() ? " (printed " + k.lettered + ")" : juce::String()) + " = " + k.valueText()
                       + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String()) // WP15 bundle 6
                       + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
            });
        }
        map.add("chord.learn", learn, [this]
        {
            return juce::String("switch, Learn ") + (learn.isLit() ? "filled: listening, play a chord (a click cancels)" : "off (a click listens for a chord)");
        });
        map.add("chord.on", chordOn, [this]
        {
            const int seen = chordTypeSeen[static_cast<std::size_t>(juce::jlimit(0, 2, shownArp))];
            return "switch, " + chordHeadOf(shownArp) + " "
                   + (chordOn.isLit() ? juce::String("On, filled (a click sets Chord to Off)")
                                      : "Off, a hollow ring (a click brings back " + coolsynth::parameters::v3::chordTypeNames()[seen > 0 ? seen : 1] + ")");
        });

        readValues();
        poll();
    }

    ArpBox::~ArpBox()
    {
        for (auto& k : pool)
            map.remove(*k);
        map.remove(*arpLaneSpot);
        map.remove(*chordLaneSpot);
        map.remove(*screen);
        map.remove(*chordKeys);
        for (auto& k : voices)
            map.remove(*k);
        map.remove(*voicesLaneSpot);
        map.remove(*moreTab);
        map.remove(*lessTab);
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn, &chordOn, &layerA, &layerB })
            map.remove(*b);
        map.remove(*this);
    }

    namespace
    {
        /** The whole Arp raised (WP38), in the board's pixels: 638 by 184, its right on the playing Arp card's. */
        juce::Rectangle<float> openedOnBoard(bool pinned)
        {
            const auto card = closedLid::cardOf(closedLid::arpLane(true, pinned));
            return { card.getRight() - openedWidth, card.getY(), openedWidth, card.getHeight() };
        }
    }

    juce::Rectangle<int> ArpBox::boundsOnBoard() const
    {
        const auto arp = closedLid::arpLane(shownOn, pinnedShown);
        juce::Rectangle<float> all { arp.getX(), arp.getY(), closedLid::voicesLane(pinnedShown).getRight() - arp.getX(), arp.getHeight() };
        if (opened) // the raised Arp and its soft shadow lie over the Sounds lane and the strips beside the lanes
            all = all.getUnion(kit::softShadowArea(openedOnBoard(pinnedShown)));
        return whole(all);
    }

    juce::Point<float> ArpBox::origin() const { return boundsOnBoard().getPosition().toFloat(); }
    juce::Rectangle<float> ArpBox::arpLane() const { return closedLid::arpLane(shownOn, pinnedShown) - origin(); }
    juce::Rectangle<float> ArpBox::voicesLane() const { return closedLid::voicesLane(pinnedShown) - origin(); }
    juce::Rectangle<float> ArpBox::chordLane() const { return closedLid::chordLane(pinnedShown) - origin(); }
    juce::Rectangle<float> ArpBox::arpCard() const { return closedLid::cardOf(arpLane()); }
    juce::Rectangle<float> ArpBox::voicesCard() const { return closedLid::cardOf(voicesLane()); }
    juce::Rectangle<float> ArpBox::chordCard() const { return closedLid::cardOf(chordLane()); }
    juce::Rectangle<float> ArpBox::openedPlate() const { return opened ? openedOnBoard(pinnedShown) - origin() : juce::Rectangle<float>(); }

    juce::Rectangle<float> ArpBox::moreArea() const
    {
        if (! shownOn)
            return {};
        const auto card = arpCard(); // open, the raised card's right is the card's: the tab stays where it was
        return { card.getRight() - tabWidth, card.getY(), tabWidth, card.getHeight() };
    }

    juce::Rectangle<float> ArpBox::screenArea() const
    {
        if (opened)
        {
            const auto plate = openedPlate();
            return { plate.getX() + screenX, plate.getY() + screenY, screenW, screenH };
        }
        return { arpCard().getX() + screenX, arpCard().getY() + screenY, narrowScreenW, screenH };
    }

    void ArpBox::setPinnedShown(bool shown)
    {
        if (shown == pinnedShown)
            return;
        pinnedShown = shown;
        placeAll();
    }

    void ArpBox::setOpened(bool open)
    {
        open = open && shownOn; // only while the arp plays
        if (open == opened)
            return;
        opened = open;
        placeAll();
        if (actions.changed)
            actions.changed();
    }

    bool ArpBox::clickedOn(const juce::Component* clicked, juce::Point<int> onBoard)
    {
        if (! opened)
            return false;
        // a press on the raised Arp (its knobs, switches, screen, tab or ground) is its own; anywhere else closes it
        if (clicked != nullptr && (clicked == this || isParentOf(clicked)) && openedPlate().contains((onBoard - getPosition()).toFloat()))
            return false;
        setOpened(false);
        return true;
    }

    void ArpBox::placeAll()
    {
        if (! shownOn)
            opened = false;
        setBounds(boundsOnBoard());
        arpLaneSpot->setBounds(whole(arpLane()));
        voicesLaneSpot->setBounds(whole(voicesLane()));
        voicesSpot->setBounds(whole(voicesCard()));
        chordLaneSpot->setBounds(whole(chordLane()));
        screen->setVisible(shownOn);
        screen->setBounds(whole(screenArea()));
        chordKeys->setBounds(whole(keysArea()));
        moreTab->setVisible(shownOn);
        moreTab->setBounds(whole(growSpotOf(moreArea())));
        moreTab->setHelpText(juce::String("Arp") + dot + (opened ? juce::String("All settings (shown)") : juce::String("All settings") + dot + "8 more"));
        lessTab->setVisible(shownOn);
        lessTab->setBounds(whole(shrinkSpotOf(moreArea())));
        lessTab->setHelpText(juce::String("Arp") + dot + (opened ? juce::String("Fewer settings (Esc)") : juce::String("six settings (fewest)")));
        const auto card = arpCard(), plate = openedPlate();
        const auto boxAt = [](juce::Point<float> centre) { return whole(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize)); };
        for (int i = 0; i < arpKnobCount; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            const int place = arpSettings[static_cast<std::size_t>(i)].place, narrow = narrowPlaceOf(i);
            const bool shown = shownOn && (opened || narrow >= 0);
            if (opened)
                k.setBounds(boxAt({ plate.getX() + knobX0 + pitch * static_cast<float>(place % perRow), plate.getY() + (place < perRow ? row1 : row2) }));
            else if (narrow >= 0)
                k.setBounds(boxAt({ card.getX() + narrowKnobX0 + pitch * static_cast<float>(narrow % narrowPerRow),
                                    card.getY() + (narrow < narrowPerRow ? row1 : row2) }));
            k.ground = opened ? Knob::Ground::floating : Knob::Ground::plate; // the dashed track's gaps on the raised card's ground
            k.setVisible(shown);
        }
        // Chord and Strum 54 apart about the card's middle (74.5; WP36: the cards' pitch): on whole pixels, 47 and 101
        const auto chord = chordCard();
        const float middle = std::floor(chord.getWidth() * 0.5f);
        for (int i = 0; i < chordKnobCount; ++i)
            pool[static_cast<std::size_t>(arpKnobCount + i)]->setBounds(boxAt({ chord.getX() + middle + (i == 0 ? -27.0f : 27.0f), chord.getY() + chordKnobY }));
        const auto voicesArea = voicesCard();
        for (std::size_t i = 0; i < voices.size(); ++i)
            voices[i]->setBounds(boxAt({ voicesArea.getX() + voicesKnobX0 + pitch * static_cast<float>(i % 4), voicesArea.getY() + (i < 4 ? row1 : row2) }));
        layOutHead();
        if (actions.lanesMoved)
            actions.lanesMoved(shownOn);
        remake();
    }

    void ArpBox::bindVoices()
    {
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            auto& k = *voices[i];
            auto* p = synth.getValueTreeState().getParameter(voicesIdOf(static_cast<int>(i), voicesShown));
            k.steps = p != nullptr ? stopsOf(*p) : 0; // Mode over its five, Voices and Bend whole numbers, Glide smooth
            k.bandFrom = 0.0f;
            k.band = skin().colours.amp; // the master's colour, white on Ice
            k.bind(p);
            k.setTitle(juce::String("Layer ") + (voicesShown == 1 ? "B" : "A") + " " + voicesWhole[i]);
            k.setHelpText(k.hint());
        }
        layerA.refresh();
        layerB.refresh();
        voicesSpot->setHelpText(juce::String("Voices") + dot + "Layer " + (voicesShown == 1 ? "B" : "A") + dot + "A | B: the layer shown");
    }

    std::vector<Knob*> ArpBox::voicesKnobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : voices)
            all.push_back(k.get());
        return all;
    }

    juce::Rectangle<float> ArpBox::keysArea() const
    {
        const auto card = chordCard();
        return { card.getX() + keysX, card.getY() + keysY, card.getWidth() - 2.0f * keysX, keysH };
    }

    bool ArpBox::hitTest(int x, int y)
    {
        const juce::Point<float> at { static_cast<float>(x), static_cast<float>(y) };
        return arpLane().contains(at) || voicesLane().contains(at) || chordLane().contains(at) || openedPlate().contains(at);
    }

    std::vector<Knob*> ArpBox::knobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : pool)
            all.push_back(k.get());
        return all;
    }

    juce::RangedAudioParameter* ArpBox::chordSetting(const juce::String& field) const
    {
        // the sound's chord, or with a layer's Own arp on that layer's (D380)
        const auto id = shownArp == ids::soundArp ? pv::soundChordParameterId(field)
                                                  : pv::chordParameterId(shownArp == 1 ? pv::Part::b : pv::Part::a, field);
        return synth.getValueTreeState().getParameter(id);
    }

    int ArpBox::chordTypeNow() const
    {
        auto* p = chordSetting("type");
        return p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : 0;
    }

    void ArpBox::switchChord()
    {
        // 0.13.2 (D566): panel behaviour over the chord's type, no setting of its own: Off sets it to Off; On brings back
        // the type last seen on this arp in this session, else the first after Off. One undo step, named as the host
        // names the setting
        auto* p = chordSetting("type");
        if (p == nullptr)
            return;
        auto& seen = chordTypeSeen[static_cast<std::size_t>(juce::jlimit(0, 2, shownArp))];
        const int now = chordTypeNow();
        if (now != 0)
            seen = now;
        const int to = now != 0 ? 0 : seen > 0 ? seen : 1;
        synth.performUndoableEdit(p->getName(64), [p, value = p->convertTo0to1(static_cast<float>(to))]
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(value);
            p->endChangeGesture();
        });
    }

    juce::String ArpBox::knobPlace(int index) const
    {
        // the place as printed, then the setting by its whole name; the place alone where it is the setting's own name
        if (index < arpKnobCount)
            return arpHeadOf(shownArp) + dot + arpSettings[static_cast<std::size_t>(index)].name;
        return index == arpKnobCount ? chordHeadOf(shownArp) : chordHeadOf(shownArp) + dot + "Strum";
    }

    void ArpBox::bindKnobs()
    {
        shownArp = arpInView(synth);
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            auto* p = i < arpSettings.size() ? arpParameter(synth, shownArp, arpSettings[i].id)
                                             : chordSetting(i == arpSettings.size() ? "type" : "strum");
            k.steps = p != nullptr ? stopsOf(*p) : 0;
            k.bandFrom = p != nullptr ? bandFromOf(*p) : 0.0f;
            k.band = skin().colours.lfo; // WP30: the Arp and the Chord in the LFOs' colour
            k.bind(p);
            k.setTitle(k.name);
            k.setHelpText(k.hint());
        }
    }

    void ArpBox::layOutHead()
    {
        // The Arp card's head (WP30): On or Off, Latch, New patterns from the card's x 9, 6 apart, 20 high at its y 3;
        // whose arp it is at its right, 9 in. The Chord card's: Learn ending 9 in from its right.
        // WP38: on the raised card while the whole Arp is open; Latch and New patterns only while the arp plays
        const auto card = opened ? openedPlate() : arpCard();
        float x = card.getX() + headLeft;
        const auto place = [&x, &card](CapButton& b)
        {
            const juce::Rectangle<float> r { x, card.getY() + headTop, capWidth(b.text()), headHeight };
            x = r.getRight() + headGap;
            b.setBounds(whole(r));
            return r;
        };
        onSwitch.setText(shownOn ? "On" : "Off");
        // its width the wider word's, "Off", so Latch and New patterns never move (WP30: capW('Off', true))
        onArea = { x, card.getY() + headTop, capWidth("Off"), headHeight };
        onSwitch.setBounds(whole(onArea));
        x = onArea.getRight() + headGap;
        latchArea = place(latch);
        newPatternsArea = place(newPatterns);
        latch.setVisible(shownOn);
        newPatterns.setVisible(shownOn);
        whoRight = card.getRight() - tabWidth - headLeft; // before the side tab
        const auto chord = chordCard();
        const float learnWidth = capWidth(learn.text());
        learnArea = { chord.getRight() - headLeft - learnWidth, chord.getY() + headTop, learnWidth, headHeight };
        learn.setBounds(whole(learnArea));
        // 0.13.2 (D566): the Chord's On switch as the Arp's, at the head's left, 9 in, "Off" wide so it never moves
        chordOnArea = { chord.getX() + headLeft, chord.getY() + headTop, capWidth("Off"), headHeight };
        chordOn.setBounds(whole(chordOnArea));
        arpSpot->setBounds(whole(card));
        // the Voices card's A | B at its head's right, 9 in, the two caps side by side as one switch
        const auto vc = voicesCard();
        const float bw = CapButton::plainWidth("B"), aw = CapButton::plainWidth("A");
        layerBArea = { vc.getRight() - headLeft - bw, vc.getY() + headTop, bw, headHeight };
        layerAArea = { layerBArea.getX() - aw, vc.getY() + headTop, aw, headHeight };
        layerA.setBounds(whole(layerAArea));
        layerB.setBounds(whole(layerBArea));
        showSwitchWords();
    }

    void ArpBox::showSwitchWords()
    {
        // WP11's lines, each set only when it changed
        const auto set = [](juce::Component& c, const juce::String& words)
        {
            if (c.getHelpText() != words)
                c.setHelpText(words);
        };
        const auto head = arpHeadOf(shownArp);
        set(onSwitch, head + ": " + switchTail(isOn(arpParameter(synth, shownArp, ids::arpEnabled))));
        set(latch, head + dot + "Latch: " + switchTail(isOn(arpParameter(synth, shownArp, ids::arpLatch))));
        set(newPatterns, head + dot + "New Patterns: " + switchTail(isOn(arpParameter(synth, shownArp, ids::arpNewPatterns))));
        set(*arpSpot, shownArp == ids::soundArp ? head + dot + "sets both layers" : head);
        set(learn, chordHeadOf(shownArp) + dot + "Learn: " + (isOn(chordSetting("learn")) ? "play a chord" + dot + "click: cancel" : "off" + dot + "click: on"));
        set(chordOn, chordHeadOf(shownArp) + ": " + switchTail(chordTypeNow() != 0));
    }

    void ArpBox::lookAgain()
    {
        // the theme's colour; another arp in view (a layer's Own arp, the layer tab last in view)
        for (auto& k : pool)
            k->band = skin().colours.lfo;
        for (auto& k : voices)
            k->band = skin().colours.amp;
        if (arpInView(synth) != shownArp)
        {
            bindKnobs();
            shownOn = arpIsOn(synth, shownArp);
            placeAll();
        }
        readValues();
        poll();
    }

    void ArpBox::showPattern()
    {
        screen->showSettings(arppattern::fromParameters(synth.getValueTreeState(), shownArp), arpIsOn(synth, shownArp));
        // the Chord's keys: the chord as set (WP30 bundle 4)
        const auto plain = [this](const juce::String& field)
        {
            auto* p = chordSetting(field);
            return p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : 0;
        };
        std::array<int, 5> learned {};
        for (int i = 0; i < 5; ++i)
            learned[static_cast<std::size_t>(i)] = plain("n" + juce::String(i + 1));
        chordKeys->showChord(plain("type"), learned);
    }

    void ArpBox::readValues()
    {
        showPattern();
        bool idleMoved = false;
        std::vector<Knob*> all = knobs();
        for (auto* k : voicesKnobs())
            all.push_back(k);
        for (auto* k : all)
        {
            if (k->refresh())
                k->setHelpText(k->hint());
            idleMoved = k->takeIdleChange() || idleMoved;
        }
        if (idleMoved)
            remake(); // an idle knob's still part is pale (D404)
    }

    void ArpBox::poll()
    {
        // Own arp switched, or another layer tab last in view: the lanes edit that arp now, their heads say so
        if (arpInView(synth) != shownArp)
        {
            bindKnobs();
            shownOn = arpIsOn(synth, shownArp);
            placeAll();
            readValues();
        }
        else if (arpIsOn(synth, shownArp) != shownOn)
        {
            // WP38: on or off (a click, a load, the host): the Arp lane's width, the knobs in view, the Sounds lane, in
            // this one pass before the next paint; switched off, the open Arp closes
            shownOn = ! shownOn;
            placeAll();
        }
        // WP38: another layer tab in view: the Voices lane shows that layer (A | B chooses one without the tab)
        if (const int tab = juce::jlimit(0, 1, model.loadLayer()); tab != seenTabLayer)
        {
            seenTabLayer = tab;
            if (voicesShown != tab)
            {
                voicesShown = tab;
                bindVoices();
                remake();
            }
        }
        bool moved = false;
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn, &chordOn, &layerA, &layerB })
            moved = b->refresh() || moved;
        // the Chord's switch: its word follows its state; the type other than Off seen last on this arp is what On
        // brings back (a turn of the Chord knob to Off keeps it too)
        chordOn.setText(chordOn.isLit() ? "On" : "Off");
        if (const int type = chordTypeNow(); type != 0)
            chordTypeSeen[static_cast<std::size_t>(juce::jlimit(0, 2, shownArp))] = type;
        if (moved)
            remake(); // a switch's fill and dot are in the kept image
        showSwitchWords();
        showPattern();
    }

    void ArpBox::paintKnob(juce::Graphics& g, const Knob& k) const
    {
        // a knob's still part and its name under it, pale while it does nothing (D404, D483: the knob at 40 %, its name
        // at full strength in the dim ink)
        const auto& p = skin().colours;
        const auto at = k.getBounds().toFloat();
        const bool idle = k.hasSetting() && k.idle();
        if (idle)
            g.beginTransparencyLayer(Knob::idleOpacity);
        kit::drawKnobStill(g, skin(), at.getPosition() + k.centre(), k.look());
        if (idle)
            g.endTransparencyLayer();
        kit::wordInk(g, idle ? p.dim : p.ink);
        g.setFont(Knob::nameFont());
        const auto& shownName = k.lettered.isNotEmpty() ? k.lettered : k.name;
        kit::shapedText(g, shownName, (k.nameArea() + at.getPosition()).expanded(20.0f, 0.0f), juce::Justification::centred, false);
    }

    void ArpBox::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        // the lanes (WP29's lane in the neutral tint, WP30), their upright labels (the Arp and Chord in the LFOs' colour,
        // the Voices lane in the master's, WP38), their cards
        // 0.18.4: the Arp's and the Chord's strips grey while they are off, as the designer's page has them (the open
        // lid's lanes' grey, WP37)
        const auto voicesLabel = juce::String("Voices") + dot + "Layer " + (voicesShown == 1 ? "B" : "A");
        using Lane = std::tuple<juce::Rectangle<float>, juce::String, juce::Colour, juce::Colour, bool>;
        for (const auto& [lane, label, tab, words, off] : { Lane { arpLane(), letteredHead(arpHeadOf(shownArp)), p.lfo, p.lfo, ! shownOn },
                                                            Lane { voicesLane(), voicesLabel, p.amp, p.dim, false },
                                                            Lane { chordLane(), letteredHead(chordHeadOf(shownArp)), p.lfo, p.lfo, ! chordOn.isLit() } })
        {
            paintLane(g, lane, closedLid::corner, p.laneAmp); // WP42: the designer's 10
            kit::noteDrawn("lane", lane);
            Rack::paintLaneLabel(g, skin(), label, closedLid::labelOf(lane), tab, words, true, off); // WP42: his strip, joined
        }
        kit::drawPlate(g, skin(), arpCard(), false);
        kit::drawPlate(g, skin(), voicesCard(), false);
        kit::drawPlate(g, skin(), chordCard(), false);
        const auto small = type::silk();

        // the Arp card's head: its switches, whose arp it is at the right where it fits (WP38: Off alone while off)
        const auto paintHead = [&]
        {
            onSwitch.paintStill(g, onArea);
            if (! shownOn)
                return;
            latch.paintStill(g, latchArea);
            newPatterns.paintStill(g, newPatternsArea);
            const auto who = whoseArp(shownArp);
            if (const float whoX = whoRight - widthOf(small, who); whoX >= newPatternsArea.getRight() + headGap)
                letterCaps(g, small, p.dim, who, whoX, onArea.getCentreY());
        };
        if (! opened)
        {
            paintHead();
            if (shownOn)
            {
                kit::noteDrawn("screen", screenArea());
                g.setColour(p.well);
                g.fillRoundedRectangle(screenArea(), 4.0f);
                paintArpTab(g, skin(), moreArea(), false);
            }
            for (int i = 0; i < arpKnobCount; ++i)
                if (const auto& k = *pool[static_cast<std::size_t>(i)]; k.isVisible())
                    paintKnob(g, k);
        }

        // the Voices card (WP38): "Voices" and A | B in its head, the four knobs
        const auto vc = voicesCard();
        letter(g, kit::cssFont(kit::Face::labelBold, 12.0f, 0.0f), p.ink, "Voices", vc.getX() + headLeft, layerAArea.getCentreY());
        layerA.paintStill(g, layerAArea);
        layerB.paintStill(g, layerBArea);
        for (const auto& k : voices)
            paintKnob(g, *k);

        // the Chord card: On (0.13.2), Learn, the keys' well, Chord and Strum; whose chord it is on a layer's own arp in
        // its lane's label, "Chord · Layer A", as the Arp's (the head's left is the switch's since 0.13.2)
        chordOn.paintStill(g, chordOnArea);
        learn.paintStill(g, learnArea);
        kit::noteDrawn("screen", keysArea());
        g.setColour(p.well);
        g.fillRoundedRectangle(keysArea(), 4.0f);
        for (int i = 0; i < chordKnobCount; ++i)
            paintKnob(g, *pool[static_cast<std::size_t>(arpKnobCount + i)]);

        // WP38: the whole Arp raised over the lanes, as the rack's opened card: its soft shadow, the menus' ground, the
        // side tab at its right, a 1 px edge round it; its head, the screen's well and the fourteen knobs
        if (opened)
        {
            const auto plate = openedPlate();
            kit::drawSoftShadow(g, skin(), plate, 6.0f);
            kit::noteDrawn("plate", plate, "arp opened");
            g.setColour(p.floatGround);
            g.fillRoundedRectangle(plate, 6.0f);
            paintArpTab(g, skin(), moreArea(), true);
            kit::drawRaisedEdge(g, skin(), plate, 6.0f);
            paintHead();
            kit::noteDrawn("screen", screenArea());
            g.setColour(p.well);
            g.fillRoundedRectangle(screenArea(), 4.0f);
            for (int i = 0; i < arpKnobCount; ++i)
                paintKnob(g, *pool[static_cast<std::size_t>(i)]);
        }
    }

    juce::String ArpBox::says() const
    {
        // "Arp (the sound's, sets both layers), in view with six: On, Latch off, New patterns off, Rate 1/16, …; Chord:
        // Chord Off, Strum 0.0 ms, Learn off"
        juce::StringArray arp;
        arp.add(shownOn ? "On" : "Off");
        if (shownOn)
        {
            arp.add(juce::String("Latch ") + (latch.isLit() ? "on" : "off"));
            arp.add(juce::String("New patterns ") + (newPatterns.isLit() ? "on" : "off"));
        }
        const auto knobWords = [](const Knob& k)
        {
            return k.name + " " + k.valueText() + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
        };
        for (int i = 0; i < arpKnobCount; ++i)
            if (const auto& k = *pool[static_cast<std::size_t>(i)]; k.isVisible())
                arp.add(knobWords(k));
        juce::StringArray chord;
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount)]));
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount + 1)]));
        chord.add(juce::String("Learn ") + (learn.isLit() ? "lit, listening for a chord" : "off"));
        const auto size = ! shownOn ? juce::String("narrow (the arp off: its card only the Off switch)")
                          : opened  ? juce::String("open (all 14 settings raised over the lanes; the smaller arrow, Escape or a click outside closes it)")
                                    : juce::String("in view with six (the bigger arrow, closed.arp.grow, opens all 14)");
        return arpHeadOf(shownArp) + (shownArp == ids::soundArp ? " (the sound's arp, sets both layers), " : " (the layer's own arp), ") + size + ": "
               + arp.joinIntoString(", ") + (shownOn ? "; the " + screen->says() : juce::String()) + "; " + chordHeadOf(shownArp) + ": " + chord.joinIntoString(", ");
    }

    juce::String ArpBox::voicesSays() const
    {
        // "Layer A (the tab last in view; A | B: A lit): Mode Poly, Voices 16, Glide 0.0 ms, Bend 2"
        juce::StringArray four;
        for (const auto& k : voices)
            four.add(k->name + " " + k->valueText() + (k->idle() ? " (idle: " + k->idleWords() + ")" : juce::String()));
        return juce::String("Layer ") + (voicesShown == 1 ? "B" : "A") + (voicesShown == seenTabLayer ? " (the layer tab last in view)" : " (chosen with A | B)")
               + ": " + four.joinIntoString(", ");
    }

    void ArpBox::showLive(const coolsynth::synth::v3::LiveFrame& frame)
    {
        // Whose arp: a layer's own its layer's record; the sound's arp plays in both layers' parts alike, so the layer
        // tab last in view's, or the other's while only it holds notes (a sound with one layer used). The Chord's keys
        // are not fed: WP30 draws them from the chord type on C, not from the notes played.
        if (shownArp == 0 || shownArp == 1)
            followed = shownArp;
        else
        {
            const int inView = juce::jlimit(0, 1, synth.getInterfaceModel().loadLayer());
            const auto holds = [&frame](int layer) { const auto& a = frame.arps[static_cast<std::size_t>(layer)]; return a.on != 0 && a.noteCount > 0; };
            followed = ! holds(inView) && holds(1 - inView) ? 1 - inView : inView;
        }
        const auto& arp = frame.arps[static_cast<std::size_t>(followed)];
        std::vector<int> notes;
        if (arp.on != 0)
            for (int i = 0; i < juce::jlimit(0, coolsynth::synth::v3::liveArpNotes, static_cast<int>(arp.noteCount)); ++i)
                notes.push_back(arp.notes[static_cast<std::size_t>(i)]);
        fedLive = true;
        screen->follow(std::move(notes), arp.on != 0 ? static_cast<int>(arp.steps) : 0, arp.on != 0 ? static_cast<int>(arp.euclidStep) : -1);
    }

    void ArpBox::restLive()
    {
        if (! fedLive) // once, as the records stop: what a test or the MCP set by hand stays
            return;
        fedLive = false;
        screen->follow({}, 0, -1);
    }
}
