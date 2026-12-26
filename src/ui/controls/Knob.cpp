#include "ui/controls/Knob.h"

#include <optional>

#include "interface/InterfaceModel.h"
#include "parameters/TextToValue.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"
#include "ui/kit/TopCard.h"

namespace coolsynth::controls
{
    namespace
    {
        /** 0.25.0 (D604): a fader whose track lies wider than high is one of the top card's sliders (Balance to Space):
            it is drawn lying and dragged left and right. */
        bool lying(const std::optional<Knob::Placement>& at) { return at.has_value() && at->track.getWidth() > at->track.getHeight(); }

        // The drawing's .kb: the knob, then its name (.kn, a line of 10.35) and its number (.kv, a line of 11.5), 1 apart
        constexpr float nameLine = 10.35f, numberLine = 11.5f, gap = 1.0f;

        float boxWidthOf(float size) { return size > 50.0f ? size + 14.0f : size + 4.0f; }
        /** A small knob (a very narrow effect card's, 18): the knob alone, no name and no number under it. */
        bool isSmall(float size) { return size < 30.0f; }

        /** A mouse wheel's notches (the old panel's D193): one notch is one step; a smooth wheel adds up. */
        int wheelSteps(const juce::MouseWheelDetails& wheel, float& sum)
        {
            if (wheel.isSmooth)
                sum += wheel.deltaY * 8.5f;
            else
            {
               #if JUCE_WINDOWS
                sum += wheel.deltaY / 0.234375f;
               #else
                sum += wheel.deltaY > 0.0f ? 1.0f : (wheel.deltaY < 0.0f ? -1.0f : 0.0f);
               #endif
            }
            const int steps = static_cast<int>(sum);
            sum -= static_cast<float>(steps);
            return steps;
        }

        /** A value on the nearest of `stops` stops, or as it is without stops. */
        float onStop(float value, int stops)
        {
            if (stops < 2)
                return value;
            const float last = static_cast<float>(stops - 1);
            return std::round(juce::jlimit(0.0f, 1.0f, value) * last) / last;
        }
    }

    Knob::Knob(const coolsynth::kit::Skin& s, coolsynth::ui::InterfaceModel& m, Repaints& r, float knobSize, bool isMacro)
        : skin(s), model(m), repaints(r), size(knobSize), macro(isMacro)
    {
        band = skin.colours.valueBand;
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(true);
        const auto box = boxOf({}, size);
        setSize(juce::roundToInt(box.getWidth()), juce::roundToInt(box.getHeight()));
    }

    Knob::~Knob()
    {
        endGesture(); // a knob gone in the middle of a drag leaves no gesture open (WP15)
    }

    juce::Rectangle<float> Knob::boxOf(juce::Point<float> knobTopLeft, float size)
    {
        if (isSmall(size))
            return { knobTopLeft.x, knobTopLeft.y, size, size };
        const float w = boxWidthOf(size);
        return { knobTopLeft.x - (w - size) * 0.5f, knobTopLeft.y, w, size + gap + nameLine + gap + numberLine };
    }

    void Knob::wearRings() { wearsRings = true; }

    void Knob::place(juce::Rectangle<int> b)
    {
        if (wearsRings)
        {
            // WP36: what it paints reaches its ring's outer edge and the dashed track's 0.6 past it (its cap's shadow is
            // its section's, in the kept image)
            const float reach = coolsynth::kit::knobGeometry(look()).outer + 1.0f;
            roomAbove = juce::jmax(0, static_cast<int>(std::ceil(reach - size * 0.5f)));
            roomSide = juce::jmax(0, static_cast<int>(std::ceil(reach - static_cast<float>(b.getWidth()) * 0.5f)));
            roomBelow = isSmall(size) ? roomAbove : 0;
        }
        setBounds(b.getX() - roomSide, b.getY() - roomAbove, b.getWidth() + 2 * roomSide, b.getHeight() + roomAbove + roomBelow);
    }

    bool Knob::hitTest(int x, int y)
    {
        if (placement.has_value())
            return placement->hit.contains(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f)
                   || ringAt({ static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f }) >= 0;
        if (x >= roomSide && x < getWidth() - roomSide && y >= roomAbove && y < getHeight() - roomBelow)
            return true;
        return ringAt({ static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f }) >= 0; // a drawn ring past its box
    }

    int Knob::ringAt(juce::Point<float> p) const
    {
        // WP36: only a shown span of a selected or armed source takes a press, on its ring from the cap's edge to 2 past
        // the ring, a few degrees past each end (WP15 E12); the rest of the ring is the knob's, which turns
        if (pill || shownSource <= 0 || ! sourceDraggable || ! ringHandler.amountOf || binding.parameter == nullptr)
            return -1;
        int i = -1;
        for (std::size_t r = 0; r < rings.size() && i < 0; ++r)
            if (rings[r].source == shownSource && rings[r].active)
                i = static_cast<int>(r);
        if (i < 0)
            return -1;
        const auto c = centre();
        const auto geo = coolsynth::kit::knobGeometry(look());
        const float d = p.getDistanceFrom(c);
        if (d < geo.cap - 1.0f || d >= geo.outer + 2.0f)
            return -1;
        const float degrees = juce::radiansToDegrees(std::atan2(p.x - c.x, c.y - p.y));
        if (std::abs(degrees) > 135.0f + ringSlackDegrees)
            return -1;
        const auto& drawn = rings[static_cast<std::size_t>(i)];
        const float from = juce::jlimit(0.0f, 1.0f, juce::jmin(drawn.from, drawn.to)), to = juce::jlimit(0.0f, 1.0f, juce::jmax(drawn.from, drawn.to));
        if (to - from < 1.0e-4f)
            return -1; // not drawn
        const float slack = ringSlackDegrees / 270.0f;
        const float travel = (degrees + 135.0f) / 270.0f;
        if (travel < from - slack || travel > to + slack)
            return -1;
        if (isSmall(size))
            if (auto* parent = getParentComponent()) // a very narrow card's small knobs are 20 apart: the nearer middle's
            {
                const auto here = parent->getLocalPoint(this, p);
                for (auto* sibling : parent->getChildren())
                    if (auto* k = dynamic_cast<const Knob*>(sibling); k != nullptr && k != this && k->isVisible() && isSmall(k->size)
                                                                     && here.getDistanceFrom(parent->getLocalPoint(k, k->centre())) < d)
                        return -1;
            }
        return i;
    }

    void Knob::setDashed(Dash why, bool on)
    {
        const int now = on ? (dashedWhy | why) : (dashedWhy & ~why);
        if (now == dashedWhy)
            return;
        dashedWhy = now;
        repaints.ask(*this);
    }

    juce::String Knob::dashedWords() const
    {
        if ((dashedWhy & dashArmed) != 0)
            return "armed";
        if ((dashedWhy & dashPick) != 0)
            return "pick";
        if ((dashedWhy & dashDrag) != 0)
            return "drag";
        return {};
    }

