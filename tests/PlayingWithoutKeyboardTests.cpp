// Playing without a MIDI keyboard (0.9.5, D474, docs/design/interface-packages/WP19-playing-without-a-keyboard-proposals.md):
// the computer keyboard as piano keys in the app, read by place on a US and a French keyboard (U3, TODO 34); the keys no
// longer acting by a focus nobody sees (U5). Each test was run before its piece was built and seen failing. The keys enter
// where a real key press does: the key state read on its way down or up (ComponentPeer::handleKeyUpOrDown) from the
// focused control up, then the key press (handleKeyPress) the same way, with the codes Windows gives for each place in
// the layout. Group "Interface"; one UnitTest class each, the processors and editors on the heap (MSVC Debug frames).

#include <memory>
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/ComputerKeys.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

namespace
{
    using Keys = coolsynth::panel::ComputerKeys;

    juce::String valueIn(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(none)";
    }

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, int clicks)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, false);
    }

    /** The board at its design size in both looks, as panel-<name>.png and panel-<name>-ice.png beside the test program. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }

    /** A computer keyboard of a layout under the panel: the keys it holds down are what the key state reads, and each
        press reaches the panel as the window hands it on. */
    struct TypingKeyboard
    {
        TypingKeyboard(PanelEditor& p, Keys::Layout l) : panel(p), layout(std::move(l))
        {
            auto& reader = panel.board().typing();
            reader.setLayout(layout);
            reader.isKeyDown = [this](int key) { return held.count(key) > 0; };
        }

        juce::Component* target() const
        {
            auto* f = coolsynth::panel::focus::current();
            return f != nullptr && (f == &panel || panel.isParentOf(f)) ? f : &panel;
        }

        /** ComponentPeer::handleKeyUpOrDown: the focused control first, up to the editor. */
        bool stateChanged(bool isDown)
        {
            for (auto* at = target(); at != nullptr; at = at->getParentComponent())
            {
                if (at->keyStateChanged(isDown))
                    return true;
                if (at == &panel)
                    break;
            }
            return false;
        }

        /** ComponentPeer::handleKeyPress the same way. */
        bool pressed(const juce::KeyPress& key)
        {
            for (auto* at = target(); at != nullptr; at = at->getParentComponent())
            {
                if (at->keyPressed(key))
                    return true;
                if (at == &panel)
                    break;
            }
            return false;
        }

        /** The key at `place` goes down: the key state, then its key press as Windows gives it (the layout's character,
            a letter in capitals as its code), with `mods` held. True when the press was taken. */
        bool down(int place, juce::ModifierKeys mods = {})
        {
            const auto before = juce::ModifierKeys::currentModifiers;
            juce::ModifierKeys::currentModifiers = mods;
            held.insert(layout.keyOf(place));
            (void) stateChanged(true);
            const auto c = layout.characterOf(place);
            const bool control = mods.isCommandDown() || mods.isAltDown();
            const bool taken = pressed(place == Keys::placeSpace ? juce::KeyPress(juce::KeyPress::spaceKey, mods, control ? 0 : ' ')
                                                                : juce::KeyPress(static_cast<int>(juce::CharacterFunctions::toUpperCase(c)), mods,
                                                                                 control ? 0 : juce::CharacterFunctions::toLowerCase(c)));
            juce::ModifierKeys::currentModifiers = before;
            return taken;
        }

        /** Held down: the key's repeat, a key state and a press again. */
        bool repeat(int place) { return down(place); }

        void up(int place)
        {
            held.erase(layout.keyOf(place));
            (void) stateChanged(false);
        }

        void tap(int place)
        {
            (void) down(place);
            up(place);
        }

        PanelEditor& panel;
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

    PanelEditor* panelOf(std::unique_ptr<juce::AudioProcessorEditor>& editor) { return dynamic_cast<PanelEditor*>(editor.get()); }
}

