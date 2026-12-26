#pragma once

#include <functional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/panel/Menu.h"

class SynthAudioProcessor;
namespace coolsynth::ui { struct Idle; struct RoutingRow; }

/*
    A setting's menu, the knob menu (WP11 bundle 1, D402's drawing, D448's picks), built in one place for every opener:
    the panel's knobs (PanelEditor::showKnobMenu shows it on the board) and the web trial's link (LinkBridge shows it
    as JUCE's PopupMenu over the page). The opener says what it knows of the control and does the rows only it can do;
    a row whose doing the opener has not got is left out. What the synth alone does (pin, unpin, lock, remove a MIDI
    mapping) is done here. Message thread.
*/
namespace coolsynth::panel::settingMenu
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
    }

    /** The rows' ids; the host's rows from hostFirst on. */
    enum Row { reset = 1, type, learn, forget, setup, lock, host, modulate, removeAll,
               rename /* a macro's Rename… (WP15 E16) */,
               wake /* an idle knob's first row, its step done ("Turn on Arp", WP26 pick 2 A) */,
               pin /* Pin to knob › (WP31) */, unpin /* Unpin from knob N, the strip's Unpin Cutoff */, clear /* a macro's Clear (after 0.11.0) */,
               removeModulation /* Remove modulation, greyed or with its rows (0.25.1, D619) */,
               pinFirst = 20 /* Pin to knob ›'s rows: 20 plus the knob, 0 to 7 */,
               hostFirst = 100,
               removeFirst = 200 /* a modulation's Remove (WP15 E13): 200 plus its place in the list */,
               modFirst = 300 /* Modulate with ›'s rows: 300 plus the source (WP12) */ };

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
        std::function<void(const juce::String& words, int milliseconds)> notice;
        std::function<void(int place, const juce::String& parameterId, const juce::String& label)> learnIt;
        std::function<juce::String(int source)> fullWords;  // the words over Modulate with's rows while the slots are full
        std::function<void(int source)> modulateWith;
        std::function<void(const std::vector<coolsynth::ui::RoutingRow>&)> removeModulations;
        std::function<void(int knob)> clearMacro;           // knob 1 to 8
        std::function<juce::PopupMenu(juce::RangedAudioParameter&)> hostMenu; // the host's own rows, empty for none
    };

    struct Built
    {
        Menu::Spec spec;
        std::function<void(int)> picked; // a row's id done; 0 nothing
    };

    /** The menu of `opener`'s setting, in the panel's order and words, and its doing. */
    [[nodiscard]] Built build(SynthAudioProcessor&, Opener opener);
}
