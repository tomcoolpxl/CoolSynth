#pragma once

#include <array>
#include <vector>

#include <juce_core/juce_core.h>

/*
    Factory bank files (resources/presets/*.csbank): plain text, one file per room.

        # comment
        [Reese]
        room = Main Stage
        kind = Bass
        g1 = VA shape=saw oct=-1 fine=+6 level=0.8
        p1 = Ladder cutoff=800 res=0.2 key=0.3
        env1 = attack=5 decay=200 sustain=1 release=120
        voice = env2ToP1=0.1 glide=15
        play = mode=legato
        f1 = Drive amount=0.15 mix=0.8
        f2 = Reverb size=0.6 mix=0.25
        master = -6

    g1..g3, p1..p3, the part's insert slots i1..i3 and the master effect slots f1..f6 name the
    slot type first, then its parameters by descriptor key (generators also take level, pan, oct,
    semi, fine, key, combine, amount; every slot takes on=off, its switch, WP10). The master slots run in slot order
    (decision D135).
    env1..env3, voice and play take the part parameters by name. arp takes on or off first, then
    its settings, layers=a, b or a+b among them (0.31.0, D640). macros, arp and chord are the sound's (D380); a layer
    has no arp or chord of its own (a.arp and b.arp are refused since 0.31.0). chord's type=off switches the chord off,
    any other type switches it on (0.31.0: the Chord switch its own setting). Values are written as the parameter shows them: units for numbers, names for
    choices, on and off for switches. Anything not written keeps its default, and naming a slot
    type loads that type's defaults. A generator may name the user's own sound, a file inside the
    User folder: g1 = Wavetable file="Pads/Glass.wav" pos=0.3 (quotes keep spaces in a value).

    The parser only maps the structure onto parameter IDs; the parameters themselves read the
    values when a preset is applied, so a value means what the generic editor would show.
*/
namespace coolsynth::presets
{
    /** One setting of a preset: a parameter ID and its value as text. */
    struct PresetEntry
    {
        juce::String parameterId;
        juce::String text;
    };

    struct BankPreset
    {
        juce::String name;
        juce::String category;   // the room
        juce::String sourceFile; // bank file name, for the loudness tool
        std::vector<PresetEntry> entries;
        juce::String section;    // a family inside the room ("family = Strings"), or empty
        juce::String kind;       // what it is ("kind = Bass"), one of soundKinds(): Home's list by kind (D373)
        // The sound's 8 macro names ("macros = names=Blare,Thickness,Swell,Shimmer", one to eight), or empty: the roles
        // (D177, D380).
        std::array<juce::String, 8> macroNames {};
        // A 0.9.0 sound that left the bank (D590: Basic Kit and 808 Kit, in 0.21.0; D607: Succession 808, in 0.26.0): its
        // place is kept, so every later host program number names the same sound (K17), but it is in no list and loads
        // nothing; retiredNotice says why when a host asks for it. Never in a file.
        bool retired = false;
        juce::String retiredNotice;
    };

    struct BankParseResult
    {
        std::vector<BankPreset> presets;
        juce::StringArray errors; // "file:line: problem"
    };

    [[nodiscard]] BankParseResult parseBankFile(const juce::String& text, const juce::String& sourceFile);

    /** The kinds a sound can be, in the order Home lists them (D373, the user's choice of ten). */
    [[nodiscard]] const juce::StringArray& soundKinds();
}
