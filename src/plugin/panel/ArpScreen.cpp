#include "plugin/panel/ArpScreen.h"

#include <algorithm>
#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

/*
    Drawn as WP30's patternScreen (docs/design/mockups/coolsynth-redesign-r2.html), in the screen's own coordinates,
    244 by 141: four beat lines from y 14 to 8 above the foot, every 4 steps from x 6; 16 steps of 14.5 from x 6; the
    notes between y 18 and 14 above the foot, a bar 6 high (4 where the notes span more than two octaves); the page mark
    at the top right, 5 in. The steps are the model's (ArpPattern), which follows the engine where the drawing's sketch
    of the walk differs (ArpPattern.cpp says where).
*/
namespace coolsynth::panel
{
    namespace
    {
        const char* const patternNames[] { "Up", "Down", "Up/Down", "As Played", "Converge", "Diverge", "Inside", "Outside", "Random", "Random Walk", "Chord",
                                                 "Down/Up", "Up then Down", "Down then Up", "Thumb Up", "Thumb Down", "Pinky Up", "Pinky Down", "Diverge Up" };

        juce::String patternName(int index)
        {
            return juce::isPositiveAndBelow(index, static_cast<int>(std::size(patternNames))) ? juce::String(patternNames[index]) : juce::String("Up");
        }

        juce::String noteName(int note) { return juce::MidiMessage::getMidiNoteName(note, true, false, 4); }

        /** F.badge, the page mark: Plex 600 9. */
        juce::Font badgeFont() { return kit::cssFont(kit::Face::mono, 9.0f); }
        /** F.tag, the foot's words: 700 9. */
        juce::Font tagFont() { return kit::cssFont(kit::Face::labelBold, 9.0f); }

        void words(juce::Graphics& g, const juce::Font& font, juce::Colour ink, const juce::String& text, juce::Rectangle<float> box,
                   juce::Justification how)
        {
            // on the box's middle line, as the drawing's txt() centres it
            g.setFont(font);
            kit::wordInk(g, ink);
            const float baseline = box.getCentreY() + capHeightOf(font) * 0.5f;
            const auto top = how.testFlags(juce::Justification::horizontallyCentred) ? juce::Justification::centredTop
                             : how.testFlags(juce::Justification::right)            ? juce::Justification::topRight
                                                                                    : juce::Justification::topLeft;
            kit::shapedText(g, text, juce::Rectangle<float>(box.getX(), baseline - font.getAscent(), box.getWidth(), font.getHeight()), top, false);
            noteText(font, text, box.getX(), box.getWidth(), box.getCentreY(), how);
        }
    }

    ArpScreen::ArpScreen(const kit::Skin& s) : skin(s)
    {
        setMouseClickGrabsKeyboardFocus(false);
        setWantsKeyboardFocus(false); // one stop of the keys less: the page is the MCP's arp.screen and a click
        setTitle("Arp pattern");
        rebuild();
    }

    void ArpScreen::showSettings(const arppattern::Settings& s, bool arpOn)
    {
        if (shown && s == settings && arpOn == on)
            return;
        shown = true;
        settings = s;
        on = arpOn;
        rebuild();
    }

    void ArpScreen::setNotes(std::vector<int> held)
    {
        if (held == notes)
            return;
        notes = std::move(held);
        rebuild();
    }

    void ArpScreen::setPosition(int slot)
    {
        const int at = slot >= 0 && slot < static_cast<int>(made.steps.size()) ? slot : -1;
        if (at == playing)
            return;
        playing = at;
        if (playing >= 0)
            shownPage = playing / arppattern::slotsPerPage; // the page follows the step playing
        setHelpText(hintWords());
        askPaint();
    }

    void ArpScreen::askPaint()
    {
        if (ledger != nullptr)
            ledger->ask(*this);
        else
            repaint();
    }

