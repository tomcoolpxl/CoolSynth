#include "plugin/panel/ArpStepGrid.h"

#include <algorithm>
#include <vector>

#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"

/*
    The drawing's grid (ae.js, G): its well 392 by 176, here 392 by 183 (the app's card 7 taller): Notes 20 to 83 (3 more),
    Steps 89 to 99, Velocity 105 to 149 (4 more), Length 155 to 177; the step numbers' line at 12.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace ids = coolsynth::parameters::ids;

        constexpr float numbersBaseline = 12.0f;
        constexpr float idleOpacity = 0.4f; // an idle knob's (Knob::idleOpacity)

        juce::Font labelFont(float size, bool bold) { return kit::cssFont(bold ? kit::Face::labelBold : kit::Face::label, size); }

        juce::String noteName(int note) { return juce::MidiMessage::getMidiNoteName(note, true, true, 4); }
    }

    ArpStepGrid::ArpStepGrid(const kit::Skin& s, SynthAudioProcessor& p) : skin(s), synth(p)
    {
        on.fill(true);
        velocity.fill(1.0f);
        length.fill(1.0f);
        notes.fill(-1);
        setMouseClickGrabsKeyboardFocus(false);
        setWantsKeyboardFocus(false);
        setTitle("Arp steps");
        readValues();
    }

    juce::Range<float> ArpStepGrid::laneSpan(Lane lane)
    {
        switch (lane)
        {
            case Lane::notes:    return { 20.0f, 83.0f };
            case Lane::on:       return { 89.0f, 99.0f };
            case Lane::velocity: return { 105.0f, 149.0f };
            case Lane::length:   return { 155.0f, 177.0f };
            case Lane::none:
            default:             return {};
        }
    }

    juce::Rectangle<float> ArpStepGrid::stepColumn(int i, Lane lane)
    {
        const auto span = laneSpan(lane);
        return { nameColumn + static_cast<float>(i) * stepWidth, span.getStart(), stepWidth, span.getLength() };
    }

    void ArpStepGrid::showLive(int slotNow, const std::array<int, stepCount>& notesNow)
    {
        if (liveHeld)
            return;
        slot = slotNow;
        notes = notesNow;
    }

    bool ArpStepGrid::readValues()
    {
        const auto value = [this](const char* id, float fallback)
        {
            auto* p = synth.getValueTreeState().getParameter(id);
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : fallback;
        };
        bool moved = false;
        const int stepsNow = juce::jlimit(1, stepCount, juce::roundToInt(value(ids::arpSteps, static_cast<float>(stepCount))));
        moved = stepsNow != steps;
        steps = stepsNow;
        for (std::size_t i = 0; i < static_cast<std::size_t>(stepCount); ++i)
        {
            const bool o = value(ids::arpStepOnIds[i], 1.0f) >= 0.5f;
            const float v = value(ids::arpStepVelocityIds[i], 1.0f), l = value(ids::arpStepLengthIds[i], 1.0f);
            moved = moved || o != on[i] || v != velocity[i] || l != length[i];
            on[i] = o;
            velocity[i] = v;
            length[i] = l;
        }
        return moved;
    }

    void ArpStepGrid::setArpOn(bool now) { arpOn = now; }

    juce::String ArpStepGrid::says() const
    {
        juce::StringArray onWords, velocityWords, lengthWords, noteWords;
        for (int i = 0; i < stepCount; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            onWords.add(on[at] ? "on" : "off");
            velocityWords.add(juce::String(juce::roundToInt(velocity[at] * 100.0f)));
            lengthWords.add(juce::String(juce::roundToInt(length[at] * 100.0f)));
            noteWords.add(notes[at] >= 0 ? noteName(notes[at]) : juce::String("-"));
        }
        return juce::String(steps) + " steps (the rest faint); steps " + onWords.joinIntoString(" ") + "; velocity % " + velocityWords.joinIntoString(" ")
               + "; length % " + lengthWords.joinIntoString(" ") + "; playing step " + (slot >= 0 ? juce::String(slot + 1) : juce::String("none"))
               + "; notes last played " + noteWords.joinIntoString(" ") + (arpOn ? juce::String() : juce::String(" (pale: the arp is off)"));
    }

    void ArpStepGrid::paint(juce::Graphics& g)
    {
        const auto& p = skin.colours;
        const auto all = getLocalBounds().toFloat();
        kit::noteDrawn("well", all, "the Arp's steps");
        g.setColour(p.well);
        g.fillRoundedRectangle(all, 6.0f);
        if (! arpOn)
            g.beginTransparencyLayer(idleOpacity);
        const auto X = [](int i) { return nameColumn + static_cast<float>(i) * stepWidth; };
        const float top = laneSpan(Lane::notes).getStart() - 4.0f, bottom = laneSpan(Lane::length).getEnd() + 3.0f;
        const auto faint = [this](int i) { return i >= steps ? 0.3f : 1.0f; }; // the steps past Steps
        // the playing step's column, lit through every lane
        if (slot >= 0 && slot < stepCount && arpOn)
        {
            g.setColour(p.wellInk.withAlpha(0.16f));
            g.fillRoundedRectangle({ X(slot) + 0.5f, top, stepWidth - 1.0f, bottom - top }, 3.0f);
            kit::noteDrawn("playing", { X(slot), top, stepWidth, bottom - top }, juce::String(slot + 1));
        }
        // the step numbers, a beat's first brighter; the beat lines through every lane
        g.setFont(labelFont(8.5f, false));
        for (int i = 0; i < stepCount; ++i)
        {
            const float alpha = i == slot ? 1.0f : (i % 4 != 0 ? 0.4f : 0.8f);
            g.setColour(p.wellInk.withAlpha(alpha * faint(i)));
            g.drawText(juce::String(i + 1), juce::Rectangle<float>(X(i), numbersBaseline - 9.0f, stepWidth, 11.0f), juce::Justification::centred, false);
        }
        g.setColour(p.wellInk.withAlpha(0.18f));
        for (int k = 1; k < 4; ++k)
            g.fillRect(juce::Rectangle<float>(X(k * 4) - 0.5f, top, 1.0f, bottom - top));
        // the drawn lanes' cells, faint: where the mouse draws (Notes has none, it is a display)
        g.setColour(p.wellInk.withAlpha(0.06f));
        for (const auto lane : { Lane::on, Lane::velocity, Lane::length })
            for (int i = 0; i < stepCount; ++i)
                g.fillRoundedRectangle(stepColumn(i, lane).reduced(1.0f, 0.0f), 2.0f);
        // the lanes' names, each in its colour; the pattern's name under Notes
        const auto name = [&g](juce::Colour c, float baseline, const juce::String& words, float size, bool bold, float alpha)
        {
            g.setColour(c.withAlpha(alpha));
            g.setFont(labelFont(size, bold));
            g.drawText(words, juce::Rectangle<float>(8.0f, baseline - size, nameColumn - 10.0f, size + 3.0f), juce::Justification::bottomLeft, false);
        };
        name(p.filter, 45.0f, "Notes", 10.0f, true, 1.0f);
        name(p.wellInk, 58.0f, juce::String(juce::CharPointer_UTF8("\xc2\xb7 ")) + (patternName ? patternName() : juce::String()), 9.0f, false, 0.6f);
        name(p.arp, 98.0f, "Steps", 10.0f, true, 1.0f);
        name(p.effect, 130.0f, "Velocity", 10.0f, true, 1.0f);
        name(p.envelope, 169.0f, "Length", 10.0f, true, 1.0f);
        // Notes: each step's last note, a dot by its pitch among the notes shown (the lowest at the foot)
        {
            std::vector<int> pitches;
            for (int i = 0; i < steps; ++i)
                if (notes[static_cast<std::size_t>(i)] >= 0)
                    pitches.push_back(notes[static_cast<std::size_t>(i)]);
            std::sort(pitches.begin(), pitches.end());
            pitches.erase(std::unique(pitches.begin(), pitches.end()), pitches.end());
            const auto span = laneSpan(Lane::notes);
            const int rows = juce::jmax(2, static_cast<int>(pitches.size()));
            const auto rowY = [&](int r) { return span.getEnd() - 7.0f - static_cast<float>(r) * ((span.getLength() - 14.0f) / static_cast<float>(rows - 1)); };
            g.setColour(p.wellInk.withAlpha(0.07f));
            for (int r = 0; r < rows; ++r)
                g.fillRect(juce::Rectangle<float>(X(0), rowY(r) - 0.5f, X(stepCount) - X(0), 1.0f));
            for (int i = 0; i < steps; ++i)
            {
                const int n = notes[static_cast<std::size_t>(i)];
                if (n < 0)
                    continue;
                const int r = static_cast<int>(std::lower_bound(pitches.begin(), pitches.end(), n) - pitches.begin());
                const float y = pitches.size() == 1 ? (span.getStart() + span.getEnd()) * 0.5f : rowY(r);
                g.setColour(p.filter.withAlpha(i == slot ? 1.0f : 0.9f));
                g.fillRoundedRectangle({ X(i) + 3.0f, y - 3.5f, stepWidth - 6.0f, 7.0f }, 3.5f);
            }
        }
        // Steps: a small mark, filled on, an outline off
        for (int i = 0; i < stepCount; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const auto span = laneSpan(Lane::on);
            const juce::Rectangle<float> mark { X(i) + 6.0f, span.getStart() + 2.0f, stepWidth - 12.0f, span.getLength() - 4.0f };
            if (on[at])
            {
                g.setColour(p.arp.withAlpha(faint(i)));
                g.fillRoundedRectangle(mark, 1.5f);
            }
            else
            {
                g.setColour(p.arp.withAlpha(0.55f * faint(i)));
                g.drawRoundedRectangle(mark.reduced(0.5f), 1.5f, 1.0f);
            }
        }
        // Velocity: a bar a step, up from the lane's floor
        for (int i = 0; i < stepCount; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const auto span = laneSpan(Lane::velocity);
            const float h = (span.getLength() - 2.0f) * juce::jlimit(0.0f, 1.0f, velocity[at]);
            g.setColour(p.effect.withAlpha((on[at] ? 1.0f : 0.28f) * faint(i)));
            g.fillRoundedRectangle({ X(i) + 5.0f, span.getEnd() - h, stepWidth - 10.0f, h }, 1.5f);
        }
        // Length: a bar from the step's start, as long as the note sounds (100 %: the whole step)
        for (int i = 0; i < stepCount; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const auto span = laneSpan(Lane::length);
            const float w = juce::jmax(3.0f, (stepWidth - 4.0f) * juce::jlimit(0.0f, 1.0f, length[at]));
            g.setColour(p.envelope.withAlpha((on[at] ? 1.0f : 0.28f) * faint(i)));
            g.fillRoundedRectangle({ X(i) + 2.0f, span.getStart() + 6.0f, w, span.getLength() - 12.0f }, 2.0f);
        }
        if (! arpOn)
            g.endTransparencyLayer();
    }

    ArpStepGrid::Lane ArpStepGrid::laneAt(juce::Point<float> at) const
    {
        if (at.x < nameColumn || at.x >= nameColumn + stepWidth * stepCount)
            return Lane::none;
        // each drawn lane takes the half gap above and below it
        for (const auto lane : { Lane::on, Lane::velocity, Lane::length })
            if (const auto span = laneSpan(lane); at.y >= span.getStart() - 3.0f && at.y < span.getEnd() + 3.0f)
                return lane;
        return Lane::none;
    }

    int ArpStepGrid::stepAt(float x) const { return juce::jlimit(0, stepCount - 1, static_cast<int>(std::floor((x - nameColumn) / stepWidth))); }

    void ArpStepGrid::touch(juce::RangedAudioParameter* p, float value)
    {
        if (p == nullptr)
            return;
        if (touched.insert(p).second)
            p->beginChangeGesture();
        const float normalised = p->convertTo0to1(value);
        if (p->getValue() != normalised)
            p->setValueNotifyingHost(normalised);
    }

    void ArpStepGrid::endTouches()
    {
        for (auto* p : touched)
            p->endChangeGesture();
        touched.clear();
    }

    void ArpStepGrid::drawAt(juce::Point<float> at, bool first)
    {
        auto& state = synth.getValueTreeState();
        const auto index = static_cast<std::size_t>(first || dragging != Lane::length ? stepAt(at.x) : dragStep);
        if (first)
        {
            dragStep = static_cast<int>(index);
            paintOn = ! on[index];
        }
        switch (dragging)
        {
            case Lane::on:
                touch(state.getParameter(ids::arpStepOnIds[index]), paintOn ? 1.0f : 0.0f);
                on[index] = paintOn;
                break;
            case Lane::velocity:
            {
                const auto span = laneSpan(Lane::velocity);
                const float v = juce::jlimit(0.01f, 1.0f, (span.getEnd() - at.y) / (span.getLength() - 2.0f));
                touch(state.getParameter(ids::arpStepVelocityIds[index]), v);
                velocity[index] = v;
                break;
            }
            case Lane::length:
            {
                const float v = juce::jlimit(0.01f, 1.0f, (at.x - (nameColumn + static_cast<float>(index) * stepWidth + 2.0f)) / (stepWidth - 4.0f));
                touch(state.getParameter(ids::arpStepLengthIds[index]), v);
                length[index] = v;
                break;
            }
            case Lane::notes:
            case Lane::none:
            default:
                break;
        }
        repaint();
    }

    void ArpStepGrid::mouseDown(const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
            return;
        dragging = laneAt(e.position);
        if (dragging == Lane::none)
            return;
        drawAt(e.position, true);
    }

    void ArpStepGrid::mouseDrag(const juce::MouseEvent& e)
    {
        if (dragging != Lane::none)
            drawAt(e.position, false);
    }

    void ArpStepGrid::mouseUp(const juce::MouseEvent&)
    {
        dragging = Lane::none;
        endTouches();
    }

    void ArpStepGrid::mouseMove(const juce::MouseEvent& e)
    {
        const auto lane = laneAt(e.position);
        setMouseCursor(lane == Lane::none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
        const int i = stepAt(e.position.x);
        const auto at = static_cast<std::size_t>(i);
        const auto step = "Arp step " + juce::String(i + 1);
        const juce::String words = lane == Lane::on       ? step + ": " + (on[at] ? "on" : "off") + " (click: " + (on[at] ? "off" : "on") + "; drag: the steps crossed the same)"
                                   : lane == Lane::velocity ? step + " velocity " + juce::String(juce::roundToInt(velocity[at] * 100.0f)) + " % (click or drag: the bar's height)"
                                   : lane == Lane::length   ? step + " length " + juce::String(juce::roundToInt(length[at] * 100.0f)) + " % (click or drag across the step: its length)"
                                                            : juce::String("Arp steps: Steps, Velocity and Length drawn with the mouse; Notes shows the note each step last played");
        if (getHelpText() != words)
            setHelpText(words);
    }

    void ArpStepGrid::setStep(Lane lane, int step, float value)
    {
        if (step < 0 || step >= stepCount)
            return;
        const auto at = static_cast<std::size_t>(step);
        auto& state = synth.getValueTreeState();
        auto* p = lane == Lane::on ? state.getParameter(ids::arpStepOnIds[at])
                  : lane == Lane::velocity ? state.getParameter(ids::arpStepVelocityIds[at])
                  : lane == Lane::length ? state.getParameter(ids::arpStepLengthIds[at]) : nullptr;
        if (p == nullptr)
            return;
        touch(p, lane == Lane::on ? (value >= 0.5f ? 1.0f : 0.0f) : juce::jlimit(0.01f, 1.0f, value));
        endTouches();
        readValues();
        repaint();
    }

    std::unique_ptr<juce::AccessibilityHandler> ArpStepGrid::createAccessibilityHandler()
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group, juce::AccessibilityActions());
    }
}
