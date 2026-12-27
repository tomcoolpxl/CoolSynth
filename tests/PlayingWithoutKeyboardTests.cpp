// Playing without a MIDI keyboard (0.9.5, D474, docs/design/interface-packages/WP19-playing-without-a-keyboard-proposals.md):
// the computer keyboard as piano keys in the app, read by place on a US and a French keyboard (U3, TODO 34). Each test was
// run before its piece was built and seen failing. The keys are read as the editor reads them: the key state on each key
// going down or up (ComputerKeys::readKeys), with the codes Windows gives for each place in the layout. Group
// "Interface"; one UnitTest class each, the processors and the keys on the heap (MSVC Debug frames).

#include <memory>
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ComputerKeys.h"
#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"

namespace
{
    using Keys = coolsynth::ui::ComputerKeys;

    /** A computer keyboard of a layout: the keys it holds down are what the key state reads, read again on each key
        going down or up. */
    struct TypingKeyboard
    {
        TypingKeyboard(SynthAudioProcessor& synth, Keys::Layout l)
            : keys(synth.getKeyboardState(), synth.getInterfaceModel()), layout(std::move(l))
        {
            keys.setLayout(layout);
            keys.isKeyDown = [this](int key) { return held.count(key) > 0; };
        }

        void down(int place)
        {
            held.insert(layout.keyOf(place));
            (void) keys.readKeys(true);
        }

        /** Held down: the key's repeat, a key state read again. */
        void repeat(int) { (void) keys.readKeys(true); }

        void up(int place)
        {
            held.erase(layout.keyOf(place));
            (void) keys.readKeys(true);
        }

        void tap(int place)
        {
            down(place);
            up(place);
        }

        Keys keys;
        Keys::Layout layout;
        std::set<int> held;
    };

    struct Velocities final : juce::MidiKeyboardState::Listener
    {
        void handleNoteOn(juce::MidiKeyboardState*, int, int note, float velocity) override
        {
            last = juce::roundToInt(velocity * 127.0f);
            lastNote = note;
        }
        void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override {}
        int last = -1, lastNote = -1;
    };
}

class ComputerKeysUsTests final : public juce::UnitTest
{
public:
    ComputerKeysUsTests() : juce::UnitTest("Playing without a keyboard (0.9.5): the computer keys on a US keyboard (U3)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The A row plays C4 to F5, the row above the black keys, the letters on the keys");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& state = synth->getKeyboardState();
        auto& model = synth->getInterfaceModel();
        Velocities velocities;
        state.addListener(&velocities);
        auto us = std::make_unique<TypingKeyboard>(*synth, Keys::usLayout());
        const auto sound = synth->getPatchName();

        const int whites[] { Keys::placeA, Keys::placeS, Keys::placeD, Keys::placeF, Keys::placeG, Keys::placeH, Keys::placeJ, Keys::placeK,
                             Keys::placeL, Keys::placeSemicolon, Keys::placeQuote };
        const int whiteNotes[] { 60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77 };
        const int blacks[] { Keys::placeW, Keys::placeE, Keys::placeT, Keys::placeY, Keys::placeU, Keys::placeO, Keys::placeP };
        const int blackNotes[] { 61, 63, 66, 68, 70, 73, 75 };
        for (int i = 0; i < 11; ++i)
        {
            us->down(whites[i]);
            expect(state.isNoteOn(1, whiteNotes[i]), Keys::usNameOf(whites[i]) + " plays " + juce::String(whiteNotes[i]));
            us->up(whites[i]);
            expect(! state.isNoteOn(1, whiteNotes[i]), "and ends when let go");
        }
        for (int i = 0; i < 7; ++i)
        {
            us->down(blacks[i]);
            expect(state.isNoteOn(1, blackNotes[i]), Keys::usNameOf(blacks[i]) + " plays " + juce::String(blackNotes[i]));
            us->up(blacks[i]);
        }
        expectEquals(synth->getPatchName(), sound, "no letter loaded a sound");
        expectEquals(velocities.last, 100, "velocity 100 to start");

        beginTest("A chord, a key held through its repeat");
        us->down(Keys::placeA);
        us->down(Keys::placeD);
        us->down(Keys::placeG);
        expect(state.isNoteOn(1, 60) && state.isNoteOn(1, 64) && state.isNoteOn(1, 67), "C E G together");
        us->repeat(Keys::placeD);
        expect(state.isNoteOn(1, 64), "a held key's repeat keeps its note");
        us->up(Keys::placeD);
        expect(state.isNoteOn(1, 60) && ! state.isNoteOn(1, 64) && state.isNoteOn(1, 67), "one let go, the others ring");
        us->up(Keys::placeA);
        us->up(Keys::placeG);