    void ArpScreen::follow(std::vector<int> notesNow, int steps, int euclidStep)
    {
        if (notesNow.empty())
            firstPick = swingPhase = 0;
        setNotes(std::move(notesNow));
        // under a Euclidean rhythm the walk meets the rhythm where the engine has it: the pattern drawn from there
        if (on && settings.euclidean && ! made.example)
            if (const int want = arppattern::alignedFirstPick(settings, made, steps, euclidStep); want != made.firstPick)
            {
                firstPick = want;
                rebuild();
            }
        const int slot = on ? arppattern::playingSlot(settings, made, steps, euclidStep) : -1;
        // the swing follows the engine's walk count (0.10.4): the step lit swung as the engine swings it
        if (slot >= 0 && settings.swing > 0.0f)
            if (const int want = arppattern::swingPhaseAt(made, slot, steps); want != made.swingPhase)
            {
                swingPhase = want;
                rebuild();
            }
        setPosition(slot);
    }

    int ArpScreen::pages() const { return arppattern::pages(made); }

    void ArpScreen::turnPage(int by)
    {
        const int n = pages();
        const int next = ((shownPage + by) % n + n) % n;
        if (next == shownPage)
            return;
        shownPage = next;
        setHelpText(hintWords());
        askPaint();
    }

    juce::String ArpScreen::pageMark() const
    {
        return pages() > 1 ? juce::String(shownPage + 1) + "/" + juce::String(pages()) : juce::String();
    }

    void ArpScreen::rebuild()
    {
        made = arppattern::make(settings, notes, settings.euclidean ? firstPick : 0, swingPhase);
        shownPage = juce::jlimit(0, pages() - 1, shownPage);
        if (playing >= static_cast<int>(made.steps.size()))
            playing = -1;
        setHelpText(hintWords());
        askPaint();
    }