    void Knob::showSource(int source, bool draggable)
    {
        if (source == shownSource && draggable == sourceDraggable)
            return;
        shownSource = source;
        sourceDraggable = draggable;
        repaints.ask(*this);
    }

    void Knob::setPin(int number, bool lit)
    {
        if (number == pinNumber && lit == pinIsLit)
            return;
        pinNumber = number;
        pinIsLit = lit;
        repaints.ask(*this);
    }

    std::optional<juce::Colour> Knob::restDot() const
    {
        std::optional<juce::Colour> one;
        int source = 0;
        for (const auto& r : rings)
            if (r.active)
            {
                if (source != 0 && r.source != source)
                    return skin.colours.light ? juce::Colour(0xff1f2a31) : juce::Colour(0xffeef3f6); // several
                source = r.source;
                one = r.colour;
            }
        return one;
    }

    bool Knob::reachShown() const { return hovering || hasKeyboardFocus(false); }

    std::vector<coolsynth::kit::Ring> Knob::spansShown() const
    {
        std::vector<coolsynth::kit::Ring> out;
        if (shownSource > 0)
        {
            for (const auto& r : rings)
                if (r.source == shownSource && r.active)
                    out.push_back(r);
            return out;
        }
        if (! reachShown())
            return out;
        // the reach of all its modulations together: each one's swing below and above the value added up
        const float v = value();
        float below = 0.0f, above = 0.0f;
        juce::Array<int> sources;
        std::optional<juce::Colour> colour;
        for (const auto& r : rings)
            if (r.active)
            {
                below += juce::jmax(0.0f, v - juce::jmin(r.from, r.to));
                above += juce::jmax(0.0f, juce::jmax(r.from, r.to) - v);
                sources.addIfNotAlreadyThere(r.source);
                colour = r.colour;
            }
        if (! colour.has_value())
            return out;
        out.push_back({ sources.size() > 1 ? juce::Colour(0xffeef3f6) : *colour, juce::jlimit(0.0f, 1.0f, v - below), juce::jlimit(0.0f, 1.0f, v + above), 0, true });
        return out;
    }

    juce::Rectangle<float> Knob::restDotArea() const
    {
        const auto geo = coolsynth::kit::knobGeometry(look());
        const auto c = centre();
        return juce::Rectangle<float>(2.0f * geo.dot, 2.0f * geo.dot).withCentre({ c.x, c.y + geo.middle });
    }

    coolsynth::kit::KnobMarks Knob::marks() const
    {
        coolsynth::kit::KnobMarks m;
        m.spans = spansShown();
        m.dashed = dashedWhy != 0;
        m.restDot = restDot();
        m.restRim = skin.colours.light && m.restDot.has_value() && *m.restDot != juce::Colour(0xff1f2a31);
        m.live = shownLive;
        m.pin = isSmall(size) ? 0 : pinNumber; // the small knob's cap is too small for a number: its hint says it
        m.pinLit = pinIsLit;
        m.ground = ground == Ground::strip ? skin.colours.strip : ground == Ground::floating ? skin.colours.floatGround : skin.colours.plate;
        return m;
    }

    void Knob::resized()
    {
        if (! parts.empty())
            parts.front()->setBounds(restDotArea().expanded(3.0f).getSmallestIntegerContainer());
    }

    void Knob::setHovered(bool on)
    {
        if (hovering == on)
            return;
        hovering = on;
        if (restDot().has_value())
            repaints.ask(*this);
    }

    void Knob::mouseEnter(const juce::MouseEvent&) { setHovered(true); }

    void Knob::mouseExit(const juce::MouseEvent&) { setHovered(false); }

    void Knob::focusGained(FocusChangeType)
    {
        if (restDot().has_value())
            repaints.ask(*this);
    }

    void Knob::focusLost(FocusChangeType)
    {
        if (restDot().has_value())
            repaints.ask(*this);
    }

    juce::String Knob::hintAt(juce::Point<float> local) const
    {
        if (ringHandler.hint)
        {
            if (heldRing >= 0)
                return ringHandler.hint(heldRing);
            if (const int i = ringAt(local); i >= 0)
                return ringHandler.hint(i);
        }
        return hint(numberArea().contains(local));
    }

    juce::Point<float> Knob::centre() const noexcept
    {
        if (placement.has_value())
            return placement->centre;
        return { static_cast<float>(getWidth()) * 0.5f, static_cast<float>(roomAbove) + size * 0.5f };
    }

    FocusOutline Knob::focusOutline() const
    {
        if (fader && lying(placement)) // 0.25.0: round the slider's groove and its handle's travel
            return { placement->track.withSizeKeepingCentre(placement->track.getWidth() + 16.0f, 26.0f), 4.0f, false };
        if (fader && placement.has_value()) // round its track and thumb's travel (0.25.0: the cap 22 by 12)
            return { placement->track.withSizeKeepingCentre(28.0f, placement->track.getHeight() + 16.0f), 4.0f, false };
        if (pill && placement.has_value()) // 0.15.0: round the switch, its On and Off, its name and value
            return { pillWordsArea().getUnion(placement->track).expanded(3.0f).getUnion(nameArea().getUnion(numberArea())), 6.0f, false };
        const auto geo = coolsynth::kit::knobGeometry(look());
        const auto dialArea = juce::Rectangle<float>(2.0f * geo.outer, 2.0f * geo.outer).withCentre(centre());
        if (isSmall(size))
            return { dialArea.expanded(1.0f), 0.0f, true };
        // WP36: a rounded box round the knob, its name and its value
        const auto words = nameArea().getUnion(numberArea());
        return { dialArea.expanded(2.0f).getUnion(words.withSizeKeepingCentre(juce::jmin(words.getWidth(), dialArea.getWidth() + 10.0f), words.getHeight())),
                 6.0f, false };
    }
    juce::Rectangle<float> Knob::nameArea() const noexcept
    {
        if (placement.has_value())
            return placement->name;
        const float x = static_cast<float>(roomSide), w = static_cast<float>(getWidth() - 2 * roomSide), y = static_cast<float>(roomAbove);
        return isSmall(size) ? juce::Rectangle<float>() : juce::Rectangle<float>(x, y + size + gap, w, nameLine);
    }
    juce::Rectangle<float> Knob::numberArea() const noexcept
    {
        if (numberElsewhere.has_value())
            return *numberElsewhere;
        if (placement.has_value())
            return placement->number;
        const float x = static_cast<float>(roomSide), w = static_cast<float>(getWidth() - 2 * roomSide), y = static_cast<float>(roomAbove);
        return isSmall(size) ? juce::Rectangle<float>() : juce::Rectangle<float>(x, y + size + gap + nameLine + gap, w, numberLine);
    }

