#include "plugin/panel/ArpBox.h"

#include <cmath>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Rack.h"
#include "synth/v3/LiveTap.h"

/*
    Layout (WP30 "The measures", docs/design/mockups/coolsynth-redesign-r2.html arpCard and chordCard), in the
    section's own coordinates: the section from the Arp lane's left (435: the drawing's 427, moved with the Macros button JUCE's text places) to the right line (1264), the lanes' top (172)
    to their foot (364). The Arp lane 652 wide, its card 24 in and 624 wide; its head's switches 20 high at the card's
    y 3 from its x 9, 6 apart, whose arp it is at the right 9 in; the pattern screen 244 by 141 at (9, 35); the knobs
    from x 279 at the cards' 54 pitch (WP36; 281 at WP29's 52), seven a row, their lines at the card's y 58 and 130 (row 1 on WP29's card knob line).
    The Chord lane under the two buttons, from y 34 (the board's 206), its card 141 by 150 (the drawing's 149): Learn at the right of its
    head, the keys at (9, 32), Chord and Strum 52 apart about the card's middle on the line y 96.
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
        constexpr float headTop = 3.0f, headHeight = 20.0f, headGap = 6.0f, headLeft = 9.0f;
        constexpr float screenX = 9.0f, screenY = 35.0f, screenW = 244.0f, screenH = 141.0f;
        constexpr float knobX0 = 279.0f, pitch = 54.0f, row1 = 58.0f, row2 = 130.0f; // WP36: the cards' 54 pitch, from 279 so the seventh ring (19.4) ends inside the 624 card
        constexpr int perRow = 7;
        constexpr float keysX = 9.0f, keysY = 32.0f, keysH = 38.0f, chordKnobY = 96.0f;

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

    ArpBox::ArpBox(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          onSwitch(skin(), repaints(), "Off", false),
          latch(skin(), repaints(), "Latch", false),
          newPatterns(skin(), repaints(), "New patterns", false),
          learn(skin(), repaints(), "Learn", false)
    {
        // it lies over the lanes' ground, the list's section; only its lanes are its own
        makeSeeThrough();
        arpLaneSpot = std::make_unique<Spot>(false);
        chordLaneSpot = std::make_unique<Spot>(false);
        arpSpot = std::make_unique<Spot>(true);
        addAndMakeVisible(*arpLaneSpot);
        addAndMakeVisible(*chordLaneSpot);
        addAndMakeVisible(*arpSpot); // under the knobs and caps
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
        // WP12: switches for the screen reader, the On/Off cap spoken as "Arp"
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn })
        {
            b->kind = CapButton::Kind::toggle;
            b->switchDot = true; // WP30's switch: filled with a dot on, a hollow ring off
            b->refresh();
            addAndMakeVisible(*b);
        }
        onSwitch.speakAs("Arp");
        newPatterns.speakAs("New Patterns");
        learn.speakAs("Chord learn");

        const auto arpCardArea = arpCard(), chordCardArea = chordCard();
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true; // D404: pale while the arp is off, Pulses to Rotation while Rhythm is Straight
            const int at = static_cast<int>(i);
            juce::Point<float> centre;
            if (at < arpKnobCount)
            {
                const int place = arpSettings[i].place;
                centre = { arpCardArea.getX() + knobX0 + pitch * static_cast<float>(place % perRow), arpCardArea.getY() + (place < perRow ? row1 : row2) };
                knob->name = arpSettings[i].name;
                knob->lettered = arpSettings[i].lettered;
                // WP30: a value over 8 letters printed short under the knob; the hint line keeps the whole word
                knob->shortValues.set("As Played", "Played");
                knob->shortValues.set("Random Walk", "Rnd walk");
                knob->shortValues.set("Euclidean", "Euclid");
            }
            else
            {
                // Chord and Strum 54 apart about the card's middle (74.5; WP36: the cards' pitch): on whole pixels, 47 and 101
                const float middle = std::floor(chordCardArea.getWidth() * 0.5f);
                centre = { chordCardArea.getX() + middle + (at == arpKnobCount ? -27.0f : 27.0f), chordCardArea.getY() + chordKnobY };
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
            knob->setBounds(whole(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize)));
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

        bindKnobs();
        shownOn = arpIsOn(synth, shownArp);
        setBounds(boundsOnBoard());
        arpLaneSpot->setBounds(whole(arpLane()));
        chordLaneSpot->setBounds(whole(chordLane()));
        screen->setBounds(whole(screenArea()));
        chordKeys->setBounds(whole(keysArea()));
        layOutHead();

        map.add("arpBox", *this, [] { return juce::String("the Arp and Chord lanes, always open"); });
        map.add("lane.arp", *arpLaneSpot, [this]
        {
            return "lane, " + letteredHead(arpHeadOf(shownArp)) + " (" + whoseArp(shownArp) + "): its switches, the pattern screen and fourteen knobs in two rows of seven";
        });
        map.add("arp.screen", *screen, [this]
        {
            return screen->says() + (screen->pages() > 1 ? juce::String() : juce::String(" (one page)"));
        });
        map.add("chord.keys", *chordKeys, [this] { return "display, " + chordKeys->says(); });
        map.add("lane.chord", *chordLaneSpot, [] { return juce::String("lane, Chord: Learn, the chord's keys, Chord and Strum"); });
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
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn })
            map.remove(*b);
        map.remove(*this);
    }

    juce::Rectangle<int> ArpBox::boundsOnBoard() const
    {
        const auto arp = closedLid::arpLane();
        return whole({ arp.getX(), arp.getY(), closedLid::right - arp.getX(), arp.getHeight() });
    }

    juce::Rectangle<float> ArpBox::arpLane() const { return closedLid::arpLane() - boundsOnBoard().getPosition().toFloat(); }
    juce::Rectangle<float> ArpBox::chordLane() const { return closedLid::chordLane() - boundsOnBoard().getPosition().toFloat(); }
    juce::Rectangle<float> ArpBox::arpCard() const { return closedLid::cardOf(arpLane()); }
    juce::Rectangle<float> ArpBox::chordCard() const { return closedLid::cardOf(chordLane()); }
    juce::Rectangle<float> ArpBox::screenArea() const { return { arpCard().getX() + screenX, arpCard().getY() + screenY, screenW, screenH }; }

    juce::Rectangle<float> ArpBox::keysArea() const
    {
        const auto card = chordCard();
        return { card.getX() + keysX, card.getY() + keysY, card.getWidth() - 2.0f * keysX, keysH };
    }

    bool ArpBox::hitTest(int x, int y)
    {
        const juce::Point<float> at { static_cast<float>(x), static_cast<float>(y) };
        return arpLane().contains(at) || chordLane().contains(at);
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
        const auto card = arpCard();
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
        whoRight = card.getRight() - headLeft;
        const auto chord = chordCard();
        const float learnWidth = capWidth(learn.text());
        learnArea = { chord.getRight() - headLeft - learnWidth, chord.getY() + headTop, learnWidth, headHeight };
        learn.setBounds(whole(learnArea));
        arpSpot->setBounds(whole(card));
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
    }

    void ArpBox::lookAgain()
    {
        // the theme's colour; another arp in view (a layer's Own arp, the layer tab last in view)
        for (auto& k : pool)
            k->band = skin().colours.lfo;
        if (arpInView(synth) != shownArp)
        {
            bindKnobs();
            shownOn = arpIsOn(synth, shownArp);
            layOutHead();
            remake();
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
        for (auto& k : pool)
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
            layOutHead();
            remake();
            readValues();
        }
        else if (arpIsOn(synth, shownArp) != shownOn)
        {
            // "On" and "Off": its words in the kept image
            shownOn = ! shownOn;
            layOutHead();
            remake();
        }
        bool moved = false;
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn })
            moved = b->refresh() || moved;
        if (moved)
            remake(); // a switch's fill and dot are in the kept image
        showSwitchWords();
        showPattern();
    }

    void ArpBox::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        // the lanes (WP29's lane in the neutral tint, WP30), their upright labels in the LFOs' colour, their cards
        for (const auto& [lane, label] : { std::pair<juce::Rectangle<float>, juce::String> { arpLane(), letteredHead(arpHeadOf(shownArp)) },
                                           std::pair<juce::Rectangle<float>, juce::String> { chordLane(), juce::String("Chord") } })
        {
            g.setColour(p.laneAmp);
            g.fillRoundedRectangle(lane, 8.0f);
            kit::noteDrawn("lane", lane);
            Rack::paintLaneLabel(g, skin(), label, closedLid::labelOf(lane), p.lfo, p.lfo);
        }
        kit::drawPlate(g, skin(), arpCard(), false);
        kit::drawPlate(g, skin(), chordCard(), false);

        // the Arp card's head: its switches, whose arp it is at the right
        onSwitch.paintStill(g, onArea);
        latch.paintStill(g, latchArea);
        newPatterns.paintStill(g, newPatternsArea);
        const auto small = type::silk();
        const auto who = whoseArp(shownArp);
        letterCaps(g, small, p.dim, who, whoRight - widthOf(small, who), onArea.getCentreY());
        learn.paintStill(g, learnArea);
        if (shownArp != ids::soundArp) // the Chord card's head: whose chord it is, on a layer's own arp
            letterCaps(g, small, p.dim, juce::String("Layer ") + (shownArp == 1 ? "B" : "A"), chordCard().getX() + headLeft, learnArea.getCentreY());

        // the pattern screen's and the keys' wells (their drawings over them: ArpScreen, and WP30 bundle 4's keys)
        kit::noteDrawn("screen", screenArea());
        g.setColour(p.well);
        g.fillRoundedRectangle(screenArea(), 4.0f);
        kit::noteDrawn("screen", keysArea());
        g.fillRoundedRectangle(keysArea(), 4.0f);

        // each knob's still part and its name under it, pale while it does nothing (D404)
        for (const auto& k : pool)
        {
            const auto at = k->getBounds().toFloat();
            // idle (D404, D483): the knob at 40 %, its name at full strength in the dim ink
            const bool idle = k->hasSetting() && k->idle();
            if (idle)
                g.beginTransparencyLayer(Knob::idleOpacity);
            kit::drawKnobStill(g, skin(), at.getPosition() + k->centre(), k->look());
            if (idle)
                g.endTransparencyLayer();
            kit::wordInk(g, idle ? p.dim : p.ink);
            g.setFont(Knob::nameFont());
            const auto& shownName = k->lettered.isNotEmpty() ? k->lettered : k->name;
            kit::shapedText(g, shownName, (k->nameArea() + at.getPosition()).expanded(20.0f, 0.0f), juce::Justification::centred, false);
        }
    }

    juce::String ArpBox::says() const
    {
        // "Arp (the sound's, sets both layers): On, Latch off, New patterns off, Rate 1/16, …; Chord: Chord Off, Strum
        // 0.0 ms, Learn off"
        juce::StringArray arp;
        arp.add(shownOn ? "On" : "Off");
        arp.add(juce::String("Latch ") + (latch.isLit() ? "on" : "off"));
        arp.add(juce::String("New patterns ") + (newPatterns.isLit() ? "on" : "off"));
        const auto knobWords = [](const Knob& k)
        {
            return k.name + " " + k.valueText() + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
        };
        for (int i = 0; i < arpKnobCount; ++i)
            arp.add(knobWords(*pool[static_cast<std::size_t>(i)]));
        juce::StringArray chord;
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount)]));
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount + 1)]));
        chord.add(juce::String("Learn ") + (learn.isLit() ? "lit, listening for a chord" : "off"));
        return arpHeadOf(shownArp) + (shownArp == ids::soundArp ? " (the sound's arp, sets both layers): " : " (the layer's own arp): ")
               + arp.joinIntoString(", ") + "; the " + screen->says() + "; " + chordHeadOf(shownArp) + ": " + chord.joinIntoString(", ");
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