    void ArpScreen::mouseUp(const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()) && pages() > 1)
            click();
    }

    juce::String ArpScreen::says() const
    {
        if (! on)
            return "pattern screen: Arp off";
        juce::String out = "pattern screen: " + patternName(settings.pattern) + ", " + juce::String(settings.octaves)
                           + (settings.octaves == 1 ? " octave" : " octaves") + (settings.euclidean ? ", Euclid " + juce::String(settings.pulses) + " of "
                                                                                                         + juce::String(settings.steps) : juce::String())
                           + ": " + juce::String(static_cast<int>(made.steps.size())) + " steps";
        if (pages() > 1)
            out << ", page " << pageMark() << " (a click turns it)";
        if (made.example) // nothing held (0.10.2 follows the arp from the live record, D504)
            return out + ", shown on C E G, no notes held";
        juce::StringArray names;
        for (const int n : notes)
            names.add(noteName(n));
        out << ", notes held " << names.joinIntoString(" ");
        if (playing >= 0)
        {
            const auto& step = made.steps[static_cast<std::size_t>(playing)];
            juce::StringArray playedNames;
            for (const int n : step.notes)
                playedNames.add(noteName(n));
            out << ", step " << juce::String(playing + 1) << " playing"
                << (step.rest ? juce::String(" (a rest)")
                    : step.range ? " (" + noteName(step.low) + " to " + noteName(step.high) + ")"
                    : playedNames.isEmpty() ? juce::String() : " (" + playedNames.joinIntoString(" ") + ")");
        }
        else
            out << ", no step playing yet";
        return out;
    }

    void ArpScreen::paint(juce::Graphics& g)
    {
        const auto& p = skin.colours;
        const float w = static_cast<float>(getWidth()), h = static_cast<float>(getHeight());
        const auto hue = p.arp; // 0.29.0: the Arp's own blue (the LFOs went yellow)
        // the beat lines, every 4 steps
        g.setColour(p.wellDim.withMultipliedAlpha(0.3f));
        for (int b = 0; b <= 4; ++b)
            g.fillRect(firstStep + static_cast<float>(b) * stepWidth() * 4.0f - 0.5f, 14.0f, 1.0f, h - 8.0f - 14.0f);
        if (! on)
        {
            words(g, type::silk(), p.wellDim, "Arp off", { 0.0f, 0.0f, w, h }, juce::Justification::centred);
            return;
        }
        if (pages() > 1)
        {
            const auto mark = pageMark();
            const float mw = std::ceil(widthOf(badgeFont(), mark)) + 1.0f;
            words(g, badgeFont(), p.wellDim, mark, { w - 5.0f - mw, 2.0f, mw, 11.0f }, juce::Justification::centredRight);
        }
        const float span = static_cast<float>(juce::jmax(1, made.high - made.low));
        const float barH = span > 24.0f ? 4.0f : 6.0f, top = 18.0f, bottom = h - 14.0f;
        const auto yOf = [&](int note) { return bottom - barH - static_cast<float>(note - made.low) / span * (bottom - top - barH); };
        const float gate = juce::jlimit(0.05f, 0.95f, settings.gate);
        const float bw = juce::jmax(2.0f, gate * stepWidth() - 1.5f);
        for (int i = 0; i < arppattern::slotsPerPage; ++i)
        {
            const int at = shownPage * arppattern::slotsPerPage + i;
            if (at >= static_cast<int>(made.steps.size()))
                break;
            const auto& step = made.steps[static_cast<std::size_t>(at)];
            const float x0 = firstStep + static_cast<float>(i) * stepWidth() + step.shift * stepWidth();
            const bool lit = at == playing;
            const auto colour = lit ? p.amberOnWell : hue;
            if (lit) // the mark above the step playing (0.10.2)
            {
                juce::Path mark;
                const float cx = x0 + bw * 0.5f;
                mark.addTriangle(cx - 3.0f, 4.0f, cx + 3.0f, 4.0f, cx, 9.0f);
                g.setColour(p.wellInk);
                g.fillPath(mark);
            }
            if (step.rest || (step.notes.empty() && ! step.range))
                continue;
            const float accent = step.accent ? 2.0f : 0.0f;
            const int splits = juce::jmax(1, step.ratchet);
            const float sub = (bw - static_cast<float>(splits - 1)) / static_cast<float>(splits);
            const float opacity = splits > 1 && step.ratchetMaybe ? 0.55f : 1.0f;
            if (step.range) // Random and Random Walk: the range the step can play
            {
                const float y1 = yOf(step.high) - accent, y2 = yOf(step.low) + barH;
                for (int r = 0; r < splits; ++r)
                {
                    const juce::Rectangle<float> box { x0 + static_cast<float>(r) * (sub + 1.0f), y1, juce::jmax(1.0f, sub), juce::jmax(barH, y2 - y1) };
                    g.setColour(colour.withMultipliedAlpha(0.22f * opacity));
                    g.fillRoundedRectangle(box, 1.5f);
                    g.setColour(colour.withMultipliedAlpha(opacity));
                    g.drawRoundedRectangle(box.reduced(0.6f), 1.5f, 1.2f);
                }
                continue;
            }
            for (const int note : step.notes)
            {
                const float by = yOf(note) - accent, bh = barH + accent;
                if (splits > 1)
                {
                    g.setColour(colour.withMultipliedAlpha(opacity));
                    for (int r = 0; r < splits; ++r)
                        g.fillRoundedRectangle(x0 + static_cast<float>(r) * (sub + 1.0f), by, juce::jmax(1.0f, sub), bh, 1.0f);
                }
                else
                {
                    g.setColour(colour.withMultipliedAlpha(made.example ? 0.45f : 1.0f));
                    g.fillRoundedRectangle(x0, by, bw, bh, 1.0f);
                }
            }
        }
        // 0.10.1 knows no notes held (D504): the pattern on C E G, and its foot says so
        if (made.example)
            words(g, tagFont(), p.wellDim, "Shown on C E G", { 6.0f, h - 13.0f, w - 12.0f, 11.0f }, juce::Justification::centredLeft);
    }

    std::unique_ptr<juce::AccessibilityHandler> ArpScreen::createAccessibilityHandler()
    {
        juce::AccessibilityActions actions;
        actions.addAction(juce::AccessibilityActionType::press, [this] { click(); });
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image, std::move(actions));
    }
}