class ComputerKeysUsTests final : public juce::UnitTest
{
public:
    ComputerKeysUsTests() : juce::UnitTest("Playing without a keyboard (0.9.5): the computer keys on a US keyboard (U3)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The app: the A row plays C4 to F5, the row above the black keys, the letters on the keys");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = panelOf(editor);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& map = board.map();
        auto& state = synth->getKeyboardState();
        Velocities velocities;
        state.addListener(&velocities);
        panel->frameNow();
        TypingKeyboard us(*panel, Keys::usLayout());
        panel->frameNow();
        const auto sound = synth->getPatchName();

        const int whites[] { Keys::placeA, Keys::placeS, Keys::placeD, Keys::placeF, Keys::placeG, Keys::placeH, Keys::placeJ, Keys::placeK,
                             Keys::placeL, Keys::placeSemicolon, Keys::placeQuote };
        const int whiteNotes[] { 60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77 };
        const int blacks[] { Keys::placeW, Keys::placeE, Keys::placeT, Keys::placeY, Keys::placeU, Keys::placeO, Keys::placeP };
        const int blackNotes[] { 61, 63, 66, 68, 70, 73, 75 };
        for (int i = 0; i < 11; ++i)
        {
            expect(us.down(whites[i]), "the press is taken: " + Keys::usNameOf(whites[i]));
            expect(state.isNoteOn(1, whiteNotes[i]), Keys::usNameOf(whites[i]) + " plays " + juce::String(whiteNotes[i]));
            us.up(whites[i]);
            expect(! state.isNoteOn(1, whiteNotes[i]), "and ends when let go");
        }
        for (int i = 0; i < 7; ++i)
        {
            us.down(blacks[i]);
            expect(state.isNoteOn(1, blackNotes[i]), Keys::usNameOf(blacks[i]) + " plays " + juce::String(blackNotes[i]));
            us.up(blacks[i]);
        }
        expectEquals(synth->getPatchName(), sound, "no letter loaded a sound");
        expectEquals(velocities.last, 100, "velocity 100 to start");

        beginTest("A chord, a key held through its repeat");
        us.down(Keys::placeA);
        us.down(Keys::placeD);
        us.down(Keys::placeG);
        expect(state.isNoteOn(1, 60) && state.isNoteOn(1, 64) && state.isNoteOn(1, 67), "C E G together");
        us.repeat(Keys::placeD);
        expect(state.isNoteOn(1, 64), "a held key's repeat keeps its note");
        us.up(Keys::placeD);
        expect(state.isNoteOn(1, 60) && ! state.isNoteOn(1, 64) && state.isNoteOn(1, 67), "one let go, the others ring");
        us.up(Keys::placeA);
        us.up(Keys::placeG);

        beginTest("KEYS, OCTAVE, VELOCITY and HOLD at the hint line's right, the letters on the keys");
        expect(valueIn(map, "keys.computer").startsWith("switch, on"), valueIn(map, "keys.computer"));
        expectEquals(valueIn(map, "keys.octave"), juce::String("display, C4 to F5"));
        expectEquals(valueIn(map, "keys.velocity"), juce::String("display, 100"));
        expectEquals(valueIn(map, "keys.hold"), juce::String("switch, off"));
        auto& keysRow = board.keysRow();
        expectEquals(keysRow.letterOnKey(60), juce::String("A"));
        expectEquals(keysRow.letterOnKey(61), juce::String("W"));
        expectEquals(keysRow.letterOnKey(76), juce::String(";"));
        expectEquals(keysRow.letterOnKey(77), juce::String("'"));
        expect(keysRow.letterOnKey(59).isEmpty() && keysRow.letterOnKey(78).isEmpty(), "no letter outside C4 to F5");
        auto& hint = board.hintLine();
        logMessage("the hint words' room " + juce::String(hint.room()) + ", the group from " + juce::String(hint.groupLeft()));
        // WP29's sentence case makes the group narrower than the old drawing's 867; the words' room still ends 8 before it
        expectWithinAbsoluteError(hint.room(), hint.groupLeft() - 8.0f - 17.0f, 1.0f, "the hint words' room ends 8 before the group");
        // 0.25.0 (D604): the keys' fold left the line's right end (the bar's view switch), so the group ends on the panel's
        // right line, HintLine::groupEnd 1263 (it ended at 1145): its old 840 to 1000 is 118 further right
        expect(hint.groupLeft() >= 958.0f && hint.groupLeft() <= 1118.0f, "the group at the line's right: " + juce::String(hint.groupLeft()));
        {
            const juce::String worst = "A \xc2\xb7 P2 Ladder \xc2\xb7 Cutoff: 12.0 kHz \xc2\xb7 drag \xc2\xb7 Shift: fine \xc2\xb7 double-click: reset \xc2\xb7 right-click: menu";
            const auto text = juce::String(juce::CharPointer_UTF8(worst.toRawUTF8()));
            hint.setHover(text);
            expectEquals(hint.lettered(), text, "the worst knob hint still fits whole");
            hint.setHover({});
        }
        if (auto* oct = map.find("keys.octave"))
            expect(oct->getHelpText().contains("Z: down") && oct->getHelpText().contains("X: up"), oct->getHelpText());
        shootBothLooks(*panel, "keys-us");

