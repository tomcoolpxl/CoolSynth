#include "plugin/panel/ComputerKeys.h"

#include <algorithm>
#include <array>

#include "interface/InterfaceModel.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace coolsynth::panel
{
    namespace
    {
        struct Known
        {
            int place;
            int offset;          // from the octave's C, -1 for the other keys
            const char* usName;
            int usKey;           // KBDUS's virtual key
            juce::juce_wchar usCharacter;
            int frKey;           // KBDFR's
            juce::juce_wchar frCharacter;
        };

        // Live's layout (WP19 Part 1 A): A S D F G H J K L ; ' white from C, W E T Y U O P black; Z X octave, C V velocity
        const std::array<Known, 23>& known()
        {
            static const std::array<Known, 23> all { {
                { ComputerKeys::placeA, 0, "A", 'A', 'A', 'Q', 'Q' },
                { ComputerKeys::placeS, 2, "S", 'S', 'S', 'S', 'S' },
                { ComputerKeys::placeD, 4, "D", 'D', 'D', 'D', 'D' },
                { ComputerKeys::placeF, 5, "F", 'F', 'F', 'F', 'F' },
                { ComputerKeys::placeG, 7, "G", 'G', 'G', 'G', 'G' },
                { ComputerKeys::placeH, 9, "H", 'H', 'H', 'H', 'H' },
                { ComputerKeys::placeJ, 11, "J", 'J', 'J', 'J', 'J' },
                { ComputerKeys::placeK, 12, "K", 'K', 'K', 'K', 'K' },
                { ComputerKeys::placeL, 14, "L", 'L', 'L', 'L', 'L' },
                { ComputerKeys::placeSemicolon, 16, ";", 0xBA, ';', 'M', 'M' },                 // VK_OEM_1; KBDFR's M
                { ComputerKeys::placeQuote, 17, "'", 0xDE, '\'', 0xC0, (juce::juce_wchar) 0xF9 }, // VK_OEM_7; KBDFR's VK_OEM_3, u grave
                { ComputerKeys::placeW, 1, "W", 'W', 'W', 'Z', 'Z' },
                { ComputerKeys::placeE, 3, "E", 'E', 'E', 'E', 'E' },
                { ComputerKeys::placeT, 6, "T", 'T', 'T', 'T', 'T' },
                { ComputerKeys::placeY, 8, "Y", 'Y', 'Y', 'Y', 'Y' },
                { ComputerKeys::placeU, 10, "U", 'U', 'U', 'U', 'U' },
                { ComputerKeys::placeO, 13, "O", 'O', 'O', 'O', 'O' },
                { ComputerKeys::placeP, 15, "P", 'P', 'P', 'P', 'P' },
                { ComputerKeys::placeZ, -1, "Z", 'Z', 'Z', 'W', 'W' },
                { ComputerKeys::placeX, -1, "X", 'X', 'X', 'X', 'X' },
                { ComputerKeys::placeC, -1, "C", 'C', 'C', 'C', 'C' },
                { ComputerKeys::placeV, -1, "V", 'V', 'V', 'V', 'V' },
                { ComputerKeys::placeSpace, -1, "Space", 0x20, ' ', 0x20, ' ' },
            } };
            return all;
        }

        const Known* find(int place)
        {
            for (const auto& k : known())
                if (k.place == place)
                    return &k;
            return nullptr;
        }

        [[maybe_unused]] constexpr int extendedKeyModifier = 0x10000; // Windows only. JUCE's: a key code that is a virtual key as it is

        /** A letter in capitals, Latin-1's too (the C library's towupper leaves u grave alone in the C locale). */
        juce::juce_wchar upperCase(juce::juce_wchar c)
        {
            if (c >= 0xE0 && c <= 0xFE && c != 0xF7)
                return c - 0x20;
            return juce::CharacterFunctions::toUpperCase(c);
        }
    }

    ComputerKeys::Layout ComputerKeys::systemLayout()
    {
       #if JUCE_WINDOWS
        Layout l;
        wchar_t id[KL_NAMELENGTH] {};
        l.name = GetKeyboardLayoutNameW(id) ? "this computer's (" + juce::String(id) + ")" : juce::String("this computer's");
        l.keyOf = [](int place)
        {
            return static_cast<int>(MapVirtualKeyExW(static_cast<UINT>(place), MAPVK_VSC_TO_VK, GetKeyboardLayout(0)));
        };
        l.characterOf = [](int place)
        {
            const auto hkl = GetKeyboardLayout(0);
            const UINT key = MapVirtualKeyExW(static_cast<UINT>(place), MAPVK_VSC_TO_VK, hkl);
            if (key == 0)
                return static_cast<juce::juce_wchar>(0);
            // as JUCE's window reads a key press (juce_Windowing_windows.cpp, doKeyChar): the unshifted character
            return static_cast<juce::juce_wchar>(LOWORD(MapVirtualKeyExW(key, MAPVK_VK_TO_CHAR, hkl)));
        };
        return l;
       #else
        // The Mac comes with the Mac (TODO J2): its key codes are not read by place yet, so a US keyboard's letters
        auto l = usLayout();
        l.name = "this computer's (by letter)";
        l.keyOf = [](int place) { const auto* k = find(place); return k != nullptr ? static_cast<int>(juce::CharacterFunctions::toLowerCase(k->usCharacter)) : 0; };
        return l;
       #endif
    }

    ComputerKeys::Layout ComputerKeys::usLayout()
    {
        Layout l;
        l.name = "US";
        l.keyOf = [](int place) { const auto* k = find(place); return k != nullptr ? k->usKey : 0; };
        l.characterOf = [](int place) { const auto* k = find(place); return k != nullptr ? k->usCharacter : static_cast<juce::juce_wchar>(0); };
        return l;
    }

    ComputerKeys::Layout ComputerKeys::frenchLayout()
    {
        Layout l;
        l.name = "French";
        l.keyOf = [](int place) { const auto* k = find(place); return k != nullptr ? k->frKey : 0; };
        l.characterOf = [](int place) { const auto* k = find(place); return k != nullptr ? k->frCharacter : static_cast<juce::juce_wchar>(0); };
        return l;
    }

    const std::vector<int>& ComputerKeys::places()
    {
        static const std::vector<int> all = []
        {
            std::vector<int> p;
            for (const auto& k : known())
                p.push_back(k.place);
            return p;
        }();
        return all;
    }

    int ComputerKeys::noteOffsetOf(int place) noexcept
    {
        const auto* k = find(place);
        return k != nullptr ? k->offset : -1;
    }

    juce::String ComputerKeys::usNameOf(int place)
    {
        const auto* k = find(place);
        return k != nullptr ? juce::String(k->usName) : juce::String();
    }

    int ComputerKeys::placeNamed(const juce::String& usName)
    {
        for (const auto& k : known())
            if (usName.trim().equalsIgnoreCase(k.usName))
                return k.place;
        return 0;
    }

    int ComputerKeys::velocityStep(int velocity, int direction) noexcept
    {
        static constexpr std::array<int, 8> steps { 1, 20, 40, 60, 80, 100, 120, 127 };
        if (direction > 0)
        {
            for (const int s : steps)
                if (s > velocity)
                    return s;
            return 127;
        }
        for (auto it = steps.rbegin(); it != steps.rend(); ++it)
            if (*it < velocity)
                return *it;
        return 1;
    }

    ComputerKeys::ComputerKeys(juce::MidiKeyboardState& state, coolsynth::ui::InterfaceModel& m)
        : keys(state), model(m), keyboard(systemLayout())
    {
       #if JUCE_WINDOWS
        isKeyDown = [](int key) { return key != 0 && juce::KeyPress::isKeyCurrentlyDown(key | extendedKeyModifier); };
       #else
        // The Mac's window keeps the keys that are down by their letter, with no flag on them (JUCE's
        // NSViewComponentPeer, keysCurrentlyDown): with the flag no key was ever down and no note played (0.11.1).
        isKeyDown = [](int key) { return key != 0 && juce::KeyPress::isKeyCurrentlyDown(key); };
       #endif
    }

    ComputerKeys::~ComputerKeys() { releaseAll(); }

    void ComputerKeys::setLayout(Layout l)
    {
        releaseAll();
        keyboard = std::move(l);
        readLetters();
    }

    void ComputerKeys::holdFromOutside(std::optional<std::set<int>> placesHeld) { outside = std::move(placesHeld); }

    bool ComputerKeys::readKeys(bool mayStart, bool onlyLetGo)
    {
        std::set<int> now;
        for (const int place : places())
        {
            if (onlyLetGo && down.count(place) == 0)
                continue;
            const bool isDown = outside.has_value() ? outside->count(place) > 0
                                                    : (isKeyDown && keyboard.keyOf && isKeyDown(keyboard.keyOf(place)));
            if (isDown)
                now.insert(place);
        }
        bool changed = false;
        // let go first: a note's key up ends it, whatever else holds
        for (const int place : down)
            if (now.count(place) == 0)
            {
                changed = true;
                if (const auto playing = sounding.find(place); playing != sounding.end())
                {
                    keys.noteOff(1, playing->second, 0.0f);
                    sounding.erase(playing);
                }
            }
        if (! onlyLetGo)
            spaceFresh = false;
        for (const int place : now)
        {
            if (down.count(place) > 0)
                continue; // held: a key's repeat
            changed = true;
            if (! mayStart)
                continue; // it stays down; it never plays until pressed again
            if (const int offset = noteOffsetOf(place); offset >= 0)
            {
                const int note = juce::jlimit(0, 127, lowNote() + offset);
                keys.noteOn(1, note, static_cast<float>(noteVelocity) / 127.0f);
                sounding[place] = note;
            }
            else if (place == placeZ)
                model.shiftOctave(-1);
            else if (place == placeX)
                model.shiftOctave(1);
            else if (place == placeC)
                stepVelocity(-1);
            else if (place == placeV)
                stepVelocity(1);
            else if (place == placeSpace)
                spaceFresh = true;
        }
        down = std::move(now);
        return changed;
    }

    bool ComputerKeys::takeSpace() noexcept
    {
        const bool fresh = spaceFresh;
        spaceFresh = false;
        return fresh;
    }

    int ComputerKeys::placeOf(const juce::KeyPress& key) const
    {
        const auto mods = key.getModifiers();
        if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown())
            return 0;
        const int code = key.getKeyCode();
        if (code == juce::KeyPress::spaceKey)
            return placeSpace;
        if (! keyboard.characterOf)
            return 0;
        const auto upper = [](juce::juce_wchar c) { return upperCase(c); };
        for (const int place : places())
            if (const auto c = keyboard.characterOf(place); c != 0
                && (upper(static_cast<juce::juce_wchar>(code)) == upper(c) || (key.getTextCharacter() != 0 && upper(key.getTextCharacter()) == upper(c))))
                return place;
        return 0;
    }

    void ComputerKeys::releaseAll()
    {
        for (const auto& [place, note] : sounding)
            keys.noteOff(1, note, 0.0f);
        sounding.clear();
        down.clear();
        spaceFresh = false;
    }

    int ComputerKeys::lowNote() const noexcept { return 60 + 12 * model.octaveShift(); }

    void ComputerKeys::readLetters()
    {
        letters.clear();
        for (const int place : places())
        {
            if (place == placeSpace)
            {
                letters[place] = "Space";
                continue;
            }
            const auto c = keyboard.characterOf ? keyboard.characterOf(place) : static_cast<juce::juce_wchar>(0);
            letters[place] = c != 0 ? juce::String::charToString(upperCase(c)) : usNameOf(place);
        }
    }

    juce::String ComputerKeys::letterOf(int place) const
    {
        if (letters.empty())
            const_cast<ComputerKeys*>(this)->readLetters();
        const auto found = letters.find(place);
        return found != letters.end() ? found->second : juce::String();
    }

    juce::String ComputerKeys::letterForNote(int note) const
    {
        const int offset = note - lowNote();
        if (offset < 0 || offset > 17)
            return {};
        for (const int place : places())
            if (noteOffsetOf(place) == offset)
                return letterOf(place);
        return {};
    }

    std::vector<int> ComputerKeys::notesSounding() const
    {
        std::vector<int> notes;
        for (const auto& [place, note] : sounding)
            notes.push_back(note);
        std::sort(notes.begin(), notes.end());
        return notes;
    }
}