    juce::String Knob::shownValue() const
    {
        if (const auto shorter = shortValues.getValue(binding.text, {}); shorter.isNotEmpty())
            return shorter; // WP30: a value word over 8 letters printed short
        if (printShort)
            if (const auto printed = printShort(binding.text); printed.isNotEmpty())
                return printed;
        const auto& text = binding.text;
        const float room = numberArea().getWidth();
        const auto font = numberFont();
        if (room <= 0.0f || coolsynth::kit::shapedWidth(font, text) <= room + 0.01f)
            return text;
        // wider than its line (0.10.0: never cut): the number with fewer decimals, its sign and unit kept ("12.345 Hz"
        // as "12.35 Hz", then "12.3 Hz")
        int start = 0;
        while (start < text.length() && ! juce::CharacterFunctions::isDigit(text[start]))
            ++start;
        int end = start;
        while (end < text.length() && (juce::CharacterFunctions::isDigit(text[end]) || text[end] == '.'))
            ++end;
        const auto number = text.substring(start, end);
        const int point = number.indexOfChar('.');
        if (start >= text.length() || point < 0)
            return text;
        for (int places = number.length() - point - 2; places >= 0; --places)
        {
            const auto shorter = text.substring(0, start) + juce::String(number.getDoubleValue(), places) + text.substring(end);
            if (places == 0 || coolsynth::kit::shapedWidth(font, shorter) <= room + 0.01f)
                return places == 0 ? text.substring(0, start) + juce::String(juce::roundToInt(number.getDoubleValue())) + text.substring(end) : shorter;
        }
        return text;
    }

    coolsynth::kit::KnobLook Knob::look() const noexcept { return { size, value(), band, macro, bandFrom, dial, ground == Ground::strip || raisedCap }; }

    juce::Font Knob::nameFont() { return coolsynth::kit::cssFont(coolsynth::kit::Face::label, nameSize, nameTracking); }
    juce::Font Knob::numberFont() { return coolsynth::kit::cssFont(coolsynth::kit::Face::mono, numberSize, 0.0f); }

    void Knob::bind(juce::RangedAudioParameter* p)
    {
        if (getTitle() != name)
            setTitle(name);
        if (bound && p == binding.parameter)
        {
            // the same parameter can be another setting now (a slot's type changed under it, its value the same, as
            // Noise's Type "White" and Kick's Model "808" both at 0): its words read again; a knob with a turn of its own
            // (Volume) reads through it, not its setting's plain words (0.11.0 repair)
            if (p != nullptr && travel.has_value())
            {
                if (readValue())
                    repaints.ask(*this);
            }
            else if (p != nullptr)
            {
                if (const auto text = p->getText(p->getValue(), 1024); text != binding.text)
                {
                    binding.shown = p->getValue();
                    binding.text = text;
                    repaints.ask(*this);
                }
            }
            return;
        }
        letGoOfPress(); // a drag on the setting before ends with it (WP15)
        bound = true;
        binding = {};
        binding.parameter = p;
        (void) readValue();
        (void) readIdle();
        if (p == nullptr)
            binding.text.clear();
        repaints.ask(*this);
    }

    bool Knob::readIdle()
    {
        const auto now = showsIdle && binding.parameter != nullptr ? model.idleOf(binding.parameter->getParameterID()) : coolsynth::ui::Idle {};
        if (now.reason == idleWhy && now.step == idleWake)
            return false;
        idleWhy = now.reason;
        idleWake = now.step;
        idleChanged = true;
        describeState();
        return true;
    }

    bool Knob::readValue()
    {
        if (! travel.has_value() || binding.parameter == nullptr)
            return binding.refresh();
        const float v = travel->position ? travel->position() : 0.0f;
        auto text = travel->text ? travel->text() : juce::String();
        if (v == binding.shown && text == binding.text)
            return false;
        binding.shown = v;
        binding.text = std::move(text);
        return true;
    }

    void Knob::beginGesture()
    {
        endGesture(); // never two open at once
        if (travel.has_value())
            gestureOpen = travel->gesture;
        else if (binding.parameter != nullptr)
            gestureOpen = { binding.parameter };
        for (auto* p : gestureOpen)
            model.beginDrag(*p);
    }

    void Knob::endGesture()
    {
        // the settings it opened, whatever it is bound to now (WP15: a tab changed under a drag left one open)
        const auto open = std::exchange(gestureOpen, {});
        for (auto it = open.rbegin(); it != open.rend(); ++it)
            model.endDrag(**it);
    }

    void Knob::letGoOfPress()
    {
        const int ring = std::exchange(heldRing, -1);
        const bool ringOpen = ring >= 0 && std::exchange(ringMoved, false);
        const bool pressed = dragging || ring >= 0;
        endGesture();
        dragging = false;
        if (pressed)
            menuClick = true; // the rest of the press does nothing (mouseDrag and mouseUp read it)
        if (ringOpen && ringHandler.letGo)
            ringHandler.letGo(ring); // its gesture closed, nothing laid out again in the middle of a binding
    }

    void Knob::moveTo(float normalised)
    {
        if (travel.has_value())
        {
            if (travel->moveTo)
                travel->moveTo(juce::jlimit(0.0f, 1.0f, normalised));
        }
        else
            model.dragTo(*binding.parameter, onStop(juce::jlimit(0.0f, 1.0f, normalised), steps));
    }

    bool Knob::readLearning()
    {
        const bool now = binding.parameter != nullptr && model.learnTargetId().isNotEmpty()
                         && model.learnTargetId() == binding.parameter->getParameterID();
        if (now == learningNow)
            return false;
        learningNow = now;
        describeState();
        return true;
    }

    void Knob::setBoxOpen(bool open)
    {
        if (open == boxOpenNow)
            return;
        boxOpenNow = open;
        describeState();
        repaints.ask(*this);
    }

    float Knob::markRingRadius() const noexcept
    {
        // the small knob's 18 and the room its rings keep (3) give it 10; a 44 knob's at 21.5, the drawing's knob() (its
        // learn and box rings, 2 wide), a 58's at the same half pixel inside its edge
        return isSmall(size) ? size * 0.5f + 1.0f : size * 0.5f - 0.5f;
    }

    bool Knob::readLocked()
    {
        const bool now = binding.parameter != nullptr && model.isLocked(*binding.parameter);
        if (now == lockedNow)
            return false;
        lockedNow = now;
        describeState();
        return true;
    }