        beginTest("Z and X the octave, C and V the velocity in Live's steps, Space for Hold");
        us->tap(Keys::placeX);
        expectEquals(model.octaveShift(), 1, "an octave up");
        us->down(Keys::placeA);
        expect(state.isNoteOn(1, 72), "an octave up: A plays C5");
        us->up(Keys::placeA);
        expectEquals(us->keys.letterForNote(72), juce::String("A"), "the letters follow the octave");
        us->tap(Keys::placeZ);
        us->tap(Keys::placeZ);
        us->down(Keys::placeA);
        expect(state.isNoteOn(1, 48), "two down: C3");
        us->up(Keys::placeA);
        us->tap(Keys::placeX);
        us->tap(Keys::placeV);
        expectEquals(us->keys.velocity(), 120);
        us->tap(Keys::placeV);
        us->tap(Keys::placeV);
        expectEquals(us->keys.velocity(), 127, "127 at the top");
        us->tap(Keys::placeC);
        us->tap(Keys::placeC);
        us->tap(Keys::placeC);
        us->down(Keys::placeS);
        expectEquals(velocities.last, 80, "three down from 127: 120, 100, 80");
        us->up(Keys::placeS);
        us->down(Keys::placeSpace);
        expect(us->keys.takeSpace(), "Space down: taken once, for Hold");
        us->repeat(Keys::placeSpace);
        expect(! us->keys.takeSpace(), "its repeat does not switch it back");
        us->up(Keys::placeSpace);

        beginTest("Letters with Ctrl or Alt are no piano keys");
        const juce::ModifierKeys ctrl(juce::ModifierKeys::commandModifier);
        expectEquals(us->keys.placeOf(juce::KeyPress('Z', ctrl, 0)), 0, "Ctrl+Z");
        expectEquals(us->keys.placeOf(juce::KeyPress('A', juce::ModifierKeys(juce::ModifierKeys::altModifier), 0)), 0, "Alt+A");
        expectEquals(us->keys.placeOf(juce::KeyPress('A', {}, 'a')), static_cast<int>(Keys::placeA), "A alone");

        beginTest("Every note let go when the keys are released at once (the window lost the focus, the keys switched off)");
        us->down(Keys::placeH);
        expect(state.isNoteOn(1, 69), "A4 held");
        us->keys.releaseAll();
        expect(! state.isNoteOn(1, 69), "let go");
        us->up(Keys::placeH);
        us.reset();
        state.removeListener(&velocities);
    }
};

static ComputerKeysUsTests computerKeysUsTests;

class ComputerKeysFrenchTests final : public juce::UnitTest
{
public:
    ComputerKeysFrenchTests() : juce::UnitTest("Playing without a keyboard (0.9.5): a French AZERTY keyboard, by place (U3)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The same places play the same notes, with the French letters on the keys");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& state = synth->getKeyboardState();
        auto& model = synth->getInterfaceModel();
        auto fr = std::make_unique<TypingKeyboard>(*synth, Keys::frenchLayout());
        const auto sound = synth->getPatchName();
        // the French keys at the US A row's places: Q S D F G H J K L M Ù; above them Z E T Y U O P
        const struct { int place; int key; juce::juce_wchar typed; int note; const char* letter; } cases[] {
            { Keys::placeA, 'Q', 'q', 60, "Q" }, { Keys::placeS, 'S', 's', 62, "S" }, { Keys::placeL, 'L', 'l', 74, "L" },
            { Keys::placeSemicolon, 'M', 'm', 76, "M" }, { Keys::placeQuote, 0xC0, 0xF9, 77, "\xc3\x99" },
            { Keys::placeW, 'Z', 'z', 61, "Z" }, { Keys::placeP, 'P', 'p', 75, "P" } };
        for (const auto& c : cases)
        {
            expectEquals(fr->layout.keyOf(c.place), c.key, "KBDFR's key at the place");
            expectEquals(fr->keys.placeOf(juce::KeyPress(static_cast<int>(juce::CharacterFunctions::toUpperCase(c.typed)), {}, c.typed)), c.place,
                         "its key press read back to the place");
            fr->down(c.place);
            expect(state.isNoteOn(1, c.note), juce::String(juce::CharPointer_UTF8(c.letter)) + " plays " + juce::String(c.note));
            fr->up(c.place);
            expectEquals(fr->keys.letterForNote(c.note), juce::String(juce::CharPointer_UTF8(c.letter)), "its letter on the key");
        }
        expectEquals(synth->getPatchName(), sound, "no letter loaded a sound");

        beginTest("W and X the octave, C and V the velocity, with the French letters");
        expectEquals(fr->keys.letterOf(Keys::placeZ), juce::String("W"), "the octave down is W");
        fr->tap(Keys::placeZ); // the French W
        expectEquals(model.octaveShift(), -1, "an octave down");
        fr->tap(Keys::placeX);
        fr->tap(Keys::placeV);
        expectEquals(fr->keys.velocity(), 120);

        beginTest("The French A (the US Q's place) is no piano key: it does not play");
        expectEquals(fr->keys.placeOf(juce::KeyPress('A', {}, 'a')), 0, "not one of its places");
        fr->held.insert('A');
        expect(! fr->keys.readKeys(true), "no place changed");
        fr->held.erase('A');
        (void) fr->keys.readKeys(true);
        for (int n = 0; n < 128; ++n)
            expect(! state.isNoteOn(1, n), "nothing sounds");
        fr.reset();
    }
};

static ComputerKeysFrenchTests computerKeysFrenchTests;
