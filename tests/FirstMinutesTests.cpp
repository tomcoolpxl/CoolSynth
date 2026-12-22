// The first minutes (0.9.3, docs/design/interface-packages/WP15-ux-review-first-minutes.md): U2, no sound output said
// on the panel with a way to Preferences; U4, the window's size, the player's scale kept apart from what a small screen
// forces, the app window's frame counted; U6, a soloed layer shown with the lid closed and ended by a whole load.
// Each test was run before its repair and seen failing. Group "Interface"; one UnitTest class each, the processors and
// editors on the heap (MSVC Debug frames).

#include <algorithm>
#include <memory>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "midi/ControllerSetup.h"
#include "plugin/PanelEditor.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "standalone/StandaloneAudioSupport.h"
#include "ui/kit/Skin.h"

namespace
{
    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A name's value in the board's map, as read_screen prints it; "(none)" when the name is not there. */
    juce::String valueIn(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(none)";
    }

    /** The board at its design size in both looks, as panel-<name>.png and panel-<name>-ice.png beside the test
        program (PanelSnapshot's way), the graphite look set again after. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        auto* synth = dynamic_cast<SynthAudioProcessor*>(panel.getAudioProcessor());
        for (int t = 0; t < 2; ++t)
        {
            if (synth != nullptr)
                synth->choosePanelTheme(t); // 0.16.1: the look and its setting together (Preferences' Theme row)
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        if (synth != nullptr)
            synth->choosePanelTheme(0);
        board.setSkin(0, true);
        panel.frameNow();
    }

    struct PlayingDevice final : juce::AudioIODevice
    {
        PlayingDevice() : juce::AudioIODevice("Speakers", "Windows Audio") {}
        juce::StringArray getOutputChannelNames() override { return { "Left", "Right" }; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 128 }; }
        int getDefaultBufferSize() override { return 128; }
        juce::String open(const juce::BigInteger&, const juce::BigInteger& outputs, double, int) override
        {
            opened = true;
            active = outputs;
            return {};
        }
        void close() override { opened = false; }
        bool isOpen() override { return opened; }
        void start(juce::AudioIODeviceCallback*) override { playing = true; }
        void stop() override { playing = false; }
        bool isPlaying() override { return opened && playing; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return 128; }
        double getCurrentSampleRate() override { return 48000.0; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return active; }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
        bool opened = false, playing = false;
        juce::BigInteger active;
    };

    struct PlayingType final : juce::AudioIODeviceType
    {
        PlayingType() : juce::AudioIODeviceType("Windows Audio") {}
        void scanForDevices() override {}
        juce::StringArray getDeviceNames(bool inputs) const override { return inputs ? juce::StringArray() : juce::StringArray { "Speakers" }; }
        int getDefaultDeviceIndex(bool) const override { return 0; }
        int getIndexOfDevice(juce::AudioIODevice* d, bool asInput) const override { return d != nullptr && ! asInput ? 0 : -1; }
        bool hasSeparateInputsAndOutputs() const override { return true; }
        juce::AudioIODevice* createDevice(const juce::String& output, const juce::String&) override
        {
            return output.isNotEmpty() ? new PlayingDevice() : nullptr;
        }
    };
}

class NoSoundOutputTests final : public juce::UnitTest
{
public:
    NoSoundOutputTests() : juce::UnitTest("First minutes (0.9.3): no sound output is said (U2)", "Interface") {}

    void runTest() override
    {
        namespace cs = coolsynth::standalone;
        beginTest("The app's words: a device manager with no device has no output; one that plays has");
        {
            juce::AudioDeviceManager none;
            const auto words = cs::noSoundOutputWords(none);
            logMessage("no device: " + words);
            expect(words.startsWith("No audio output"), "no device: said, " + words);
            expect(cs::soundOutputWords(none) == words, "Preferences' line says the same");

            juce::AudioDeviceManager playing;
            playing.addAudioDeviceType(std::make_unique<PlayingType>());
            (void) playing.initialise(0, 2, nullptr, true);
            juce::AudioSourcePlayer silence;
            playing.addAudioCallback(&silence);
            expect(playing.getCurrentAudioDevice() != nullptr, "the stand-in device opens");
            expect(cs::noSoundOutputWords(playing).isEmpty(), "a device that plays: nothing to say, " + cs::noSoundOutputWords(playing));
            const auto named = cs::soundOutputWords(playing);
            logMessage("Preferences says: " + named);
            expect(named.contains("Speakers") && named.contains("48.0 kHz") && named.contains("128 samples"), "Preferences names the device: " + named);
            // D562: Linux's ALSA device says "not playing" after one late buffer and plays on; blocks still coming win
            auto* stub = dynamic_cast<PlayingDevice*>(playing.getCurrentAudioDevice());
            expect(stub != nullptr, "the stand-in device is ours");
            if (stub != nullptr)
            {
                stub->playing = false;
                expect(cs::noSoundOutputWords(playing).startsWith("No audio output"), "its flag says stopped, no blocks: said");
                expect(cs::noSoundOutputWords(playing, true).isEmpty(), "its flag says stopped, blocks still come: nothing to say");
                expect(cs::soundOutputWords(playing, true).contains("Speakers"), "Preferences names the device then");
                stub->playing = true;
            }
            playing.removeAudioCallback(&silence);
            playing.closeAudioDevice();
            expect(cs::noSoundOutputWords(playing).startsWith("No audio output"), "the device gone: said again");
        }

        beginTest("The panel says it: the top bar, the hint line, Preferences, the screen reader, read_screen");
        {
            const juce::ScopedJuceInitialiser_GUI gui;
            auto synth = std::make_unique<SynthAudioProcessor>();
            juce::String problem = "No audio output: no device is open";
            synth->showAudioSettings = [] {};
            synth->soundOutputProblem = [&problem] { return problem; };
            synth->soundOutputWords = [&problem] { return problem.isNotEmpty() ? problem : juce::String(juce::CharPointer_UTF8("48.0 kHz \xc2\xb7 128 samples \xc2\xb7 Windows Audio \xc2\xb7 Speakers (Realtek(R) High Definition Audio)")); };
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            auto& board = panel->board();
            auto& map = board.map();
            panel->frameNow();

            const auto load = valueIn(map, "load");
            expect(load.containsIgnoreCase("no audio"), "the top bar's reading: " + load);
            if (auto* reading = map.find("load"))
            {
                const auto words = juce::String("No audio");
                const float wide = coolsynth::panel::widthOf(coolsynth::panel::type::silk(), words);
                logMessage("\"No audio\" is " + juce::String(wide, 1) + " wide in a room of " + juce::String(reading->getWidth()));
                expect(wide <= static_cast<float>(reading->getWidth()), "the words fit the reading's room");
                expect(reading->getHelpText().contains("No audio output") && reading->getHelpText().contains("Preferences"),
                       "its hint says why and where: " + reading->getHelpText());
            }
            board.hintLine().setHover({});
            const auto resting = board.hintLine().says();
            expect(resting.contains("No audio output") && resting.contains("Prefs"), "the hint line says it and where: " + resting);
            shootBothLooks(*panel, "noaudio");

            bool said = false;
            for (const auto& line : board.announcer().lines())
                said = said || line.text.contains("No audio output");
            expect(said, "said to a screen reader once");

            expect(panel->describeForMcp().contains("No audio output"), "read_screen has it");

            expect(panel->clickForMcp("load").startsWith("Clicked"), "the reading clicks");
            expect(board.prefs().showing(), "a click on it opens Preferences");
            bool rowSays = false;
            for (const auto& row : board.prefs().rows())
                if (row.label == "Audio and MIDI")
                {
                    logMessage("Preferences, Audio and MIDI: " + row.says);
                    rowSays = row.says.contains("No audio output");
                }
            expect(rowSays, "Preferences says it under Audio and MIDI");
            shootBothLooks(*panel, "prefs-noaudio");
            board.prefs().hide();

            problem = {};
            panel->frameNow();
            panel->showPreferences();
            shootBothLooks(*panel, "prefs-device"); // a long device name, cut to its column
            board.prefs().hide();
            panel->frameNow();
            expect(valueIn(map, "load").contains("CPU"), "a device back: the CPU reading again, " + valueIn(map, "load"));
            board.hintLine().setNotice({}, 0);
            expect(! board.hintLine().says().contains("No audio output"), "and the hint line's own words: " + board.hintLine().says());
        }

        beginTest("In a host there is nothing to say: the host has the device");
        {
            const juce::ScopedJuceInitialiser_GUI gui;
            auto synth = std::make_unique<SynthAudioProcessor>();
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            if (auto* panel = dynamic_cast<PanelEditor*>(editor.get()))
            {
                panel->frameNow();
                expect(valueIn(panel->board().map(), "load").contains("CPU"), "the CPU reading");
            }
        }
    }
};

static NoSoundOutputTests noSoundOutputTests;

class WindowSizeTests final : public juce::UnitTest
{
public:
    WindowSizeTests() : juce::UnitTest("First minutes (0.9.3): the window's size (U4)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        // 0.25.0 (D604): the lid is the Editor view, shown at first; these start with it hidden and show it (994).
        // 0.32.0 (D647): Play and Editor are a pair, so the Editor hidden is the Play view (Controls and Keys shown: 685,
        // ViewState::designHeight; 471 before, with both hidden)
        beginTest("The Editor view shown on a small screen: hidden again, the window is back at the player's size, and that size is kept");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->getViewState().lidOpen = false;
            synth->getViewState().playOpen = true;
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            // 0.34.0: read once the board exists; it sets the view's twoLayers from the sound (the strip 216 or 248)
            const int closed = panel->designHeight();
            auto& board = panel->board();
            panel->screenForTesting = 700;
            panel->frameForTesting = 0;
            editor->setSize(1280, closed);
            expectWithinAbsoluteError(synth->keptEditorScale(), 1.0, 0.001, "the player's size: 1");
            board.toggleLid();
            logMessage("open on a screen 700 high: " + juce::String(editor->getWidth()) + " x " + juce::String(editor->getHeight()));
            expect(editor->getHeight() <= 700, "the open lid fits the screen");
            expectWithinAbsoluteError(synth->keptEditorScale(), 1.0, 0.001, "the size the screen forced is not kept as the player's");
            board.toggleLid();
            logMessage("closed again: " + juce::String(editor->getWidth()) + " x " + juce::String(editor->getHeight()));
            expectEquals(editor->getHeight(), closed, "the closed lid back at the player's size");

            editor->setSize(1024, juce::roundToInt(closed * 0.8)); // the player's own smaller size
            expectWithinAbsoluteError(synth->keptEditorScale(), 0.8, 0.01, "the player's choice kept");
            board.toggleLid();
            board.toggleLid();
            expectWithinAbsoluteError(editor->getHeight(), juce::roundToInt(closed * 0.8), 1, "and come back to after the lid");
            expectWithinAbsoluteError(synth->keptEditorScale(), 0.8, 0.01, "still the player's");

            editor->setSize(1280, closed);
            board.toggleLid();
            juce::MemoryBlock state;
            synth->getStateInformation(state);
            if (const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize())))
                expectWithinAbsoluteError(xml->getDoubleAttribute("panelScale", 0.0), 1.0, 0.001, "the project keeps the player's 1, not the screen's");
            board.toggleLid();
        }

        beginTest("The app window's frame is counted: the open window's foot stays above the taskbar");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->getViewState().lidOpen = false; // 0.25.0: the Editor view hidden first, as the closed lid was
            synth->getViewState().playOpen = true; // 0.32.0 (D647): the pair's other one
            const int closed = synth->getViewState().designHeight();
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            if (panel == nullptr)
                return;
            panel->screenForTesting = 700;
            panel->frameForTesting = 26;
            editor->setSize(1280, closed);
            panel->board().toggleLid();
            logMessage("open, a frame of 26 on a screen 700 high: " + juce::String(editor->getHeight()));
            expect(editor->getHeight() + 26 <= 700, "the window with its frame fits the work area");
            // a screen too small for the closed window with its frame (was 570 for 592 and 26; 22 short, as then)
            const int small = closed + 26 - 22;
            panel->screenForTesting = small;
            panel->board().toggleLid(); // the lid closed on a screen too small for the closed window with its frame
            expect(editor->getHeight() + 26 <= small, "closed on a screen " + juce::String(small) + " high: " + juce::String(editor->getHeight()));
        }

        beginTest("The app's window is placed with its frame inside the work area, its title bar in view");
        {
            const juce::Rectangle<int> area(0, 0, 1920, 1040);
            const auto low = PanelEditor::placeOnScreen({ 100, 100, 1280, 1000 }, 31, 8, area);
            expect(low.y - 31 >= area.getY() && low.y + 1000 + 8 <= area.getBottom(), "moved up so the foot is above the taskbar: " + low.toString());
            const auto centred = PanelEditor::placeOnScreen({ 320, 213, 1280, 614 }, 31, 8, area);
            expect(centred == juce::Point<int>(320, 213), "a window that fits stays: " + centred.toString());
            const auto high = PanelEditor::placeOnScreen({ 320, 10, 1280, 614 }, 31, 8, area);
            expectEquals(high.y, 31, "a title bar above the screen comes down");
            const auto tall = PanelEditor::placeOnScreen({ 0, 0, 1280, 1020 }, 31, 8, area);
            expectEquals(tall.y, 31, "too tall to fit whole: the title bar stays in view");
        }
    }
};

static WindowSizeTests windowSizeTests;

class SoloShownTests final : public juce::UnitTest
{
public:
    SoloShownTests() : juce::UnitTest("First minutes (0.9.3): solo with the lid closed (U6)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        // 0.25.0 (D604): no closed lid (the Editor view hidden instead); the room line is the sound list popup's head
        // (Board::roomLine), lettered over the popup's plate less its padding each side
        beginTest("A layer soloed shows with the Editor view hidden: the room line says SOLO B, the glass's muted row says so");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->getViewState().lidOpen = false;
        synth->getViewState().playOpen = true; // 0.32.0 (D647): the Editor hidden is the Play view
        int both = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && both < 0; ++i)
            if (SynthAudioProcessor::isCombination(i))
                both = i;
        expect(both >= 0, "a sound of both layers");
        synth->loadSound(both);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr && ! synth->getViewState().lidOpen, "the Editor view hidden");
        if (panel == nullptr)
            return;
        auto& map = panel->board().map();
        auto& soundList = panel->board().soundList();
        const float roomWidth = soundList.plateArea().getWidth() - 2.0f * coolsynth::panel::SoundList::platePad;
        synth->setSoloLayer(1);
        panel->frameNow();
        const auto room = panel->board().roomLine();
        logMessage("the room line: " + room);
        expect(room.containsIgnoreCase("Solo B"), "the room line says which layer is heard alone");
        expect(valueIn(map, "sound.name").containsIgnoreCase("Solo B"), "read_screen's sound.name says it too: " + valueIn(map, "sound.name"));
        {
            const float wide = coolsynth::panel::widthOf(coolsynth::panel::type::silk(), room);
            expect(wide <= roomWidth, "and fits its room: " + juce::String(wide, 1) + " of " + juce::String(roomWidth, 1));
        }
        // the worst case: two sounds from the two widest rooms, a velocity split, solo
        {
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            juce::StringArray rooms;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                rooms.addIfNotAlreadyThere(coolsynth::presets::getFactoryPreset(i).category);
            const auto wideOf = [](const juce::String& s) { return coolsynth::panel::widthOf(coolsynth::panel::type::silk(), s); };
            std::sort(rooms.begin(), rooms.end(), [&](const juce::String& x, const juce::String& y) { return wideOf(x) > wideOf(y); });
            const auto worst = "A " + rooms[0] + dot + "B " + rooms[1] + dot + "Solo B"; // solo in the place of the layer mode
            if (auto* p = synth->getValueTreeState().getParameter("macro1"))
                p->setValueNotifyingHost(p->getValue() < 0.5f ? 0.9f : 0.1f);
            panel->frameNow();
            {
                logMessage("the worst room line \"" + worst + "\" is " + juce::String(wideOf(worst), 1) + " wide; its room in the popup "
                           + juce::String(roomWidth, 1) + (synth->dirtyInWork() ? " (edited)" : " (not edited)"));
                // since 0.9.5's SAVE (K12) it may be cut with an ellipsis, its words on the hint line
                const auto drawn = coolsynth::panel::PlayStrip::roomFitted(worst, roomWidth);
                expect(wideOf(drawn) <= roomWidth, "the worst case fits, cut if it must: " + drawn);
            }
        }
        // the chain's layer letters by name (picture.A, picture.B; the "chain." names are its chips)
        const auto a = valueIn(map, "picture.A"), b = valueIn(map, "picture.B");
        logMessage("picture.A: " + a + "; picture.B: " + b);
        expect(a.containsIgnoreCase("muted"), "layer A's row on the glass says it is muted");
        expect(b != "(none)" && ! b.containsIgnoreCase("muted"), "layer B's does not");
        expect(panel->describeForMcp().containsIgnoreCase("muted"), "read_screen has it");
        if (auto* letter = map.find("picture.A"))
            expect(letter->getTitle().containsIgnoreCase("muted") || letter->getHelpText().containsIgnoreCase("muted"), "a screen reader hears it: " + letter->getHelpText());
        // 0.10.0 (WP29): the chain's row of the muted layer under the plate's colour, its chips say so
        if (auto* chip = map.find("chain.A.amp"))
            expect(chip->getTitle().containsIgnoreCase("muted"), "layer A's chips muted: " + chip->getTitle());
        if (auto* chip = map.find("chain.B.amp"))
            expect(! chip->getTitle().containsIgnoreCase("muted"), "layer B's not: " + chip->getTitle());
        expect(panel->board().playStrip().pictureSays().contains("(muted, layer B solo)"), panel->board().playStrip().pictureSays());
        shootBothLooks(*panel, "solo-b");
        synth->setSoloLayer(0);
        shootBothLooks(*panel, "solo-a");
        synth->setSoloLayer(1);

        beginTest("A whole load ends solo, so the sound loaded is heard");
        synth->loadSound(presetNamed("Reese"));
        expectEquals(synth->soloLayer(), -1, "no layer soloed after a whole load");
        panel->frameNow();
        expect(! panel->board().roomLine().containsIgnoreCase("solo"), "the room line without it");
        synth->setSoloLayer(0);
        synth->setCurrentProgram(both);
        expectEquals(synth->soloLayer(), -1, "a host's program change too");
    }
};

static SoloShownTests soloShownTests;

/* Preferences' WINDOW SIZE row on a made-up screen (0.10.1, WP30 bundle 5; WP22 pick 1 A, D483): headless, no window
   on the screen. A 1920 by 1080 screen at 125 % Windows scaling leaves 785 (WP30: a 31 title bar and a 48 taskbar);
   at 100 % 1001. The window opens closed at full size; the open lid is fitted to the screen; closed again the chosen
   size comes back; the row lights the size in use and its line names the sizes too large here. */
class WindowSizeRowTests final : public juce::UnitTest
{
public:
    WindowSizeRowTests() : juce::UnitTest("Window size (0.10.1): the WINDOW SIZE row on a 1080 screen", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto screenWas = PanelEditor::screenForEveryEditorForTesting;
        // 0.25.0 (D604): "closed" is the Editor view hidden with Controls and Keys shown (ViewState::designHeight);
        // "open" the Editor shown, 994. 0.32.0 (D647): Play and Editor a pair, so "closed" is the Play view, 685 (471
        // before, with both hidden): at 785, 125 % (856) and up are too large and the open view fitted; at 1001, 150 %
        // (1028) and 200 % are too large, and the open view (994) fits
        beginTest("At 125 % Windows scaling (785): the Play view at 100 % fits, the Editor view fitted, 100 % back; 125 and up too large");
        PanelEditor::screenForEveryEditorForTesting = 785;
        onScreen(785, "Too large here: 125, 150, 200. The open lid is fitted.");
        beginTest("At 100 % Windows scaling (1001): the Play view to 125 % fits; the Editor view fits too (994)");
        PanelEditor::screenForEveryEditorForTesting = 1001;
        onScreen(1001, "Too large here: 200."); // 0.34.0: the one-layer Play view 648, so 150 % (972) fits
        PanelEditor::screenForEveryEditorForTesting = screenWas;
    }

private:
    static juce::String read(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String("(no words)");
        return "(not in the map)";
    }