    void Knob::describeState()
    {
        // its value stays its value (WP12); what it does not show in words is its description, in the paper's order: the
        // idle reason, Locked, what moves it, the controller's knob on it
        juce::StringArray said;
        if (learningNow)
            said.add("MIDI learn waiting for a control"); // WP27 pick 3 A
        if (boxOpenNow)
            said.add("Its box open"); // WP27 pick 4 A
        if (idleWhy.isNotEmpty())
            said.add("idle: " + idleWords());
        if (lockedNow)
            said.add("Locked");
        if (movedBy.isNotEmpty())
            said.add(movedBy);
        for (const auto& mark : controllerMarks)
        {
            if (mark.containsOnly("0123456789"))
                said.add("Controller knob " + mark);
            else if (mark.startsWith("F"))
                said.add("Controller fader " + mark.substring(1));
            else if (mark.startsWith("CC"))
                said.add("Learned CC " + mark.substring(2));
            else if (mark.startsWith("P"))
                said.add("Learned pad " + mark.substring(1));
            else
                said.add("Learned note " + mark.substring(1));
        }
        if (valueWords.isNotEmpty())
            said.add("its controller knob turns " + valueWords.fromFirstOccurrenceOf(" ", false, false)); // "→ Glide"
        if (const auto words = said.joinIntoString(", "); words != getDescription())
            setDescription(words);
    }

    void Knob::setControllerMarks(const juce::StringArray& marks)
    {
        if (marks == controllerMarks)
            return;
        controllerMarks = marks;
        describeState();
    }

    void Knob::setValueWords(const juce::String& words)
    {
        if (words == valueWords)
            return;
        valueWords = words;
        describeState();
        repaints.ask(*this);
    }

    void Knob::setMovedBy(const juce::String& words)
    {
        if (words == movedBy)
            return;
        movedBy = words;
        describeState();
    }

    void Knob::setControllerKnob(int number)
    {
        setControllerMarks(number > 0 ? juce::StringArray(juce::String(number)) : juce::StringArray());
    }

    juce::Rectangle<float> Knob::padlockArea() const
    {
        // on the cap's middle, every size (WP15 bundle 6): beside the value it cut 2,246 of 10,127 slot values on the
        // card's 56 line, Cutoff's "12.00 kHz" among them; on the cap the value keeps its whole line
        if (fader && lying(placement)) // 0.25.0: on the slider's handle
            return juce::Rectangle<float>(padlockWidth, 9.0f).withCentre(coolsynth::kit::topCard::sliderHandle(placement->track, value()).getCentre());
        if (fader && placement.has_value()) // on the cap, which moves with the value
            return juce::Rectangle<float>(padlockWidth, 9.0f).withCentre(coolsynth::kit::topCard::faderCap(placement->track, value()).getCentre());
        return juce::Rectangle<float>(padlockWidth, 9.0f).withCentre(centre());
    }

    void Knob::setAlarmWords(const juce::String& words)
    {
        if (words == alarmWords)
            return;
        alarmWords = words;
        repaints.ask(*this);
    }

    bool Knob::refresh()
    {
        // another setting can make this one idle (the arp switched off, a layer emptied): read on every refresh
        const bool idleMoved = readIdle() | readLocked() | readLearning();
        if (! readValue())
        {
            events.changed(*this, false);
            if (idleMoved)
                repaints.ask(*this);
            return idleMoved;
        }
        repaints.ask(*this);
        // the value event only after the player's own change (WP12): a host, a controller, a sound load raise none
        events.changed(*this, true);
        return true;
    }

    void Knob::changed() { (void) refresh(); }

    void Knob::setFromOutside(float normalised)
    {
        if (binding.parameter == nullptr)
            return;
        beginGesture();
        moveTo(normalised);
        endGesture();
        changed();
    }

    int Knob::wheelNotches(const juce::MouseWheelDetails& wheel, float& sum) { return wheelSteps(wheel, sum); }

    std::optional<float> Knob::valueOfTyped(juce::RangedAudioParameter& p, const juce::String& typed)
    {
        // a text that says no value is refused, as Surge XT's type-in refuses it ("Invalid value!", its
        // TypeinParamEditor), not read as the lowest value or the one there (WP15 bundle 6)
        const auto text = typed.trim();
        if (! coolsynth::parameters::saysAValue(text, [&p](float v) { return p.getText(v, 1024); }))
            return std::nullopt;
        // "50" on a setting shown in per cent is 50 %, as the player reads it (the package's check: a typed 50 sets
        // a percentage knob to half); the parameter's own reading takes a bare number in its own units
        auto wanted = text;
        if (text.containsOnly("+-.0123456789") && p.getCurrentValueAsText().trim().endsWith("%"))
            wanted = text + "%";
        return juce::jlimit(0.0f, 1.0f, p.getValueForText(wanted));
    }

    juce::String Knob::refusalOf(const juce::String& settingName, const juce::String& typed)
    {
        return settingName + ": \"" + typed.trim() + "\" is not a value";
    }