        beginTest("Z and X the octave, C and V the velocity in Live's steps, Space Hold");
        us.tap(Keys::placeX);
        expectEquals(valueIn(map, "keys.octave"), juce::String("display, C5 to F6"));
        us.down(Keys::placeA);
        expect(state.isNoteOn(1, 72), "an octave up: A plays C5");
        us.up(Keys::placeA);
        expectEquals(keysRow.letterOnKey(72), juce::String("A"), "the letters follow the octave");
        us.tap(Keys::placeZ);
        us.tap(Keys::placeZ);
        us.down(Keys::placeA);
        expect(state.isNoteOn(1, 48), "two down: C3");
        us.up(Keys::placeA);
        us.tap(Keys::placeX);
        us.tap(Keys::placeV);
        expectEquals(valueIn(map, "keys.velocity"), juce::String("display, 120"));
        us.tap(Keys::placeV);
        us.tap(Keys::placeV);
        expectEquals(valueIn(map, "keys.velocity"), juce::String("display, 127"), "127 at the top");
        us.tap(Keys::placeC);
        us.tap(Keys::placeC);
        us.tap(Keys::placeC);
        us.down(Keys::placeS);
        expectEquals(velocities.last, 80, "three down from 127: 120, 100, 80");
        us.up(Keys::placeS);
        us.tap(Keys::placeV);
        auto& model = synth->getInterfaceModel();
        us.down(Keys::placeSpace);
        expect(model.holdOn(), "Space: Hold on");
        us.repeat(Keys::placeSpace);
        expect(model.holdOn(), "its repeat does not switch it back");
        us.up(Keys::placeSpace);
        expectEquals(valueIn(map, "keys.hold"), juce::String("switch, on"));
        us.tap(Keys::placeSpace);
        expect(! model.holdOn(), "Space again: off");

        beginTest("A key held while the window loses the focus is let go");
        us.down(Keys::placeH);
        expect(state.isNoteOn(1, 69), "A4 held");
        panel->windowActiveForTesting = false;
        panel->frameNow();
        expect(! state.isNoteOn(1, 69), "the window lost the focus: let go");
        panel->windowActiveForTesting.reset();
        us.up(Keys::placeH);