    void onScreen(int room, const juce::String& tooLarge)
    {
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->getViewState().lidOpen = false;
        synth->getViewState().keysFolded = false;
        synth->getViewState().macrosOpen = true; // 0.25.0: the Controls view (was the closed lid's Macros strip)
        synth->getViewState().playOpen = true;   // 0.32.0 (D647): the pair's Play
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        // 0.34.0: read once the board exists; it sets the view's twoLayers from the sound (the strip 216 or 248)
        const int closed = panel->designHeight();
        const juce::String closedSize = "1280 x " + juce::String(closed);
        panel->frameForTesting = 0;
        auto& board = panel->board();
        const auto size = [&editor] { return juce::String(editor->getWidth()) + " x " + juce::String(editor->getHeight()); };
        logMessage(juce::String(room) + " of room, opened: " + size());
        expectEquals(size(), closedSize, "opens closed at full size");
        board.toggleLid();
        const int open = synth->getViewState().designHeight();
        logMessage("the lid opened (" + juce::String(open) + " at 100 %): " + size());
        if (open > room)
        {
            expectEquals(editor->getHeight(), room, "the open lid fitted to the screen");
            expectWithinAbsoluteError(editor->getWidth(), juce::roundToInt(room * 1280.0 / open), 1, "its shape kept");
        }
        else
            expectEquals(editor->getHeight(), open, "the open lid at 100 %");
        expectWithinAbsoluteError(synth->keptEditorScale(), 1.0, 0.001, "the size chosen kept, not the screen's");
        board.toggleLid();
        expectEquals(size(), closedSize, "closed again: the chosen size back");

        panel->showPreferences();
        panel->frameNow();
        for (const int percent : { 75, 100, 125, 150, 200 })
        {
            const auto words = read(*panel, "prefs.windowSize." + juce::String(percent));
            expect(words.startsWith("button, " + juce::String(percent)), "prefs.windowSize." + juce::String(percent) + ": " + words);
            expect(words.contains("(chosen)") == (percent == 100), "lit: the size in use, " + words);
        }
        const auto line = read(*panel, "prefs.windowSize.says");
        logMessage("the row's words: " + line);
        expect(line.contains("In per cent. New windows open at it."), line);
        expect(line.contains(tooLarge), "names the sizes too large here: " + line);
        if (tooLarge.isEmpty())
            expect(! line.contains("Too large") && ! line.contains("fitted"), "nothing too large, nothing fitted: " + line);
        if (! tooLarge.contains("fitted"))
            expect(! line.contains("fitted"), "the open view not fitted: " + line);

        expect(panel->clickForMcp("prefs.windowSize.125").startsWith("Clicked"), "125 clicked");
        panel->frameNow();
        logMessage("at 125: " + size());
        expectWithinAbsoluteError(synth->keptEditorScale(), 1.25, 0.001, "125 kept");
        expectEquals(editor->getHeight(), juce::jmin(room, juce::roundToInt(closed * 1.25)), "the window at 125 %");
        expect(read(*panel, "prefs.windowSize.125").contains("(chosen)"), read(*panel, "prefs.windowSize.125"));
        expect(! read(*panel, "prefs.windowSize.100").contains("(chosen)"), "100 no longer lit");

        expect(panel->clickForMcp("prefs.windowSize.200").startsWith("Clicked"), "200 clicked");
        panel->frameNow();
        logMessage("at 200: " + size());
        expectEquals(editor->getHeight(), juce::jmin(room, juce::roundToInt(closed * 2.0)), "200 % fitted to the screen where too large");
        expectWithinAbsoluteError(synth->keptEditorScale(), 2.0, 0.001, "200 kept as the size chosen, though fitted");
        expect(read(*panel, "prefs.windowSize.200").contains("(chosen)"), "200 lit while fitted");

        editor->setSize(1100, juce::roundToInt(1100 * closed / 1280.0)); // the corner dragged
        panel->frameNow();
        bool anyLit = false;
        for (const int percent : { 75, 100, 125, 150, 200 })
            anyLit = anyLit || read(*panel, "prefs.windowSize." + juce::String(percent)).contains("(chosen)");
        expect(! anyLit, "a size dragged with the corner lights none");

        expect(panel->clickForMcp("prefs.windowSize.100").startsWith("Clicked"), "100 clicked");
        panel->frameNow();
        expectEquals(size(), closedSize, "back at 100 %");
        panel->board().prefs().hide();
    }
};

static WindowSizeRowTests windowSizeRowTests;
