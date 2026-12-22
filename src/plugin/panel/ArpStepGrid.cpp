#include "plugin/panel/ArpStepGrid.h"

#include <algorithm>
#include <vector>

#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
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

        int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

        juce::String ordinal(int n) // 1st, 2nd, 3rd, 4th, 11th
        {
            const int tens = n % 100;
            const char* tail = (tens >= 11 && tens <= 13) ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th";
            return juce::String(n) + tail;
        }

        /** 0.35.0: a step's block in the Notes lane for the MCP: a choice of its note ("3rd note +1 oct", "order"); it
            takes no mouse. */
        class NoteSpot final : public juce::Component, public Choosable
        {
        public:
            NoteSpot(ArpStepGrid& g, int s) : grid(g), step(s)
            {
                setInterceptsMouseClicks(false, false);
                setWantsKeyboardFocus(false);
                setTitle("Arp step " + juce::String(s + 1) + " note");
            }
            juce::StringArray choices() const override
            {
                juce::StringArray all { "order" };
                for (int n = 1; n <= grid.noteRows(); ++n)
                    for (const auto* oct : { "", " +1 oct", " +2 oct", " -1 oct", " -2 oct" })
                        all.add(ordinal(n) + " note" + oct);
                return all;
            }
            bool choose(const juce::String& choice, juce::String& said) override
            {
                const auto words = choice.trim().toLowerCase();
                if (words == "order")
                {
                    grid.setStepNote(step, -1, 0);
                    said = "step " + juce::String(step + 1) + " follows the order";
                    return true;
                }
                const int n = words.getIntValue();
                if (n < 1 || ! words.contains("note"))
                {
                    said = "no note in \"" + choice + "\" (\"2nd note\", \"3rd note +1 oct\", \"order\")";
                    return false;
                }
                int octave = 0;
                if (const int at = words.indexOf("oct"); at > 0)
                {
                    auto sign = words.substring(0, at).trimEnd().fromLastOccurrenceOf(" ", false, false);
                    octave = juce::jlimit(-2, 2, sign.startsWithChar('+') ? sign.substring(1).getIntValue() : sign.getIntValue());
                }
                grid.setStepNote(step, n - 1, octave);
                said = "step " + juce::String(step + 1) + " plays the " + ordinal(n) + " note" + (octave != 0 ? (octave > 0 ? ", +" : ", ") + juce::String(octave) + " oct" : juce::String());
                return true;
            }
        private:
            ArpStepGrid& grid;
            const int step;
        };

        /** 0.35.0: the Notes lane for the MCP: a click opens its menu (Clear edits). */
        class NotesSpot final : public juce::Component, public Clickable
        {
        public:
            explicit NotesSpot(ArpStepGrid& g) : grid(g)
            {
                setInterceptsMouseClicks(false, false);
                setWantsKeyboardFocus(false);
                setTitle("Notes lane");
            }
            void click() override { grid.openNotesMenu(getBounds().toFloat().getCentre()); }
        private:
            ArpStepGrid& grid;
        };
    }

    ArpStepGrid::ArpStepGrid(const kit::Skin& s, SynthAudioProcessor& p) : skin(s), synth(p)
    {
        on.fill(true);
        velocity.fill(1.0f);
        length.fill(1.0f);
        notes.fill(-1);
        ownNote.fill(-1);
        ownOctave.fill(0);
        setMouseClickGrabsKeyboardFocus(false);
        setWantsKeyboardFocus(false);
        setTitle("Arp steps");
        for (int i = 0; i < stepCount; ++i)
        {
            noteSpots[static_cast<std::size_t>(i)] = std::make_unique<NoteSpot>(*this, i);
            addAndMakeVisible(*noteSpots[static_cast<std::size_t>(i)]);
        }
        notesSpot = std::make_unique<NotesSpot>(*this);
        addAndMakeVisible(*notesSpot);
        readValues();
    }

    void ArpStepGrid::resized()
    {
        for (int i = 0; i < stepCount; ++i)
            noteSpots[static_cast<std::size_t>(i)]->setBounds(stepColumn(i, Lane::notes).toNearestInt());
        const auto span = laneSpan(Lane::notes);
        notesSpot->setBounds(juce::Rectangle<float>(0.0f, span.getStart(), nameColumn, span.getLength()).toNearestInt());
    }

    void ArpStepGrid::nameParts(UiMap& map)
    {
        map.add("arp.notes", *notesSpot, [this]
        {
            const int count = static_cast<int>(std::count_if(ownNote.begin(), ownNote.end(), [](int n) { return n >= 0; }));
            return "lane, the Arp's Notes: " + juce::String(count) + " step" + (count == 1 ? "" : "s") + " edited, " + juce::String(noteRows())
                   + " rows (the notes held, low to high); a click opens its menu (arp.notes.menu.clear: Clear edits)";
        });
        for (int i = 0; i < stepCount; ++i)
            map.add("arp.note." + juce::String(i + 1), *noteSpots[static_cast<std::size_t>(i)], [this, i]
            {
                const auto at = static_cast<std::size_t>(i);
                const auto order = orderRow(i);
                const juce::String orderWords = order.first >= 0 ? noteWords(order.first, order.second) : juce::String("none yet");
                return "note block, Arp step " + juce::String(i + 1) + ": "
                       + (ownNote[at] >= 0 ? noteWords(ownNote[at], ownOctave[at]) + " (edited; the order's: " + orderWords + ")" : "the order's, " + orderWords)
                       + " (a choice \"2nd note\", \"3rd note +1 oct\" or \"order\", one undo step)";
            });
    }

    void ArpStepGrid::unnameParts(UiMap& map)
    {
        map.remove(*notesSpot);
        for (auto& spot : noteSpots)
            map.remove(*spot);
    }

    juce::String ArpStepGrid::noteWords(int note, int octave)
    {
        return ordinal(note + 1) + " note" + (octave != 0 ? juce::String(octave > 0 ? ", +" : ", ") + juce::String(octave) + " oct" : juce::String());
    }

    int ArpStepGrid::noteRows() const
    {
        if (! held.empty())
            return static_cast<int>(held.size());
        int rows = 3;
        for (const int n : ownNote)
            rows = juce::jmax(rows, n + 1);
        std::vector<int> pitches;
        for (const int n : notes)
            if (n >= 0)
                pitches.push_back(n);
        std::sort(pitches.begin(), pitches.end());
        pitches.erase(std::unique(pitches.begin(), pitches.end()), pitches.end());
        return juce::jmax(rows, static_cast<int>(pitches.size()));
    }

    float ArpStepGrid::rowStep() const
    {
        const int rows = noteRows();
        const auto span = laneSpan(Lane::notes);
        return rows > 1 ? (span.getLength() - 14.0f) / static_cast<float>(rows - 1) : 14.0f;
    }

    float ArpStepGrid::rowY(int row) const
    {
        const auto span = laneSpan(Lane::notes);
        if (noteRows() <= 1)
            return (span.getStart() + span.getEnd()) * 0.5f;
        return span.getEnd() - 7.0f - static_cast<float>(row) * rowStep();
    }

    std::pair<int, int> ArpStepGrid::orderRow(int i) const
    {
        const int n = notes[static_cast<std::size_t>(i)];
        if (n < 0)
            return { -1, 0 };
        if (! held.empty())
        {
            int best = -1, bestOctave = 0;
            for (int k = 0; k < static_cast<int>(held.size()); ++k)
                if (const int d = n - held[static_cast<std::size_t>(k)]; d % 12 == 0 && (best < 0 || std::abs(d / 12) < std::abs(bestOctave)))
                {
                    best = k;
                    bestOctave = d / 12;
                }
            if (best >= 0)
                return { best, bestOctave };
            const auto at = std::lower_bound(held.begin(), held.end(), n) - held.begin();
            return { juce::jlimit(0, static_cast<int>(held.size()) - 1, static_cast<int>(at)), 0 };
        }
        std::vector<int> pitches;
        for (const int p : notes)
            if (p >= 0)
                pitches.push_back(p);
        std::sort(pitches.begin(), pitches.end());
        pitches.erase(std::unique(pitches.begin(), pitches.end()), pitches.end());
        return { static_cast<int>(std::lower_bound(pitches.begin(), pitches.end(), n) - pitches.begin()), 0 };
    }

    void ArpStepGrid::setStepNote(int step, int note, int octave)
    {
        if (step < 0 || step >= stepCount)
            return;
        synth.setArpStepNote(step, { note < 0 ? -1 : note, note < 0 ? 0 : juce::jlimit(-2, 2, octave) });
        readValues();
        repaint();
    }

    void ArpStepGrid::openNotesMenu(juce::Point<float> at)
    {
        auto* board = findParentComponentOfClass<Board>();
        if (board == nullptr)
            return;
        const int count = static_cast<int>(std::count_if(ownNote.begin(), ownNote.end(), [](int n) { return n >= 0; }));
        Menu::Spec spec;
        spec.head = "Notes";
        spec.mapName = "arp.notes.menu";
        Menu::Item clear;
        clear.text = "Clear edits" + (count > 0 ? " (" + juce::String(count) + (count == 1 ? " step)" : " steps)") : juce::String());
        clear.id = 1;
        clear.enabled = count > 0;
        clear.name = "clear";
        Menu::Column column;
        column.items.push_back(std::move(clear));
        spec.columns.push_back(std::move(column));
        const auto onBoard = board->getLocalPoint(this, at);
        juce::Component::SafePointer<ArpStepGrid> self(this);
        board->menu().showAt(std::move(spec), { std::round(onBoard.x), std::round(onBoard.y) }, [self](int id)
        {
            if (self == nullptr || id != 1)
                return;
            self->synth.clearArpStepNotes();
            self->readValues();
            self->repaint();
        });
    }

    void ArpStepGrid::showReadOut(int step)
    {
        readOutStep = step;
        const auto at = static_cast<std::size_t>(juce::jlimit(0, stepCount - 1, step));
        readOutWords = "step " + juce::String(step + 1) + ": " + noteWords(juce::jmax(0, ownNote[at]), ownOctave[at]);
        repaint();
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

    bool ArpStepGrid::showLive(int slotNow, const std::array<int, stepCount>& notesNow, const std::vector<int>& heldNotes)
    {
        if (liveHeld)
            return false;
        slot = slotNow;
        notes = notesNow;
        if (heldNotes.empty() || heldNotes == held) // none held: the rows of the last notes held stay
            return false;
        held = heldNotes;
        return true;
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
            // 0.35.0: the step's own note, kept with the sound (not while the mouse drags it: the drag's own)
            if (dragging == Lane::notes && static_cast<int>(i) == dragStep)
                continue;
            const auto own = synth.arpStepNote(static_cast<int>(i));
            moved = moved || own.note != ownNote[i] || own.octave != ownOctave[i];
            ownNote[i] = own.note;
            ownOctave[i] = own.octave;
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
        juce::StringArray edits; // 0.35.0: the steps with their own note
        for (int i = 0; i < stepCount; ++i)
            if (ownNote[static_cast<std::size_t>(i)] >= 0)
                edits.add(juce::String(i + 1) + " " + ArpStepGrid::noteWords(ownNote[static_cast<std::size_t>(i)], ownOctave[static_cast<std::size_t>(i)]));
        return juce::String(steps) + " steps (the rest faint); steps " + onWords.joinIntoString(" ") + "; velocity % " + velocityWords.joinIntoString(" ")
               + "; length % " + lengthWords.joinIntoString(" ") + "; playing step " + (slot >= 0 ? juce::String(slot + 1) : juce::String("none"))
               + "; notes last played (the order's) " + noteWords.joinIntoString(" ")
               + "; edited notes " + (edits.isEmpty() ? juce::String("none") : edits.joinIntoString("; "))
               + (arpOn ? juce::String() : juce::String(" (pale: the arp is off)"));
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
        if (const auto edited = std::count_if(ownNote.begin(), ownNote.end(), [](int n) { return n >= 0; }); edited > 0) // 0.35.0
            name(p.wellInk, 70.0f, juce::String(juce::CharPointer_UTF8("\xc2\xb7 ")) + juce::String(static_cast<int>(edited)) + " edited", 9.0f, false, 0.6f);
        name(p.arp, 98.0f, "Steps", 10.0f, true, 1.0f);
        name(p.effect, 130.0f, "Velocity", 10.0f, true, 1.0f);
        name(p.envelope, 169.0f, "Length", 10.0f, true, 1.0f);
        // Notes: each step's note, a block on its held note's row (the lowest at the foot); 0.35.0 an edited step pale with
        // an orange edge, the order's own note a faint outline, an octave away a tag under it
        paintNotes(g);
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

    void ArpStepGrid::paintNotes(juce::Graphics& g) const
    {
        const auto& p = skin.colours;
        const auto X = [](int i) { return nameColumn + static_cast<float>(i) * stepWidth; };
        const int rows = noteRows();
        const auto span = laneSpan(Lane::notes);
        g.setColour(p.wellInk.withAlpha(0.07f));
        for (int r = 0; r < juce::jmax(2, rows); ++r)
            if (rows > 1 || r == 0)
                g.fillRect(juce::Rectangle<float>(X(0), rowY(r) - 0.5f, X(stepCount) - X(0), 1.0f));
        const auto block = [&](int i, int row) { return juce::Rectangle<float> { X(i) + 3.0f, rowY(row) - 3.5f, stepWidth - 6.0f, 7.0f }; };
        const auto octaveTag = [&](int i, int row, int octave, float alpha)
        {
            if (octave == 0)
                return;
            const auto b = block(i, row);
            const float y = b.getBottom() + 0.5f; // under the block, in the gap to the next row (or the lane's foot)
            g.setColour(p.wellInk.withAlpha(alpha));
            g.setFont(labelFont(8.5f, true));
            g.drawText((octave > 0 ? "+" : juce::String(juce::CharPointer_UTF8("\xe2\x88\x92"))) + juce::String(std::abs(octave)),
                       juce::Rectangle<float>(X(i), y, stepWidth, 9.0f), juce::Justification::centred, false);
        };
        const auto faint = [this](int i) { return i >= steps ? 0.3f : 1.0f; };
        for (int i = 0; i < stepCount; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const auto order = orderRow(i);
            if (ownNote[at] < 0)
            {
                if (order.first < 0 || i >= steps)
                    continue;
                g.setColour(p.filter.withAlpha(i == slot ? 1.0f : 0.9f));
                g.fillRoundedRectangle(block(i, order.first), 3.5f);
                octaveTag(i, order.first, order.second, 0.7f);
                continue;
            }
            const int row = ownNote[at] % juce::jmax(1, rows); // more notes asked than held: counted round again
            if (order.first >= 0 && (order.first != row || order.second != ownOctave[at]))
            {
                g.setColour(p.filter.withAlpha(0.45f * faint(i)));
                g.drawRoundedRectangle(block(i, order.first).reduced(0.5f), 3.0f, 1.0f);
            }
            const auto b = block(i, row);
            g.setColour(p.wellInk.withAlpha(0.9f * faint(i)));
            g.fillRoundedRectangle(b, 3.5f);
            g.setColour(p.filter.withAlpha(faint(i)));
            g.drawRoundedRectangle(b.reduced(0.75f), 2.75f, 1.5f);
            octaveTag(i, row, ownOctave[at], faint(i));
        }
        // the drag's read-out, a light label on the step numbers' line over the step (the blocks stay in sight)
        if (readOutWords.isNotEmpty() && readOutStep >= 0)
        {
            const auto font = labelFont(9.0f, true);
            const float w = juce::GlyphArrangement::getStringWidth(font, readOutWords) + 10.0f;
            const float x = juce::jlimit(X(0), X(stepCount) - w, X(readOutStep) + stepWidth * 0.5f - w * 0.5f);
            const juce::Rectangle<float> label { x, numbersBaseline - 10.0f, w, 13.0f };
            g.setColour(p.wellInk.withAlpha(0.95f));
            g.fillRoundedRectangle(label, 3.0f);
            g.setColour(p.well);
            g.setFont(font);
            g.drawText(readOutWords, label, juce::Justification::centred, false);
        }
    }

    ArpStepGrid::Lane ArpStepGrid::laneAt(juce::Point<float> at) const
    {
        if (at.x < nameColumn || at.x >= nameColumn + stepWidth * stepCount)
            return Lane::none;
        // each drawn lane takes the half gap above and below it
        for (const auto lane : { Lane::notes, Lane::on, Lane::velocity, Lane::length })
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
        const auto lane = laneAt(e.position);
        if (e.mods.isPopupMenu())
        {
            const auto span = laneSpan(Lane::notes);
            if (lane == Lane::notes || (e.position.x < nameColumn && e.position.y >= span.getStart() && e.position.y < span.getEnd()))
                openNotesMenu(e.position); // 0.35.0: the Notes lane's menu
            return;
        }
        dragging = lane;
        if (dragging == Lane::none)
            return;
        if (dragging == Lane::notes) // 0.35.0: a step's note, set by the drag up or down from where it is now
        {
            dragStep = stepAt(e.position.x);
            const auto at = static_cast<std::size_t>(dragStep);
            const int rows = juce::jmax(1, noteRows());
            const auto order = orderRow(dragStep);
            noteDragStart = ownNote[at] >= 0 ? ownOctave[at] * rows + ownNote[at] % rows : (order.first >= 0 ? order.second * rows + order.first : 0);
            noteDragNote = ownNote[at];
            noteDragOctave = ownOctave[at];
            noteDragY = e.position.y;
            return;
        }
        drawAt(e.position, true);
    }

    void ArpStepGrid::mouseDrag(const juce::MouseEvent& e)
    {
        if (dragging == Lane::notes)
        {
            const int rows = juce::jmax(1, noteRows());
            const float spacing = juce::jmax(rowStep(), 6.0f) * (e.mods.isCtrlDown() ? 2.5f : 1.0f); // Ctrl: fine
            const int moved = juce::roundToInt((noteDragY - e.position.y) / spacing);
            const auto at = static_cast<std::size_t>(dragStep);
            if (moved == 0 && noteDragNote < 0 && ownNote[at] < 0)
                return; // not moved off the order's note yet
            const int row = juce::jlimit(-2 * rows, 3 * rows - 1, noteDragStart + moved);
            const int octave = floorDiv(row, rows), note = row - octave * rows;
            if (note != ownNote[at] || octave != ownOctave[at])
            {
                ownNote[at] = note;
                ownOctave[at] = octave;
                synth.setArpStepNote(dragStep, { note, octave }, false); // heard as it moves; the drag's end is the undo step
            }
            showReadOut(dragStep);
            return;
        }
        if (dragging != Lane::none)
            drawAt(e.position, false);
    }

    void ArpStepGrid::mouseUp(const juce::MouseEvent&)
    {
        if (dragging == Lane::notes)
        {
            const auto at = static_cast<std::size_t>(dragStep);
            const SynthAudioProcessor::ArpStepNote now { ownNote[at], ownOctave[at] }, before { noteDragNote, noteDragOctave };
            dragging = Lane::none;
            readOutWords.clear();
            readOutStep = -1;
            if (! (now == before))
            {
                synth.setArpStepNote(dragStep, before, false); // back as it was, then the whole drag as one undo step
                synth.setArpStepNote(dragStep, now);
            }
            readValues();
            repaint();
            return;
        }
        dragging = Lane::none;
        endTouches();
    }

    void ArpStepGrid::mouseDoubleClick(const juce::MouseEvent& e)
    {
        // 0.35.0: a double-click on an edited step gives it back to the order
        if (laneAt(e.position) != Lane::notes || e.mods.isPopupMenu())
            return;
        if (const int i = stepAt(e.position.x); ownNote[static_cast<std::size_t>(i)] >= 0)
            setStepNote(i, -1, 0);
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
                                   : lane == Lane::notes    ? step + ": " + (ownNote[at] >= 0 ? noteWords(ownNote[at], ownOctave[at]) + ", edited (double-click: back to the order)" : juce::String("the order's note"))
                                                                  + " (drag up or down: which held note it plays; right-click: Clear edits)"
                                                            : juce::String("Arp steps: Notes, Steps, Velocity and Length drawn with the mouse");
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
