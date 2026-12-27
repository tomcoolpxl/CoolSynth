#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_utils/juce_audio_utils.h>

#include "interface/KeysRules.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/SettingValue.h"

namespace coolsynth::ui { class InterfaceModel; }

/*
    The hint line and the keys (D375, WP04), the foot of the drawing: one line naming what is under the mouse and how
    to work it (0.25.0, D604: the keys' fold at its right went to the bar's view switch); under it the Pitch and Mod strips left of the keys (D404, D406,
    coolsynth-etched-additions.html section 4), the existing flat keyboard and the line over the player's own keys.
*/
namespace coolsynth::panel
{
    class HintLine final : public Section
    {
    public:
        HintLine(Context, UiMap&);
        ~HintLine() override;

        void paintStill(juce::Graphics&) override;
        void poll() override;

        /** What the mouse is over (empty: the drawing's words for nothing), or a notice that stands for a while. */
        void setHover(const juce::String& text);
        /** A notice on the hint line, said; `important`: a refusal, said over what is being said (WP12); `said` false:
            shown only (a sound the list's cursor loaded, its focused row says it). */
        void setNotice(const juce::String& text, int milliseconds, bool important = false, bool said = true);
        /** The notice standing, else "Loading …", else empty (WP14 F8: the open browser's line shows it too). */
        [[nodiscard]] juce::String noticeNow() const { return notice.isNotEmpty() ? notice : loading; }
        /** True while the notice standing is one of a step that took something away and Undo brings back (it ends in
            undoNotice::closing(), "· Undo brings it back"): where an Undo button would sit in it. */
        [[nodiscard]] bool noticeOffersUndo() const { return undoNotice::offers(notice); }
        /** A sampled instrument being read in (D404): "Loading <instrument>…" stands on the line until it is ready, after
            a notice and over the mouse's words. Empty: none. */
        void setLoading(const juce::String& instrument);
        /** Every notice and "Loading …" as it comes (WP12: the announcer says them). */
        std::function<void(const juce::String&, bool important)> onNotice;
        /** U2: words the line rests on while the mouse is over nothing, in place of its own (the app with no sound
            output); empty: its own. Read on a frame; said once as they come. */
        std::function<juce::String()> resting;
        [[nodiscard]] juce::String says() const;
        /** Which of its words stand (WP27 repair, read_screen): "a notice", "a refusal", "loading", "the pointer's words"
            or "resting". */
        [[nodiscard]] juce::String saysWhat() const;
        /** What it letters: says(), fitted to its room. */
        [[nodiscard]] juce::String lettered() const;

        /** Words as the hint line letters them in `room` design pixels (WP11): whole when they fit; else the "mod:" list
            shortened first ("mod: Warmth -35 %, Env 2 and 3 more"), then cut on a whole character, ending in "…". */
        [[nodiscard]] static juce::String fitted(const juce::String& text, const juce::Font& font, float room);
        /** The room its words have. */
        [[nodiscard]] float room() const { return static_cast<float>(line.getWidth()); }

        /** The computer keys' group at the line's right (0.9.5, D474, WP19 Part 1 A): KEYS, OCTAVE ‹ C4 ›,
            VELOCITY 100, HOLD, read on each frame; shown while `shown` says (the app). Its items are keys.computer,
            keys.octave (with keys.octave.down and keys.octave.up), keys.velocity and keys.hold in the map. */
        struct Typing
        {
            std::function<bool()> shown, on, hold;
            std::function<int()> lowNote, velocity;
            std::function<juce::String(int place)> letter; // the layout's letter on a place (ComputerKeys::Place)
            std::function<void()> toggle, octaveDown, octaveUp, toggleHold;
        };
        void setTyping(Typing);
        /** The group's left edge on the line while it shows, else the line's end; the hint words end 8 before it. */
        [[nodiscard]] float groupLeft() const;
        /** The pop-up hints' switch (0.35.0, D665, D672; hints-midi-2026-12-23 part 1): a small "?" at the line's right
            end in the dark buttons' form, 20 square and 5 round, its lamp the title bar's cyan-white while on; 10 after
            the words or the keys' group. "hint.popups" in the map. */
        static constexpr float popupsSize = 20.0f, popupsGap = 10.0f;
        /** Where the line ends (the "?" ends there) and where the words or the group end: 0.25.0's panel right line, then
            0.35.0's "?" and its gap before it. */
        static constexpr float lineEnd = 1263.0f, groupEnd = lineEnd - popupsSize - popupsGap;
        /** Whether the pop-up hints are on, and the switch's click (the board's: kept on this computer). */
        std::function<bool()> popupsOn;
        std::function<void()> togglePopups;
        [[nodiscard]] juce::Component& popupsButton() noexcept;
        class PopupsButton;

