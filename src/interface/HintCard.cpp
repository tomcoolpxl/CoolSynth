#include "interface/HintCard.h"

#include <cmath>

/*
    Moved from the old panel's HintPopup.cpp (hintCardFor, its words and pictures); the layout, the timing and the
    placement are the page's now (page-play/hints.js).
*/
namespace coolsynth::ui
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        juce::String capitalised(const juce::String& s) { return s.isEmpty() ? s : s.substring(0, 1).toUpperCase() + s.substring(1); }

        bool isGesture(const juce::String& part)
        {
            static const char* const starts[] { "drag", "click", "double-click", "right-click", "Shift", "Ctrl", "Cmd", "Space", "Esc", "Enter",
                                                "Return", "the arrow", "arrow", "wheel", "scroll", "Tab" };
            for (const auto* s : starts)
                if (part.startsWith(s))
                    return true;
            // a computer key's letter: "Z: down"
            return part.length() >= 2 && part[1] == ':' && juce::CharacterFunctions::isLetterOrDigit(part[0]);
        }

        /** A filter mode's curve in a 44 by 26 box (the drawing's), by its choice's name; empty for none drawn. */
        juce::String curveOf(const juce::String& mode)
        {
            if (mode == "LP24" || mode == "LP")
                return "M2 8H22C30 8 32 12 36 22";
            if (mode == "LP12")
                return "M2 8H18C28 8 34 14 42 20";
            if (mode == "BP")
                return "M2 22C12 21 16 6 22 6S32 21 42 22";
            if (mode == "HP12" || mode == "HP")
                return "M2 22C10 16 16 8 26 8H42";
            return {};
        }

        bool allNumbers(const juce::StringArray& words)
        {
            for (const auto& w : words)
                if (w.isEmpty() || ! w.containsOnly("0123456789+-."))
                    return false;
            return ! words.isEmpty();
        }
    }

    juce::String unisonRow(int i, int rows)
    {
        const float mid = static_cast<float>(rows - 1) * 0.5f;
        const float x = 2.0f + 3.0f * std::abs(static_cast<float>(i) - mid);
        const float y = 6.0f + 7.0f * static_cast<float>(i);
        return "M" + juce::String(x) + " " + juce::String(y) + "l8-4v4l8-4v4l8-4v4";
    }

    juce::String HintCard::says() const
    {
        juce::StringArray out;
        out.add(title + (place.isEmpty() ? juce::String() : " (" + place + ")"));
        for (const auto& n : notes)
            out.add(n);
        if (picture == Picture::unison)
            out.add("picture: " + pictureWords);
        if (picture == Picture::mode && juce::isPositiveAndBelow(pictureValue, modes.size()))
            out.add("picture: " + modes.joinIntoString(", ") + ", " + modes[pictureValue] + " lit");
        if (value.isNotEmpty())
            out.add(value + (range.isEmpty() ? juce::String() : " (" + range + ")"));
        if (! modulators.isEmpty())
            out.add("modulated by " + modulators.joinIntoString(", "));
        if (gestures.isNotEmpty())
            out.add(gestures);
        return out.joinIntoString("; ");
    }

    HintCard hintCardFor(const juce::String& text, juce::RangedAudioParameter* parameter, const juce::StringArray& stops,
                         const juce::String& settingName, bool canType)
    {
        HintCard c;
        juce::StringArray parts; // split on the whole " · ", never on its characters
        for (auto rest = text;;)
        {
            const int at = rest.indexOf(dot);
            parts.add(at < 0 ? rest : rest.substring(0, at));
            if (at < 0)
                break;
            rest = rest.substring(at + dot.length());
        }
        parts.trim();
        parts.removeEmptyStrings();
        if (parts.isEmpty())
            return c;
        int g = parts.size();
        for (int i = 1; i < parts.size(); ++i)
            if (isGesture(parts[i]))
            {
                g = i;
                break;
            }
        int t = 0;
        for (int i = 0; i < g; ++i)
            if (parts[i].contains(": "))
            {
                t = i;
                break;
            }
        juce::StringArray placeParts;
        for (int i = 0; i < t; ++i)
            placeParts.add(parts[i]);
        c.place = placeParts.joinIntoString(dot);
        const auto head = parts[t];
        c.title = head.upToFirstOccurrenceOf(": ", false, false).trim();
        const auto valueText = head.contains(": ") ? head.fromFirstOccurrenceOf(": ", false, false).trim() : juce::String();
        if (parameter != nullptr)
        {
            c.value = valueText;
            if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
                c.range = parameter->getText(0.0f, 64) + ", " + parameter->getText(1.0f, 64);
            else if (! stops.isEmpty() && ! allNumbers(stops))
                c.range = stops.joinIntoString(", ");
            else
                c.range = parameter->getText(0.0f, 64) + " to " + parameter->getText(1.0f, 64);
        }
        else if (valueText.isNotEmpty())
        {
            // a switch's state ("on") on the value's line, a sentence as a line of words
            if (juce::StringArray::fromTokens(valueText, " ", "").size() <= 2)
                c.value = valueText;
            else
                c.notes.add(capitalised(valueText));
        }
        for (int i = t + 1; i < g; ++i)
        {
            const auto& p = parts[i];
            if (p.startsWith("mod: "))
            {
                auto by = juce::StringArray::fromTokens(p.fromFirstOccurrenceOf("mod: ", false, false), ",", "");
                by.trim();
                by.removeEmptyStrings();
                c.modulators.addArray(by);
            }
            else
                c.notes.add(capitalised(p));
        }
        juce::StringArray gestures;
        for (int i = g; i < parts.size(); ++i)
        {
            gestures.add(parts[i]);
            // a knob that takes a typed value says so (Ctrl-click, Cmd-click on a Mac)
            if (parts[i] == "double-click: reset" && canType)
                gestures.add((juce::SystemStats::getOperatingSystemType() & juce::SystemStats::MacOSX) != 0 ? "Cmd-click: type" : "Ctrl-click: type");
        }
        c.gestures = gestures.joinIntoString(dot);
        // the pictures (D672): Unison's voices, the filter's Mode
        if (parameter != nullptr)
        {
            if (settingName == "Unison" && dynamic_cast<juce::AudioParameterChoice*>(parameter) == nullptr)
            {
                // by its words: a slot's setting runs 0 to 1 and says the type's own numbers
                const int most = parameter->getText(1.0f, 64).getIntValue();
                const int now = parameter->getCurrentValueAsText().getIntValue();
                if (most >= 2 && most <= 8 && now >= 1)
                {
                    c.picture = HintCard::Picture::unison;
                    c.pictureCount = most;
                    c.pictureValue = now;
                    c.pictureWords = juce::String(now) + (now == 1 ? " voice" : " voices") + " now, up to " + juce::String(most);
                }
            }
            else if (settingName == "Mode")
            {
                bool drawn = stops.size() >= 2;
                for (const auto& m : stops)
                    drawn = drawn && curveOf(m).isNotEmpty();
                if (drawn)
                {
                    c.picture = HintCard::Picture::mode;
                    c.modes = stops;
                    for (const auto& m : stops)
                        c.curves.add(curveOf(m));
                    c.pictureCount = stops.size();
                    const int named = stops.indexOf(parameter->getCurrentValueAsText());
                    c.pictureValue = named >= 0 ? named
                                                : juce::jlimit(0, stops.size() - 1, juce::roundToInt(parameter->getValue() * static_cast<float>(stops.size() - 1)));
                }
            }
        }
        return c;
    }
}
