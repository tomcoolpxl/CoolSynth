#include "plugin/panel/ArpBox.h"

#include <cmath>
#include <tuple>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Rack.h"
#include "synth/v3/ChordMemory.h"

/*
    Layout (0.29.0, the designer's page of 20 December: index.html's Play markup and its CSS lines 79 to 111; ClosedLid.h
    for the lanes), in the section's own coordinates. The kit lays a card's row from his knob-x less half a pitch: each
    knob takes a pitch of 54, an upright switch 48 (his span 0.8889), a separator its width; each sits in the middle of
    its room, the knobs' middles 27 under the card's top.
    - The Arp card (907 by 85; his 871 and 0.31.0's layer choice, 36): Arp 27, the layer choice A, B, A+B (three small
      buttons 34 by 20 stacked from x 60, centred in the card's height), then his row 36 on: Hold 111, a separator 21
      (its line at 145.5), Div 183, Pattern 237, Oct 291, Gate 345, Swing 399, Chance 453, Offset 507, a separator 21
      (544.5), Euclid 579, a separator 36 (613.5) holding the upright "Trigger loop" at 629, its Length 666 and Triggers
      720, a separator 36 (757.5) holding "Note loop" at 773, its Length 810 and Triggers 864. The separators' hair
      lines from the card's y 9 to 77, the foot of the values (0.31.0, his 68 long; 65 before); the captions 11 by 69
      from y 8.
    - The Chord card (238 by 85): Chord 27, a separator 63 (61.5) holding Learn (a column 34 wide at x 77, y 16: its 22
      lamp with an 8 dot at 7, 7, "Learn" 14 under the lamp), the line from the lamp to the Chord knob (x 105 to 124 at
      y 27), Chord 141, Strum 195.
    - The Voices card (484 by 85, his; 0.29.0's layer Arp switch went with 0.31.0): A | B 62 wide at x 8, centred, the
      hair line at x 82 as the others, Mode 120, Voices 174, Glide 228, Bend 282, Accent 336, Threshold 390, Slide 444.
    An upright switch is the app's (Knob::makeUpright's look): the pill 14 by 38, 8 under the knobs' middle since
    0.31.0 (the designer's point 1, centred in the card's height), "On" and "Off" 4 right of it; its name a knob's name
    line, 8 lower (his translate 8), where it was; no value line.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace ids = coolsynth::parameters::ids;
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        constexpr float knobSize = 44.0f, knobY = 27.0f;
        // the Arp card; 0.31.0 (D640): the layer choice A, B, A+B beside the Arp switch, everything after it 36 on
        constexpr float layersShift = 36.0f;
        constexpr float arpPillX = 27.0f, holdPillX = 75.0f + layersShift, euclidPillX = 543.0f + layersShift;
        // the three stacked, joined as the Voices card's A | B, 34 by 20 each, from 60 (4 past the Arp's Off) and centred in
        // the card's height
        constexpr float layersX = 52.0f, layersW = 34.0f, layersRowH = 20.0f; // 0.31.0: 7 after Arp's words (45), 7 before Hold's pill (93)
        constexpr std::array<float, ArpBox::arpKnobCount> arpKnobX { 147.0f + layersShift, 201.0f + layersShift, 255.0f + layersShift, 309.0f + layersShift,
                                                                     363.0f + layersShift, 417.0f + layersShift, 471.0f + layersShift, 630.0f + layersShift,
                                                                     684.0f + layersShift, 774.0f + layersShift, 828.0f + layersShift };
        constexpr std::array<float, 4> arpSeparatorX { 109.5f + layersShift, 508.5f + layersShift, 577.5f + layersShift, 721.5f + layersShift };
        // 0.31.0 (the designer's point 2): every card's hair lines from 9 down to the foot of the knobs' values, his 68
        // long (9 to 77; his page of 21 December, close-up 5) where they were 56 (9 to 65)
        constexpr float separatorTop = 9.0f, separatorBottom = 77.0f;
        constexpr std::array<float, 2> captionX { 593.0f + layersShift, 737.0f + layersShift };
        constexpr float captionY = 8.0f, captionW = 11.0f, captionH = 69.0f;
        // the Chord card
        constexpr float chordPillX = 27.0f, chordSeparatorX = 61.5f;
        constexpr std::array<float, ArpBox::chordKnobCount> chordKnobX { 141.0f, 195.0f };
        constexpr float learnX = 77.0f, learnY = 16.0f, learnW = 34.0f, lampSize = 22.0f, lampDotSize = 8.0f, lampDotAt = 7.0f, learnNameGap = 14.0f, learnNameH = 12.0f;
        constexpr float learnLineFrom = 105.0f, learnLineTo = 124.0f;
        // the Voices card (0.31.0: the layer's Arp switch went, the knobs back to the designer's 120)
        constexpr float pairX = 8.0f, pairW = 62.0f, pairH = 22.0f, voicesLineX = 82.0f;
        constexpr float voicesKnobX0 = 120.0f, pitch = 54.0f;
        // an upright switch: its room 44 wide (his), the pill 14 by 38, its words 4 right of it; its name 8 under a knob's.
        // 0.31.0 (the designer's point 1): the pill and its words 8 lower than 0.29.0's, its name where it was
        constexpr float pillRoom = 44.0f, pillW = 14.0f, pillH = 38.0f, pillWordsGap = 4.0f, pillNameDrop = 8.0f, pillDrop = 8.0f;

        const char* const voicesNames[] { "Mode", "Voices", "Glide", "Bend", "Accent", "Threshold", "Slide" };
        const char* const voicesWhole[] { "Mode", "Voices", "Glide", "Bend", "Accent", "Accent Threshold", "Slide" };
        const char* const voicesMcp[] { "mode", "voices", "glide", "bend", "accent", "threshold", "slide" };

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** The Arp's eleven knobs, left to right as his page has them: the name printed, the whole name (the hint line,
            read_screen), the MCP's name (the bank's before 0.29.0; Rotation's became Offset's). */
        struct ArpSetting
        {
            const char* id;
            const char* name;
            const char* whole;
            const char* mcp;
        };
        const std::array<ArpSetting, ArpBox::arpKnobCount> arpSettings {{
            { ids::arpRateDivision, "Div", "Div", "rate" },
            { ids::arpPattern, "Pattern", "Pattern", "pattern" },
            { ids::arpOctaveRange, "Oct", "Oct", "octaves" },
            { ids::arpGate, "Gate", "Gate", "gate" },
            { ids::arpSwing, "Swing", "Swing", "swing" },
            { ids::arpChance, "Chance", "Chance", "chance" },
            { ids::arpOffset, "Offset", "Offset", "rotation" },
            { ids::arpEuclideanSteps, "Length", "Trigger loop Length", "steps" },
            { ids::arpEuclideanPulses, "Triggers", "Trigger loop Triggers", "pulses" },
            { ids::arpNoteSteps, "Length", "Note loop Length", "noteSteps" },
            { ids::arpNotePulses, "Triggers", "Note loop Triggers", "notePulses" },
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

        /** A setting that runs as far below 0 as above (Strum, Offset) starts its band at its 0, as the rack's knobs
            (D406; his from="middle"). */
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

        juce::RangedAudioParameter* arpParameter(SynthAudioProcessor& synth, const char* id) { return synth.getValueTreeState().getParameter(id); }

        /** "on · click: off" or "off · click: on" (WP11). */
        juce::String switchTail(bool on) { return on ? juce::String("on" + dot + "click: off") : juce::String("off" + dot + "click: on"); }

        juce::String layerLetter(int layer) { return layer == 1 ? "B" : "A"; }

        /** The Voices lane's settings (WP38; 0.20.0, D588, Accent, Accent Threshold and Slide). */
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

        /** An upright switch's pill in its room (the CapButton's bounds): on the knobs' middle, the pill and its words
            centred on the room's middle (Knob::makeUpright's). */
        juce::Rectangle<float> pillTrackIn(juce::Rectangle<float> room)
        {
            const float words = std::ceil(juce::GlyphArrangement::getStringWidth(Knob::pillFont(), "Off"));
            const float across = pillW + pillWordsGap + words;
            return { room.getCentreX() - across * 0.5f, room.getY() + 22.0f - pillH * 0.5f + pillDrop, pillW, pillH }; // the room from 22 above the knobs' middle
        }

        /** The arp's layer choice (0.31.0): 0 A, 1 B, 2 A+B, as the setting's own. */
        const char* const layerChoiceWords[] { "A", "B", "A+B" };
        const char* const layerChoiceMcp[] { "arp.layers.a", "arp.layers.b", "arp.layers.ab" };
    }

    bool arpIsOn(SynthAudioProcessor& synth) { return isOn(arpParameter(synth, ids::arpEnabled)); }

    void toggleArp(SynthAudioProcessor& synth) { flip(synth, arpParameter(synth, ids::arpEnabled)); }

    juce::String arpSwitchWords(SynthAudioProcessor& synth) { return "Arp: " + switchTail(arpIsOn(synth)); }

    /** A spot with no drawing of its own: a card's ground for its hint line, and the lanes for the MCP's names
        (lane.arp, lane.chord, lane.voices). It takes no keys. */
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

    /** The Learn lamp's blue dot while it listens (his .cs-lamp::after on: #7fd4ff with a 5 px glow, blinking at 0.8 s,
        dark at 12 % between): it alone repaints as it blinks, over the kept image's dark lamp. No mouse, no keys. */
    class ArpBox::LampDot final : public juce::Component
    {
    public:
        explicit LampDot(const kit::Skin& s) : skin(s)
        {
            setInterceptsMouseClicks(false, false);
            setWantsKeyboardFocus(false);
        }

        void show(bool listeningNow, bool litNow)
        {
            listening = listeningNow;
            lit = litNow;
        }

        void paint(juce::Graphics& g) override
        {
            if (! listening)
                return;
            const auto colour = skin.colours.arp;
            const auto at = juce::Rectangle<float>(lampDotSize, lampDotSize).withCentre(getLocalBounds().toFloat().getCentre());
            kit::noteDrawn("lamp dot", at, lit ? "lit" : "dark");
            if (lit)
            {
                juce::Path round;
                round.addEllipse(at);
                kit::drawPathShadow(g, colour, 5, round);
            }
            g.setColour(colour.withMultipliedAlpha(lit ? 1.0f : 0.12f));
            g.fillEllipse(at);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return createIgnoredAccessibilityHandler(*this); }

    private:
        const kit::Skin& skin;
        bool listening = false, lit = false;
    };

    ArpBox::ArpBox(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          onSwitch(skin(), repaints(), "Arp", false),
          arpOnA(skin(), repaints(), "A", false),
          arpOnB(skin(), repaints(), "B", false),
          arpOnBoth(skin(), repaints(), "A+B", false),
          hold(skin(), repaints(), "Hold", false),
          euclid(skin(), repaints(), "Euclid", false),
          chordOn(skin(), repaints(), "Chord", false),
          learn(skin(), repaints(), "Learn", false),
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
        chordSpot = std::make_unique<Spot>(true);
        voicesSpot = std::make_unique<Spot>(true);
        for (auto* spot : { arpLaneSpot.get(), chordLaneSpot.get(), voicesLaneSpot.get(), arpSpot.get(), chordSpot.get(), voicesSpot.get() })
            addAndMakeVisible(*spot); // under the knobs and switches

        const auto clicked = [this]
        {
            if (actions.changed)
                actions.changed();
        };
        onSwitch.lit = [this] { return arpIsOn(synth); };
        onSwitch.onClick = [this, clicked] { toggleArp(synth); clicked(); };
        hold.lit = [this] { return isOn(arpParameter(synth, ids::arpLatch)); };
        hold.onClick = [this, clicked] { flip(synth, arpParameter(synth, ids::arpLatch)); clicked(); };
        euclid.lit = [this] { return isOn(arpParameter(synth, ids::arpRhythm)); };
        euclid.onClick = [this, clicked] { flip(synth, arpParameter(synth, ids::arpRhythm)); clicked(); };
        // 0.31.0 (the designer's point 7): the Chord switch, a setting of its own ("chord.on"); the knob only the type
        chordOn.lit = [this] { return isOn(chordSetting("on")); };
        chordOn.onClick = [this, clicked] { flip(synth, chordSetting("on")); clicked(); };
        // Learn (his item 8): lit while it listens; dimmed, a click does nothing (his pointer-events: none)
        learn.lit = [this] { return isOn(chordSetting("learn")); };
        learn.onClick = [this, clicked]
        {
            if (learnNow() == Learn::dimmed)
                return;
            flip(synth, chordSetting("learn"));
            clicked();
        };
        for (auto* b : { &onSwitch, &hold, &euclid, &chordOn, &learn })
        {
            b->kind = CapButton::Kind::toggle; // WP12: a switch, checked while lit
            b->refresh();
            addAndMakeVisible(*b);
        }
        hold.speakAs("Arp hold");
        euclid.speakAs("Arp euclid");
        learn.speakAs("Chord learn");
        // 0.31.0 (D640): the layers the arp plays, A, B or A+B, three small buttons beside its switch in the form of the
        // Voices card's A | B (one lit, filled in the tab's ink)
        for (int i = 0; i < ids::arpLayerChoice::count; ++i)
        {
            auto* b = layerChoice()[static_cast<std::size_t>(i)];
            b->kind = CapButton::Kind::radio;
            b->fillWhenLit = true;
            b->small = true;
            b->lit = [this, i] { return layersNow() == i; };
            b->onClick = [this, i, clicked] { chooseLayers(i); clicked(); };
            b->speakAs(juce::String("Arp plays ") + (i == 0 ? "layer A" : i == 1 ? "layer B" : "layers A and B"));
            b->refresh();
            addAndMakeVisible(*b);
        }
        // WP38: the Voices card's A | B, which layer the lane shows; the editor's tab stays as it is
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
            b->setHelpText(juce::String("Voices") + dot + "show Layer " + layerLetter(layer) + "'s settings" + dot + "click");
            b->speakAs(juce::String("Voices of layer ") + layerLetter(layer));
            b->refresh();
            addAndMakeVisible(*b);
        }
        lampDot = std::make_unique<LampDot>(skin());
        addAndMakeVisible(*lampDot);

        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true; // D404: pale while the arp is off, Offset and the loops while Euclid is off
            const int at = static_cast<int>(i);
            if (at < arpKnobCount)
            {
                knob->name = arpSettings[i].name;
                // WP30: a value over 8 letters printed short under the knob; the hint line keeps the whole word
                knob->shortValues.set("As Played", "Played");
                knob->shortValues.set("Random Walk", "Rnd walk");
            }
            else
            {
                knob->name = at == arpKnobCount ? "Chord" : "Strum";
                knob->shortValues.set("Dominant 7", "Dom 7");
                // Strum: whole ms from 100 ("-200 ms"), so its value keeps to 8 characters (WP30)
                knob->printShort = [](const juce::String& wholeText)
                {
                    if (! wholeText.endsWith(" ms"))
                        return juce::String();
                    const double ms = wholeText.upToFirstOccurrenceOf(" ", false, false).getDoubleValue();
                    return std::abs(ms) >= 99.95 ? juce::String(juce::roundToInt(ms)) + " ms" : juce::String();
                };
            }
            // WP11: the place as printed, the setting by its whole name, "Arp · Div: 1/16", "Chord: Custom 1"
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

        // WP38: the Voices lane's seven, the master's colour, as every panel knob (drag, wheel, double-click, the hint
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
                return "Layer " + layerLetter(voicesShown) + dot + voicesWhole[at] + ": " + k.valueText();
            };
            knob->onMenu = [this, at]
            {
                auto& k = *voices[static_cast<std::size_t>(at)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), "Layer " + layerLetter(voicesShown) + dot + voicesWhole[at], k);
            };
            addAndMakeVisible(*knob);
            voices[i] = std::move(knob);
        }

        bindKnobs();
        seenTabLayer = juce::jlimit(0, 1, model.loadLayer());
        voicesShown = seenTabLayer;
        bindVoices();
        readStates();
        placeAll();

        map.add("arpBox", *this, [this]
        {
            return juce::String("the Play view's Arp, Chord and Voices lanes; the Arp ") + (shownOn ? "on" : "off, its settings pale");
        });
        map.add("lane.arp", *arpLaneSpot, [this]
        {
            return juce::String("lane, Arp (the sound's arp): Arp, the layers it plays (A, B, A+B), Hold, Div, Pattern, Oct, Gate, Swing, Chance, Offset, Euclid, "
                                "the trigger loop's Length and Triggers, the note loop's Length and Triggers")
                   + (shownOn ? (shownLoops ? juce::String() : juce::String(", Offset and the loops pale: Euclid is off")) : juce::String(", pale: the arp is off"));
        });
        map.add("lane.chord", *chordLaneSpot, [this]
        {
            return juce::String("lane, Chord: the Chord switch, Learn, Chord and Strum") + (shownChordOn ? juce::String() : juce::String(", its tag grey: Chord is off"));
        });
        map.add("lane.voices", *voicesLaneSpot, [this]
        {
            return "lane, Voices" + dot + "Layer " + layerLetter(voicesShown)
                   + ": A | B chooses the layer, then Mode, Voices, Glide, Bend, Accent, Threshold and Slide in one row";
        });
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            auto& k = *voices[i];
            map.add("closed.voices." + juce::String(voicesMcp[i]), k, [this, &k, i]
            {
                return "knob, Layer " + layerLetter(voicesShown) + " " + voicesWhole[i] + " = " + k.valueText()
                       + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String())
                       + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
            });
        }
        for (auto* b : { &layerA, &layerB })
            map.add(b == &layerA ? "closed.voices.layerA" : "closed.voices.layerB", *b, [this, b]
            {
                return juce::String("switch, ") + (b == &layerA ? "A" : "B") + (b->isLit() ? ": lit, the lane shows this layer" : ": unlit (a click shows this layer)");
            });
        for (int i = 0; i < ids::arpLayerChoice::count; ++i)
        {
            auto* b = layerChoice()[static_cast<std::size_t>(i)];
            map.add(layerChoiceMcp[i], *b, [b, i]
            {
                const juce::String plays = i == 0 ? "layer A" : i == 1 ? "layer B" : "layers A and B";
                return "button, Arp layers " + juce::String(layerChoiceWords[i])
                       + (b->isLit() ? ": lit, the arp plays " + plays : ": unlit (a click: the arp plays " + plays + ")");
            });
        }
        const auto switchSays = [](const juce::String& name, const CapButton& b, bool pale)
        {
            return "switch, " + name + " " + (b.isLit() ? juce::String("on (a click switches it off)") : juce::String("off (a click switches it on)"))
                   + (pale ? juce::String(" (idle: arp off, turn on Arp)") : juce::String());
        };
        map.add("arp.on", onSwitch, [this, switchSays] { return switchSays("Arp", onSwitch, false); });
        map.add("arp.latch", hold, [this, switchSays] { return switchSays("Hold", hold, ! shownOn); });
        map.add("arp.rhythm", euclid, [this, switchSays] { return switchSays("Euclid", euclid, ! shownOn); });
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            const bool arp = i < arpSettings.size();
            const auto name = arp ? "arp." + juce::String(arpSettings[i].mcp) : juce::String(i == arpSettings.size() ? "chord.type" : "chord.strum");
            const juce::String wholeName = arp ? juce::String(arpSettings[i].whole) : k.name;
            map.add(name, k, [&k, wholeName]
            {
                return "knob, " + wholeName + (wholeName != k.name ? " (printed " + k.name + ")" : juce::String()) + " = " + k.valueText()
                       + (k.locked() ? juce::String(", locked (a padlock on its cap)") : juce::String()) // WP15 bundle 6
                       + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
            });
        }
        map.add("chord.on", chordOn, [this]
        {
            const auto type = pv::chordTypeNames()[juce::jlimit(0, pv::chordTypeNames().size() - 1, chordTypeNow())];
            return "switch, Chord " + (chordOn.isLit() ? "on, playing " + type + " (a click switches it off)"
                                                       : "off (a click switches it on: " + type + ")");
        });
        map.add("chord.learn", learn, [this]
        {
            const auto custom = pv::chordTypeNames()[juce::jlimit(0, pv::chordTypeNames().size() - 1, chordTypeNow())];
            switch (shownLearn)
            {
                case Learn::listening: return "switch, Learn: listening (its lamp blinks blue; the next chord played goes into " + custom + ", one undo step; a click cancels)";
                case Learn::ready:     return "switch, Learn: ready (its lamp dark; a click listens for a chord into " + custom + ")";
                case Learn::dimmed:
                default:               return juce::String("switch, Learn: dimmed (Learn works on Custom 1, 2 and 3 only, with Chord on; a click does nothing)");
            }
        });

        readValues();
        poll();
    }

    ArpBox::~ArpBox()
    {
        for (auto& k : pool)
            map.remove(*k);
        for (auto& k : voices)
            map.remove(*k);
        map.remove(*arpLaneSpot);
        map.remove(*chordLaneSpot);
        map.remove(*voicesLaneSpot);
        for (auto* b : { &onSwitch, &arpOnA, &arpOnB, &arpOnBoth, &hold, &euclid, &chordOn, &learn, &layerA, &layerB })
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

    juce::Rectangle<float> ArpBox::learnLamp() const
    {
        const auto card = chordCard();
        return { card.getX() + learnX + (learnW - lampSize) * 0.5f, card.getY() + learnY, lampSize, lampSize };
    }

    juce::Rectangle<float> ArpBox::learnLine() const
    {
        const auto card = chordCard();
        return { card.getX() + learnLineFrom, card.getY() + knobY, learnLineTo - learnLineFrom, 1.0f };
    }

    juce::Rectangle<float> ArpBox::captionArea(int loop) const
    {
        const auto card = arpCard();
        return { card.getX() + captionX[static_cast<std::size_t>(juce::jlimit(0, 1, loop))], card.getY() + captionY, captionW, captionH };
    }

    std::vector<juce::Rectangle<float>> ArpBox::separators() const
    {
        std::vector<juce::Rectangle<float>> lines;
        const auto line = [&lines](juce::Rectangle<float> card, float x)
        {
            lines.push_back({ card.getX() + x - 0.5f, card.getY() + separatorTop, 1.0f, separatorBottom - separatorTop });
        };
        for (const float x : arpSeparatorX)
            line(arpCard(), x);
        line(chordCard(), chordSeparatorX);
        // the Voices card's, between A | B and the rest: as the others since 0.31.0 (12 from its top to 12 above its foot before)
        line(voicesCard(), voicesLineX + 0.5f);
        return lines;
    }

    juce::RangedAudioParameter* ArpBox::parameter(const juce::String& id) const { return synth.getValueTreeState().getParameter(id); }

    juce::RangedAudioParameter* ArpBox::chordSetting(const juce::String& field) const { return parameter(pv::soundChordParameterId(field)); }

    int ArpBox::chordTypeNow() const
    {
        auto* p = chordSetting("type");
        return p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : 0;
    }

    ArpBox::Learn ArpBox::learnNow() const
    {
        // his page.js: ready while Chord is on and the Chord knob is on Custom 1, 2 or 3 (0.31.0: the switch its own setting)
        if (! isOn(chordSetting("on")) || ! sv3::chordType::isCustom(chordTypeNow()))
            return Learn::dimmed;
        return isOn(chordSetting("learn")) ? Learn::listening : Learn::ready;
    }

    juce::String ArpBox::learnWords(Learn state)
    {
        switch (state)
        {
            case Learn::listening: return "listening";
            case Learn::ready:     return "ready";
            case Learn::dimmed:
            default:               return "dimmed";
        }
    }

    void ArpBox::holdLamp(std::optional<bool> held)
    {
        heldLamp = held;
        poll();
    }

    void ArpBox::placeAll()
    {
        setBounds(boundsOnBoard());
        arpLaneSpot->setBounds(whole(arpLane()));
        chordLaneSpot->setBounds(whole(chordLane()));
        voicesLaneSpot->setBounds(whole(voicesLane()));
        arpSpot->setBounds(whole(arpCard()));
        chordSpot->setBounds(whole(chordCard()));
        voicesSpot->setBounds(whole(voicesCard()));
        const auto boxAt = [](juce::Point<float> centre) { return whole(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize)); };
        // an upright switch's room: 44 wide on its middle, from the knobs' top (5) to their value line's foot
        const auto pillRoomAt = [](juce::Rectangle<float> card, float x) { return juce::Rectangle<float>(card.getX() + x - pillRoom * 0.5f, card.getY() + knobY - 22.0f, pillRoom, 70.0f); };
        const auto card = arpCard();
        for (int i = 0; i < arpKnobCount; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            k.setBounds(boxAt({ card.getX() + arpKnobX[static_cast<std::size_t>(i)], card.getY() + knobY }));
            k.ground = Knob::Ground::plate;
        }
        onSwitch.setBounds(whole(pillRoomAt(card, arpPillX)));
        const float layersTop = card.getY() + std::floor((card.getHeight() - 3.0f * layersRowH) * 0.5f);
        for (int i = 0; i < ids::arpLayerChoice::count; ++i)
            layerChoice()[static_cast<std::size_t>(i)]->setBounds(whole({ card.getX() + layersX, layersTop + layersRowH * static_cast<float>(i), layersW, layersRowH }));
        // 0.31.0: Hold's room 36 wide on its middle, its pill and words ("Off") and no more, so it starts 1 after the
        // Layers' buttons (44 would reach under them)
        hold.setBounds(whole(pillRoomAt(card, holdPillX).withSizeKeepingCentre(36.0f, 70.0f)));
        euclid.setBounds(whole(pillRoomAt(card, euclidPillX)));
        const auto chord = chordCard();
        for (int i = 0; i < chordKnobCount; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(arpKnobCount + i)];
            k.setBounds(boxAt({ chord.getX() + chordKnobX[static_cast<std::size_t>(i)], chord.getY() + knobY }));
            k.ground = Knob::Ground::plate;
        }
        chordOn.setBounds(whole(pillRoomAt(chord, chordPillX)));
        // Learn: its column, the lamp and its name under it
        learn.setBounds(whole({ chord.getX() + learnX, chord.getY() + learnY, learnW, lampSize + learnNameGap + learnNameH }));
        lampDot->setBounds(whole(learnLamp().expanded(6.0f)));
        const auto vc = voicesCard();
        const float top = vc.getY() + std::floor((vc.getHeight() - pairH) * 0.5f);
        layerA.setBounds(whole({ vc.getX() + pairX, top, pairW * 0.5f, pairH }));
        layerB.setBounds(whole({ vc.getX() + pairX + pairW * 0.5f, top, pairW * 0.5f, pairH }));
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            voices[i]->setBounds(boxAt({ vc.getX() + voicesKnobX0 + pitch * static_cast<float>(i), vc.getY() + knobY }));
            voices[i]->ground = Knob::Ground::plate;
        }
        showSwitchWords();
        remake();
    }

    void ArpBox::bindVoices()
    {
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            auto& k = *voices[i];
            auto* p = parameter(voicesIdOf(static_cast<int>(i), voicesShown));
            k.steps = p != nullptr ? stopsOf(*p) : 0; // Mode over its five, Voices and Bend whole numbers, Glide smooth
            k.bandFrom = 0.0f;
            k.band = skin().colours.amp; // the master's colour, white on Ice
            k.bind(p);
            k.setTitle("Layer " + layerLetter(voicesShown) + " " + voicesWhole[i]);
            k.setHelpText(k.hint());
        }
        layerA.refresh();
        layerB.refresh();
        voicesSpot->setHelpText(juce::String("Voices") + dot + "Layer " + layerLetter(voicesShown) + dot + "A | B: the layer shown");
        showSwitchWords();
    }

    std::vector<Knob*> ArpBox::voicesKnobs() const
    {
        std::vector<Knob*> all;
        for (const auto& k : voices)
            all.push_back(k.get());
        return all;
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

    int ArpBox::layersNow() const
    {
        if (const auto* p = parameter(ids::arpLayers))
            return juce::jlimit(0, ids::arpLayerChoice::count - 1, juce::roundToInt(p->convertFrom0to1(p->getValue())));
        return ids::arpLayerChoice::both;
    }

    void ArpBox::chooseLayers(int choice)
    {
        // 0.31.0 (D640): the arp's layers, one undo step named as the host names the setting
        auto* p = parameter(ids::arpLayers);
        if (p == nullptr || layersNow() == choice)
            return;
        synth.performUndoableEdit(p->getName(64), [p, value = p->convertTo0to1(static_cast<float>(choice))]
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
            return "Arp" + dot + arpSettings[static_cast<std::size_t>(index)].whole;
        return index == arpKnobCount ? juce::String("Chord") : "Chord" + dot + "Strum";
    }

    void ArpBox::bindKnobs()
    {
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            auto* p = i < arpSettings.size() ? arpParameter(synth, arpSettings[i].id) : chordSetting(i == arpSettings.size() ? "type" : "strum");
            k.steps = p != nullptr ? stopsOf(*p) : 0; // Div's thirteen in his order, the parameter's own since 0.29.0
            k.bandFrom = p != nullptr ? bandFromOf(*p) : 0.0f; // Offset and Strum from their middle
            k.band = skin().colours.arp; // the Arp's and the Chord's own light blue (0.29.0)
            k.bind(p);
            k.setTitle(i < arpSettings.size() ? juce::String(arpSettings[i].whole) : k.name);
            k.setHelpText(k.hint());
        }
    }

    bool ArpBox::readStates()
    {
        const bool on = arpIsOn(synth);
        const bool loops = on && isOn(arpParameter(synth, ids::arpRhythm));
        const bool chord = isOn(chordSetting("on"));
        const auto learnState = learnNow();
        const bool moved = on != shownOn || loops != shownLoops || chord != shownChordOn || learnState != shownLearn;
        shownOn = on;
        shownLoops = loops;
        shownChordOn = chord;
        shownLearn = learnState;
        return moved;
    }

    void ArpBox::showSwitchWords()
    {
        // WP11's lines, each set only when it changed
        const auto set = [](juce::Component& c, const juce::String& words)
        {
            if (c.getHelpText() != words)
                c.setHelpText(words);
        };
        const auto idle = shownOn ? juce::String() : dot + "idle: arp off, turn on Arp";
        set(onSwitch, "Arp: " + switchTail(shownOn));
        set(hold, "Arp" + dot + "Hold: " + switchTail(isOn(arpParameter(synth, ids::arpLatch))) + idle);
        set(euclid, "Arp" + dot + "Euclid: " + switchTail(isOn(arpParameter(synth, ids::arpRhythm))) + idle);
        set(*arpSpot, "Arp" + dot + "one arp for the sound; A, B and A+B beside its switch: the layers it plays");
        const auto layers = layersNow();
        for (int i = 0; i < ids::arpLayerChoice::count; ++i)
            set(*layerChoice()[static_cast<std::size_t>(i)],
                "Arp" + dot + "Layers " + layerChoiceWords[i] + (layers == i ? juce::String(": chosen") : juce::String(": click: the arp plays ") + layerChoiceWords[i]));
        set(chordOn, "Chord: " + switchTail(shownChordOn));
        set(*chordSpot, juce::String("Chord"));
        const auto custom = pv::chordTypeNames()[juce::jlimit(0, pv::chordTypeNames().size() - 1, chordTypeNow())];
        set(learn, shownLearn == Learn::dimmed ? juce::String("Learn works on Custom 1, 2 and 3 only, with Chord on")
                   : shownLearn == Learn::listening ? "Chord" + dot + "Learn: play a chord, it goes into " + custom + dot + "click: cancel"
                                                    : "Chord" + dot + "Learn: off" + dot + "click: listen for a chord into " + custom);
    }

    void ArpBox::lookAgain()
    {
        // the theme's colour
        for (auto& k : pool)
            k->band = skin().colours.arp;
        for (auto& k : voices)
            k->band = skin().colours.amp;
        readValues();
        poll();
    }

    void ArpBox::readValues()
    {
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
        // WP38: another layer tab in view: the Voices lane shows that layer (A | B chooses one without the tab)
        bool again = false;
        if (const int tab = juce::jlimit(0, 1, model.loadLayer()); tab != seenTabLayer)
        {
            seenTabLayer = tab;
            if (voicesShown != tab)
            {
                voicesShown = tab;
                bindVoices();
                again = true;
            }
        }
        // the arp on or off, Euclid, the Chord switch, Learn (a click, a load, the host, the processor's learned chord):
        // the lanes' tags, the pale parts and the lamp are in the kept image
        again = readStates() || again;
        for (auto* b : { &onSwitch, &arpOnA, &arpOnB, &arpOnBoth, &hold, &euclid, &chordOn, &learn, &layerA, &layerB })
            again = b->refresh() || again;
        // the lamp blinks while it listens: lit 0.4 s, dark 0.4 s (his steps(1, end) over 0.8 s)
        const bool listening = shownLearn == Learn::listening;
        const bool lit = listening && heldLamp.value_or(((juce::Time::getMillisecondCounter() / 400u) & 1u) == 0u);
        if (lit != shownLampLit || again)
        {
            shownLampLit = lit;
            lampDot->show(listening, lit);
            repaints().ask(*lampDot);
        }
        if (again)
            remake();
        showSwitchWords();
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
        kit::wordInk(g, idle ? Knob::paleInk(p.ink) : p.ink); // 0.31.0: the name pale with the knob (the designer's point 4)
        g.setFont(Rack::knobNameFont(k.name));
        kit::shapedText(g, k.name, (k.nameArea() + at.getPosition()).expanded(20.0f, 0.0f), juce::Justification::centred, false);
    }

    void ArpBox::paintPill(juce::Graphics& g, const CapButton& b, const juce::String& name, bool on, bool dotLit, bool pale) const
    {
        // the designer's upright switch as the app draws it (Knob::paintPill): the pill 14 wide, 7 round, in the well's
        // colour with a shade along its inside top; its dot 10 across, 2 in, at the top while on and at the foot while
        // off, in the arp's colour only while on and its lane on (his page), else the off ink; "On" over "Off" 4 right of
        // it, the one in use in the ink; its name a knob's name line, 8 lower. Pale as an idle knob (D404, D483).
        const auto& p = skin().colours;
        const auto room = b.getBounds().toFloat();
        const auto t = pillTrackIn(room);
        if (pale)
            g.beginTransparencyLayer(Knob::idleOpacity);
        kit::noteDrawn("switch", t, on ? "on" : "off");
        g.setColour(p.well);
        g.fillRoundedRectangle(t, t.getWidth() * 0.5f);
        {
            juce::Graphics::ScopedSaveState s(g);
            juce::Path inside;
            inside.addRoundedRectangle(t, t.getWidth() * 0.5f);
            g.reduceClipRegion(inside);
            juce::Path ring;
            ring.addRoundedRectangle(t.expanded(4.0f), t.getWidth() * 0.5f + 4.0f);
            ring.addRoundedRectangle(t.translated(0.0f, 1.0f), t.getWidth() * 0.5f);
            ring.setUsingNonZeroWinding(false);
            kit::drawPathShadow(g, juce::Colours::black.withAlpha(0.5f), 2, ring);
        }
        const auto dotArea = juce::Rectangle<float>(t.getX() + 2.0f, on ? t.getY() + 2.0f : t.getBottom() - 12.0f, 10.0f, 10.0f);
        kit::noteDrawn("dot", dotArea, dotLit ? "lit" : "grey");
        g.setColour(dotLit ? p.arp : p.optionOffInk);
        g.fillEllipse(dotArea);
        const auto words = juce::Rectangle<float>(t.getRight() + pillWordsGap, t.getY(), 20.0f, t.getHeight());
        g.setFont(Knob::pillFont());
        kit::wordInk(g, on ? p.ink : p.optionOffInk);
        kit::shapedText(g, "On", words.withHeight(13.0f), juce::Justification::centredLeft, false);
        kit::wordInk(g, on ? p.optionOffInk : p.ink);
        kit::shapedText(g, "Off", words.withTrimmedTop(25.0f).withHeight(13.0f), juce::Justification::centredLeft, false);
        if (pale)
            g.endTransparencyLayer();
        // its name: a knob's name line, 8 lower (the first knob's line, from its middle, stands for every knob's)
        kit::wordInk(g, pale ? Knob::paleInk(p.ink) : p.ink);
        g.setFont(Rack::knobNameFont(name));
        kit::shapedText(g, name, pillNameArea(b), juce::Justification::centred, false);
    }

    juce::Rectangle<float> ArpBox::pillNameArea(const CapButton& b) const
    {
        const auto& first = *pool.front();
        const auto room = b.getBounds().toFloat();
        const float middle = room.getY() + 22.0f; // the knobs' middle: the room starts 22 above it
        const auto line = first.nameArea();
        return { room.getCentreX() - 30.0f, middle + (line.getY() - first.centre().y) + pillNameDrop, 60.0f, line.getHeight() };
    }

    juce::Rectangle<float> ArpBox::pillTrack(const CapButton& b) const { return pillTrackIn(b.getBounds().toFloat()); }

    void ArpBox::paintLearn(juce::Graphics& g) const
    {
        // his Learn (index.html 96 to 111, light look; the Ice and Fresh equivalents from the skin): the lamp 22 round in
        // the dot ring's dark (his #1f2a31), its dot 8 at (7, 7) in the off arc's grey (#7f909b) while ready, blue and
        // blinking while listening (the LampDot over it); dimmed the lamp in the idle lane's grey (#9fb0ba), its dot in
        // the strip's (#c0ccd3), the name in the switches' off ink, the line a hairline. The line to the Chord knob in
        // the off ink while ready, the arp's blue while listening.
        const auto& p = skin().colours;
        const auto lamp = learnLamp();
        const bool dimmed = shownLearn == Learn::dimmed, listening = shownLearn == Learn::listening;
        juce::Colour lineColour = dimmed ? p.hair : listening ? (p.light ? juce::Colour(0xff2f9fd6) : p.arp) : p.offInk;
        kit::noteDrawn("line", learnLine(), learnWords(shownLearn));
        g.setColour(lineColour);
        g.fillRect(learnLine());
        kit::noteDrawn("lamp", lamp, learnWords(shownLearn));
        if (! dimmed)
        {
            juce::Path round;
            round.addEllipse(lamp.translated(0.0f, 1.0f));
            kit::drawPathShadow(g, p.shadowInk.withAlpha(0.35f), 2, round); // his 0 1px 2px at .35
        }
        g.setColour(dimmed ? p.laneIdle : p.dotRing);
        g.fillEllipse(lamp);
        if (! listening) // listening, the LampDot draws the blue dot over the dark lamp
        {
            const auto dotArea = juce::Rectangle<float>(lamp.getX() + lampDotAt, lamp.getY() + lampDotAt, lampDotSize, lampDotSize);
            g.setColour(dimmed ? p.strip : p.offArc);
            g.fillEllipse(dotArea);
        }
        const auto nameArea = juce::Rectangle<float>(lamp.getCentreX() - learnW * 0.5f, lamp.getBottom() + learnNameGap, learnW, learnNameH);
        kit::wordInk(g, dimmed ? p.optionOffInk : p.ink);
        g.setFont(Rack::knobNameFont("Learn"));
        kit::shapedText(g, "Learn", nameArea.expanded(10.0f, 0.0f), juce::Justification::centred, false);
    }

    void ArpBox::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        // the lanes (WP29's lane in the neutral tint), their upright name tags (the Arp and Chord in their light blue,
        // grey while off, as his page; the Voices lane in the master's colour, WP38), their cards
        const auto voicesLabel = juce::String("Voices") + dot + "Layer " + layerLetter(voicesShown);
        using Lane = std::tuple<juce::Rectangle<float>, juce::String, juce::Colour, juce::Colour, bool>;
        for (const auto& [lane, label, tab, words, off] : { Lane { arpLane(), "Arp", p.arp, p.arp, ! shownOn },
                                                            Lane { chordLane(), "Chord", p.arp, p.arp, ! shownChordOn },
                                                            Lane { voicesLane(), voicesLabel, p.amp, p.dim, false } })
        {
            paintLane(g, lane, closedLid::corner, p.laneAmp); // WP42: the designer's 10
            kit::noteDrawn("lane", lane);
            Rack::paintLaneLabel(g, skin(), label, closedLid::labelOf(lane), tab, words, true, off); // WP42: his tag, joined
        }
        kit::drawPlate(g, skin(), arpCard(), false);
        kit::drawPlate(g, skin(), chordCard(), false);
        kit::drawPlate(g, skin(), voicesCard(), false);

        // the separators' hair lines (his cs-sep, --cs-hair)
        for (const auto& line : separators())
        {
            kit::noteDrawn("separator", line);
            g.setColour(p.hair);
            g.fillRect(line);
        }

        // the Arp card: Arp, Hold, the seven knobs, Euclid, the two loops with their upright captions
        const bool arpOn = shownOn;
        paintPill(g, onSwitch, "Arp", onSwitch.isLit(), onSwitch.isLit(), false);
        // the layers it plays (0.31.0): pale with the arp's other settings while it is off
        if (! arpOn)
            g.beginTransparencyLayer(Knob::idleOpacity);
        for (auto* b : layerButtons())
            b->paintStill(g, b->getBounds().toFloat());
        if (! arpOn)
            g.endTransparencyLayer();
        paintPill(g, hold, "Hold", hold.isLit(), hold.isLit() && arpOn, ! arpOn);
        paintPill(g, euclid, "Euclid", euclid.isLit(), euclid.isLit() && arpOn, ! arpOn);
        for (int i = 0; i < arpKnobCount; ++i)
            paintKnob(g, *pool[static_cast<std::size_t>(i)]);
        for (int loop = 0; loop < 2; ++loop)
        {
            // his .cap: 600 9 px, upright (read from the foot up), in the ink, greyed (#7d8c96, the switches' off ink)
            // while the loops do nothing
            const auto area = captionArea(loop);
            const juce::String words = loop == 0 ? "Trigger loop" : "Note loop";
            kit::noteDrawn("caption", area, words);
            juce::Graphics::ScopedSaveState s(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, area.getCentreX(), area.getCentreY()));
            kit::wordInk(g, shownLoops ? p.ink : p.optionOffInk);
            g.setFont(Knob::pillFont());
            kit::shapedText(g, words, area.withSizeKeepingCentre(area.getHeight(), area.getWidth()), juce::Justification::centred, false);
        }

        // the Chord card: the Chord switch, Learn and its line, Chord and Strum
        paintPill(g, chordOn, "Chord", chordOn.isLit(), chordOn.isLit(), false);
        paintLearn(g);
        for (int i = 0; i < chordKnobCount; ++i)
            paintKnob(g, *pool[static_cast<std::size_t>(arpKnobCount + i)]);

        // the Voices card: A | B, the line, the seven knobs
        layerA.paintStill(g, layerA.getBounds().toFloat());
        layerB.paintStill(g, layerB.getBounds().toFloat());
        for (const auto& k : voices)
            paintKnob(g, *k);
    }

    juce::String ArpBox::says() const
    {
        // "Arp (the sound's arp), on: Arp on, Hold off, Div 1/16, …, Euclid on, Trigger loop Length 8, …; Chord: Chord
        // off, Learn dimmed, Chord Off, Strum 0.0 ms"
        const auto knobWords = [](const Knob& k, const juce::String& wholeName)
        {
            return wholeName + " " + k.valueText() + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
        };
        const auto pale = shownOn ? juce::String() : juce::String(" (idle: arp off)");
        juce::StringArray arp;
        arp.add(juce::String("Arp ") + (shownOn ? "on" : "off"));
        arp.add(juce::String("Layers ") + layerChoiceWords[layersNow()] + pale);
        arp.add(juce::String("Hold ") + (hold.isLit() ? "on" : "off") + pale);
        for (int i = 0; i < 7; ++i)
            arp.add(knobWords(*pool[static_cast<std::size_t>(i)], arpSettings[static_cast<std::size_t>(i)].whole));
        arp.add(juce::String("Euclid ") + (euclid.isLit() ? "on" : "off") + pale);
        for (int i = 7; i < arpKnobCount; ++i)
            arp.add(knobWords(*pool[static_cast<std::size_t>(i)], arpSettings[static_cast<std::size_t>(i)].whole));
        juce::StringArray chord;
        chord.add(juce::String("Chord switch ") + (shownChordOn ? "on" : "off"));
        chord.add("Learn " + learnWords(shownLearn));
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount)], "Chord"));
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount + 1)], "Strum"));
        const auto state = shownOn ? (shownLoops ? juce::String("on, Euclid on") : juce::String("on, Euclid off: Offset and the loops pale"))
                                   : juce::String("off, its settings pale");
        return "Arp (the sound's arp), " + state + ": " + arp.joinIntoString(", ") + "; Chord: " + chord.joinIntoString(", ");
    }

    juce::String ArpBox::voicesSays() const
    {
        // "Layer A (the tab last in view; A | B: A lit): Mode Poly, Voices 16, Glide 0.0 ms, Bend 2, …"
        juce::StringArray all;
        for (const auto& k : voices)
            all.add(k->name + " " + k->valueText() + (k->idle() ? " (idle: " + k->idleWords() + ")" : juce::String()));
        return "Layer " + layerLetter(voicesShown) + (voicesShown == seenTabLayer ? " (the layer tab last in view)" : " (chosen with A | B)")
               + ": " + all.joinIntoString(", ");
    }
}
