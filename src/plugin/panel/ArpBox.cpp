#include "plugin/panel/ArpBox.h"

#include <cmath>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"

/*
    Layout, in design pixels, read off coolsynth-etched-arp-box.html way A through the page's own DOM at one CSS pixel a
    device pixel (its .plate: 1 px edge, padding 8 by 10; its head .ph: 26 high, gaps of 8, "10 more" 12 after them;
    its .row of 44 knobs 8 apart, the nine "space-between", 10 under the first five). In the box's own coordinates: the
    Arp plate from 0 to 550, the Chord plate from 558 to 768; the head from 9 to 35, its middle 22; the knobs from 43,
    the nine from 121 (the page's 120.85); the plates 120 high folded and the Arp plate 198 open (119.84 and 197.69).
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace ids = coolsynth::parameters::ids;
        namespace pv = coolsynth::parameters::v3;
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        constexpr float inner = 11.0f;                                       // the plate's edge and padding
        constexpr float headTop = 9.0f, headHeight = 26.0f, headMiddle = headTop + headHeight * 0.5f;
        constexpr float rowTop = 43.0f, furtherTop = 121.0f;                 // the knobs' tops: the first line, the nine
        constexpr float knobSize = 44.0f, firstStep = 56.0f, furtherStep = 60.0f;
        constexpr float headGap = 8.0f;                                      // .ph's gap
        constexpr float moreGap = 8.0f + 12.0f;                              // the gap and .more's margin before "10 more"
        constexpr float plateShadow = 4.0f, floatShadow = 11.0f;             // how far under its plate each shadow reaches
        constexpr int firstCount = 5, furtherCount = 9;

        juce::Font moreFont() { return kit::cssFont(kit::Face::labelBold, 10.5f, 0.0f); } // .more

        /** A cap's width (.cap2: a 1 px edge, 11 each side, the lens and its gap 14), on a whole pixel. */
        float capWidth(const juce::String& text, bool lens)
        {
            return std::ceil(2.0f + 22.0f + (lens ? 14.0f : 0.0f) + widthOf(type::cap(), text));
        }

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** The Arp's fourteen knobs in the engine's order (D392): the first five, then the nine "10 more" shows. Their
            whole names on the hint line and in the host, three lettered short on the panel (D395); their MCP names
            the bank's. */
        struct ArpSetting
        {
            const char* id;       // layer A's; arpOfLayer gives the sound's and layer B's
            const char* name;
            const char* lettered; // printed in place of the name, or empty
            const char* mcp;
        };
        const std::array<ArpSetting, ArpBox::arpKnobCount> arpSettings {{
            { ids::arpRateDivision, "Rate", "", "rate" },
            { ids::arpPattern, "Pattern", "", "pattern" },
            { ids::arpOctaveRange, "Octaves", "", "octaves" },
            { ids::arpGate, "Gate", "", "gate" },
            { ids::arpSwing, "Swing", "", "swing" },
            { ids::arpChance, "Chance", "", "chance" },
            { ids::arpRatchetCount, "Ratchet", "", "ratchet" },
            { ids::arpRatchetChance, "Ratchet Chance", "Ratch Prob", "ratchetChance" },
            { ids::arpAccentEvery, "Accent Every", "Acc Every", "accentEvery" },
            { ids::arpAccentAmount, "Accent Amount", "Accent", "accent" },
            { ids::arpRhythm, "Rhythm", "", "rhythm" },
            { ids::arpEuclideanPulses, "Pulses", "", "pulses" },
            { ids::arpEuclideanSteps, "Steps", "", "steps" },
            { ids::arpEuclideanRotation, "Rotation", "", "rotation" },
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
    }

    bool arpIsOn(SynthAudioProcessor& synth, int arp) { return isOn(arpParameter(synth, arp, ids::arpEnabled)); }

    void toggleArpInView(SynthAudioProcessor& synth) { flip(synth, arpParameter(synth, arpInView(synth), ids::arpEnabled)); }

    juce::String arpSwitchWords(SynthAudioProcessor& synth)
    {
        const int arp = arpInView(synth);
        return arpHeadOf(arp) + ": " + switchTail(arpIsOn(synth, arp));
    }

    /** "10 more" and "Less", and the Arp plate's ground for its hint line: a spot with no drawing of its own. */
    class ArpBox::Spot final : public juce::Component, public Clickable
    {
    public:
        explicit Spot(bool clicks) : clickable(clicks)
        {
            setMouseClickGrabsKeyboardFocus(false); // the board gives the keys to the editor (Board::mouseDown)
            setWantsKeyboardFocus(clicks);           // WP12: one that clicks is a button on the keys
            if (clicks)
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        std::function<void()> onClick;

        void click() override
        {
            if (onClick)
                onClick();
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! clickable || ! focus::isPressKey(key))
                return false;
            click();
            return true;
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (clickable && ! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::function<bool()> isOpen; // a fold's state for the screen reader (WP12)

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            if (! clickable)
                return createIgnoredAccessibilityHandler(*this); // the plate's ground: not in the tree
            if (isOpen)
                return focus::foldHandler(*this, isOpen, [this] { click(); });
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        const bool clickable;
    };

    ArpBox::ArpBox(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), synth(s), model(m), map(names), actions(std::move(a)),
          onSwitch(skin(), repaints(), "Off", true),
          latch(skin(), repaints(), "Latch", true),
          newPatterns(skin(), repaints(), "New Patterns", true),
          learn(skin(), repaints(), "Learn", true)
    {
        // it floats over the list's panel and, open, over the hint line, with the unfolded card's shadow (D395)
        makeSeeThrough();
        arpSpot = std::make_unique<Spot>(false);
        addAndMakeVisible(*arpSpot); // first: under the knobs and caps
        more = std::make_unique<Spot>(true);

        const auto clicked = [this]
        {
            if (actions.changed)
                actions.changed();
        };
        // the switch reads "On" with its lens lit, "Off" unlit (D415); it switches the arp the top bar's cap does
        onSwitch.lit = [this] { return arpIsOn(synth, shownArp); };
        onSwitch.onClick = [this, clicked] { toggleArpInView(synth); clicked(); };
        latch.lit = [this] { return isOn(arpParameter(synth, shownArp, ids::arpLatch)); };
        latch.onClick = [this, clicked] { flip(synth, arpParameter(synth, shownArp, ids::arpLatch)); clicked(); };
        newPatterns.lit = [this] { return isOn(arpParameter(synth, shownArp, ids::arpNewPatterns)); };
        newPatterns.onClick = [this, clicked] { flip(synth, arpParameter(synth, shownArp, ids::arpNewPatterns)); clicked(); };
        // Learn: lit only while it listens; the chord played sets Chord to "Learned" and Learn off (D392, D395)
        learn.lit = [this] { return isOn(chordSetting("learn")); };
        learn.onClick = [this, clicked] { flip(synth, chordSetting("learn")); clicked(); };
        more->onClick = [this] { setOpen(! open); };
        // WP12: switches for the screen reader, the On/Off cap spoken as "Arp"; "10 more" a fold
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn })
            b->kind = CapButton::Kind::toggle;
        onSwitch.speakAs("Arp");
        learn.speakAs("Chord learn");
        more->setTitle("More arp settings");
        more->isOpen = [this] { return open; };
        for (auto* b : { &onSwitch, &latch, &learn })
            addAndMakeVisible(*b);
        addChildComponent(newPatterns);
        addAndMakeVisible(*more);

        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true; // D404: pale while the arp is off, Pulses to Rotation while Rhythm is Straight
            const int at = static_cast<int>(i);
            const auto topLeft = at < firstCount ? juce::Point<float>(inner + 2.0f + firstStep * static_cast<float>(at), rowTop)
                               : at < arpKnobCount ? juce::Point<float>(inner + 2.0f + furtherStep * static_cast<float>(at - firstCount), furtherTop)
                                                   : juce::Point<float>(chordX + inner + 2.0f + firstStep * static_cast<float>(at - arpKnobCount), rowTop);
            knob->setBounds(whole(Knob::boxOf(topLeft, knobSize)));
            if (at < arpKnobCount)
            {
                knob->name = arpSettings[i].name;
                knob->lettered = arpSettings[i].lettered;
            }
            else
                knob->name = at == arpKnobCount ? "Chord" : "Strum";
            // WP11: the place as printed, the setting by its whole name, "Arp · Rate: 1/16", "Chord: Minor 7"
            knob->describe = [this, at] { return knobPlace(at) + ": " + pool[static_cast<std::size_t>(at)]->valueText(); };
            // D429: a right click learns the setting, as macros 5 to 8 do (D380)
            knob->onMenu = [this, at]
            {
                auto& k = *pool[static_cast<std::size_t>(at)];
                if (actions.learnSettingMenu && k.parameter() != nullptr)
                    actions.learnSettingMenu(k.parameter()->getParameterID(), knobPlace(at), k);
            };
            if (at >= firstCount && at < arpKnobCount)
                addChildComponent(*knob); // shown with "10 more"
            else
                addAndMakeVisible(*knob);
            pool[i] = std::move(knob);
        }

        bindKnobs();
        shownOn = arpIsOn(synth, shownArp);
        layOutHead();
        setBounds(boundsOnBoard());

        map.add("arpBox", *this, [this] { return juce::String("the Arp and Chord box, ") + (open ? "open" : "folded"); });
        map.add("arp.on", onSwitch, [this]
        {
            return "switch, " + arpHeadOf(shownArp) + " " + (shownOn ? "On, its lens lit (a click switches the arp off)" : "Off, its lens unlit (a click switches the arp on)");
        });
        map.add("arp.latch", latch, [this] { return juce::String("switch, Latch ") + (latch.isLit() ? "on, lit (a click switches it off)" : "off (a click switches it on)"); });
        map.add("arp.newPatterns", newPatterns, [this]
        {
            return juce::String("switch, New Patterns ") + (newPatterns.isLit() ? "on, lit (a click switches it off)" : "off (a click switches it on)")
                   + (open ? "" : ", shown with 10 more open");
        });
        map.add("arp.more", *more, [this]
        {
            return open ? juce::String("button, Less (a click folds the box)") : juce::String("button, 10 more (a click unfolds the box one line downward)");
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
            return juce::String("switch, Learn ") + (learn.isLit() ? "lit: listening, play a chord (a click cancels)" : "off (a click listens for a chord)");
        });

        readValues();
        poll();
    }

    ArpBox::~ArpBox()
    {
        for (auto& k : pool)
            map.remove(*k);
        if (more != nullptr)
            map.remove(*more);
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn })
            map.remove(*b);
        map.remove(*this);
    }

    juce::Rectangle<int> ArpBox::boundsOnBoard() const
    {
        return { boardX, boardY, width, static_cast<int>(open ? openHeight + floatShadow : foldedHeight + plateShadow) };
    }

    juce::Rectangle<float> ArpBox::arpPlate() const { return { 0.0f, 0.0f, arpWidth, open ? openHeight : foldedHeight }; }
    juce::Rectangle<float> ArpBox::chordPlate() const { return { chordX, 0.0f, chordWidth, foldedHeight }; }

    bool ArpBox::hitTest(int x, int y)
    {
        const juce::Point<float> at { static_cast<float>(x), static_cast<float>(y) };
        return arpPlate().contains(at) || chordPlate().contains(at);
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
            k.band = skin().colours.valueBand;
            k.bind(p);
            k.setTitle(k.name);
            k.setHelpText(k.hint());
        }
    }

    void ArpBox::layOutHead()
    {
        // The Arp's head as the drawing's flex row lays it, each cap on whole pixels: its head, the switch, Latch, New
        // Patterns while open, 8 apart; at its right "10 more" or "Less", and 20 before it "sets both layers" on the
        // sound's arp. The Chord's: its head, and Learn ending at its right.
        const auto silk = type::silk();
        float x = std::round(inner + widthOf(silk, letteredHead(arpHeadOf(shownArp))) + headGap);
        const auto place = [&x](CapButton& b, bool shown)
        {
            const juce::Rectangle<float> r { x, headTop, capWidth(b.text(), b.hasLens()), headHeight };
            if (shown)
                x = r.getRight() + headGap;
            b.setBounds(whole(r));
            b.setVisible(shown);
            return r;
        };
        onSwitch.setText(shownOn ? "On" : "Off");
        onArea = place(onSwitch, true);
        latchArea = place(latch, true);
        newPatternsArea = place(newPatterns, open);
        const juce::String moreWords = open ? "Less" : "10 more";
        const float moreWidth = widthOf(moreFont(), moreWords);
        moreX = arpWidth - inner - moreWidth;
        setsX = moreX - moreGap - widthOf(silk, "Sets both layers");
        more->setBounds(whole({ moreX - 3.0f, headTop, moreWidth + 6.0f, headHeight }));
        const float learnWidth = capWidth(learn.text(), true);
        learnArea = { chordX + chordWidth - inner - learnWidth, headTop, learnWidth, headHeight };
        learn.setBounds(whole(learnArea));
        arpSpot->setBounds(whole(arpPlate()));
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
        set(*more, head + dot + (open ? "click: show less" : "click: show all 10 more"));
        set(*arpSpot, shownArp == ids::soundArp ? head + dot + "sets both layers" : head);
        set(learn, chordHeadOf(shownArp) + dot + "Learn: " + (isOn(chordSetting("learn")) ? "play a chord" + dot + "click: cancel" : "off" + dot + "click: on"));
    }

    void ArpBox::setOpen(bool now)
    {
        if (now == open)
            return;
        open = now;
        for (int i = firstCount; i < arpKnobCount; ++i)
            pool[static_cast<std::size_t>(i)]->setVisible(open);
        layOutHead();
        setBounds(boundsOnBoard());
        remake();
    }

    void ArpBox::lookAgain()
    {
        // the theme's band; another arp in view (a layer's Own arp, the layer tab last in view)
        for (auto& k : pool)
            k->band = skin().colours.valueBand;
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

    void ArpBox::readValues()
    {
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
        // Own arp switched, or another layer tab last in view: the box edits that arp now, its heads say so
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
            // "On" and "Off" differ in width: Latch and New Patterns move with it
            shownOn = ! shownOn;
            layOutHead();
            remake();
        }
        for (auto* b : { &onSwitch, &latch, &newPatterns, &learn })
            b->refresh();
        showSwitchWords();
    }

    void ArpBox::paintStill(juce::Graphics& g)
    {
        const auto& p = skin().colours;
        // the Arp plate: a plate folded; open, it floats with the unfolded card's shadow (D395)
        const auto arp = arpPlate();
        if (open)
        {
            kit::noteDrawn("plate", arp);
            kit::drawFloatShadow(g, skin(), arp, 6.0f);
            g.setColour(p.plate);
            g.fillRoundedRectangle(arp, 6.0f);
            g.setColour(p.plateEdge);
            g.drawRoundedRectangle(arp.reduced(0.5f), 5.5f, 1.0f);
        }
        else
            kit::drawPlate(g, skin(), arp, false);
        kit::drawPlate(g, skin(), chordPlate(), false);

        // the heads, every word's capitals on the head's middle (D406)
        const auto silk = type::silk();
        letterCaps(g, silk, p.ink, letteredHead(arpHeadOf(shownArp)), inner, headMiddle);
        onSwitch.paintStill(g, onArea);
        latch.paintStill(g, latchArea);
        if (open)
            newPatterns.paintStill(g, newPatternsArea);
        if (shownArp == ids::soundArp)
            letterCaps(g, silk, p.dim, "Sets both layers", setsX, headMiddle);
        letterCaps(g, moreFont(), p.dim, open ? "Less" : "10 more", moreX, headMiddle);
        letterCaps(g, silk, p.ink, letteredHead(chordHeadOf(shownArp)), chordX + inner, headMiddle);
        learn.paintStill(g, learnArea);

        // each knob's still part and its name under it, pale while it does nothing (D404)
        for (const auto& k : pool)
        {
            if (! k->isVisible())
                continue;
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
        // "Arp (the sound's, sets both layers): On, Latch off, Rate 1/16, …; folded (10 more unfolds it); Chord: Chord Off,
        // Strum 0.0 ms, Learn off"
        juce::StringArray arp;
        arp.add(shownOn ? "On" : "Off");
        arp.add(juce::String("Latch ") + (latch.isLit() ? "on" : "off"));
        if (open)
            arp.add(juce::String("New Patterns ") + (newPatterns.isLit() ? "on" : "off"));
        const auto knobWords = [](const Knob& k)
        {
            return k.name + " " + k.valueText() + (k.idle() ? " (idle: " + k.idleWords() + ")" : juce::String());
        };
        for (int i = 0; i < arpKnobCount; ++i)
            if (i < firstCount || open)
                arp.add(knobWords(*pool[static_cast<std::size_t>(i)]));
        juce::StringArray chord;
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount)]));
        chord.add(knobWords(*pool[static_cast<std::size_t>(arpKnobCount + 1)]));
        chord.add(juce::String("Learn ") + (learn.isLit() ? "lit, listening for a chord" : "off"));
        return arpHeadOf(shownArp) + (shownArp == ids::soundArp ? " (the sound's arp, sets both layers): " : " (the layer's own arp): ")
               + arp.joinIntoString(", ") + "; " + (open ? "open (Less folds it)" : "folded (10 more unfolds it)") + "; "
               + chordHeadOf(shownArp) + ": " + chord.joinIntoString(", ");
    }
}
