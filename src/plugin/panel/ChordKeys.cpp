#include "plugin/panel/ChordKeys.h"

#include <algorithm>

#include <juce_audio_basics/juce_audio_basics.h>

#include "synth/v3/ChordMemory.h"

/*
    Drawn as WP30's chordKeys (docs/design/mockups/coolsynth-redesign-r2.html), in the keys' own coordinates (the card's
    131 by 38 well, 123 here: the card is 141 wide, see ArpBox.cpp): 2 in all round; white keys of (w - 4) / n, 1 apart,
    1.2 round; the black keys 0.64 of a white key wide and 0.6 of its height, 1 round, edged in the well's colour; the
    root's dot 8 over the foot.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace sv3 = coolsynth::synth::v3;
        constexpr int whiteSemitones[] { 0, 2, 4, 5, 7, 9, 11 };
    }

    ChordKeys::ChordKeys(const kit::Skin& s) : skin(s)
    {
        setOpaque(false);
        setInterceptsMouseClicks(false, false);
        setTitle("Chord keys");
        showChord(-1, {}); // none lit: the chord off
    }

    void ChordKeys::showChord(int type, const std::array<int, 5>& learned)
    {
        if (type == shownType && learned == shownLearned)
            return;
        shownType = type;
        shownLearned = learned;
        shownLit.clear();
        if (type >= 0) // below 0 the chord is off: none lit (the engine plays the key alone; 0.31.0, no Off type)
        {
            sv3::ChordSettings settings;
            settings.enabled = true;
            settings.type = type;
            // 0.29.0: a custom chord's notes go to its own slot (Custom 1 to 3); a built-in type has none
            if (sv3::chordType::isCustom(type))
            {
                auto& notes = settings.custom[static_cast<std::size_t>(type - sv3::chordType::custom1)];
                for (std::size_t i = 0; i < learned.size() && i < notes.size(); ++i)
                    notes[i] = learned[i];
            }
            const auto shape = sv3::chordShape(settings);
            for (int i = 0; i < shape.count; ++i)
                shownLit.push_back(shape.semitones[static_cast<std::size_t>(i)]);
        }
        setDescription(says());
        repaint();
    }

    int ChordKeys::whiteKeys() const noexcept
    {
        const int top = shownLit.empty() ? 0 : shownLit.back();
        return std::clamp(7 * ((top + 1 + 11) / 12), 11, 22);
    }

    juce::String ChordKeys::says() const
    {
        juce::StringArray names;
        for (const int semitone : shownLit)
            names.add(juce::MidiMessage::getMidiNoteName(60 + semitone, true, true, 4));
        return "chord keys: " + (names.isEmpty() ? juce::String("none lit (Chord Off)") : names.joinIntoString(" ") + " lit, root C4")
               + ", " + juce::String(whiteKeys()) + " white keys";
    }

    void ChordKeys::paint(juce::Graphics& g)
    {
        const auto& p = skin.colours;
        const float w = static_cast<float>(getWidth()), h = static_cast<float>(getHeight());
        const int n = whiteKeys();
        const float kw = (w - 4.0f) / static_cast<float>(n);
        const auto isLit = [this](int semitone) { return std::find(shownLit.begin(), shownLit.end(), semitone) != shownLit.end(); };
        for (int i = 0; i < n; ++i)
        {
            const int semitone = i / 7 * 12 + whiteSemitones[i % 7];
            const juce::Rectangle<float> key { 2.0f + static_cast<float>(i) * kw + 0.5f, 2.0f, kw - 1.0f, h - 4.0f };
            g.setColour(isLit(semitone) ? p.arp : p.keyOffWell);
            g.fillRoundedRectangle(key, 1.2f);
            if (semitone == 0 && isLit(0))
            {
                const float r = std::min(2.4f, kw / 4.0f);
                g.setColour(p.well);
                g.fillEllipse(key.getCentreX() - r, h - 8.0f - r, 2.0f * r, 2.0f * r);
            }
        }
        for (int i = 0; i < n - 1; ++i)
        {
            const int inOctave = i % 7;
            if (inOctave == 2 || inOctave == 6) // no black key after E or B
                continue;
            const int semitone = i / 7 * 12 + whiteSemitones[inOctave] + 1;
            const juce::Rectangle<float> key { 2.0f + static_cast<float>(i + 1) * kw - kw * 0.32f, 2.0f, kw * 0.64f, (h - 4.0f) * 0.6f };
            g.setColour(isLit(semitone) ? p.arp : p.well);
            g.fillRoundedRectangle(key, 1.0f);
            g.setColour(p.well);
            g.drawRoundedRectangle(key, 1.0f, 0.8f);
        }
    }

    std::unique_ptr<juce::AccessibilityHandler> ChordKeys::createAccessibilityHandler()
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
    }
}
