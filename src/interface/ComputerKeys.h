#pragma once

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace coolsynth::ui { class InterfaceModel; }

/*
    The computer keyboard as piano keys, in the app (0.9.5, D474 option A, WP19 Part 1; U3, TODO 34): Live's layout. The A
    row plays C4 to F5 white, the row above the black keys; Z and X the octave, C and V the velocity in Live's steps of 20,
    Space Hold.

    Keys are read by where they sit, not by the letter printed on them: each place is its PC scan code (set 1, the US
    layout's names), which is the same on QWERTY, AZERTY and QWERTZ (learn.microsoft.com, "About Keyboard Input"). The
    layout in use turns a place into the key Windows reports for it (MapVirtualKeyEx) and into the letter it prints, so a
    French keyboard plays Q S D F G H J K L M Ù and W and X are its octave keys, as Live's French manual names them. The
    keys down are read from the key state, as JUCE's MidiKeyboardComponent and Vital poll it, on every key going down or
    up; so chords, a key held while another goes and the repeat of a held key all read right. Message thread.
*/
namespace coolsynth::ui
{
    class ComputerKeys final
    {
    public:
        /** The places, by their scan codes, named as on a US keyboard. */
        enum Place : int
        {
            placeW = 0x11, placeE = 0x12, placeT = 0x14, placeY = 0x15, placeU = 0x16, placeO = 0x18, placeP = 0x19,
            placeA = 0x1E, placeS = 0x1F, placeD = 0x20, placeF = 0x21, placeG = 0x22, placeH = 0x23, placeJ = 0x24,
            placeK = 0x25, placeL = 0x26, placeSemicolon = 0x27, placeQuote = 0x28,
            placeZ = 0x2C, placeX = 0x2D, placeC = 0x2E, placeV = 0x2F, placeSpace = 0x39
        };

        /** A keyboard layout: the key a place reports (Windows' virtual key) and the character it types unshifted, as
            JUCE's KeyPress gets it (its key code: a letter in capitals). */
        struct Layout
        {
            juce::String name;
            std::function<int(int place)> keyOf;
            std::function<juce::juce_wchar(int place)> characterOf;
        };
        /** The layout in use on this computer (Windows: the keyboard layout of the app's thread). */
        [[nodiscard]] static Layout systemLayout();
        /** Tests: a US and a French (AZERTY) layout, as Windows' KBDUS and KBDFR give them (kbdlayout.info). */
        [[nodiscard]] static Layout usLayout();
        [[nodiscard]] static Layout frenchLayout();

        /** Every place it reads, the note keys first (white, then black), then Z, X, C, V and Space. */
        [[nodiscard]] static const std::vector<int>& places();
        /** A place's note from the octave's C (0 to 17), -1 for the octave, velocity and Hold keys. */
        [[nodiscard]] static int noteOffsetOf(int place) noexcept;
        /** A place's US name, "A", ";", "Space"; and back, 0 for none. */
        [[nodiscard]] static juce::String usNameOf(int place);
        [[nodiscard]] static int placeNamed(const juce::String& usName);
        /** Live's velocity steps (C and V): 1, 20, 40 ... 120, 127 (ableton.com forum, School of Synthesis). */
        [[nodiscard]] static int velocityStep(int velocity, int direction) noexcept;

        ComputerKeys(juce::MidiKeyboardState&, coolsynth::ui::InterfaceModel&);
        ~ComputerKeys();

        void setLayout(Layout);
        [[nodiscard]] const Layout& layout() const noexcept { return keyboard; }

        /** Whether a key (as layout().keyOf gives it) is down now; the computer's own key state unless replaced (tests). */
        std::function<bool(int key)> isKeyDown;
        /** The MCP's keys (D443): these places count as held, the real keyboard is not read; nullopt reads it again. */
        void holdFromOutside(std::optional<std::set<int>> placesHeld);
        [[nodiscard]] bool heldFromOutside() const noexcept { return outside.has_value(); }

        /** On a key going down or up: the places down now. A place newly down plays its note, or moves the octave or the
            velocity, when `mayStart`; a place let go ends its note whatever `mayStart` says. Space newly down is kept for
            takeSpace (the key press decides: a focused button with its mark keeps it). With onlyLetGo, the frame's look,
            which ends the notes of keys let go and never takes a key newly down (its key event may still be on its way).
            True when a place changed. */
        bool readKeys(bool mayStart, bool onlyLetGo = false);
        /** Space went down since the last read and was not taken: true once, the caller toggles Hold. */
        [[nodiscard]] bool takeSpace() noexcept;
        /** The place a key press comes from (its character in the layout, no Ctrl or Alt), 0 when none of its places. */
        [[nodiscard]] int placeOf(const juce::KeyPress&) const;
        /** Every note it plays ends (the window lost the focus, the keys switched off). */
        void releaseAll();

        /** The lowest note it plays: C4 (60) moved by the model's octave. */
        [[nodiscard]] int lowNote() const noexcept;
        [[nodiscard]] int velocity() const noexcept { return noteVelocity; }
        void stepVelocity(int direction) noexcept { noteVelocity = velocityStep(noteVelocity, direction); }
        /** The letter the layout prints on a place, in capitals ("Q", "Ù"). */
        [[nodiscard]] juce::String letterOf(int place) const;
        /** The home row's nine letters as the layout prints them, "A S D F G H J K L" (French: "Q S D F G H J K L"), for
            the opening's words (0.9.5). */
        [[nodiscard]] juce::String homeRow() const
        {
            juce::StringArray row;
            for (int place = placeA; place <= placeL; ++place)
                row.add(letterOf(place));
            return row.joinIntoString(" ");
        }
        /** The letter on the key of a note, empty when no place plays it now. */
        [[nodiscard]] juce::String letterForNote(int note) const;
        /** The places down and the notes sounding, for the MCP. */
        [[nodiscard]] std::vector<int> placesDown() const { return { down.begin(), down.end() }; }
        [[nodiscard]] std::vector<int> notesSounding() const;
        /** The layout's letters read again (the player may switch layouts while the app runs): on each read of the keys
            and now and then from the frame. */
        void readLetters();

    private:
        std::map<int, juce::String> letters;
        juce::MidiKeyboardState& keys;
        coolsynth::ui::InterfaceModel& model;
        Layout keyboard;
        std::optional<std::set<int>> outside;
        std::set<int> down;
        std::map<int, int> sounding; // place to the note it started (the octave may move while it is held)
        bool spaceFresh = false;
        int noteVelocity = 100;
    };
}

// The panel's own name for it while the panel is still built (it goes with the panel, remove-panel stage 6).
namespace coolsynth::panel { using coolsynth::ui::ComputerKeys; }