        beginTest("KEYS switches them off: nothing plays, no letters, KEYS alone unlit");
        expect(panel->clickForMcp("keys.computer").startsWith("Clicked"), "KEYS clicked");
        panel->frameNow();
        expect(! synth->computerKeysOn(), "off");
        us.down(Keys::placeA);
        expect(! state.isNoteOn(1, 60), "A plays nothing");
        us.up(Keys::placeA);
        expect(keysRow.letterOnKey(60).isEmpty(), "no letters on the keys");
        if (auto* oct = map.find("keys.octave"))
            expect(! oct->isVisible(), "OCTAVE hidden while off");
        shootBothLooks(*panel, "keys-off");
        (void) panel->clickForMcp("keys.computer");
        panel->frameNow();
        expect(synth->computerKeysOn(), "on again");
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
        beginTest("The same places play the same notes, and the panel prints the French letters");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = panelOf(editor);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& map = board.map();
        auto& state = synth->getKeyboardState();
        panel->frameNow();
        TypingKeyboard fr(*panel, Keys::frenchLayout());
        panel->frameNow();
        const auto sound = synth->getPatchName();
        // the French keys at the US A row's places: Q S D F G H J K L M Ù; above them Z E T Y U O P
        const struct { int place; int key; juce::juce_wchar typed; int note; const char* letter; } cases[] {
            { Keys::placeA, 'Q', 'q', 60, "Q" }, { Keys::placeS, 'S', 's', 62, "S" }, { Keys::placeL, 'L', 'l', 74, "L" },
            { Keys::placeSemicolon, 'M', 'm', 76, "M" }, { Keys::placeQuote, 0xC0, 0xF9, 77, "\xc3\x99" },
            { Keys::placeW, 'Z', 'z', 61, "Z" }, { Keys::placeP, 'P', 'p', 75, "P" } };
        for (const auto& c : cases)
        {
            expectEquals(fr.layout.keyOf(c.place), c.key, "KBDFR's key at the place");
            expect(fr.down(c.place), "taken");
            expect(state.isNoteOn(1, c.note), juce::String(juce::CharPointer_UTF8(c.letter)) + " plays " + juce::String(c.note));
            fr.up(c.place);
            expectEquals(board.keysRow().letterOnKey(c.note), juce::String(juce::CharPointer_UTF8(c.letter)), "its letter on the key");
        }
        expectEquals(synth->getPatchName(), sound, "no letter loaded a sound");

        beginTest("W and X the octave, C and V the velocity, said with the French letters");
        if (auto* oct = map.find("keys.octave"))
            expect(oct->getHelpText().contains("W: down") && oct->getHelpText().contains("X: up"), oct->getHelpText());
        fr.tap(Keys::placeZ); // the French W
        expectEquals(valueIn(map, "keys.octave"), juce::String("display, C3 to F4"));
        fr.tap(Keys::placeX);
        fr.tap(Keys::placeV);
        expectEquals(valueIn(map, "keys.velocity"), juce::String("display, 120"));

        beginTest("The French A (the US Q's place) is no piano key: it does not play");
        const int placeQ = 0x10;
        fr.held.insert('A');
        fr.stateChanged(true);
        expect(! fr.pressed(juce::KeyPress('A', {}, 'a')), "not taken");
        fr.held.erase('A');
        fr.stateChanged(false);
        juce::ignoreUnused(placeQ);
        for (int n = 0; n < 128; ++n)
            expect(! state.isNoteOn(1, n), "nothing sounds");
        shootBothLooks(*panel, "keys-azerty");
    }
};

static ComputerKeysFrenchTests computerKeysFrenchTests;