    void Knob::drawPadlock(juce::Graphics& g, juce::Rectangle<float> at, juce::Colour ink)
    {
        // the padlock (WP11 bundle 3, D447): 7 by 9, a shackle over a body, in the number's ink
        coolsynth::kit::noteDrawn("padlock", at);
        const auto body = at.withTrimmedTop(4.0f);
        g.setColour(ink);
        g.fillRoundedRectangle(body, 1.0f);
        juce::Path shackle;
        shackle.addCentredArc(at.getCentreX(), at.getY() + 3.5f, 2.2f, 2.6f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        shackle.lineTo(at.getCentreX() + 2.2f, body.getY() + 0.5f);
        shackle.startNewSubPath(at.getCentreX() - 2.2f, at.getY() + 3.5f);
        shackle.lineTo(at.getCentreX() - 2.2f, body.getY() + 0.5f);
        g.strokePath(shackle, juce::PathStrokeType(1.2f));
    }

    bool Knob::setTypedText(const juce::String& typed)
    {
        auto* p = binding.parameter;
        const auto text = typed.trim();
        if (p == nullptr || text.isEmpty())
            return false;
        std::optional<float> at;
        if (travel.has_value()) // its own turn (Volume): a text that says a value of its setting, then its turn's reading
        {
            if (coolsynth::parameters::saysAValue(text, [p](float v) { return p->getText(v, 1024); }) && travel->fromText)
                at = travel->fromText(text);
        }
        else
            at = valueOfTyped(*p, text);
        if (! at.has_value())
        {
            model.refuse(refusalOf(name, text)); // the hint line, said as a refusal (WP15 bundle 6)
            return false;
        }
        events.byPlayer();
        setFromOutside(*at);
        return true;
    }

    juce::String Knob::hint(bool overNumber) const
    {
        // WP11's grammar (D393, D400): name and value, then the mouse, every knob the same tail; a double-click resets
        // all over it, its number too (WP15 bundle 6)
        if (binding.parameter == nullptr)
            return describe ? describe() : name + ": not assigned";
        // a lock waiting for another type than the slot holds says where it is, and draws no padlock (WP15 E7)
        const auto waiting = lockedNow ? juce::String() : model.lockElsewhere(*binding.parameter);
        juce::ignoreUnused(overNumber);
        return hintLine(describe ? describe() : name + ": " + binding.text, idle() ? idleWords() : juce::String(), lockedNow, waiting, onMenu != nullptr);
    }

    juce::String Knob::hintLine(const juce::String& says, const juce::String& idleWords, bool locked, const juce::String& waiting, bool menu,
                                const juce::String& clickTo)
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // idle: the reason and the step right after the value, before the mouse words (WP26 pick 1 A)
        auto text = says + (idleWords.isNotEmpty() ? dot + "idle: " + idleWords : juce::String())
                    + (locked ? dot + "locked" : waiting.isNotEmpty() ? dot + waiting : juce::String())
                    + (clickTo.isNotEmpty() ? dot + "click: " + clickTo : dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset");
        if (menu)
            text << dot << "right-click: menu";
        return text;
    }

    bool Knob::setLive(std::optional<float> live)
    {
        // WP36: the dot runs on the ring's middle line (drawKnobMoving): a pixel of travel is 1 / (radius * 1.5 pi) of the
        // range
        const float trackLength = coolsynth::kit::knobGeometry(look()).middle * juce::MathConstants<float>::pi * 1.5f;
        std::optional<float> now;
        if (live.has_value() && binding.parameter != nullptr)
        {
            const float v = juce::jlimit(0.0f, 1.0f, *live);
            if (std::abs(v - value()) * trackLength > 1.0f)
                now = v;
        }
        const bool same = now.has_value() == shownLive.has_value() && (! now.has_value() || std::abs(*now - *shownLive) * trackLength < 0.5f);
        if (same)
            return false;
        shownLive = now;
        repaints.ask(*this);
        return true;
    }

    void Knob::paint(juce::Graphics& g)
    {
        if (binding.parameter == nullptr || drawsNothing)
            return; // a knob without a setting never moves: its section keeps all of it, faint (the drawing's "free")
        // an idle knob at 40 %, as the unused macro knob (D404), its value at full strength in the dim ink (D483, WP22
        // pick 3 A: 5.46 to 1 on Graphite, 7.46 on Silver); its section draws its still part and name so too
        // a knob painted unclipped (the combine block's Amount, 0.11.0 bundle 3) has its parent's whole clip: the pale
        // layer would be as large as the row and cost it three times over (23 ms for the sources' row). Held to the
        // knob and the few pixels its rings reach past it
        std::optional<juce::Graphics::ScopedSaveState> heldToItself;
        if (idle() && isPaintingUnclipped())
        {
            heldToItself.emplace(g);
            g.reduceClipRegion(getLocalBounds().expanded(8));
        }
        if (idle())
            g.beginTransparencyLayer(idleOpacity);
        const auto endPale = [&] { if (idle()) g.endTransparencyLayer(); };
        // WP36 (D535): one ring, its value arc, the spans on demand, the dashed empty track, the rest dot, the live dot, the
        // pin number; locked, the padlock on its cap, its value lettered as unlocked (WP15 bundle 6)
        // 0.25.0 (D604): the top card's fader, its dark cap lettered ("A", "B", "Fx", "Vol": `lettered`; Volume the one
        // with its own turn), the padlock in the letter's place while locked; a lying one the card's slider
        if (fader && lying(placement))
            coolsynth::kit::topCard::drawSliderMoving(g, skin, placement->track, value(), bandFrom >= 0.5f);
        else if (fader && placement.has_value())
            coolsynth::kit::topCard::drawFaderMoving(g, skin, placement->track, value(), travel.has_value(), lockedNow ? juce::String() : lettered);
        else if (pill && placement.has_value())
            paintPill(g);
        else
            coolsynth::kit::drawKnobMoving(g, skin, centre(), look(), marks());
        if (lockedNow)
            // a fader's and a slider's on their dark cap (0.25.0, D604): in the cap's light ink, both looks
            drawPadlock(g, padlockArea(), fader ? coolsynth::kit::topCard::coloursOf(skin.colours).capInk : skin.colours.number);
        endPale();
        // WP36: no learn ring and no box ring on a knob (the amber Learn tag stays); a fader keeps its outline round its
        // track and the thumb's travel (0.10.0), as it has no ring
        if ((learningNow || boxOpenNow) && fader && placement.has_value())
        {
            // 0.25.0 (D604): a lying slider's round its groove, 9 past either end, the slider's whole height less 1
            // above and below: inside its own bounds, where it is drawn (the card's row leaves no room outside them)
            const auto bounds = getLocalBounds().toFloat();
            const auto outline = lying(placement) ? juce::Rectangle<float>(placement->track.getCentreX() - (placement->track.getWidth() + 18.0f) * 0.5f, bounds.getY() + 1.0f,
                                                                           placement->track.getWidth() + 18.0f, bounds.getHeight() - 2.0f)
                                                        .getIntersection(bounds.reduced(1.0f, 0.0f)) // 0.33.0: the strip bar's longer sliders
                                                  : placement->track.withSizeKeepingCentre(30.0f, placement->track.getHeight() + 18.0f);
            g.setColour(learningNow ? skin.colours.amber : skin.colours.ink);
            g.drawRoundedRectangle(outline.reduced(markRingWidth * 0.5f), 4.0f, markRingWidth);
            coolsynth::kit::noteDrawn(learningNow ? "learn ring" : "box ring", outline);
        }
        if (isSmall(size))
            return; // no number
        if (learningNow && typingBox == nullptr && ! numberElsewhere.has_value())
        {
            // the Learn tag in its value line (the drawing's knobWords()): 34 by 11, 2 round, in the amber, "Learn" in
            // F.tag (Archivo Semi Condensed bold 9) in the amber's ink, on the value line's middle
            const juce::String tag("Learn");
            const auto area = juce::Rectangle<float>(learnTagWidth, learnTagHeight).withCentre(numberArea().getCentre());
            coolsynth::kit::noteDrawn("tag", area, tag);
            g.setColour(skin.colours.amber);
            g.fillRoundedRectangle(area, 2.0f);
            coolsynth::kit::wordInk(g, skin.colours.amberInk);
            g.setFont(coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 9.0f));
            coolsynth::kit::shapedText(g, tag, area, juce::Justification::centred, false);
            return;
        }
        const auto justification = placement.has_value() ? placement->numberJustification : juce::Justification(juce::Justification::centred);
        // Volume's "Clip" in the red in its value line while the meter's clip is held (0.10.0)
        if (typingBox == nullptr && alarmWords.isNotEmpty())
        {
            coolsynth::kit::noteDrawn("text", numberArea(), alarmWords);
            coolsynth::kit::wordInk(g, skin.colours.red);
            g.setFont(numberFont());
            coolsynth::kit::shapedText(g, alarmWords, numberArea(), justification, false);
            return;
        }
        // K10: words in the value line ("→ Glide") are its section's, drawn at full strength in the still image
        if (typingBox == nullptr && ! numberElsewhere.has_value() && (valueWords.isEmpty() || ! valueWordsInLine))
        {
            if (lockedNow)
                coolsynth::kit::noteDrawn("text", numberArea(), binding.text);
            coolsynth::kit::wordInk(g, idle() ? paleInk(skin.colours.number) : skin.colours.number); // 0.31.0: pale with the knob
            g.setFont(numberFont());
            coolsynth::kit::shapedText(g, shownValue(), numberArea(), justification, false);
        }
    }

