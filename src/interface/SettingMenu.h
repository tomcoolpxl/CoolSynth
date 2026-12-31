#pragma once

#include <functional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/MenuSpec.h"

class SynthAudioProcessor;
namespace coolsynth::ui { struct Idle; struct RoutingRow; }

/*
    A setting's menu, the knob menu (WP11 bundle 1, D402's drawing, D448's picks), built in one place for every opener:
    the web editor's link (LinkBridge shows it as JUCE's PopupMenu over the page; the old panel's knobs did too). The
    opener says what it knows of the control and does the rows only it can do; a row whose doing the opener has not
    got is left out. What the synth alone does (pin, unpin, lock, remove a MIDI mapping) is done here, and the
    shared halves of MIDI learn and a macro's Rename… and Clear below. Message thread.
*/
namespace coolsynth::ui::settingMenu
{
    /** Its words, in one place for every opener. */
    namespace words
    {
        inline juce::String reset() { return "Reset"; }
        inline juce::String resetClick() { return "Double-click"; }
        inline juce::String enterValue() { return "Enter value" + juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")); }
        inline juce::String pin() { return "Pin to knob"; }
        inline juce::String unpinFrom(int knob) { return "Unpin from knob " + juce::String(knob); }
        inline juce::String lock(bool locked) { return locked ? "Unlock" : "Lock through sound changes"; }
        inline juce::String lockArpHold(bool locked) { return locked ? "Unlock Arp and Hold" : "Lock Arp and Hold"; }
    }

    /** The rows' ids; the host's rows from hostFirst on. */
    enum Row { reset = 1, type, learn, forget, setup, lock, host, modulate, removeAll,
               rename /* a macro's Rename… (WP15 E16) */,
               wake /* an idle knob's first row, its step done ("Turn on Arp", WP26 pick 2 A) */,
               pin /* Pin to knob › (WP31) */, unpin /* Unpin from knob N, the strip's Unpin Cutoff */, clear /* a macro's Clear (after 0.11.0) */,
               removeModulation /* Remove modulation, greyed or with its rows (0.25.1, D619) */,
               lockArpHold /* on Arp and on Hold: both locks in one step, what lets the arp play on across sounds (D719) */,
               pinFirst = 20 /* Pin to knob ›'s rows: 20 plus the knob, 0 to 7 */,
               hostFirst = 100,
               removeFirst = 200 /* a modulation's Remove (WP15 E13): 200 plus its place in the list */,
               modFirst = 300 /* Modulate with ›'s rows: 300 plus the source (WP12) */ };

    /** A notice on the opener's hint line: its words for `milliseconds`, 0 until the next, empty words none. */
    using Notice = std::function<void(const juce::String& words, int milliseconds)>;

    /** What opens the menu: what it knows of the control, and the rows it can do. An empty doing leaves its row out. */
    struct Opener
    {
        juce::RangedAudioParameter* parameter = nullptr; // the control's setting; null for none
        juce::String head;                                 // the menu's head line, the place ("A · P2 Ladder · Cutoff")
        juce::String label;                                // the setting's name in MIDI learn and the notices
        int place = 0;        // the controller place its MIDI learn takes (9 to 12, the faders), 0 for its setting
        bool canType = true;  // Enter value… can type now
        bool shownIdle = false; // the control shows its setting idle: its step first where one action does it
        bool opensSoundList = false; // an idle step that opens the sound list can be done
        int macro = -1;       // a macro's knob on the Play strip, 0 to 7, else -1
        int modLayer = -1;    // the layer whose sources may modulate it (a rack's knob, Modulate with), -1 none

        std::function<void()> resetIt, typeIt, renameIt, controllerSetup, changed;
        std::function<bool(const coolsynth::ui::Idle&)> wakeIt;
        Notice notice;
        std::function<void(int place, const juce::String& parameterId, const juce::String& label)> learnIt;
        std::function<juce::String(int source)> fullWords;  // the words over Modulate with's rows while the slots are full
        std::function<void(int source)> modulateWith;
        std::function<void(const std::vector<coolsynth::ui::RoutingRow>&)> removeModulations;
        std::function<void(int knob)> clearMacro;           // knob 1 to 8
        std::function<juce::PopupMenu(juce::RangedAudioParameter&)> hostMenu; // the host's own rows, empty for none
    };

    struct Built
    {
        menu::Spec spec;
        std::function<void(int)> picked; // a row's id done; 0 nothing
    };

    /** The menu of `opener`'s setting, in the old panel's order and words, and its doing. */
    [[nodiscard]] Built build(SynthAudioProcessor&, Opener opener);

    // ---- The rows' doing that every opener shares; the opener does only what is its own (its box, its board) ----

    /** The macro a setting is, 0 to 7 ("macro1" 0), else -1. */
    [[nodiscard]] int macroOf(const juce::String& parameterId);
    /** A macro's Rename… (WP15 E16): the words its box starts from, its own name, else the name its knob shows
        (`shown`), a Free one "Macro N"; and the most letters a name under its knob holds (the knobs beside it, 78 apart). */
    [[nodiscard]] juce::String renameStart(SynthAudioProcessor&, int macro, const juce::String& shown);
    inline constexpr int macroNameLength = 12;
    /** The name typed: an empty one, or the plain "Macro N", gives the plain name back. The notice's words. */
    juce::String renameMacro(SynthAudioProcessor&, int macro, const juce::String& name);
    /** A macro's Clear (after 0.11.0): its routings in both layers and the master's effect routes gone, every "scaled
        by" naming it set back to None, its plain name and its value 0; one undo step "Clear Swirl". Knob 1 to 8. The
        notice's words (with Undo), empty when the knob holds no macro. */
    juce::String clearMacro(SynthAudioProcessor&, int knob);
    /** MIDI learn (D211, WP11): listens for the next control moved, for a controller's place (`place`, a
        midi::Place) or, with `parameterId`, for that setting, which waits shown (InterfaceModel::learnTargetId) until a
        control comes; what it hears and the mapping (one undo step) said by `notice`. `heard` is asked first when a
        control came: false, the opener went, nothing done. The learning's token. */
    int midiLearn(SynthAudioProcessor&, int place, const juce::String& parameterId, const juce::String& label, Notice notice,
              std::function<bool()> heard);
    /** Stops the learning with `token`, if it still listens; no setting waits shown. */
    void stopLearning(SynthAudioProcessor&, int token);
}