        static constexpr int height = 26;
        /** With the keys hidden, the band under the line (0.25.1): the designer's hint band 34 high, from 2 under the
            face's foot (his 8 over the words, 12 under them). */
        static constexpr int bandBelow = 6;

        // The Undo button (after 0.11.0, q13 A): a notice that offers Undo (undoNotice::offers) letters its words without
        // the " · Undo brings it back" ending, then a button "Undo" 12 after them: the top bar's button ground and ink,
        // 20 high, round 4, a 1 px edge in the band's lesser ink (3 to 1 and more in both looks). It stands about 8 s, or
        // until the player's next action: a press elsewhere, a key, a new undo step (a knob turned, a load); the pointer
        // on it keeps it. A click is the top bar's Undo. Reached by Tab while it shows, never taking the keys itself.
        static constexpr int undoMilliseconds = coolsynth::ui::undoNotice::milliseconds;
        static constexpr float undoGap = 12.0f, undoHeight = 20.0f, undoPad = 22.0f;
        /** The button's width: "Undo" in the top bar's lettering and 22. */
        [[nodiscard]] static float undoWidth();
        /** True while the button shows. */
        [[nodiscard]] bool undoShown() const;
        /** The whole seconds it has left (rounded up), 0 while it does not show. */
        [[nodiscard]] int undoSecondsLeft() const;
        /** The player's next action: the notice that offers Undo goes, with its button; false when none stood. */
        bool endUndo();
        /** Its click (the board's top bar Undo). */
        std::function<void()> onUndo;
        /** The undo history's revision (SynthAudioProcessor::undoRevision): a new step, an undo or a redo after the notice
            ends it. */
        std::function<std::uint32_t()> undoRevision;
        /** The settings' moves (SynthAudioProcessor::settingMoves): a setting moved after the notice, by the host's
            automation or a controller too, ends it (0.12.2). */
        std::function<std::uint32_t()> settingMoves;
        /** The clock its notices are timed by, in ms (juce::Time::getMillisecondCounter); the tests set their own. */
        std::function<juce::uint32()> clock;
        /** The button, for the tests and the board (null never). */
        [[nodiscard]] juce::Component& undoButton() noexcept;

        class KeysGroup;
        class UndoButton;

    private:
        [[nodiscard]] juce::uint32 now() const { return clock ? clock() : juce::Time::getMillisecondCounter(); }
        void placeUndo();
        std::unique_ptr<UndoButton> undo;
        std::unique_ptr<PopupsButton> popups;
        int popupsSeen = -1; // the switch as last drawn: 1 on, 0 off
        std::uint32_t undoMark = 0, movesMark = 0;
        void placeLine();
        UiMap& map;
        std::unique_ptr<KeysGroup> group;
        Typing typing;
        bool groupShown = false;
        Readout line;
        juce::String hover, notice, loading, restingNow;
        juce::uint32 noticeUntil = 0;
        bool noticeRefusal = false; // the notice a refusal, said over what is being said (read_screen, WP27)
        int noticeLength = 0;       // its time in ms, 0: until replaced
        bool noticeUnseen = false;  // set and not yet through a frame: its time starts at the first frame (0.23.0 repair)
    };

    class KeysRow final : public Section
    {
    public:
        /** send: a message the strips play, as a keyboard's bend and mod wheels would (the processor's live MIDI).
            bendRange: the bend range in semitones of the layer in view, which the Pitch strip's hint reads by (D414). */
        KeysRow(Context, juce::MidiKeyboardState&, coolsynth::ui::InterfaceModel&, UiMap&, std::function<void(const juce::MidiMessage&)> send,
                std::function<float()> bendRange);
        ~KeysRow() override;

        void paintStill(juce::Graphics&) override;
        void poll() override;
        void lookAgain() override { poll(); }

        /** The keys with their margin under them: the designer's 56 and 12 (0.25.1; 69 with a frame's edge before). */
        static constexpr int height = 68;

        /** The first key shown (a C): C0 moved by the octave shift, or with a MiniLab as far as its keys need; the keys
            show it and shownSpan() keys after it (poll, and the web trial's keys topic). */
        [[nodiscard]] static int firstShown(const coolsynth::ui::InterfaceModel& m) { return coolsynth::ui::keysRules::firstShown(m); }
        [[nodiscard]] static int shownSpan() noexcept { return coolsynth::ui::keysRules::shownSpan; }
        /** A wheel's words on the hint line (keysRules::wheelWords). */
        [[nodiscard]] static juce::String wheelWords(bool pitch, float shown, float bendRange) { return coolsynth::ui::keysRules::wheelWords(pitch, shown, bendRange); }
        /** The Pitch strip's MIDI bend, 0 to 16383, for its place -1 to 1. */
        [[nodiscard]] static int bendOf(float shown) noexcept { return coolsynth::ui::keysRules::bendOf(shown); }