    void Knob::reset()
    {
        if (binding.parameter == nullptr)
            return;
        if (travel.has_value())
            setFromOutside(travel->resetTo);
        else
        {
            model.resetToDefault(*binding.parameter);
            changed();
        }
    }

    bool Knob::canType() const noexcept { return binding.parameter != nullptr && ! isSmall(size); }

    void Knob::startTyping()
    {
        if (canType() && typingBox == nullptr)
            openTyping();
    }

    bool Knob::typeValue(const juce::String& text)
    {
        if (text.trim().isEmpty())
            return false;
        startTyping();
        if (typingBox == nullptr)
            return false;
        typingBox->setText(text, false);
        placeTyping();
        if (typingBox->onReturnKey)
            typingBox->onReturnKey();
        return typingBox == nullptr; // closed: set; open: refused
    }

    void Knob::mouseDown(const juce::MouseEvent& e)
    {
        const int serial = ++pressSerial;
        menuClick = e.mods.isPopupMenu();
        if (menuClick)
        {
            if (onMenu)
                onMenu();
            return;
        }
        if (e.source.isTouch() && onMenu)
        {
            // a long press opens the menu, as a right click (JUCE maps none: forum.juce.com/t/16905); a drag or a let
            // go before it ends it
            juce::Timer::callAfterDelay(longPressMilliseconds, [safe = juce::Component::SafePointer<Knob>(this), serial]
            {
                if (safe == nullptr || safe->pressSerial != serial || safe->dragging || safe->ringMoved || ! safe->onMenu)
                    return;
                safe->menuClick = true; // the rest of the press does nothing
                safe->onMenu();
            });
        }
        dragging = false;
        // 0.25.0: a lying slider is dragged left and right; its last x is kept where an upright one keeps its y
        lastY = fader && lying(placement) ? e.position.x : e.position.y;
        // WP36: a press on the rest dot, let go without a drag, opens the knob's box
        pressOnDot = onRestDot && restDot().has_value() && restDotArea().expanded(3.0f).contains(e.position);
        // a press on a shown span takes its modulation (WP09, WP36), one on the body turns the knob
        heldRing = ringAt(e.position);
        ringMoved = false;
        if (heldRing >= 0)
        {
            ringAmount = ringHandler.amountOf(heldRing);
            return;
        }
        dragValue = binding.parameter == nullptr ? 0.0f : travel.has_value() ? value() : binding.parameter->getValue();
    }

    void Knob::mouseDrag(const juce::MouseEvent& e)
    {
        if (menuClick || binding.parameter == nullptr)
            return;
        if (heldRing >= 0)
        {
            const float dy = lastY - e.position.y;
            lastY = e.position.y;
            if (dy == 0.0f || ! ringHandler.draggable || ! ringHandler.draggable(heldRing) || ! ringHandler.set)
                return;
            if (! ringMoved)
            {
                if (ringHandler.begin)
                    ringHandler.begin(heldRing); // opened at the first movement: a click alone is no undo step
                ringMoved = true;
            }
            ringAmount = juce::jlimit(-1.0f, 1.0f, ringAmount + dy / (e.mods.isShiftDown() ? fineDragPixels : dragPixels));
            ringHandler.set(heldRing, ringAmount);
            return;
        }
        const bool sideways = fader && lying(placement); // 0.25.0: a slider, right is up
        const float dy = sideways ? e.position.x - lastY : lastY - e.position.y;
        lastY = sideways ? e.position.x : e.position.y;
        if (dy == 0.0f)
            return;
        if (! dragging)
        {
            beginGesture(); // opened at the first movement: a click alone is no undo step
            dragging = true;
        }
        dragValue = juce::jlimit(0.0f, 1.0f, dragValue + dy / (e.mods.isShiftDown() ? fineDragPixels : dragPixels));
        moveTo(dragValue);
        events.byPlayer();
        changed();
    }

    void Knob::mouseUp(const juce::MouseEvent& e)
    {
        if (heldRing >= 0)
        {
            if (ringMoved && ringHandler.end)
                ringHandler.end(heldRing);
            heldRing = -1;
            ringMoved = false;
            menuClick = false;
            return;
        }
        const bool clicked = ! dragging && ! menuClick && getLocalBounds().contains(e.getPosition());
        if (dragging)
            endGesture();
        dragging = false;
        menuClick = false;
        ++pressSerial;
        if (clicked && e.mods.isCommandDown() && canType())
        {
            startTyping(); // Ctrl-click (Cmd-click on a Mac) types, as Bitwig's (WP15 bundle 6)
            return;
        }
        if (clicked && std::exchange(pressOnDot, false) && onRestDot)
        {
            onRestDot();
            return;
        }
        if (clicked && pill)
        {
            // a pill of two choices: a click on a word takes that one (0.19.0). A pill of three (EG int's Target): a click
            // anywhere, the switch, its words or its name, goes to the next stop, from the last back to the first (the
            // designer's point 8 of 21 December 2026; a click on a word took that stop before)
            if (const int n = pillOptions.size(); n == 2 && binding.parameter != nullptr && placement.has_value()
                                                  && pillWordsArea().expanded(2.0f, 0.0f).contains(e.position))
            {
                const auto& t = placement->track;
                const float lineHeight = 13.0f;
                const int stop = juce::jlimit(0, n - 1, juce::roundToInt((e.position.y - t.getY() - 0.5f * lineHeight) / ((t.getHeight() - lineHeight) / static_cast<float>(n - 1))));
                events.byPlayer();
                setFromOutside(static_cast<float>(stop) / static_cast<float>(n - 1));
                return;
            }
            flip(); // 0.15.0: a click flips the switch
            return;
        }
        if (clicked && onClick)
            onClick();
    }

    void Knob::flip()
    {
        if (binding.parameter == nullptr)
            return;
        events.byPlayer();
        // from the setting's own value, not the one drawn: an undo since the last frame is not drawn yet
        if (const int n = pillOptions.size(); n >= 2)
        {
            // 0.19.0: a pill of three steps down to the next stop, from the last back to the first
            const int now = juce::jlimit(0, n - 1, juce::roundToInt(binding.parameter->getValue() * static_cast<float>(n - 1)));
            setFromOutside(static_cast<float>((now + 1) % n) / static_cast<float>(n - 1));
            return;
        }
        setFromOutside(binding.parameter->getValue() >= 0.5f ? 0.0f : 1.0f);
    }

