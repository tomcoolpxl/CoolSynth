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
    Layout (WP30 "The measures", docs/design/mockups/coolsynth-redesign-r2.html arpCard and chordCard; 0.25.0, D604: the
    Play view's lanes across the panel, ClosedLid.h), in the section's own coordinates: the section from the left line
    (20) to the right one (1260), the lanes' top to their foot. The Arp lane 786 wide (20 to 806), its card 24 in and 756
    wide: its head's switches 20 high at the card's y 4 from its x 8, 6 apart (On, Latch, New patterns, Own arp), whose
    arp it is at the right 8 in; the pattern screen 244 by 141 at (9, 35); the fourteen knobs from x 279 at the cards' 54
    pitch, seven a row, their lines at the card's y 58 and 130; all of it pale while the arp is off. The Chord lane 190
    wide (816 to 1006): On at the left of its head as the Arp's (0.13.2), Learn at its right, the keys at (9, 32), Chord
    and Strum 54 apart about the card's middle on the Arp's lower knob line. The Voices lane 244 wide (1016 to 1260), its
    card 214 wide: "Voices" and the A | B switch in its head, Mode, Voices, Glide and Bend 54 apart from the card's x 27
    on the upper knob line, Accent, Threshold and Slide on the lower.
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
        // the Voices card's four from 27 (D604: the narrow Arp, its side tab and the raised whole Arp went; the lane
        // holds all fourteen)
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
          learn(skin(), repaints(), "Learn", false),
          ownArp(skin(), repaints(), "Own arp", false),
          chordOn(skin(), repaints(), "Off", false),
          layerA(skin(), repaints(), "A", false),
          layerB(skin(), repaints(), "B", false)
    {
        // it lies over the editor's section's ground; only its lanes are its own
        makeSeeThrough();
        lanesTop = closedLid::lanesTop;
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
        // D604: Own arp (WP34, q5 A), the layer tab last in view's switch, from the editor's row to the Arp's head
        ownArp.lit = [this] { return ownArpOn(); };
        ownArp.onClick = [this, clicked] { switchOwnArp(); clicked(); };
        // WP12: switches for the screen reader, the On/Off cap spoken as "Arp" (the Chord's as "Chord")
        for (auto* b : { &onSwitch, &latch, &newPatterns, &ownArp, &learn, &chordOn })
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
            return juce::String("the Play view's Arp, Chord and Voices lanes; the Arp ") + (shownOn ? "on" : "off, its knobs pale");
        });
        map.add("lane.arp", *arpLaneSpot, [this]
        {
            return "lane, " + letteredHead(arpHeadOf(shownArp)) + " (" + whoseArp(shownArp) + "): its switches (On, Latch, New patterns, "
                   "Own arp), the pattern screen and all fourteen knobs in two rows of seven" + (shownOn ? juce::String() : juce::String(", pale: the arp is off"));
        });
        map.add("tab.ownArp", ownArp, [this]
        {
            return juce::String("switch, Own arp ") + (ownArpOn() ? "on" : "off") + " (Layer " + (juce::jlimit(0, 1, model.loadLayer()) == 1 ? "B" : "A")
                   + "'s own arp and chord; off: the sound's; a click switches it)";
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
        for (auto* b : { &onSwitch, &latch, &newPatterns, &ownArp, &learn, &chordOn, &layerA, &layerB })
            map.remove(*b);
        map.remove(*this);
    }

    juce::Rectangle<int> ArpBox::boundsOnBoard() const
    {
        return whole({ closedLid::left, lanesTop, closedLid::right - closedLid::left, closedLid::laneHeight });
    }

    void ArpBox::setLanesTop(int top)
    {
        if (static_cast<float>(top) == lanesTop && getBounds() == boundsOnBoard())
            return;
        lanesTop = static_cast<float>(top);
        placeAll();
    }

    juce::Point<float> ArpBox::origin() const { return boundsOnBoard().getPosition().toFloat(); }
    juce::Rectangle<float> ArpBox::arpLane() const { return closedLid::arpLane(lanesTop) - origin(); }
    juce::Rectangle<float> ArpBox::voicesLane() const { return closedLid::voicesLane(lanesTop) - origin(); }
    juce::Rectangle<float> ArpBox::chordLane() const { return closedLid::chordLane(lanesTop) - origin(); }
    juce::Rectangle<float> ArpBox::arpCard() const { return closedLid::cardOf(arpLane()); }
    juce::Rectangle<float> ArpBox::voicesCard() const { return closedLid::cardOf(voicesLane()); }
    juce::Rectangle<float> ArpBox::chordCard() const { return closedLid::cardOf(chordLane()); }

    juce::Rectangle<float> ArpBox::screenArea() const
    {
        return { arpCard().getX() + screenX, arpCard().getY() + screenY, screenW, screenH };
    }

    bool ArpBox::ownArpOn() const
    {
        const auto* own = synth.getValueTreeState().getRawParameterValue(ids::ownArpOf(juce::jlimit(0, 1, model.loadLayer())));
        return own != nullptr && own->load() >= 0.5f;
    }

    void ArpBox::switchOwnArp()
    {
        // the layer tab last in view's (D404), as the editor's row had it, one undo step named "Own arp"
        if (auto* own = synth.getValueTreeState().getParameter(ids::ownArpOf(juce::jlimit(0, 1, model.loadLayer()))); own != nullptr)
            synth.performUndoableEdit("Own arp", [own, on = own->getValue() < 0.5f]
            {
                own->beginChangeGesture();
                own->setValueNotifyingHost(on ? 1.0f : 0.0f);
                own->endChangeGesture();
            });
        ownArpWords();
        remake(); // its fill and dot are in the kept image
    }

    void ArpBox::ownArpWords()
    {
        const auto layer = juce::String(juce::jlimit(0, 1, model.loadLayer()) == 1 ? "Layer B" : "Layer A");
        const auto words = layer + dot + (ownArpOn() ? "Own arp: on" + dot + "click: off" : "Own arp: off (uses the sound's arp)" + dot + "click: on");
        if (ownArp.getHelpText() != words)
            ownArp.setHelpText(words);
    }

    void ArpBox::placeAll()
    {
        setBounds(boundsOnBoard());
        arpLaneSpot->setBounds(whole(arpLane()));
        voicesLaneSpot->setBounds(whole(voicesLane()));
        voicesSpot->setBounds(whole(voicesCard()));
        chordLaneSpot->setBounds(whole(chordLane()));
        screen->setBounds(whole(screenArea()));
        chordKeys->setBounds(whole(keysArea()));
        const auto card = arpCard();
        const auto boxAt = [](juce::Point<float> centre) { return whole(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize)); };
        // D604: all fourteen always in view, seven a row from 279, pale while the arp is off (showsIdle)
        for (int i = 0; i < arpKnobCount; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            const int place = arpSettings[static_cast<std::size_t>(i)].place;
            k.setBounds(boxAt({ card.getX() + knobX0 + pitch * static_cast<float>(place % perRow), card.getY() + (place < perRow ? row1 : row2) }));
            k.ground = Knob::Ground::plate;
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
        return arpLane().contains(at) || voicesLane().contains(at) || chordLane().contains(at);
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
            k.band = skin().colours.arp; // WP30: the Arp and the Chord in the LFOs' colour (0.29.0: their own, the LFOs' yellow)
            k.bind(p);
            k.setTitle(k.name);
            k.setHelpText(k.hint());
        }
    }

    void ArpBox::layOutHead()
    {
        // The Arp card's head (WP30): On or Off, Latch, New patterns from the card's x 8, 6 apart, 20 high at its y 4;
        // D604: Own arp after them (from the editor's row), all four always shown; whose arp it is at its right, 8 in.
        // The Chord card's: Learn ending 8 in from its right.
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
        ownArpArea = place(ownArp);
        whoRight = card.getRight() - headLeft;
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
        ownArpWords();
        set(*arpSpot, shownArp == ids::soundArp ? head + dot + "sets both layers" : head);
        set(learn, chordHeadOf(shownArp) + dot + "Learn: " + (isOn(chordSetting("learn")) ? "play a chord" + dot + "click: cancel" : "off" + dot + "click: on"));
        set(chordOn, chordHeadOf(shownArp) + ": " + switchTail(chordTypeNow() != 0));
    }

    void ArpBox::lookAgain()
    {
        // the theme's colour; another arp in view (a layer's Own arp, the layer tab last in view)
        for (auto& k : pool)
            k->band = skin().colours.arp;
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
            // on or off (a click, a load, the host): the lane's strip grey or coloured, the knobs pale or not (D604)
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
        for (auto* b : { &onSwitch, &latch, &newPatterns, &ownArp, &learn, &chordOn, &layerA, &layerB })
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
        const auto& shownName = k.lettered.isNotEmpty() ? k.lettered : k.name;
        g.setFont(Rack::knobNameFont(shownName)); // 0.25.0 (D604): a name past the 54 pitch less 2 ("Ratch Prob") in the lettering before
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
        for (const auto& [lane, label, tab, words, off] : { Lane { arpLane(), letteredHead(arpHeadOf(shownArp)), p.arp, p.arp, ! shownOn },
                                                            Lane { voicesLane(), voicesLabel, p.amp, p.dim, false },
                                                            Lane { chordLane(), letteredHead(chordHeadOf(shownArp)), p.arp, p.arp, ! chordOn.isLit() } })
        {
            paintLane(g, lane, closedLid::corner, p.laneAmp); // WP42: the designer's 10
            kit::noteDrawn("lane", lane);
            Rack::paintLaneLabel(g, skin(), label, closedLid::labelOf(lane), tab, words, true, off); // WP42: his strip, joined
        }
        kit::drawPlate(g, skin(), arpCard(), false);
        kit::drawPlate(g, skin(), voicesCard(), false);
        kit::drawPlate(g, skin(), chordCard(), false);
        const auto small = type::silk();

        // the Arp card's head: its switches, whose arp it is at the right (D604: all of it shown while the arp is off,
        // its knobs pale)
        onSwitch.paintStill(g, onArea);
        latch.paintStill(g, latchArea);
        newPatterns.paintStill(g, newPatternsArea);
        ownArp.paintStill(g, ownArpArea);
        {
            const auto who = whoseArp(shownArp);
            if (const float whoX = whoRight - widthOf(small, who); whoX >= ownArpArea.getRight() + headGap)
                letterCaps(g, small, p.dim, who, whoX, onArea.getCentreY());
        }
        kit::noteDrawn("screen", screenArea());
        g.setColour(p.well);
        g.fillRoundedRectangle(screenArea(), 4.0f);
        for (int i = 0; i < arpKnobCount; ++i)
            paintKnob(g, *pool[static_cast<std::size_t>(i)]);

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
    }

    juce::String ArpBox::says() const
    {
        // "Arp (the sound's, sets both layers), in view with six: On, Latch off, New patterns off, Rate 1/16, …; Chord:
        // Chord Off, Strum 0.0 ms, Learn off"
        juce::StringArray arp;
        arp.add(shownOn ? "On" : "Off");
        arp.add(juce::String("Latch ") + (latch.isLit() ? "on" : "off"));
        arp.add(juce::String("New patterns ") + (newPatterns.isLit() ? "on" : "off"));
        arp.add(juce::String("Own arp ") + (ownArp.isLit() ? "on" : "off"));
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
        const auto size = shownOn ? juce::String("all 14 settings in view") : juce::String("all 14 settings in view, pale (the arp off)");
        return arpHeadOf(shownArp) + (shownArp == ids::soundArp ? " (the sound's arp, sets both layers), " : " (the layer's own arp), ") + size + ": "
               + arp.joinIntoString(", ") + "; the " + screen->says() + "; " + chordHeadOf(shownArp) + ": " + chord.joinIntoString(", ");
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
