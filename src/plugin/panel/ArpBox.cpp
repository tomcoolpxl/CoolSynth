#include "plugin/panel/ArpBox.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpPattern.h"
#include "plugin/panel/ArpScreen.h"
#include "plugin/panel/ArpStepGrid.h"
#include "synth/v3/LiveTap.h"
#include "plugin/panel/ChordKeys.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "synth/v3/ChordMemory.h"

/*
    Layout (0.29.0, the designer's page of 20 December: index.html's Play markup and its CSS lines 79 to 111; ClosedLid.h
    for the lanes), in the section's own coordinates. The kit lays a card's row from his knob-x less half a pitch: each
    knob takes a pitch of 54, an upright switch 48 (his span 0.8889), a separator its width; each sits in the middle of
    its room, the knobs' middles 27 under the card's top.
    - The Arp card (907 by 85; his 871 and 0.31.0's layer choice, 36): Arp 27, the layer choice A, B, A+B (three small
      buttons 34 by 20 stacked from x 60, centred in the card's height), then his row 36 on: Hold 111, a separator 21
      (its line at 145.5), Div 183, Pattern 237, Oct 291, Gate 345, Swing 399, Chance 453, Rotate 507 (Offset before 0.34.0), a separator 21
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
        // 0.32.0 (the owner's pick A of 22 December): the layer choice the EG card's Target switch, its words A, B and
        // A+B, "Plays" on the switches' name line, 10 after the Arp's room and 10 before Hold's: 38 more than 0.31.0's 36
        constexpr float layersShift = 74.0f, playsPillX = 88.0f;
        // 0.34.0 (D664): Offset, "Rotate" now, in the Euclid group after the Euclid switch: the separator 54 earlier
        // (454.5), Euclid at 489, Rotate at 540, the group's foot where it was (577.5)
        constexpr float arpPillX = 27.0f, holdPillX = 75.0f + layersShift, euclidPillX = 489.0f + layersShift;
        // the three stacked, joined as the Voices card's A | B, 34 by 20 each, from 60 (4 past the Arp's Off) and centred in
        // the card's height
        constexpr float playsLineHeight = 13.0f; // the Target switch's word lines, 13 high over the pill's 38 // 0.31.0: 7 after Arp's words (45), 7 before Hold's pill (93)
        constexpr std::array<float, ArpBox::arpKnobCount> arpKnobX { 147.0f + layersShift, 201.0f + layersShift, 255.0f + layersShift, 309.0f + layersShift,
                                                                     363.0f + layersShift, 417.0f + layersShift, 540.0f + layersShift, 630.0f + layersShift,
                                                                     684.0f + layersShift, 774.0f + layersShift, 828.0f + layersShift };
        constexpr std::array<float, 4> arpSeparatorX { 109.5f + layersShift, 454.5f + layersShift, 577.5f + layersShift, 721.5f + layersShift };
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
        // 0.34.0 (D665): the Voices card went to the Layer lane (Rack's row 3), which the Play view shows under its lanes
        // 0.32.0: a card's side column, the rack's 21, at the Arp's and the Chord's right; the wide Chord's keys
        constexpr float sideColumn = 21.0f, keysInset = 8.0f;
        // an upright switch: its room 44 wide (his), the pill 14 by 38, its words 4 right of it; its name 8 under a knob's.
        // 0.31.0 (the designer's point 1): the pill and its words 8 lower than 0.29.0's, its name where it was
        constexpr float pillRoom = 44.0f, pillW = 14.0f, pillH = 38.0f, pillWordsGap = 4.0f, pillNameDrop = 8.0f, pillDrop = 8.0f;

        // 0.33.0 (D655, D658): the enhanced card, the drawing arp-enhanced-2 of 22 December (its card 966 by 192, the
        // app's 199: the second row, its captions and hair lines 4 lower, the grid 7 taller, ‹ Fold 7 lower). The
        // controls' middles: the first row at 30 (Arp 30, Plays 88, Hold 146, Div 222, Pattern 276, Oct 330, Steps 384),
        // the second at 126 (Gate 30, Swing 84, Chance 138, Rotate 192, Euclid 262, the trigger loop's Length 322 and
        // Triggers 376, the note loop's 444 and 498), each loop's caption over its two at 92; the hair lines at x 180
        // (10 to 78), 232 and 410 (106 to 174), and across at 88 from 8, 516 long; the grid's well at 538, 8.
        constexpr float enhancedRowY = 30.0f, enhancedRowTwoY = 126.0f, enhancedCaptionY = 92.0f;
        // 0.34.0 (D664): Rotate (Offset before) after Euclid in its group: the hair line at 178 (232 before), Euclid 212, Rotate 262
        constexpr float enhancedPillX[] { 30.0f, 146.0f, 212.0f }; // Arp, Hold, Euclid
        constexpr float enhancedGroupLineX = 178.0f;
        // the eleven arp knobs' middles, in arpSettings' order, and Steps'
        constexpr std::array<juce::Point<float>, ArpBox::arpKnobCount> enhancedKnobAt {{
            { 222.0f, enhancedRowY }, { 276.0f, enhancedRowY }, { 330.0f, enhancedRowY }, { 30.0f, enhancedRowTwoY },
            { 84.0f, enhancedRowTwoY }, { 138.0f, enhancedRowTwoY }, { 262.0f, enhancedRowTwoY }, { 322.0f, enhancedRowTwoY },
            { 376.0f, enhancedRowTwoY }, { 444.0f, enhancedRowTwoY }, { 498.0f, enhancedRowTwoY } }};
        constexpr juce::Point<float> enhancedStepsAt { 384.0f, enhancedRowY };
        constexpr std::array<float, 2> enhancedCaptionMiddle { 349.0f, 471.0f };
        constexpr float gridX = 538.0f, gridY = 8.0f, gridW = 392.0f;
        constexpr float foldX = 8.0f, smallButtonH = 16.0f, foldUp = 2.0f, openUp = 8.0f;
        // the edge tab: 30 wide, ⌄ 10 high and ⌃ 12, centred on the card's bottom edge left of the › column
        constexpr float edgeW = 30.0f, edgeDownH = 10.0f, edgeUpH = 12.0f;
        // folded: the lane 102 wide (its card 68), the Arp switch in the card's middle, Open › 8 over its foot
        constexpr float foldedLaneWidth = 102.0f;


        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** 0.35.0 (D672, the drawing arp-notes of 23 December): the Pattern menu's groups in its two columns, each
            order by its index (ArpPatternChoice), and its picture: which of four held notes each of eight steps plays
            (0 the lowest), as the engine walks them (As Played and the randoms: an example). */
        struct PatternGroup
        {
            const char* name;
            std::vector<int> orders;
        };
        const std::array<std::vector<PatternGroup>, 2> patternColumns {{
            { { "Up and down", { 0, 1, 2, 11, 12, 13 } }, { "Thumb and pinky", { 14, 15, 16, 17 } } },
            { { "Outside in", { 4, 7, 6, 5, 18 } }, { "Played and random", { 3, 8, 9 } }, { "All at once", { 10 } } },
        }};
        constexpr std::array<std::array<int, 8>, coolsynth::parameters::arpPatternChoiceCount> patternPictures {{
            { 0, 1, 2, 3, 0, 1, 2, 3 }, // Up
            { 3, 2, 1, 0, 3, 2, 1, 0 }, // Down
            { 0, 1, 2, 3, 2, 1, 0, 1 }, // Up/Down
            { 2, 0, 3, 1, 2, 0, 3, 1 }, // As Played
            { 0, 3, 1, 2, 0, 3, 1, 2 }, // Converge
            { 2, 1, 3, 0, 2, 1, 3, 0 }, // Diverge
            { 0, 3, 1, 2, 0, 3, 1, 2 }, // Inside
            { 3, 0, 2, 1, 3, 0, 2, 1 }, // Outside
            { 2, 0, 3, 3, 1, 0, 2, 1 }, // Random
            { 0, 1, 2, 1, 2, 3, 2, 1 }, // Random Walk
            { -1, -1, -1, -1, -1, -1, -1, -1 }, // Chord: every note on every other step
            { 3, 2, 1, 0, 1, 2, 3, 2 }, // Down/Up
            { 0, 1, 2, 3, 3, 2, 1, 0 }, // Up then Down
            { 3, 2, 1, 0, 0, 1, 2, 3 }, // Down then Up
            { 0, 1, 0, 2, 0, 3, 0, 1 }, // Thumb Up
            { 0, 3, 0, 2, 0, 1, 0, 3 }, // Thumb Down
            { 0, 3, 1, 3, 2, 3, 0, 3 }, // Pinky Up
            { 2, 3, 1, 3, 0, 3, 2, 3 }, // Pinky Down
            { 1, 2, 0, 3, 1, 2, 0, 3 }, // Diverge Up
        }};
        constexpr float patternPictureWidth = 44.0f;

        /** An order's picture in `r` (44 by 18): a block 4 by 2.5 a note, 5 apart, a row 4 apart from the foot. */
        void paintPatternPicture(juce::Graphics& g, juce::Rectangle<float> r, int order, juce::Colour ink)
        {
            if (! juce::isPositiveAndBelow(order, static_cast<int>(patternPictures.size())))
                return;
            g.setColour(ink);
            const auto block = [&](int step, int row)
            {
                g.fillRoundedRectangle({ r.getX() + 2.0f + 5.0f * static_cast<float>(step), r.getY() + 13.25f - 4.0f * static_cast<float>(row), 4.0f, 2.5f }, 1.25f);
            };
            if (order == static_cast<int>(coolsynth::parameters::ArpPatternChoice::chord))
            {
                for (int step = 0; step < 8; step += 2)
                    for (int row = 0; row < 4; ++row)
                        block(step, row);
                return;
            }
            for (int step = 0; step < 8; ++step)
                block(step, patternPictures[static_cast<std::size_t>(order)][static_cast<std::size_t>(step)]);
        }

        /** A part the MCP clicks that the mouse never meets (it takes no mouse): its click does `onClick`. */
        class ClickSpot final : public juce::Component, public Clickable
        {
        public:
            ClickSpot()
            {
                setInterceptsMouseClicks(false, false);
                setWantsKeyboardFocus(false);
                setAccessible(false); // the MCP's alone: a screen reader reaches the list through the Pattern knob
            }
            void click() override
            {
                if (onClick)
                    onClick();
            }
            std::function<void()> onClick;
        };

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
            { ids::arpOffset, "Rotate", "Rotate", "rotation" }, // 0.34.0 (D664): "Rotate", in the Euclid group (was "Offset")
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

        /** A setting that runs as far below 0 as above (Strum, Rotate) starts its band at its 0, as the rack's knobs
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

    /** 0.32.0: a side column's spot, its › or ‹ (the arrow in the kept image): a click calls `onClick`. */
    class SideClick final : public juce::Component, public Clickable
    {
    public:
        SideClick()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setWantsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        std::function<void()> onClick;
        void click() override
        {
            if (onClick)
                onClick();
        }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()) && onClick)
                onClick();
        }
        /** A button to a screen reader, named by its title ("Arp full view"), pressed as a click. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }
    };

    /** 0.32.0 (D647): the Arp's or the Chord's full view, over both rows of lanes, which dim. Its head line: the light
        and the name, every switch and stepped choice (the Arp: On, Hold, Euclid, Plays A / B / A+B, Div, Pattern, Oct;
        the Chord: On, Learn, Chord), × at the right, a hair line under; below, the screen kept since 0.29.0 large at the
        left (the Arp's pattern, the Chord's keys) and the knobs in their groups. ×, Escape or a click on the dimmed rows
        closes it. */
    class ArpBox::FullView final : public juce::Component, public Clickable
    {
    public:
        explicit FullView(ArpBox& b) : box(b), screen(b.skin()), keys(b.skin()), close(b.skin(), b.repaints(), juce::String(juce::CharPointer_UTF8("\xc3\x97")), false)
        {
            setWantsKeyboardFocus(false);
            setMouseClickGrabsKeyboardFocus(false);
            screen.useRepaints(b.repaints());
            addChildComponent(screen);
            addChildComponent(keys);
            close.small = true;
            close.speakAs("Close");
            close.onClick = [this] { box.closeFull(); };
            addAndMakeVisible(close);
        }

        ~FullView() override { forget(); }

        void forget()
        {
            for (auto& item : head)
                box.map.remove(*item.button);
            for (auto& k : knobs)
                box.map.remove(*k);
            box.map.remove(close);
            box.map.remove(screen);
            box.map.remove(keys);
            box.map.remove(*this);
        }

        struct HeadItem
        {
            std::unique_ptr<CapButton> button;
            juce::String id, name;
            int kind = 0; // 0 a switch, 1 a choice (its list), 2 one of Plays A, B, A+B
            int choice = 0;
        };

        void show(Full what)
        {
            forget();
            head.clear();
            knobs.clear();
            groups.clear();
            kind = what;
            if (what == Full::none)
            {
                setVisible(false);
                return;
            }
            setBounds(box.getLocalBounds());
            const bool arp = what == Full::arp;
            const auto base = juce::String(arp ? "arp" : "chord") + ".full";
            const auto addSwitch = [&](const juce::String& id, const juce::String& name)
            {
                HeadItem item { std::make_unique<CapButton>(box.skin(), box.repaints(), name, false), id, name, 0, 0 };
                item.button->switchDot = true;
                item.button->small = true;
                item.button->kind = CapButton::Kind::toggle;
                item.button->lit = [this, id] { return isOn(box.parameter(id)); };
                item.button->onClick = [this, id] { flip(box.synth, box.parameter(id)); box.poll(); };
                head.push_back(std::move(item));
            };
            const auto addChoice = [&](const juce::String& id, const juce::String& name)
            {
                HeadItem item { std::make_unique<CapButton>(box.skin(), box.repaints(), name, false), id, name, 1, 0 };
                item.button->small = true;
                head.push_back(std::move(item));
            };
            if (arp)
            {
                addSwitch(ids::arpEnabled, "On");
                addSwitch(ids::arpLatch, "Hold");
                addSwitch(ids::arpRhythm, "Euclid");
                for (int i = 0; i < 3; ++i)
                {
                    const juce::String words = i == 0 ? "A" : i == 1 ? "B" : "A+B";
                    HeadItem item { std::make_unique<CapButton>(box.skin(), box.repaints(), words, false), ids::arpLayers, "Plays " + words, 2, i };
                    item.button->small = true;
                    item.button->fillWhenLit = true;
                    item.button->kind = CapButton::Kind::radio;
                    item.button->lit = [this, i] { return box.layersNow() == i; };
                    item.button->onClick = [this, i] { box.chooseLayers(i); box.poll(); };
                    head.push_back(std::move(item));
                }
                addChoice(ids::arpRateDivision, "Div");
                addChoice(ids::arpPattern, "Pattern");
                addChoice(ids::arpOctaveRange, "Oct");
            }
            else
            {
                addSwitch(pv::soundChordParameterId("on"), "On");
                addSwitch(pv::soundChordParameterId("learn"), "Learn");
                addChoice(pv::soundChordParameterId("type"), "Chord");
            }
            for (auto& item : head)
            {
                if (item.kind == 1)
                    item.button->onClick = [this, &item] { showChoice(item); };
                addAndMakeVisible(*item.button);
            }
            // the knobs below, in their groups
            const auto addKnob = [&](const juce::String& id, const juce::String& name, const juce::String& whole)
            {
                auto k = std::make_unique<Knob>(box.skin(), box.model, box.repaints(), knobSize, false);
                k->showsIdle = true;
                k->name = name;
                auto* p = box.parameter(id);
                k->steps = p != nullptr ? stopsOf(*p) : 0;
                k->bandFrom = p != nullptr ? bandFromOf(*p) : 0.0f;
                k->band = box.skin().colours.arp;
                k->bind(p);
                k->setTitle(whole);
                k->ground = Knob::Ground::floating;
                addAndMakeVisible(*k);
                knobs.push_back(std::move(k));
            };
            if (arp)
            {
                groups = { { "Pattern", 4 }, { "Trigger loop", 2 }, { "Note loop", 2 } };
                for (int i = 3; i < arpKnobCount; ++i)
                    addKnob(arpSettings[static_cast<std::size_t>(i)].id, arpSettings[static_cast<std::size_t>(i)].name, arpSettings[static_cast<std::size_t>(i)].whole);
            }
            else
            {
                groups = { { "Chord", 1 } };
                addKnob(pv::soundChordParameterId("strum"), "Strum", "Strum");
            }
            screen.setVisible(arp);
            keys.setVisible(! arp);
            layOut();
            // its names: arp.full, arp.full.close, arp.full.screen, arp.full.head.<name>, arp.full.knob.N
            box.map.add(base, *this, [this, arp]
            {
                return juce::String(arp ? "full view, Arp" : "full view, Chord") + ", " + juce::String(juce::roundToInt(card.getWidth())) + " by "
                       + juce::String(juce::roundToInt(card.getHeight())) + ", its head: " + headWords().joinIntoString(", ") + ", "
                       + juce::String(static_cast<int>(knobs.size())) + (knobs.size() == 1 ? " knob" : " knobs")
                       + ", the rows dimmed (x, Escape or a click on the dimmed rows closes it)";
            });
            box.map.add(base + ".close", close, [] { return juce::String("button, x: closes the full view"); });
            if (arp)
                box.map.add(base + ".screen", screen, [this] { return "screen, " + screen.says(); });
            else
                box.map.add(base + ".keys", keys, [this] { return "screen, " + keys.says(); });
            for (auto& item : head)
            {
                auto* b = item.button.get();
                const auto name = item.name.removeCharacters(" +");
                box.map.add(base + ".head." + (item.kind == 2 ? "plays" + juce::String(item.choice == 0 ? "A" : item.choice == 1 ? "B" : "AB") : name), *b,
                            [this, b, kindOf = item.kind, id = item.id, words = item.name]
                {
                    auto* p = box.parameter(id);
                    if (kindOf == 0)
                        return "switch, " + words + ": " + (isOn(p) ? "on" : "off") + " (a click switches it)";
                    if (kindOf == 2)
                        return "button, " + words + (b->isLit() ? ": lit" : ": unlit") + " (a click chooses it)";
                    return "button, " + words + ": " + (p != nullptr ? p->getCurrentValueAsText() : juce::String()) + " (a click opens its list)";
                });
            }
            for (std::size_t i = 0; i < knobs.size(); ++i)
            {
                auto* k = knobs[i].get();
                box.map.add(base + ".knob." + juce::String(static_cast<int>(i) + 1), *k, [k] { return "knob, " + k->getTitle() + " = " + k->valueText(); });
            }
            poll();
            setVisible(true);
            toFront(false);
        }

        void layOut()
        {
            const auto all = getLocalBounds().toFloat();
            const bool arp = kind == Full::arp;
            const float w = arp ? all.getWidth() - 16.0f : 520.0f;
            const float x = arp ? all.getX() + 8.0f : juce::jmin(box.chordLane().getX(), all.getRight() - 8.0f - w);
            card = { x, all.getY() + 6.0f, w, all.getHeight() - 12.0f };
            screenArea = { card.getX() + 12.0f, card.getY() + headLine + 8.0f, arp ? 380.0f : 240.0f, card.getHeight() - headLine - 20.0f };
            screen.setBounds(screenArea.getSmallestIntegerContainer());
            keys.setBounds(screenArea.getSmallestIntegerContainer());
            close.setBounds(juce::Rectangle<float>(card.getRight() - 30.0f, card.getY() + headLine * 0.5f - 11.0f, 22.0f, 22.0f).getSmallestIntegerContainer());
            placeHead();
            // the groups: each its name over its knobs, 64 apart, 24 between groups
            float gx = screenArea.getRight() + 28.0f;
            std::size_t k = 0;
            groupAreas.clear();
            for (const auto& [name, count] : groups)
            {
                const float gw = 64.0f * static_cast<float>(count);
                groupAreas.push_back({ gx, screenArea.getY(), gw - 10.0f, 14.0f });
                for (int i = 0; i < count && k < knobs.size(); ++i, ++k)
                {
                    const juce::Point<float> centre { gx + 32.0f + 64.0f * static_cast<float>(i) - 5.0f, screenArea.getY() + 56.0f };
                    knobs[k]->setBounds(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize).getSmallestIntegerContainer());
                }
                gx += gw + 24.0f;
            }
        }

        void placeHead()
        {
            const float nameRoom = widthOf(kit::cssFont(kit::Face::labelBold, 12.0f, 0.0f), kind == Full::arp ? "Arp" : "Chord");
            float x = card.getX() + 30.0f + nameRoom + 16.0f;
            const float right = card.getRight() - 36.0f;
            for (auto& item : head)
            {
                auto* p = box.parameter(item.id);
                juce::String words = item.kind == 1 && p != nullptr ? item.name + " " + p->getCurrentValueAsText() + juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")) : item.kind == 2 ? item.button->text() : item.name;
                if (item.kind == 2 && item.choice == 0)
                {
                    playsLabelX = x;
                    x += widthOf(kit::cssFont(kit::Face::label, 11.0f), "Plays") + 6.0f;
                }
                item.button->setText(words);
                const float bw = item.kind == 0 ? CapButton::switchWidth(words) : item.kind == 2 ? 30.0f + (item.choice == 2 ? 8.0f : 0.0f) : CapButton::plainWidth(words);
                const bool fits = x + bw <= right;
                item.button->setVisible(fits);
                item.button->setBounds(juce::Rectangle<float>(x, card.getY() + headLine * 0.5f - 11.0f, bw, 22.0f).getSmallestIntegerContainer());
                x += bw + (item.kind == 2 && item.choice < 2 ? 0.0f : 6.0f);
            }
        }

        void showChoice(HeadItem& item)
        {
            auto* p = box.parameter(item.id);
            if (p == nullptr)
                return;
            if (item.id == ids::arpPattern) // 0.35.0 (D672): the Pattern menu with its pictures, as the card's
            {
                box.openPatternMenu(*item.button);
                return;
            }
            juce::StringArray names;
            int first = 0, ticked = -1;
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p))
            {
                names = c->choices;
                ticked = c->getIndex();
            }
            else if (auto* n = dynamic_cast<juce::AudioParameterInt*>(p))
            {
                first = n->getRange().getStart();
                for (int v = first; v <= n->getRange().getEnd(); ++v)
                    names.add(juce::String(v));
                ticked = n->get() - first;
            }
            Menu::Spec spec;
            spec.choice = true;
            spec.mapName = juce::String(kind == Full::arp ? "arp" : "chord") + ".full.head." + item.name.removeCharacters(" ") + ".menu";
            Menu::Column column;
            for (int i = 0; i < names.size(); ++i)
            {
                Menu::Item row;
                row.text = names[i];
                row.id = i + 1;
                row.ticked = i == ticked;
                column.items.push_back(row);
            }
            spec.columns.push_back(column);
            Menu::showFor(*item.button, spec, [this, p, first](int id)
            {
                if (id <= 0)
                    return;
                const float plain = dynamic_cast<juce::AudioParameterChoice*>(p) != nullptr ? static_cast<float>(id - 1) : static_cast<float>(first + id - 1);
                box.synth.performUndoableEdit(p->getName(64), [p, value = p->convertTo0to1(plain)]
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost(value);
                    p->endChangeGesture();
                });
                poll();
            });
        }

        juce::StringArray headWords() const
        {
            juce::StringArray out;
            for (const auto& item : head)
            {
                if (! item.button->isVisible())
                    continue;
                auto* p = box.parameter(item.id);
                if (item.kind == 0)
                    out.add(item.name + ": " + (isOn(p) ? "on" : "off"));
                else if (item.kind == 2)
                {
                    if (item.button->isLit())
                        out.add("Plays: " + item.button->text());
                }
                else
                    out.add(item.name + ": " + (p != nullptr ? p->getCurrentValueAsText() : juce::String()));
            }
            return out;
        }

        /** The frame: the switches lit, the choices' values, the screen's pattern or the keys' chord, the knobs. */
        void poll()
        {
            if (kind == Full::none)
                return;
            bool moved = false;
            juce::String now;
            for (auto& item : head)
            {
                moved = item.button->refresh() || moved;
                if (auto* p = box.parameter(item.id))
                    now << p->getCurrentValueAsText() << "|";
            }
            if (now != valuesShown)
            {
                valuesShown = now;
                placeHead();
                moved = true;
            }
            if (kind == Full::arp)
                screen.showSettings(arppattern::fromParameters(box.synth.getValueTreeState()), arpIsOn(box.synth));
            else
                keys.showChord(box.chordTypeNow(), box.learnedNow());
            for (auto& k : knobs)
                moved = (k->refresh() && k->takeIdleChange()) || moved;
            if (moved)
                repaint();
        }

        void paint(juce::Graphics& g) override
        {
            const auto& skin = box.skin();
            const auto& p = skin.colours;
            g.setColour(p.panel.withAlpha(0.55f));
            g.fillRect(getLocalBounds());
            kit::noteDrawn("dim", getLocalBounds().toFloat(), "full view");
            kit::drawSoftShadow(g, skin, card, 6.0f);
            g.setColour(p.floatGround);
            g.fillRoundedRectangle(card, 6.0f);
            kit::noteDrawn("plate", card, kind == Full::arp ? "Arp full view" : "Chord full view");
            // the light and the name
            const bool on = kind == Full::arp ? arpIsOn(box.synth) : isOn(box.chordSetting("on"));
            const juce::Point<float> lamp { card.getX() + 15.0f, card.getY() + headLine * 0.5f };
            kit::drawPowerDot(g, skin, lamp, on, p.arp);
            const auto nameFont = kit::cssFont(kit::Face::labelBold, 12.0f, 0.0f);
            letter(g, nameFont, p.ink, kind == Full::arp ? "Arp" : "Chord", card.getX() + 30.0f, card.getY() + headLine * 0.5f);
            for (const auto& item : head)
                if (item.button->isVisible())
                {
                    item.button->paintStill(g, item.button->getBounds().toFloat());
                    kit::noteDrawn("button", item.button->getBounds().toFloat(), item.name);
                }
            if (kind == Full::arp && playsLabelX > 0.0f)
                letter(g, kit::cssFont(kit::Face::label, 11.0f), p.dim, "Plays", playsLabelX, card.getY() + headLine * 0.5f);
            close.paintStill(g, close.getBounds().toFloat());
            g.setColour(p.hair);
            g.fillRect(card.getX() + 9.0f, card.getY() + headLine - 1.0f, card.getWidth() - 18.0f, 1.0f);
            kit::noteDrawn("rule", { card.getX() + 9.0f, card.getY() + headLine - 1.0f, card.getWidth() - 18.0f, 1.0f }, "head line");
            kit::drawScreen(g, skin, screenArea);
            std::size_t gi = 0;
            for (const auto& [name, count] : groups)
            {
                if (gi < groupAreas.size())
                {
                    const auto a = groupAreas[gi];
                    letter(g, kit::cssFont(kit::Face::labelBold, 10.0f, 0.0f), p.dim, name, a.getX(), a.getCentreY(), a.getWidth());
                    kit::noteDrawn("group", a, name);
                }
                ++gi;
            }
            for (const auto& k : knobs)
                box.paintKnob(g, *k);
            kit::drawRaisedEdge(g, skin, card, 6.0f);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.eventComponent == this && ! card.contains(e.position))
                box.closeFull();
        }

        /** The MCP's click on arp.full or chord.full: as a click on the dimmed rows, it closes. */
        void click() override { box.closeFull(); }

        ArpBox& box;
        Full kind = Full::none;
        juce::Rectangle<float> card, screenArea;
        std::vector<HeadItem> head;
        std::vector<std::unique_ptr<Knob>> knobs;
        std::vector<std::pair<juce::String, int>> groups;
        std::vector<juce::Rectangle<float>> groupAreas;
        ArpScreen screen;
        ChordKeys keys;
        CapButton close;
        juce::String valuesShown;
        float playsLabelX = -1.0f;
        static constexpr float headLine = 34.0f;
    };

    ArpBox::ArpBox(Context c, SynthAudioProcessor& s, coolsynth::ui::InterfaceModel& m, UiMap& names, Actions a)
        : Section(std::move(c)), fold(skin(), repaints(), juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9 Fold")), false),
          reopen(skin(), repaints(), juce::String(juce::CharPointer_UTF8("Open \xe2\x80\xba")), false),
          synth(s), model(m), map(names), actions(std::move(a)),
          onSwitch(skin(), repaints(), "Arp", false),
          arpOnA(skin(), repaints(), "A", false),
          arpOnB(skin(), repaints(), "B", false),
          arpOnBoth(skin(), repaints(), "A+B", false),
          hold(skin(), repaints(), "Hold", false),
          euclid(skin(), repaints(), "Euclid", false),
          chordOn(skin(), repaints(), "Chord", false),
          learn(skin(), repaints(), "Learn", false)
    {
        // it lies over the editor's section's ground; only its lanes are its own
        makeSeeThrough();
        lanesTop = closedLid::lanesTop;
        arpLaneSpot = std::make_unique<Spot>(false);
        chordLaneSpot = std::make_unique<Spot>(false);
        arpSpot = std::make_unique<Spot>(true);
        chordSpot = std::make_unique<Spot>(true);
        for (auto* spot : { arpLaneSpot.get(), chordLaneSpot.get(), arpSpot.get(), chordSpot.get() })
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
        lampDot = std::make_unique<LampDot>(skin());
        addAndMakeVisible(*lampDot);

        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true; // D404: pale while the arp is off, Rotate and the loops while Euclid is off
            const int at = static_cast<int>(i);
            if (at < arpKnobCount)
            {
                knob->name = arpSettings[i].name;
                // WP30: a value over 8 letters printed short under the knob; the hint line keeps the whole word
                knob->shortValues.set("As Played", "Played");
                knob->shortValues.set("Random Walk", "Rnd walk");
                // 0.35.0 (D672): the new orders' long names
                knob->shortValues.set("Up then Down", "Up>Down");
                knob->shortValues.set("Down then Up", "Down>Up");
                knob->shortValues.set("Thumb Down", "Thumb Dn");
                knob->shortValues.set("Pinky Down", "Pinky Dn");
                knob->shortValues.set("Diverge Up", "Div Up");
                // a click on Pattern opens its menu of every order with their pictures (a drag still turns it)
                if (juce::String(arpSettings[i].id) == ids::arpPattern)
                    knob->onClick = [this, k = knob.get()] { openPatternMenu(*k); };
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


        bindKnobs();
        // 0.32.0 (D647): the Arp's ›, the Chord's › (normal: wide; wide: the full view) and ‹ (wide: normal), the wide
        // Chord's keys, the full view over the rows
        {
            auto more = std::make_unique<SideClick>();
            more->onClick = [this] { openFull(Full::arp); };
            more->setTitle("Arp full view");
            more->setHelpText(juce::String("Arp") + dot + "click: its full view (the pattern screen and every setting)");
            arpMore = std::move(more);
            auto chordWider = std::make_unique<SideClick>();
            chordWider->onClick = [this] { if (chordWide) openFull(Full::chord); else setChordWide(true); };
            chordWider->setTitle("Chord wider");
            chordWider->setHelpText(juce::String("Chord") + dot + "click: wider, with its keys and Learn");
            chordMore = std::move(chordWider);
            auto chordNarrower = std::make_unique<SideClick>();
            chordNarrower->onClick = [this] { setChordWide(false); };
            chordNarrower->setTitle("Chord smaller");
            chordNarrower->setHelpText(juce::String("Chord") + dot + "click: smaller (its keys go)");
            chordLess = std::move(chordNarrower);
            for (auto* spot : { arpMore.get(), chordMore.get(), chordLess.get() })
                addAndMakeVisible(*spot);
            auto keysNow = std::make_unique<ChordKeys>(skin());
            keysNow->setInterceptsMouseClicks(false, false);
            addChildComponent(*keysNow);
            wideKeys = std::move(keysNow);
            full = std::make_unique<FullView>(*this);
            addChildComponent(*full);
        }
        // 0.33.0 (D655, D658): the Arp card's edge tab (⌄ normal: enhanced; ⌃ enhanced: back), ‹ Fold, Open ›, Steps
        // and the step grid
        {
            auto tab = std::make_unique<SideClick>();
            tab->onClick = [this] { setArpView(arpView == ArpView::enhanced ? ArpView::normal : ArpView::enhanced); };
            tab->setTitle("Arp enhanced view");
            edgeTab = std::move(tab);
            addAndMakeVisible(*edgeTab);
            for (auto* b : { &fold, &reopen })
            {
                b->small = true;
                addChildComponent(*b);
            }
            fold.speakAs("Fold the Arp");
            fold.onClick = [this] { setArpView(ArpView::folded); };
            fold.setHelpText("Arp" + dot + "click: folded, the Arp switch alone (Open brings it back as it was)");
            reopen.speakAs("Open the Arp");
            reopen.onClick = [this] { setArpView(synth.arpCardBeforeFold() == "enhanced" ? ArpView::enhanced : ArpView::normal); };
            reopen.setHelpText("Arp" + dot + "click: open again, as it was left");
            auto knob = std::make_unique<Knob>(skin(), model, repaints(), knobSize, false);
            knob->showsIdle = true;
            knob->name = "Steps";
            auto* p = parameter(ids::arpSteps);
            knob->steps = p != nullptr ? stopsOf(*p) : 0;
            knob->band = skin().colours.arp;
            knob->bind(p);
            knob->setTitle("Steps");
            knob->describe = [k = knob.get()] { return "Arp" + dot + "Steps: " + k->valueText(); };
            knob->onMenu = [this]
            {
                if (actions.learnSettingMenu && steps->parameter() != nullptr)
                    actions.learnSettingMenu(steps->parameter()->getParameterID(), "Arp" + dot + "Steps", *steps);
            };
            knob->setHelpText(knob->hint());
            addChildComponent(*knob);
            steps = std::move(knob);
            grid = std::make_unique<ArpStepGrid>(skin(), synth);
            grid->patternName = [this]
            {
                auto* pattern = parameter(ids::arpPattern);
                return pattern != nullptr ? pattern->getCurrentValueAsText() : juce::String();
            };
            addChildComponent(*grid);
            readArpView();
            // 0.35.0 (D672): the Pattern menu by name, as a click on the knob opens it
            auto spot = std::make_unique<ClickSpot>();
            spot->setTitle("Pattern list");
            spot->onClick = [this] { openPatternMenu(*pool[1]); };
            addChildComponent(*spot);
            patternSpot = std::move(spot);
        }
        readStates();
        placeAll();

        map.add("arpBox", *this, [this]
        {
            // 0.34.0 (D665): the Voices lane went; the Layer lane (lane.layer) shows under these lanes
            return juce::String("the Play view's Arp and Chord lanes; the Arp ") + (shownOn ? "on" : "off, its settings pale");
        });
        map.add("lane.arp", *arpLaneSpot, [this]
        {
            return juce::String("lane, Arp (the sound's arp): Arp, the layers it plays (A, B, A+B), Hold, Div, Pattern, Oct, Gate, Swing, Chance, Euclid, Rotate, "
                                "the trigger loop's Length and Triggers, the note loop's Length and Triggers")
                   + (shownOn ? (shownLoops ? juce::String() : juce::String(", Rotate and the loops pale: Euclid is off")) : juce::String(", pale: the arp is off"));
        });
        map.add("lane.chord", *chordLaneSpot, [this]
        {
            return juce::String("lane, Chord: the Chord switch, Learn, Chord and Strum") + (shownChordOn ? juce::String() : juce::String(", its tag grey: Chord is off"));
        });
        map.add("arp.more", *arpMore, [this]
        {
            return arpView == ArpView::folded ? juce::String("button, hidden (the Arp is folded)")
                                              : juce::String("button, the Arp's side column (its arrow): opens its full view");
        });
        // 0.33.0: the card's states
        map.add("arp.edge", *edgeTab, [this]
        {
            return arpView == ArpView::enhanced ? juce::String("button, the Arp's edge tab: up arrow, back to the normal card")
                   : arpView == ArpView::normal ? juce::String("button, the Arp's edge tab: down arrow, the enhanced view (two rows, the step grid)")
                                                : juce::String("button, hidden (the Arp is folded)");
        });
        map.add("arp.fold", fold, [this]
        {
            return arpView == ArpView::enhanced ? juce::String("button, Fold: the Arp folded, its switch alone") : juce::String("button, hidden (Fold is on the enhanced card)");
        });
        map.add("arp.open", reopen, [this]
        {
            return arpView == ArpView::folded ? "button, Open: the Arp back " + synth.arpCardBeforeFold() : juce::String("button, hidden (the Arp is not folded)");
        });
        map.add("arp.stepCount", *steps, [this]
        {
            return "knob, Steps = " + steps->valueText() + (steps->idle() ? " (idle: " + steps->idleWords() + ")" : juce::String())
                   + (arpView == ArpView::enhanced ? juce::String() : juce::String(" (hidden: on the enhanced card)"));
        });
        map.add("arp.grid", *grid, [this]
        {
            return arpView == ArpView::enhanced ? "grid, the Arp's steps: " + grid->says() : juce::String("grid, hidden (on the enhanced card)");
        });
        // 0.35.0 (D672): the Pattern menu, as a click on the Pattern knob opens it; the Notes lane's parts
        map.add("arp.pattern.list", *patternSpot, [this]
        {
            auto* p = parameter(ids::arpPattern);
            return "button, the Pattern menu (as a click on the Pattern knob): every order with its picture, two columns; now "
                   + (p != nullptr ? p->getCurrentValueAsText() : juce::String()) + " (a click opens it: arp.patterns.<order> picks one, one undo step)";
        });
        grid->nameParts(map);
        map.add("chord.more", *chordMore, [this]
        {
            return chordWide ? juce::String("button, the wide Chord's side column, its lower arrow: opens its full view")
                             : juce::String("button, the Chord's side column (its arrow): wide, its keys beside its settings");
        });
        map.add("chord.less", *chordLess, [this]
        {
            return chordWide ? juce::String("button, the wide Chord's side column, its upper arrow: smaller, its keys go")
                             : juce::String("button, hidden (the Chord is normal)");
        });
        map.add("chord.keys", *wideKeys, [this]
        {
            return chordWide ? "screen, the Chord's keys: " + wideKeysSays() : juce::String("screen, hidden (the Chord is normal; its arrow makes it wide)");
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
        map.remove(*arpLaneSpot);
        map.remove(*chordLaneSpot);
        for (auto* b : { &onSwitch, &arpOnA, &arpOnB, &arpOnBoth, &hold, &euclid, &chordOn, &learn })
            map.remove(*b);
        grid->unnameParts(map); // 0.35.0
        for (auto* spot : { arpMore.get(), chordMore.get(), chordLess.get(), wideKeys.get(), edgeTab.get(), patternSpot.get(), static_cast<juce::Component*>(grid.get()),
                            static_cast<juce::Component*>(steps.get()), static_cast<juce::Component*>(&fold), static_cast<juce::Component*>(&reopen) })
            map.remove(*spot);
        full.reset();
        map.remove(*this);
    }

    juce::Rectangle<int> ArpBox::boundsOnBoard() const
    {
        return whole({ closedLid::left, lanesTop, closedLid::right - closedLid::left, closedLid::laneHeight + (arpView == ArpView::enhanced ? enhancedExtra() : 0.0f) });
    }

    float ArpBox::enhancedExtra() { return closedLid::rowHeight + closedLid::gap; }

    void ArpBox::setLanesTop(int top)
    {
        if (static_cast<float>(top) == lanesTop && getBounds() == boundsOnBoard())
            return;
        lanesTop = static_cast<float>(top);
        placeAll();
    }

    juce::Point<float> ArpBox::origin() const { return boundsOnBoard().getPosition().toFloat(); }
    juce::Rectangle<float> ArpBox::arpLane() const
    {
        // 0.33.0: enhanced, the row a row and a gap taller; folded, 102 wide
        auto lane = closedLid::arpLane(lanesTop);
        if (arpView == ArpView::enhanced)
            lane.setHeight(lane.getHeight() + enhancedExtra());
        else if (arpView == ArpView::folded)
            lane.setWidth(foldedLaneWidth);
        return lane - origin();
    }
    juce::Rectangle<float> ArpBox::chordLane() const
    {
        return closedLid::chordLane(lanesTop + (arpView == ArpView::enhanced ? enhancedExtra() : 0.0f), chordWide) - origin();
    }
    juce::Rectangle<float> ArpBox::arpCard() const
    {
        // enhanced: 9 under the lane's top and 10 over its foot, as a normal card (199 high)
        const auto lane = arpLane();
        if (arpView == ArpView::enhanced)
            return { lane.getX() + closedLid::cardInset, lane.getY() + closedLid::cardDown, lane.getWidth() - closedLid::cardInset - closedLid::pad,
                     lane.getHeight() - closedLid::cardDown - (closedLid::rowHeight - closedLid::cardDown - closedLid::cardHeight) };
        return closedLid::cardOf(lane);
    }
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
        if (arpView == ArpView::normal)
            for (const float x : arpSeparatorX)
                line(arpCard(), x);
        else if (arpView == ArpView::enhanced)
        {
            // 0.33.0: the enhanced card's: upright at 180 (10 to 78), 232 and 410 (106 to 174), across at 88
            const auto card = arpCard();
            lines.push_back({ card.getX() + 180.0f, card.getY() + 10.0f, 1.0f, 68.0f });
            lines.push_back({ card.getX() + enhancedGroupLineX, card.getY() + 106.0f, 1.0f, 68.0f }); // 0.34.0: 232 before
            lines.push_back({ card.getX() + 410.0f, card.getY() + 106.0f, 1.0f, 68.0f });
            lines.push_back({ card.getX() + 8.0f, card.getY() + 88.0f, 516.0f, 1.0f });
        }
        line(chordCard(), chordSeparatorX);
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
        arpSpot->setBounds(whole(arpCard()));
        chordSpot->setBounds(whole(chordCard()));
        const auto boxAt = [](juce::Point<float> centre) { return whole(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize)); };
        // an upright switch's room: 44 wide on its middle, from the knobs' top (5) to their value line's foot
        const auto pillRoomAt = [](juce::Rectangle<float> card, float x) { return juce::Rectangle<float>(card.getX() + x - pillRoom * 0.5f, card.getY() + knobY - 22.0f, pillRoom, 70.0f); };
        placeArpCard();
        // 0.32.0: the Plays switch; its three stops' clicks each a band across the pill and its word (a click on a
        // stop's word or beside it on the pill takes that stop)
        {
            const auto t = playsTrack();
            const float step = (t.getHeight() - playsLineHeight) / 2.0f;
            for (int i = 0; i < ids::arpLayerChoice::count; ++i)
            {
                const float top = i == 0 ? t.getY() - 4.0f : t.getY() + step * static_cast<float>(i) + playsLineHeight * 0.5f - step * 0.5f;
                const float bottom = i == 2 ? t.getBottom() + 4.0f : t.getY() + step * static_cast<float>(i + 1) + playsLineHeight * 0.5f - step * 0.5f;
                layerChoice()[static_cast<std::size_t>(i)]->setBounds(whole({ t.getX() - 4.0f, top, playsWordsRight() - t.getX() + 8.0f, bottom - top }));
            }
        }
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
        // 0.32.0: the side columns, the wide Chord's keys, the full view over everything
        const auto chordColumn = chord.withTrimmedLeft(chord.getWidth() - sideColumn);
        if (chordWide)
        {
            chordLess->setBounds(whole(chordColumn.withHeight(chordColumn.getHeight() * 0.5f)));
            chordMore->setBounds(whole(chordColumn.withTrimmedTop(chordColumn.getHeight() * 0.5f)));
        }
        else
            chordMore->setBounds(whole(chordColumn));
        chordLess->setVisible(chordWide);
        wideKeys->setVisible(chordWide);
        wideKeys->setBounds(whole(wideKeysArea()));
        if (full != nullptr && fullNow != Full::none)
            full->show(fullNow);
        showSwitchWords();
        remake();
    }

    void ArpBox::placeArpCard()
    {
        // 0.33.0 (D655): the Arp card's settings at their places for its state
        const auto card = arpCard();
        const auto boxAt = [](juce::Point<float> centre) { return whole(Knob::boxOf(centre - juce::Point<float>(knobSize, knobSize) * 0.5f, knobSize)); };
        const auto pillRoomAt = [&card](float x, float y) { return whole({ card.getX() + x - pillRoom * 0.5f, card.getY() + y - 22.0f, pillRoom, 70.0f }); };
        const bool enhanced = arpView == ArpView::enhanced, folded = arpView == ArpView::folded;
        for (int i = 0; i < arpKnobCount; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            const auto at = static_cast<std::size_t>(i);
            k.setBounds(boxAt(card.getPosition() + (enhanced ? enhancedKnobAt[at] : juce::Point<float>(arpKnobX[at], knobY))));
            k.ground = Knob::Ground::plate;
            k.setVisible(! folded);
        }
        steps->setBounds(boxAt(card.getPosition() + enhancedStepsAt));
        steps->ground = Knob::Ground::plate;
        steps->setVisible(enhanced);
        if (folded)
            onSwitch.setBounds(pillRoomAt(card.getWidth() * 0.5f, knobY));
        else
            onSwitch.setBounds(pillRoomAt(enhanced ? enhancedPillX[0] : arpPillX, enhanced ? enhancedRowY : knobY));
        // 0.32.0: the Plays switch; its three stops' clicks each a band across the pill and its word (a click on a
        // stop's word or beside it on the pill takes that stop)
        {
            const auto t = playsTrack();
            const float step = (t.getHeight() - playsLineHeight) / 2.0f;
            for (int i = 0; i < ids::arpLayerChoice::count; ++i)
            {
                const float top = i == 0 ? t.getY() - 4.0f : t.getY() + step * static_cast<float>(i) + playsLineHeight * 0.5f - step * 0.5f;
                const float bottom = i == 2 ? t.getBottom() + 4.0f : t.getY() + step * static_cast<float>(i + 1) + playsLineHeight * 0.5f - step * 0.5f;
                layerChoice()[static_cast<std::size_t>(i)]->setBounds(whole({ t.getX() - 4.0f, top, playsWordsRight() - t.getX() + 8.0f, bottom - top }));
                layerChoice()[static_cast<std::size_t>(i)]->setVisible(! folded);
            }
        }
        // 0.32.0: Hold's room its whole 44 again (0.31.0's stacked buttons took 8 of it)
        hold.setBounds(pillRoomAt(enhanced ? enhancedPillX[1] : holdPillX, enhanced ? enhancedRowY : knobY));
        euclid.setBounds(pillRoomAt(enhanced ? enhancedPillX[2] : euclidPillX, enhanced ? enhancedRowTwoY : knobY));
        hold.setVisible(! folded);
        euclid.setVisible(! folded);
        // the › column (normal and enhanced), the edge tab (⌄ normal, ⌃ enhanced), ‹ Fold (enhanced), Open › (folded)
        arpMore->setBounds(whole(card.withTrimmedLeft(card.getWidth() - sideColumn)));
        arpMore->setVisible(! folded);
        edgeTab->setBounds(whole(edgeTabArea()));
        edgeTab->setVisible(! folded);
        edgeTab->setTitle(enhanced ? "Arp normal card" : "Arp enhanced view");
        edgeTab->setHelpText("Arp" + dot + (enhanced ? "click: back to the normal card" : "click: the enhanced view, its steps drawn in a grid"));
        const float foldW = CapButton::plainWidth(fold.text()), openW = CapButton::plainWidth(reopen.text());
        fold.setBounds(whole({ card.getX() + foldX, card.getBottom() - foldUp - smallButtonH, foldW, smallButtonH }));
        fold.setVisible(enhanced);
        reopen.setBounds(whole({ card.getCentreX() - openW * 0.5f, card.getBottom() - openUp - smallButtonH, openW, smallButtonH }));
        reopen.setVisible(folded);
        grid->setBounds(whole(stepGridArea()));
        grid->setVisible(enhanced);
        if (patternSpot != nullptr) // 0.35.0: over the Pattern knob, while it shows
        {
            patternSpot->setBounds(pool[1]->getBounds());
            patternSpot->setVisible(! folded);
        }
    }

    juce::Rectangle<float> ArpBox::stepGridArea() const
    {
        if (arpView != ArpView::enhanced)
            return {};
        const auto card = arpCard();
        return { card.getX() + gridX, card.getY() + gridY, gridW, card.getHeight() - 2.0f * gridY };
    }

    juce::Rectangle<float> ArpBox::edgeTabArea() const
    {
        if (arpView == ArpView::folded)
            return {};
        const auto card = arpCard();
        const float h = arpView == ArpView::enhanced ? edgeUpH : edgeDownH;
        return { card.getX() + (card.getWidth() - sideColumn) * 0.5f - edgeW * 0.5f, card.getBottom() - h, edgeW, h };
    }

    bool ArpBox::readArpView()
    {
        const auto words = synth.arpCardView();
        const auto now = words == "enhanced" ? ArpView::enhanced : words == "folded" ? ArpView::folded : ArpView::normal;
        if (now == arpView)
            return false;
        arpView = now;
        if (fullNow != Full::none && now == ArpView::folded)
            closeFull();
        placeAll();
        return true;
    }

    void ArpBox::setArpView(ArpView now)
    {
        if (now == arpView)
            return;
        const auto wordsOf = [](ArpView v) { return v == ArpView::enhanced ? juce::String("enhanced") : v == ArpView::folded ? juce::String("folded") : juce::String("normal"); };
        // the state a fold leaves is what Open goes back to; otherwise kept as it was
        const auto before = now == ArpView::folded ? wordsOf(arpView) : synth.arpCardBeforeFold();
        synth.setArpCardView(wordsOf(now), before);
        arpView = now;
        placeAll();
        if (actions.arpViewMoved)
            actions.arpViewMoved(now == ArpView::enhanced ? "Arp enhanced" : now == ArpView::folded ? "Arp folded" : "Arp normal");
    }

    void ArpBox::showLive(const coolsynth::synth::v3::LiveFrame& frame)
    {
        if (arpView != ArpView::enhanced)
            return;
        // the layer the arp plays: B alone when it plays B, else A
        const auto& record = frame.arpSteps[layersNow() == ids::arpLayerChoice::b ? 1u : 0u];
        std::array<int, ArpStepGrid::stepCount> notes {};
        for (std::size_t i = 0; i < notes.size(); ++i)
            notes[i] = record.notes[i];
        const int slotBefore = grid->playingStep();
        bool moved = false;
        for (int i = 0; i < ArpStepGrid::stepCount && ! moved; ++i)
            moved = grid->stepNote(i) != notes[static_cast<std::size_t>(i)];
        // 0.35.0 (D672): the notes held, each once, low to high: the Notes lane's rows
        const auto& arp = frame.arps[layersNow() == ids::arpLayerChoice::b ? 1u : 0u];
        std::vector<int> held;
        for (int i = 0; i < juce::jlimit(0, sv3::liveArpNotes, static_cast<int>(arp.noteCount)); ++i)
            held.push_back(arp.notes[static_cast<std::size_t>(i)]);
        std::sort(held.begin(), held.end());
        held.erase(std::unique(held.begin(), held.end()), held.end());
        moved = grid->showLive(record.slot, notes, held) || moved;
        if (moved || grid->playingStep() != slotBefore)
            repaints().ask(*grid);
    }

    void ArpBox::openPatternMenu(juce::Component& near)
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*>(parameter(ids::arpPattern));
        if (p == nullptr)
            return;
        Menu::Spec spec;
        spec.choice = true;
        spec.mapName = "arp.patterns";
        const int current = p->getIndex();
        const auto ink = skin().colours.filter; // the Notes lane's orange
        for (const auto& groups : patternColumns)
        {
            Menu::Column column;
            for (const auto& group : groups)
            {
                Menu::Item head;
                head.kind = Menu::Item::Kind::head;
                head.text = group.name;
                column.items.push_back(head);
                for (const int order : group.orders)
                {
                    if (order >= p->choices.size())
                        continue;
                    Menu::Item row;
                    row.text = p->choices[order];
                    row.id = order + 1;
                    row.ticked = order == current;
                    row.pictureWidth = patternPictureWidth;
                    row.picture = [order, ink](juce::Graphics& g, juce::Rectangle<float> r) { paintPatternPicture(g, r, order, ink); };
                    column.items.push_back(std::move(row));
                }
            }
            spec.columns.push_back(std::move(column));
        }
        Menu::showFor(near, std::move(spec), [this, p](int id)
        {
            if (id <= 0)
                return;
            synth.performUndoableEdit(p->getName(64), [p, value = p->convertTo0to1(static_cast<float>(id - 1))]
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost(value);
                p->endChangeGesture();
            });
            poll();
        });
    }

    bool ArpBox::hitTest(int x, int y)
    {
        const juce::Point<float> at { static_cast<float>(x), static_cast<float>(y) };
        if (fullNow != Full::none)
            return true; // the full view and the dimmed rows round it
        return arpLane().contains(at) || chordLane().contains(at);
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
            k.bandFrom = p != nullptr ? bandFromOf(*p) : 0.0f; // Rotate and Strum from their middle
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
        readValues();
        poll();
    }

    void ArpBox::readValues()
    {
        bool idleMoved = false;
        std::vector<Knob*> all = knobs();
        all.push_back(steps.get()); // 0.33.0
        if (grid->readValues())
            repaints().ask(*grid);
        for (auto* k : all)
        {
            if (k->refresh())
                k->setHelpText(k->hint());
            idleMoved = k->takeIdleChange() || idleMoved;
        }
        if (idleMoved)
            remake(); // an idle knob's still part is pale (D404)
        if (chordWide)
            showWideKeys();
        if (full != nullptr)
            full->poll();
    }

    void ArpBox::poll()
    {
        // 0.34.0 (D665): the Voices lane, which followed the layer picked, went to the Layer lane
        bool again = false;
        // the arp on or off, Euclid, the Chord switch, Learn (a click, a load, the host, the processor's learned chord):
        // the lanes' tags, the pale parts and the lamp are in the kept image
        again = readStates() || again;
        if (grid->isVisible() && again)
        {
            grid->setArpOn(shownOn);
            repaints().ask(*grid);
        }
        grid->setArpOn(shownOn);
        for (auto* b : { &onSwitch, &arpOnA, &arpOnB, &arpOnBoth, &hold, &euclid, &chordOn, &learn })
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

    juce::Rectangle<float> ArpBox::playsTrack() const
    {
        // the EG card's Target as Knob::makeUpright places it: the pill and its widest word ("A+B") centred on its room's
        // middle, on the line of the Arp's and Hold's pills
        const auto card = arpCard();
        const float rowY = arpView == ArpView::enhanced ? enhancedRowY : knobY; // 0.33.0: the enhanced card's first row
        const juce::Rectangle<float> room { card.getX() + playsPillX - pillRoom * 0.5f, card.getY() + rowY - 22.0f, pillRoom, 70.0f };
        const float words = std::ceil(juce::GlyphArrangement::getStringWidth(Knob::pillFont(), "A+B"));
        const float across = pillW + pillWordsGap + words;
        const auto arpPill = pillTrackIn(room);
        return { room.getCentreX() - across * 0.5f, arpPill.getY(), pillW, pillH };
    }

    float ArpBox::playsWordsRight() const
    {
        const auto t = playsTrack();
        return t.getRight() + pillWordsGap + std::ceil(juce::GlyphArrangement::getStringWidth(Knob::pillFont(), "A+B"));
    }

    void ArpBox::paintPlays(juce::Graphics& g) const
    {
        // Knob::paintPill's three stops (the EG card's Target): the dot 2 in, (38 - 14) / 2 a stop, in the arp's colour
        // while the arp is on; the words 13 high over the pill's height, the one in use in the ink, the others the off ink
        const auto& p = skin().colours;
        const auto t = playsTrack();
        const int at = layersNow();
        kit::noteDrawn("switch", t, juce::String("Plays ") + layerChoiceWords[at]);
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
        const float travel = (t.getHeight() - 14.0f) / 2.0f;
        const auto dot = juce::Rectangle<float>(t.getX() + 2.0f, t.getY() + 2.0f + travel * static_cast<float>(at), 10.0f, 10.0f);
        kit::noteDrawn("dot", dot, layerChoiceWords[at]);
        g.setColour(shownOn ? p.arp : p.optionOffInk);
        g.fillEllipse(dot);
        g.setFont(Knob::pillFont());
        const float step = (t.getHeight() - playsLineHeight) / 2.0f;
        for (int j = 0; j < 3; ++j)
        {
            const juce::Rectangle<float> line { t.getRight() + pillWordsGap, t.getY() + step * static_cast<float>(j), playsWordsRight() - t.getRight() - pillWordsGap, playsLineHeight };
            kit::wordInk(g, j == at ? p.ink : p.optionOffInk);
            kit::shapedText(g, layerChoiceWords[j], line, juce::Justification::centredLeft, false);
            kit::noteDrawn("words", line, layerChoiceWords[j]);
        }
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
        // grey while off, as his page), their cards; 0.34.0 (D665): the Voices lane went to the Layer lane
        using Lane = std::tuple<juce::Rectangle<float>, juce::String, juce::Colour, juce::Colour, bool>;
        for (const auto& [lane, label, tab, words, off] : { Lane { arpLane(), "Arp", p.arp, p.arp, ! shownOn },
                                                            Lane { chordLane(), "Chord", p.arp, p.arp, ! shownChordOn } })
        {
            paintLane(g, lane, closedLid::corner, p.laneAmp); // WP42: the designer's 10
            kit::noteDrawn("lane", lane);
            Rack::paintLaneLabel(g, skin(), label, closedLid::labelOf(lane), tab, words, true, off); // WP42: his tag, joined
        }
        kit::drawPlate(g, skin(), arpCard(), false);
        kit::drawPlate(g, skin(), chordCard(), false);

        // the separators' hair lines (his cs-sep, --cs-hair)
        for (const auto& line : separators())
        {
            kit::noteDrawn("separator", line);
            g.setColour(p.hair);
            g.fillRect(line);
        }

        // the Arp card: Arp, Hold, the seven knobs, Euclid, the two loops with their upright captions
        // 0.33.0 (D655): folded, the Arp switch alone (its name hidden) and Open ›
        if (arpView == ArpView::folded)
        {
            paintPill(g, onSwitch, {}, onSwitch.isLit(), onSwitch.isLit(), false);
            reopen.paintStill(g, reopen.getBounds().toFloat());
        }
        else
            paintArpCard(g);
        paintChordAndVoices(g);
    }

    void ArpBox::paintArpCard(juce::Graphics& g) const
    {
        const auto& p = skin().colours;
        const bool arpOn = shownOn;
        const bool enhanced = arpView == ArpView::enhanced;
        paintPill(g, onSwitch, "Arp", onSwitch.isLit(), onSwitch.isLit(), false);
        // the layers it plays (0.31.0): pale with the arp's other settings while it is off
        if (! arpOn)
            g.beginTransparencyLayer(Knob::idleOpacity);
        paintPlays(g);
        if (! arpOn)
            g.endTransparencyLayer();
        {
            // "Plays" on the switches' name line, as "Arp" and "Hold"
            const auto line = pillNameArea(onSwitch);
            const auto t = playsTrack();
            kit::wordInk(g, arpOn ? p.ink : Knob::paleInk(p.ink));
            g.setFont(Rack::knobNameFont("Plays"));
            const float middle = (t.getX() + playsWordsRight()) * 0.5f;
            kit::shapedText(g, "Plays", line.withX(middle - line.getWidth() * 0.5f), juce::Justification::centred, false);
            kit::noteDrawn("name", line.withX(middle - line.getWidth() * 0.5f), "Plays");
        }
        paintPill(g, hold, "Hold", hold.isLit(), hold.isLit() && arpOn, ! arpOn);
        paintPill(g, euclid, "Euclid", euclid.isLit(), euclid.isLit() && arpOn, ! arpOn);
        for (int i = 0; i < arpKnobCount; ++i)
            paintKnob(g, *pool[static_cast<std::size_t>(i)]);
        if (enhanced)
        {
            // 0.33.0: Steps; each loop's caption across over its two knobs (his .gcap: 600 10 px, the dim ink, the
            // switches' off ink while the loops do nothing)
            paintKnob(g, *steps);
            const auto card = arpCard();
            g.setFont(kit::cssFont(kit::Face::labelBold, 10.0f));
            for (int loop = 0; loop < 2; ++loop)
            {
                const juce::String words = loop == 0 ? "Trigger loop" : "Note loop";
                const auto area = juce::Rectangle<float>(card.getX() + enhancedCaptionMiddle[static_cast<std::size_t>(loop)] - 40.0f, card.getY() + enhancedCaptionY, 80.0f, 12.0f);
                kit::noteDrawn("caption", area, words);
                kit::wordInk(g, shownLoops ? p.dim : p.optionOffInk);
                kit::shapedText(g, words, area, juce::Justification::centred, false);
            }
            // ⌃ on the bottom edge, › at the right, ‹ Fold at the foot's left
            paintEdgeTab(g);
            fold.paintStill(g, fold.getBounds().toFloat());
            Rack::paintSideColumnOf(g, skin(), arpMore->getBounds().toFloat(), false);
            return;
        }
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
        paintEdgeTab(g);
        Rack::paintSideColumnOf(g, skin(), arpMore->getBounds().toFloat(), false);
    }

    void ArpBox::paintEdgeTab(juce::Graphics& g) const
    {
        // 0.33.0 (the drawing's .edge): 30 wide, its top corners 5 round, the card's plate with a hair line along its top
        // and sides, ⌄ (10 high) or ⌃ (12), 700 11 px in the ink
        const auto& p = skin().colours;
        const auto tab = edgeTabArea();
        if (tab.isEmpty())
            return;
        const bool up = arpView == ArpView::enhanced;
        kit::noteDrawn("edge tab", tab, up ? "up" : "down");
        juce::Path shape;
        shape.addRoundedRectangle(tab.getX(), tab.getY(), tab.getWidth(), tab.getHeight(), 5.0f, 5.0f, true, true, false, false);
        g.setColour(p.plate);
        g.fillPath(shape);
        g.setColour(p.hair);
        g.strokePath(shape, juce::PathStrokeType(1.0f));
        g.setColour(p.plate);
        g.fillRect(tab.withTop(tab.getBottom() - 1.0f).reduced(1.0f, 0.0f));
        // the arrow: a chevron 8 wide, 4 high, in the tab's middle
        const auto c = tab.getCentre().translated(0.0f, up ? 0.5f : -0.5f);
        juce::Path chevron;
        chevron.startNewSubPath(c.x - 4.0f, c.y + (up ? 2.0f : -2.0f));
        chevron.lineTo(c.x, c.y + (up ? -2.0f : 2.0f));
        chevron.lineTo(c.x + 4.0f, c.y + (up ? 2.0f : -2.0f));
        g.setColour(p.ink);
        g.strokePath(chevron, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void ArpBox::paintChordAndVoices(juce::Graphics& g) const
    {
        // the Chord card: the Chord switch, Learn and its line, Chord and Strum
        paintPill(g, chordOn, "Chord", chordOn.isLit(), chordOn.isLit(), false);
        paintLearn(g);
        for (int i = 0; i < chordKnobCount; ++i)
            paintKnob(g, *pool[static_cast<std::size_t>(arpKnobCount + i)]);

        // 0.32.0 (D647): the side columns: the Arp's › (with its card); the Chord's › while normal, ‹ over › while wide,
        // its keys on a screen beside its settings
        if (chordWide)
        {
            Rack::paintSideColumnOf(g, skin(), chordLess->getBounds().toFloat(), true);
            Rack::paintSideColumnOf(g, skin(), chordMore->getBounds().toFloat(), false);
            kit::drawScreen(g, skin(), wideKeysArea().expanded(2.0f));
            kit::noteDrawn("screen", wideKeysArea(), "the Chord's keys");
        }
        else
            Rack::paintSideColumnOf(g, skin(), chordMore->getBounds().toFloat(), false);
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
        const auto state = shownOn ? (shownLoops ? juce::String("on, Euclid on") : juce::String("on, Euclid off: Rotate and the loops pale"))
                                   : juce::String("off, its settings pale");
        return "Arp (the sound's arp), " + state + ": " + arp.joinIntoString(", ") + "; Chord: " + chord.joinIntoString(", ");
    }
}

namespace coolsynth::panel
{
    std::array<int, 5> ArpBox::learnedNow() const
    {
        std::array<int, 5> learned {};
        const int type = chordTypeNow();
        if (! sv3::chordType::isCustom(type))
            return learned;
        const int custom = type - sv3::chordType::custom1 + 1;
        for (int i = 0; i < 5; ++i)
            if (auto* p = parameter(pv::soundChordParameterId(pv::customChordNoteField(custom, i + 1))))
                learned[static_cast<std::size_t>(i)] = juce::roundToInt(p->convertFrom0to1(p->getValue()));
        return learned;
    }

    juce::Rectangle<float> ArpBox::wideKeysArea() const
    {
        if (! chordWide)
            return {};
        const auto card = chordCard();
        return { card.getRight() - sideColumn - closedLid::chordKeysRoom + keysInset, card.getY() + 12.0f, closedLid::chordKeysRoom - 2.0f * keysInset, card.getHeight() - 24.0f };
    }

    juce::String ArpBox::wideKeysSays() const { return static_cast<const ChordKeys&>(*wideKeys).says(); }

    void ArpBox::showWideKeys() { static_cast<ChordKeys&>(*wideKeys).showChord(chordTypeNow(), learnedNow()); }

    void ArpBox::setChordWide(bool wide)
    {
        if (chordWide == wide)
            return;
        chordWide = wide;
        if (wide)
            showWideKeys();
        if (chordMore != nullptr)
            chordMore->setTitle(wide ? "Chord full view" : "Chord wider");
        if (chordMore != nullptr)
            chordMore->setHelpText(juce::String("Chord") + dot + (wide ? "click: its full view (every setting and its keys)" : "click: wider, with its keys and Learn"));
        placeAll();
    }

    void ArpBox::openFull(Full what)
    {
        fullNow = what;
        full->show(what);
        remake();
    }

    void ArpBox::closeFull()
    {
        if (fullNow == Full::none)
            return;
        fullNow = Full::none;
        full->show(Full::none);
        remake();
    }

    juce::Rectangle<float> ArpBox::fullCard() const { return fullNow != Full::none ? full->card : juce::Rectangle<float>(); }
    juce::Rectangle<float> ArpBox::fullScreenArea() const { return fullNow != Full::none ? full->screenArea : juce::Rectangle<float>(); }
    juce::StringArray ArpBox::fullHeadWords() const { return fullNow != Full::none ? full->headWords() : juce::StringArray(); }

    std::vector<Knob*> ArpBox::fullKnobs() const
    {
        std::vector<Knob*> all;
        if (fullNow != Full::none)
            for (const auto& k : full->knobs)
                all.push_back(k.get());
        return all;
    }
}