    void Knob::makeUpright(float shift)
    {
        placement.reset();
        pillOptions.clear();
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(binding.parameter))
            pillOptions = choice->choices;
        Placement at;
        at.name = nameArea();
        at.number = numberArea();
        at.hit = getLocalBounds().toFloat();
        const auto middle = centre();
        float words = 0.0f;
        for (const auto& o : pillOptions) // 0.23.0: a word with a short form (shortValues) is drawn short
            words = juce::jmax(words, std::ceil(juce::GlyphArrangement::getStringWidth(pillFont(), shortValues.getValue(o, o))));
        const float across = 14.0f + 4.0f + words;
        // 38 high, 3 under the dial's top (0.31.0: EG int's Target has three stops again; 0.23.0's four took 44)
        at.track = { middle.x + shift - across * 0.5f, middle.y - size * 0.5f + 3.0f, 14.0f, 38.0f };
        at.centre = at.track.getCentre();
        placement = at;
        pill = true;
    }

    juce::Rectangle<float> Knob::pillWordsArea() const
    {
        // the designer's: "On" and "Off" 4 right of the pill, 13 high, at its top and 25 lower; a pill of three its
        // stops' words, the widest's width
        if (! placement.has_value())
            return {};
        const auto& t = placement->track;
        float width = std::ceil(juce::GlyphArrangement::getStringWidth(pillFont(), "Off"));
        if (pillOptions.size() >= 2)
        {
            width = 0.0f;
            for (const auto& o : pillOptions)
                width = juce::jmax(width, std::ceil(juce::GlyphArrangement::getStringWidth(pillFont(), shortValues.getValue(o, o))));
        }
        return { t.getRight() + 4.0f, t.getY(), juce::jmax(14.0f, width), t.getHeight() };
    }

    juce::Font Knob::pillFont() { return coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 9.0f); }

    void Knob::paintPill(juce::Graphics& g) const
    {
        // the designer's .cs-pill: 14 wide, 7 round, in the well's colour with a shade along its inside top (inset 0 1
        // 2 at 50 %); its dot 10 across, 2 in, at the top while on and at the foot while off, in the knob's colour, the
        // off ink while off; "On" and "Off" in Inter 600 9, the one in use in the ink
        const auto& p = skin.colours;
        const auto& t = placement->track;
        if (const int n = pillOptions.size(); n >= 2)
        {
            // 0.19.0 (the designer's Target): his stops top to bottom, the dot 2 in and moved (38 - 4 - 10) / (n - 1)
            // a stop, the words 13 high spread over the pill's height, the one in use in the ink, the others the off ink
            const int at = juce::jlimit(0, n - 1, juce::roundToInt(value() * static_cast<float>(n - 1)));
            coolsynth::kit::noteDrawn("switch", t, pillOptions[at]);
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
                coolsynth::kit::drawPathShadow(g, juce::Colours::black.withAlpha(0.5f), 2, ring);
            }
            const float travel = (t.getHeight() - 14.0f) / static_cast<float>(n - 1);
            const auto dot = juce::Rectangle<float>(t.getX() + 2.0f, t.getY() + 2.0f + travel * static_cast<float>(at), 10.0f, 10.0f);
            coolsynth::kit::noteDrawn("dot", dot, pillOptions[at]);
            g.setColour(band);
            g.fillEllipse(dot);
            const auto words = pillWordsArea();
            g.setFont(pillFont());
            const float lineHeight = n >= 4 ? 11.0f : 13.0f; // 0.23.0: four stops, a line each, none over the next
            const float step = (t.getHeight() - lineHeight) / static_cast<float>(n - 1);
            for (int j = 0; j < n; ++j)
            {
                coolsynth::kit::wordInk(g, j == at ? p.ink : p.optionOffInk);
                coolsynth::kit::shapedText(g, shortValues.getValue(pillOptions[j], pillOptions[j]), words.withY(t.getY() + step * static_cast<float>(j)).withHeight(lineHeight), juce::Justification::centredLeft, false);
            }
            return;
        }
        const bool on = value() >= 0.5f;
        coolsynth::kit::noteDrawn("switch", t, on ? "on" : "off");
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
            coolsynth::kit::drawPathShadow(g, juce::Colours::black.withAlpha(0.5f), 2, ring); // its picture kept (D577)
        }
        const auto dot = juce::Rectangle<float>(t.getX() + 2.0f, on ? t.getY() + 2.0f : t.getBottom() - 12.0f, 10.0f, 10.0f);
        coolsynth::kit::noteDrawn("dot", dot, on ? "on" : "off");
        g.setColour(on ? band : p.optionOffInk);
        g.fillEllipse(dot);
        const auto words = pillWordsArea();
        g.setFont(pillFont());
        coolsynth::kit::wordInk(g, on ? p.ink : p.optionOffInk);
        coolsynth::kit::shapedText(g, "On", words.withHeight(13.0f), juce::Justification::centredLeft, false);
        coolsynth::kit::wordInk(g, on ? p.optionOffInk : p.ink);
        coolsynth::kit::shapedText(g, "Off", words.withTrimmedTop(25.0f).withHeight(13.0f), juce::Justification::centredLeft, false);
    }

    void Knob::mouseDoubleClick(const juce::MouseEvent& e)
    {
        if (binding.parameter == nullptr || e.mods.isPopupMenu())
            return;
        if (const int ring = ringAt(e.position); ring >= 0)
        {
            // a ring's double-click removes its modulation; with Shift it sets it to 0 (WP15 E13, before it D425's 0
            // alone); a fixed connection's does nothing
            if (ringHandler.draggable && ringHandler.draggable(ring))
            {
                if (! e.mods.isShiftDown() && ringHandler.remove)
                    ringHandler.remove(ring);
                else if (ringHandler.zero)
                    ringHandler.zero(ring);
            }
            return;
        }
        // one meaning all over it (WP15 bundle 6): reset, its number too, as Vital, Surge XT, Phase Plant and Bitwig;
        // typing is Ctrl-click, Return and the menu's Enter value…
        events.byPlayer();
        reset();
    }

    void Knob::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        if (binding.parameter == nullptr)
            return;
        if (const int notches = wheelNotches(wheel, wheelSum); notches != 0)
        {
            events.byPlayer();
            if (travel.has_value()) // a turn of its own (Volume): its notches join as every other knob's (WP15 E8)
                model.asJoinedStep(this, [this, to = value() + static_cast<float>(notches) * wheelStep] { setFromOutside(to); });
            else if (steps >= 2) // a choice: one stop a notch
                model.nudge(*binding.parameter, onStop(binding.parameter->getValue() + static_cast<float>(notches) / static_cast<float>(steps - 1), steps)
                                                    - binding.parameter->getValue());
            else
                model.nudge(*binding.parameter, static_cast<float>(notches) * wheelStep);
            changed();
        }
    }

    bool Knob::keyPressed(const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey && typingBox != nullptr) // its box open, the keys still on the knob
        {
            closeTyping();
            return true;
        }
        if (binding.parameter != nullptr && keyOnlyShowsMark()
            && (key == juce::KeyPress::returnKey || keyStep(key, travel.has_value() ? 0 : steps).kind != KeyStep::Kind::none))
        {
            keyOnlyShowsMark() = false; // one key only
            return true;                // U5: clicked with the mouse, this key only shows the mark
        }
        if (keysFirst && keysFirst(key))
            return true;
        if (pill && key == juce::KeyPress::spaceKey && ! key.getModifiers().isAnyModifierKeyDown() && binding.parameter != nullptr)
        {
            flip(); // 0.15.0: Space flips a switch, as a click
            return true;
        }
        if (key == juce::KeyPress::returnKey && binding.parameter != nullptr && ! isSmall(size)) // a small knob has no number to type in
        {
            openTyping();
            return true;
        }
        return binding.parameter != nullptr && stepByKey(keyStep(key, travel.has_value() ? 0 : steps));
    }

    bool Knob::stepByKey(const KeyStep& step)
    {
        auto* p = binding.parameter;
        if (p == nullptr || step.kind == KeyStep::Kind::none)
            return false;
        events.byPlayer();
        switch (step.kind)
        {
            case KeyStep::Kind::by:
                // as the wheel: steps within 300 ms one undo step (InterfaceModel::nudge); a turn of its own (Volume)
                // joins the same way (WP15 E8)
                if (travel.has_value())
                    model.asJoinedStep(this, [this, to = value() + step.by] { setFromOutside(to); });
                else
                {
                    model.nudge(*p, onStop(p->getValue() + step.by, steps) - p->getValue());
                    changed();
                }
                break;
            case KeyStep::Kind::minimum: setFromOutside(0.0f); break;
            case KeyStep::Kind::maximum: setFromOutside(1.0f); break;
            case KeyStep::Kind::reset:   reset(); break;
            case KeyStep::Kind::none:    break;
        }
        return true;
    }

    std::unique_ptr<juce::TextEditor> Knob::makeTypingBox(const coolsynth::kit::Skin& skin)
    {
        // D394, look A of coolsynth-etched-states.html: the drawing's well; the number selected (#f1ebde on the panel's
        // orange at 50 %), the caret after it
        struct Box final : juce::TextEditor
        {
            explicit Box(const coolsynth::kit::Skin& s) : skin(s) {}
            void paint(juce::Graphics& g) override
            {
                coolsynth::kit::drawWell(g, skin, getLocalBounds().toFloat());
                juce::TextEditor::paint(g);
            }
            const coolsynth::kit::Skin& skin;
        };
        auto made = std::make_unique<Box>(skin);
        auto& box = *made;
        const juce::Colour ink(0xfff1ebdeu);
        box.setFont(numberFont());
        box.setJustification(juce::Justification::centred);
        box.setIndents(0, 0);
        box.setBorder({});
        box.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        box.setColour(juce::TextEditor::textColourId, ink);
        box.setColour(juce::TextEditor::highlightColourId, juce::Colour(232, 116, 42).withAlpha(0.5f));
        box.setColour(juce::TextEditor::highlightedTextColourId, ink);
        box.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        box.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        box.setColour(juce::CaretComponent::caretColourId, ink);
        return made;
    }

    void Knob::openTyping()
    {
        if (typingBox != nullptr || binding.parameter == nullptr)
            return;
        retiredBox.reset();
        // The typing box (D394): 15 high, 3 at each side of the text, as wide as the text needs. It lies over the
        // neighbours' values, so it sits on the knob's section, not inside the knob.
        typingBox = makeTypingBox(skin);
        auto& box = *typingBox;
        box.setTitle(name + " value"); // its name to a screen reader (WP12): "Cutoff value"
        box.setText(binding.text, false);
        box.onTextChange = [this] { placeTyping(); };
        box.setSelectAllWhenFocused(true);
        box.onReturnKey = [this]
        {
            const auto text = typingBox->getText();
            if (text.trim().isEmpty())
            {
                closeTyping(); // nothing typed: nothing set, as Escape
                return;
            }
            // a text that says no value: refused on the hint line, the box stays open with it selected to type over,
            // as Surge XT's type-in stays (WP15 bundle 6); Escape or a click away gives the old value back
            if (! setTypedText(text))
            {
                if (typingBox != nullptr)
                    typingBox->selectAll();
                return;
            }
            closeTyping();
        };
        box.onEscapeKey = [this] { closeTyping(); };
        box.onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<Knob>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
        if (auto* parent = getParentComponent())
            parent->addAndMakeVisible(box);
        else
            addAndMakeVisible(box);
        placeTyping();
        box.toFront(false);
        box.grabKeyboardFocus();
        repaints.ask(*this);
    }

    void Knob::placeTyping()
    {
        if (typingBox == nullptr)
            return;
        // centred on the value's place: the text's width, 3 at each side, the caret and the 1 px edges; 15 high
        const float w = coolsynth::kit::shapedWidth(numberFont(), typingBox->getText()) + 6.0f + 2.0f + 2.0f;
        auto area = juce::Rectangle<float>(w, 15.0f).withCentre(numberArea().getCentre());
        if (auto* parent = typingBox->getParentComponent(); parent != nullptr && parent != this)
            area = area + getPosition().toFloat();
        typingBox->setBounds(area.toNearestInt());
    }

    void Knob::closeTyping()
    {
        if (typingBox == nullptr)
            return;
        // kept until the next box: this is called from the box's own key handling
        const bool hadKeys = typingBox->hasKeyboardFocus(true);
        retiredBox = std::move(typingBox);
        if (auto* parent = retiredBox->getParentComponent())
            parent->removeChildComponent(retiredBox.get());
        if (hadKeys)
            grabKeyboardFocus(); // the keys stay on the knob, not on whatever takes them first (the search field)
        repaints.ask(*this);
    }

    std::unique_ptr<juce::AccessibilityHandler> Knob::createAccessibilityHandler()
    {
        // A slider with its value as text and as its place (WP12): Narrator and UI Automation read "Warmth, 42%", get
        // RangeValue as well as Value, and can set or type a value
        SettingValue::Source source;
        source.text = [this] { return binding.parameter == nullptr ? juce::String("not assigned") : binding.text; }; // a free macro's
        source.number = [this] { return static_cast<double>(value()); };
        source.set = [this](double v)
        {
            events.byPlayer();
            setFromOutside(static_cast<float>(v));
        };
        source.type = [this](const juce::String& t)
        {
            events.byPlayer();
            return setTypedText(t);
        };
        source.readOnly = [this] { return binding.parameter == nullptr; };
        source.step = [this] { return static_cast<double>(arrowStep(travel.has_value() ? 0 : steps, false)); };
        juce::AccessibilityActions actions;
        if (onMenu)
            actions.addAction(juce::AccessibilityActionType::showMenu, [safe = juce::Component::SafePointer<Knob>(this)]
            {
                if (safe != nullptr && safe->onMenu)
                    safe->onMenu();
            });
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, std::move(actions),
                                                            juce::AccessibilityHandler::Interfaces { std::make_unique<SettingValue>(std::move(source)) });
    }
}