        [[nodiscard]] juce::Component& keyboard() noexcept;
        [[nodiscard]] juce::String says() const;
        /** The computer keys' letters on the keys they play (0.9.5): a note's letter, empty for none; read on each frame. */
        void setLetters(std::function<juce::String(int note)> letterOfNote);
        /** A keyboard's wheels as the sound heard them (0.9.5, TODO 41): {bend 0 to 16383, mod 0 to 127, the bends'
            count, the mods' count}, -1 for one not heard yet; the strips follow each new one. */
        std::function<std::array<int, 4>()> wheels;
        /** The letter drawn on a note's key now, empty for none (tests and the MCP). */
        [[nodiscard]] juce::String letterOnKey(int note) const;

        /** Pitch (-1 to 1, 0 at rest, springing back on release) or Mod (0 to 1, staying): a strip of the kit's well,
            upright, with a handle; dragged up or down. It reaches the sound as a keyboard's bend and mod wheels do. */
        class Strip final : public juce::Component, public Settable
        {
        public:
            Strip(KeysRow&, bool isPitch, std::function<void(const juce::MidiMessage&)> send);
            void set(float value);
            [[nodiscard]] float value() const noexcept { return shown; }
            [[nodiscard]] bool isPitch() const noexcept { return pitch; }
            /** The bend as MIDI carries it, 0 to 16383, 8192 at rest. */
            [[nodiscard]] int bendValue() const noexcept;
            /** The MCP's click with a value, 0 to 1 of the travel: Pitch stays where it is set (no mouse to let go). */
            bool setFromOutside(float travel, juce::String& said) override;
            /** A keyboard's wheel moved it (TODO 41): shown, nothing sent, no value event; not while the mouse holds it. */
            void follow(float value);
            /** Its hint again (the bend range or the layer in view may have changed while bent). */
            void updateWords();
            void mouseDown(const juce::MouseEvent&) override;
            void mouseDrag(const juce::MouseEvent&) override;
            void mouseUp(const juce::MouseEvent&) override;
            void paint(juce::Graphics&) override;
            /** A setting's keys (WP12): the arrows, Page keys, Home, End; Delete back to rest (Pitch's middle, Mod's foot). */
            bool keyPressed(const juce::KeyPress&) override;
            /** Pitch springs back when the keys leave it, as when the mouse lets go. */
            void focusLost(FocusChangeType) override;
            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
            [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        private:
            [[nodiscard]] float handleCentre() const;
            void dragTo(float y);

            KeysRow& owner;
            const bool pitch;
            std::function<void(const juce::MidiMessage&)> send;
            float shown = 0.0f;
            bool sent = false;
            controls::ValueEvents events;
        };
        [[nodiscard]] Strip& pitchStrip() noexcept { return *strips[0]; }

        /** A zone line (0.10.1, WP30 bundle 4): while Split is on, each layer's keys in view, 2 high in the 7 under the
            keys, its letter at its left end. In the row's coordinates: from left to right, the letter from letterX. */
        struct ZoneLine
        {
            juce::String letter;
            int low = 0, high = 127;
            float letterX = 0.0f, left = 0.0f, right = 0.0f;
        };
        /** The zone lines as drawn now; none while Split is off. */
        [[nodiscard]] std::vector<ZoneLine> zoneLines() const;
        /** The split note: the upper layer's lowest key, -1 while Split is off. */
        [[nodiscard]] int splitNote() const;
        /** Where a note's key starts in the row, from its left (the line between it and the key below). */
        [[nodiscard]] float keyLeft(int note) const;
        [[nodiscard]] Strip& modStrip() noexcept { return *strips[1]; }

    private:
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        juce::MidiKeyboardState& keyState; // what lights the keys: the notes the audio heard and the keys clicked
        std::unique_ptr<juce::MidiKeyboardComponent> keys;
        std::function<float()> bendRange;
        std::array<std::unique_ptr<Strip>, 2> strips;
        class Zones;
        std::unique_ptr<Zones> zones; // "keys.zones"
        juce::String zonesShown;      // the zone lines as last drawn, one string
        int shownStart = -1, shownLow = -1, shownKeys = -1;
        std::function<juce::String(int)> letters;
        juce::String lettersShown; // the letters as last drawn, one string
        int bendsSeen = 0, modsSeen = 0; // the wheels' counts the strips last followed
    };
}