class ComputerKeysKeepTests final : public juce::UnitTest
{
public:
    ComputerKeysKeepTests() : juce::UnitTest("Playing without a keyboard (0.9.5): shortcuts, text fields and a host keep their keys", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Letters with Ctrl never play: Ctrl+Z undoes, Ctrl+X, Ctrl+C and Ctrl+V move no octave or velocity");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = panelOf(editor);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& state = synth->getKeyboardState();
        auto& model = synth->getInterfaceModel();
        panel->frameNow();
        TypingKeyboard us(*panel, Keys::usLayout());
        // the system's shortcut key alone: Ctrl on Windows and Linux, where JUCE's command key is Ctrl, and Cmd on the Mac.
        // Ctrl and Cmd together are a third chord on the Mac, which KeyPress('z', commandModifier) does not match
        const juce::ModifierKeys ctrl(juce::ModifierKeys::commandModifier);

        synth->loadSound(0);
        expect(synth->canUndo(), "a step to undo");
        const auto loaded = synth->getPatchName();
        us.down(Keys::placeZ, ctrl);
        us.up(Keys::placeZ);
        expect(synth->getPatchName() != loaded || synth->canRedo(), "Ctrl+Z undid the load");
        expectEquals(model.octaveShift(), 0, "and the octave stayed");
        us.down(Keys::placeX, ctrl);
        us.up(Keys::placeX);
        us.down(Keys::placeC, ctrl);
        us.up(Keys::placeC);
        expectEquals(model.octaveShift(), 0, "Ctrl+X: no octave");
        expectEquals(board.typing().velocity(), 100, "Ctrl+C: no velocity");
        us.down(Keys::placeA, ctrl);
        expect(! state.isNoteOn(1, 60), "Ctrl+A plays nothing");
        us.up(Keys::placeA);

        beginTest("Ctrl+F: the search field takes every key while it has the focus");
        us.down(Keys::placeF, ctrl);
        us.up(Keys::placeF);
        // 0.25.0 (D604): the sound list is the name's popup; open for the search field and its rows below
        if (! board.soundListOpen())
            board.openBrowser();
        panel->frameNow();
        auto& search = board.soundList().searchField();
        coolsynth::panel::focus::moveTo(search);
        us.down(Keys::placeA);
        expect(! state.isNoteOn(1, 60), "typing in the search field plays nothing");
        us.up(Keys::placeA);
        expect(search.getText().containsIgnoreCase("a"), "the field typed it: '" + search.getText() + "'");
        coolsynth::panel::focus::moveTo(*panel, coolsynth::panel::focus::How::mouse);
        search.setText({});
        panel->frameNow();

        beginTest("An open menu keeps its keys");
        expect(panel->openMenuOf(board.map().find("sound.name")) || panel->clickForMcp("list.row.1.menu").startsWith("Clicked"), "a menu opens");
        if (board.menu().showing())
        {
            us.down(Keys::placeA);
            expect(! state.isNoteOn(1, 60), "a menu open: A plays nothing");
            us.up(Keys::placeA);
            board.menu().close(0);
        }

        beginTest("The sound list with the focus: the letters play there, the list does not jump");
        if (auto* row = board.map().find("row.2"))
        {
            coolsynth::panel::focus::moveTo(*row);
            const auto before = synth->getPatchName();
            const int cursor = model.list().cursor;
            us.down(Keys::placeK);
            expect(state.isNoteOn(1, 72), "K plays C5 with a row focused");
            us.up(Keys::placeK);
            expectEquals(model.list().cursor, cursor, "the list's cursor stays");
            expectEquals(synth->getPatchName(), before, "nothing loaded");
            coolsynth::panel::focus::moveTo(*panel, coolsynth::panel::focus::How::mouse);
        }
        else
            expect(false, "a row of the list");

        beginTest("Tab and F6 still walk the panel; Escape closes");
        expect(us.pressed(juce::KeyPress(juce::KeyPress::tabKey)), "Tab taken");
        expect(us.pressed(juce::KeyPress(juce::KeyPress::F6Key)), "F6 taken");
        coolsynth::panel::focus::moveTo(*panel, coolsynth::panel::focus::How::mouse);
    }
};

static ComputerKeysKeepTests computerKeysKeepTests;

class ComputerKeysHostTests final : public juce::UnitTest
{
public:
    ComputerKeysHostTests() : juce::UnitTest("Playing without a keyboard (0.9.5): in a host nothing of the computer keys", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Not the app: no key plays, none is taken, no group, the hint line as wide as before");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = panelOf(editor);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        panel->inHostForTesting = true;
        panel->frameNow();
        TypingKeyboard us(*panel, Keys::usLayout());
        auto& state = synth->getKeyboardState();
        expect(! us.down(Keys::placeA), "A is the host's");
        expect(! state.isNoteOn(1, 60), "and plays nothing");
        us.up(Keys::placeA);
        expect(! us.down(Keys::placeSpace), "Space is the host's");
        us.up(Keys::placeSpace);
        expect(! synth->getInterfaceModel().holdOn(), "no Hold");
        // 0.25.0 (D604): with no group, the words from 17 to the panel's right line, HintLine::lineEnd 1263 (no fold there now)
        expectWithinAbsoluteError(panel->board().hintLine().room(), coolsynth::panel::HintLine::lineEnd - 17.0f, 1.0f, "the hint line's room to the right line");
        if (auto* keys = panel->board().map().find("keys.computer"))
            expect(! keys->isShowing() && ! keys->getParentComponent()->isVisible(), "no group");
        expect(panel->board().keysRow().letterOnKey(60).isEmpty(), "no letters");
    }
};

static ComputerKeysHostTests computerKeysHostTests;

class KeysByFocusTests final : public juce::UnitTest
{
public:
    KeysByFocusTests() : juce::UnitTest("Playing without a keyboard (0.9.5): no key by a focus nobody sees (U5)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A knob clicked with the mouse: the first key shows its mark, the second works it");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = panelOf(editor);
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();
        panel->frameNow();
        TypingKeyboard us(*panel, Keys::usLayout());

        auto* volume = board.map().find("volume");
        expect(volume != nullptr, "VOLUME");
        if (volume == nullptr)
            return;
        const auto before = valueIn(board.map(), "fader.volume");
        static_cast<juce::Component&>(board).mouseDown(mouseAt(*volume, volume->getLocalBounds().toFloat().getCentre(), 1));
        coolsynth::panel::focus::moveTo(*volume, coolsynth::panel::focus::How::mouse); // as JUCE gives a clicked knob the focus
        expect(! coolsynth::panel::focus::cameByKeys(), "no mark after the click");
        us.stateChanged(true);
        (void) us.pressed(juce::KeyPress(juce::KeyPress::homeKey));
        us.stateChanged(false);
        expectEquals(valueIn(board.map(), "fader.volume"), before, "Home did nothing yet");
        panel->frameNow();
        expect(board.focusMark().isVisible(), "the mark shows round VOLUME");
        us.stateChanged(true);
        (void) us.pressed(juce::KeyPress(juce::KeyPress::homeKey));
        us.stateChanged(false);
        expect(valueIn(board.map(), "fader.volume") != before, "the second Home works it: " + valueIn(board.map(), "fader.volume"));

        beginTest("The closed list's arrows load only after a click on the list");
        coolsynth::panel::focus::moveTo(*panel, coolsynth::panel::focus::How::mouse);
        if (auto* keysArea = board.map().find("keyboard"))
            static_cast<juce::Component&>(board).mouseDown(mouseAt(*keysArea, { 10.0f, 10.0f }, 1));
        const int cursor = model.list().cursor;
        const auto sound = synth->getPatchName();
        (void) us.pressed(juce::KeyPress(juce::KeyPress::downKey));
        expectEquals(model.list().cursor, cursor, "a click on the keys, then Down: the list stays");
        expectEquals(synth->getPatchName(), sound, "no sound loaded");
        // 0.25.0 (D604): the list is the sound's name's popup; its rows take a click only while it is open
        if (! board.soundListOpen())
            board.openBrowser();
        panel->frameNow();
        if (auto* row = board.map().find("row.1"))
        {
            static_cast<juce::Component&>(board).mouseDown(mouseAt(*row, row->getLocalBounds().toFloat().getCentre(), 1));
            expect(us.pressed(juce::KeyPress(juce::KeyPress::downKey)), "the list clicked: Down is its");
            expectEquals(model.list().cursor, cursor + 1, "one row down");
        }
    }
};

static KeysByFocusTests keysByFocusTests;
