// The browser's parts that need no window (WP10 chunks 9 and 10; D412, D415): ratings kept in their file, read back,
// cleared by a click on the stars a sound has, moved with a renamed sound, and read again when another CoolSynth wrote
// the file; the ten preview phrases, two bars each, the Keys phrase for a sound with no kind; the tempo, the host's
// while it plays and 120 otherwise; the player's notes, each started once and ended once, the last ask winning and a
// stop ending what sounds.
// Then the browser and Save sound on the panel (WP10 chunks 8 to 10; D390, D406, D412, D415, D417, D425, D427, D429,
// D430, D442): the browser's size at 539 and 471, 11 sound rows at 539, the Room column's 16 rows against the list's
// room and its scroll; the lines it shares (the filter rows on the table's row lines, the head's caps, the foot; on
// Samples from a card, chunk 11, "For A · G1 Sample" after the tabs and the rows' cells under their heads); a
// click, the arrow keys, Enter, Escape, a double-click and a click on the dimmed panel; the filters and the search; the
// preview keeping and giving back the sound in work whole (its name, "(edited)" per layer, Revert's loads, B's held
// macros, the undo steps and the kept edit); the stars, Undo and Clear; My sounds' menu, Rename under its row, Delete in
// the middle, empty; Save sound to its end with a name and a kind, its Replace step, a Bin and a folder that fail.
// Group "Interface". The ratings file, the saved sounds and the Bin are the test's own; nothing opens a window.

#include <cmath>
#include <memory>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/PreviewPhrases.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/SmallBox.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"
#include "synth/v3/Part.h"

#if JUCE_MSVC
 #define BROWSER_TEST_APART __declspec(noinline)
#else
 #define BROWSER_TEST_APART
#endif

class PanelBrowserTests final : public juce::UnitTest
{
public:
    PanelBrowserTests() : juce::UnitTest("Panel: the browser's ratings and preview phrases", "Interface") {}

    using Ratings = coolsynth::presets::Ratings;

    void runTest() override
    {
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth browser test").getChildFile("ratings.json");
        (void) file.getParentDirectory().deleteRecursively();
        Ratings::setFileForTesting(file);

        ratings(file);
        phrases();
        player();

        (void) file.getParentDirectory().deleteRecursively();
        Ratings::setFileForTesting({});
    }

private:
    void ratings(const juce::File& file)
    {
        beginTest("Ratings: none until set, kept in the file, read back after the memory is forgotten (D415)");
        const auto supersaw = Ratings::factoryKey("Main Stage", "Supersaw");
        expectEquals(supersaw, juce::String("factory/Main Stage/Supersaw"));
        expectEquals(Ratings::mineKey("Reese Wide"), juce::String("mine/Reese Wide"));
        expectEquals(Ratings::stars(supersaw), 0);
        expect(Ratings::setStars(supersaw, 3));
        expect(file.existsAsFile(), "written beside My Sounds (here, the test's own file)");
        Ratings::forgetForTesting();
        expectEquals(Ratings::stars(supersaw), 3, "read back from the file");

        beginTest("Ratings: a click on a star sets that many, on the stars a sound has clears them (D412, D415)");
        expectEquals(Ratings::afterClick(0, 1), 1);
        expectEquals(Ratings::afterClick(3, 4), 4);
        expectEquals(Ratings::afterClick(3, 1), 1);
        expectEquals(Ratings::afterClick(3, 3), 0);
        expect(Ratings::setStars(supersaw, Ratings::afterClick(Ratings::stars(supersaw), 3)));
        expectEquals(Ratings::stars(supersaw), 0, "cleared");
        Ratings::forgetForTesting();
        expectEquals(Ratings::stars(supersaw), 0, "and cleared in the file");
        expect(Ratings::setStars(supersaw, 9));
        expectEquals(Ratings::stars(supersaw), 0, "more than five stars is none");

        beginTest("Ratings: a renamed sound keeps its stars; a rename over a rated name takes the old sound's");
        const auto oldName = Ratings::mineKey("Old"), newName = Ratings::mineKey("New"), other = Ratings::mineKey("Other");
        expect(Ratings::setStars(oldName, 4));
        expect(Ratings::renamed(oldName, newName));
        expectEquals(Ratings::stars(oldName), 0);
        expectEquals(Ratings::stars(newName), 4);
        expect(Ratings::setStars(other, 2));
        expect(Ratings::renamed(Ratings::mineKey("Unrated"), other));
        expectEquals(Ratings::stars(other), 0, "the replaced sound's stars go with it");

        beginTest("Ratings: a file another CoolSynth wrote is read again");
        expect(file.replaceWithText("{\"ratings\": {\"factory/Main Stage/Supersaw\": 5, \"mine/Bad\": 7}}"));
        // the same second and possibly the same size: a different size makes the change certain
        expectEquals(Ratings::stars(supersaw), 5);
        expectEquals(Ratings::stars(Ratings::mineKey("Bad")), 0, "a value out of range is no rating");
        expectEquals(Ratings::stars(newName), 0, "what the other file lacks is gone");
    }

    void phrases()
    {
        namespace preview = coolsynth::preview;
        const auto& kinds = coolsynth::presets::soundKinds();

        beginTest("Phrases: one for each of the bank's ten kinds, two bars each, every note inside them (D415)");
        expectEquals(preview::phraseCount(), kinds.size());
        for (int i = 0; i < preview::phraseCount(); ++i)
        {
            const auto& notes = preview::phrase(i);
            expect(! notes.empty(), kinds[i] + " has notes");
            for (const auto& n : notes)
            {
                expect(n.start >= 0.0 && n.start < n.end && n.end <= preview::phraseBeats, kinds[i] + ": a note inside the two bars");
                expect(n.note >= 0 && n.note <= 127 && n.velocity >= 1 && n.velocity <= 127, kinds[i] + ": a real note and velocity");
            }
        }

        beginTest("Phrases: a sound's kind picks its phrase; no kind, or one the bank lacks, the Keys phrase (D415)");
        for (int i = 0; i < kinds.size(); ++i)
            expectEquals(preview::phraseIndexFor(kinds[i]), i);
        const int keys = kinds.indexOf("Keys");
        expect(keys >= 0);
        expectEquals(preview::phraseIndexFor({}), keys);
        expectEquals(preview::phraseIndexFor("Nothing the bank has"), keys);

        beginTest("Phrases: the host's tempo while it plays, 120 otherwise (D415)");
        expectEquals(preview::previewTempo(true, 93.0), 93.0);
        expectEquals(preview::previewTempo(false, 93.0), 120.0);
        expectEquals(preview::previewTempo(true, 0.0), 120.0, "a host with no tempo");
    }

    struct Counted
    {
        int ons = 0, offs = 0, blocks = 0;
    };

    /** Blocks of 512 at 48 kHz and `bpm` until the player is silent or `limit` blocks have run. */
    static Counted run(coolsynth::preview::PhrasePlayer& player, double bpm, int limit)
    {
        Counted c;
        while (c.blocks < limit)
        {
            juce::MidiBuffer midi;
            player.render(midi, 512, 48000.0, bpm);
            ++c.blocks;
            for (const auto m : midi)
            {
                const auto msg = m.getMessage();
                if (msg.isNoteOn())
                    ++c.ons;
                else if (msg.isNoteOff())
                    ++c.offs;
            }
            if (! player.playing())
                break;
        }
        return c;
    }

    void player()
    {
        namespace preview = coolsynth::preview;
        auto player = std::make_unique<preview::PhrasePlayer>();

        beginTest("Player: every phrase's notes each started once and ended once, then silent");
        for (int i = 0; i < preview::phraseCount(); ++i)
        {
            player->reset();
            player->play(i);
            expect(player->playing());
            // two bars at 120 are 4 seconds: 375 blocks of 512 at 48 kHz, and one more for the last note's end
            const auto c = run(*player, 120.0, 400);
            expectEquals(c.ons, static_cast<int>(preview::phrase(i).size()), "phrase " + juce::String(i) + ": a note-on a note");
            expectEquals(c.offs, c.ons, "phrase " + juce::String(i) + ": each ended");
            expect(! player->playing(), "phrase " + juce::String(i) + ": silent after its two bars");
            expect(c.blocks <= 376, "phrase " + juce::String(i) + ": no longer than two bars");
        }

        beginTest("Player: the tempo sets its length; a stop ends what sounds at once");
        player->reset();
        player->play(0);
        const auto slow = run(*player, 60.0, 1000);
        expect(slow.blocks > 376 && slow.blocks <= 751, "two bars at 60 take twice as long");
        player->play(2); // the Pad: long notes
        auto part = run(*player, 120.0, 10);
        expect(player->playing());
        player->stop();
        expect(! player->playing());
        const auto after = run(*player, 120.0, 1);
        expectEquals(part.ons, part.offs + after.offs, "the stop ended every note sounding");

        beginTest("Player: the last ask wins; a new phrase ends the one sounding first");
        player->reset();
        player->play(2);
        part = run(*player, 120.0, 10);
        player->play(5);
        player->play(0); // asked twice before a block: the Bass phrase plays
        const auto bass = run(*player, 120.0, 400);
        expectEquals(bass.ons, static_cast<int>(preview::phrase(0).size()));
        expectEquals(part.ons + bass.ons, part.offs + bass.offs, "the Pad's notes ended when the Bass began");
    }
};

static PanelBrowserTests panelBrowserTests;

namespace
{
    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A setting moved as one gesture, as a knob's drag is: one undo step. */
    void gestured(SynthAudioProcessor& synth, const juce::String& id, float value)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(value);
            p->endChangeGesture();
        }
    }

    float valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getValue() : -1.0f;
    }

    float otherThan(float value) { return value > 0.5f ? 0.15f : 0.85f; }

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods, int clicks = 1)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, false);
    }

    /** `notches` of a wheel's notch on `c`: -0.234375 is one notch down on Windows (the sign alone counts elsewhere). */
    void wheel(juce::Component& c, int notches)
    {
        juce::MouseWheelDetails w;
        w.deltaX = 0.0f;
        w.deltaY = notches > 0 ? -0.234375f : 0.234375f;
        w.isReversed = false;
        w.isSmooth = false;
        w.isInertial = false;
        for (int i = 0; i < std::abs(notches); ++i)
            c.mouseWheelMove(mouseAt(c, { 10.0f, 10.0f }, {}), w);
    }

    /** The bank's rooms in the order the panel shows them (the Atelier first, D469). */
    juce::StringArray bankRooms()
    {
        juce::StringArray out;
        for (int i : coolsynth::presets::factoryShownOrder())
            out.addIfNotAlreadyThere(coolsynth::presets::getFactoryPreset(i).category);
        return out;
    }

    const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
}

class PanelBrowserPanelTests final : public juce::UnitTest
{
public:
    PanelBrowserPanelTests() : juce::UnitTest("Panel: the browser and Save sound", "Interface") {}

    using MySounds = coolsynth::presets::MySounds;
    using Ratings = coolsynth::presets::Ratings;
    using Browser = coolsynth::panel::Browser;
    using Tab = coolsynth::panel::Browser::Tab;
    using Mode = coolsynth::panel::SmallBox::Mode;

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
        folder = temp.getChildFile("CoolSynth browser panel test");
        bin = temp.getChildFile("CoolSynth browser panel Bin");
        (void) folder.deleteRecursively();
        (void) bin.deleteRecursively();
        (void) bin.createDirectory();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        MySounds::setBinForTesting([this](const juce::File& f) { return binWorks && f.moveFileTo(bin.getChildFile(f.getFileName())); });
        Ratings::setFileForTesting(folder.getChildFile("ratings.json"));
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            beginTest("The panel opens"); // a result to count in when this class runs alone (COOLSYNTH_TEST_ONLY)
            expect(panel != nullptr);
            if (panel != nullptr)
            {
                // 0.25.0 (D604): the closed lid's face is the Editor view hidden with Play shown; Controls hidden too, so
                // the board stands at 590 (Play and Keys), the views' nearest to the closed lid's 592
                auto& view = synth->getViewState();
                view.lidOpen = false;
                view.macrosOpen = false;
                view.playOpen = true;
                view.keysFolded = false;
                panel->board().viewChanged();
                synth->getInterfaceModel().setLoadLayer(0);
                panel->frameNow();
                measured(*panel, *synth);
                lines(*panel, *synth);
                samplesLines(*panel, *synth);
                picks(*panel, *synth);
                keys(*panel, *synth);
                previews(*panel, *synth);
                rated(*panel, *synth);
                mine(*panel, *synth);
                saving(*panel, *synth);
            }
        }
        Ratings::setFileForTesting({});
        MySounds::setBinForTesting({});
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
        (void) bin.deleteRecursively();
    }

private:
    juce::File folder, bin;
    bool binWorks = true;

    juce::File inBin(const juce::String& sound) const { return bin.getChildFile(MySounds::fileFor(sound).getFileName()); }

    static juce::Rectangle<int> onBoard(PanelEditor& panel, juce::Component* c)
    {
        return c == nullptr ? juce::Rectangle<int>() : panel.board().getLocalArea(c->getParentComponent(), c->getBounds());
    }

    /** The browser open on Sounds, with no filter and no search, the loaded sound's row in view. */
    void open(PanelEditor& panel)
    {
        auto& browser = panel.board().browser();
        if (! browser.showing())
            panel.board().openFullBrowser(); // 0.25.0 (D604): openBrowser() is the sound list's popup
        browser.chooseTab(Tab::sounds);
        for (int c = 0; c < 3; ++c)
            browser.chooseFilter(c, {});
        browser.typeSearch({});
        panel.frameNow();
    }

    /** Save sound opened as the player opens it: Preferences, then its Save sound button, which closes Preferences first
        (Prefs.cpp), as the old window did. */
    void openSaveSound(PanelEditor& panel)
    {
        if (! panel.board().prefs().showing())
            panel.showPreferences();
        expect(panel.board().prefs().showing(), "Preferences open");
        expect(panel.clickForMcp("prefs.saveSound").startsWith("Clicked prefs.saveSound"), "Preferences' Save sound");
        panel.frameNow();
    }

    /** The first row in view whose sound is a factory sound of one layer other than `besides`: its slot from 0. */
    int otherRow(Browser& browser, const juce::String& besides)
    {
        const auto names = browser.namesShown();
        for (int i = 0; i < juce::jmin(names.size(), browser.rowsInView()); ++i)
            if (names[i] != besides && presetIndex(names[i]) >= 0 && ! SynthAudioProcessor::isCombination(presetIndex(names[i])))
                return i;
        expect(false, "a row of one layer besides " + besides + ": " + names.joinIntoString(", "));
        return 0;
    }

    static juce::String rowName(int slot) { return "browser.row." + juce::String(slot + 1); }

    BROWSER_TEST_APART void measured(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The browser (D417): 16 in from the window at its height; 13 sound rows at 599 (0.29.0, Play and Keys; 12 at 587 before, 13 at 592); the Room column's 16 rows scroll");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        expectEquals(board.getHeight(), 599, "Play and Keys shown (0.29.0: 279 + 214 + 38 + 68)");
        // 0.25.0 (D604): the sound's name opens the sound list's popup; its Browse button the browser
        expect(panel.clickForMcp("sound.name").startsWith("Clicked sound.name"), "a click on the sound's name opens the popup");
        panel.frameNow();
        expect(board.soundListOpen() && ! browser.showing(), "the popup, not the browser");
        expect(panel.clickForMcp("list.browse").startsWith("Clicked list.browse"), "the popup's Browse button opens the browser");
        panel.frameNow();
        expect(browser.showing() && browser.tab() == Tab::sounds && ! board.soundListOpen(), "open on Sounds, the popup closed");
        const auto plate = browser.plateArea();
        logMessage("the browser at 599: the plate " + plate.toString());
        expectEquals(plate.getX(), 17.0f, "16 in from the window's 1 px frame");
        expectEquals(plate.getY(), 17.0f);
        expectEquals(plate.getRight(), static_cast<float>(board.getWidth()) - 17.0f);
        expectEquals(plate.getBottom(), static_cast<float>(board.getHeight()) - 17.0f, "the window's height (D417)");

        auto* table = map.find("browser.row.1") != nullptr ? map.find("browser.row.1")->getParentComponent() : nullptr;
        auto* room = map.find("browser.room.All rooms") != nullptr ? map.find("browser.room.All rooms")->getParentComponent() : nullptr;
        auto* kind = map.find("browser.kind.All kinds") != nullptr ? map.find("browser.kind.All kinds")->getParentComponent() : nullptr;
        auto* made = map.find("browser.madeWith.Anything") != nullptr ? map.find("browser.madeWith.Anything")->getParentComponent() : nullptr;
        expect(table != nullptr && room != nullptr && kind != nullptr && made != nullptr, "the table and the three filter columns named");
        if (table == nullptr || room == nullptr || kind == nullptr || made == nullptr)
            return;
        const auto countOf = [&](const juce::String& prefix)
        {
            int n = 0;
            for (const auto& e : map.all())
                if (e.name.startsWith(prefix))
                    ++n;
            return n;
        };
        const auto rooms = bankRooms();
        expectEquals(rooms.size(), 15, "the bank's 15 rooms (D428)");
        expectEquals(countOf("browser.room."), 16, "All rooms and the 15 rooms");
        expectEquals(countOf("browser.kind."), 11, "All kinds and the ten kinds");
        // 0.21.0 (D587): TB-303, 808 and Kick left with their sources
        expectEquals(countOf("browser.madeWith."), 10, "Anything and the code's 9 engines with Filter (the lead's answer)");
        const auto measure = [&](int height)
        {
            logMessage("at " + juce::String(height) + ": the table's rows " + juce::String(table->getHeight()) + " high, "
                       + juce::String(browser.rowsInView()) + " whole; Room's 16 rows are 448 in " + juce::String(room->getHeight())
                       + ", Kind's 11 are 308 in " + juce::String(kind->getHeight()) + ", Made with's 10 are 280 in " + juce::String(made->getHeight()));
        };
        measure(599);
        // 0.25.0: the browser's own measures unchanged, so 2 less than at 592 (558 less 194 was 364)
        expectEquals(browser.rowsInView(), 13, "13 whole sound rows at 599 (364 in 371)");
        expectEquals(table->getHeight(), 371, "the rows' room: 565 less the head, the body's padding, the labels, the hint line and the foot");
        expectEquals(room->getHeight(), 371, "Room's list as tall as the rows' room: 448 does not fit, it scrolls");
        expectEquals(kind->getHeight(), 308, "Kind's 11 rows whole (308 in 371)");
        expectEquals(made->getHeight(), 280, "Made with's 10 rows whole at 599 (280 in 371)");

        beginTest("The Room column scrolls by the wheel, a notch a row, to its last room whole; Kind does not at 590");
        auto* allRooms = map.find("browser.room.All rooms");
        auto* lastRoom = map.find("browser.room." + rooms[rooms.size() - 1]);
        expect(lastRoom != nullptr, "the last room named");
        if (lastRoom == nullptr)
            return;
        expect(allRooms->isVisible() && allRooms->getY() == 0, "All rooms at the top");
        expect(! lastRoom->isVisible(), "the last room under the list's edge");
        wheel(*room, 1);
        expect(! allRooms->isVisible(), "one notch down: one row up, All rooms out of view");
        wheel(*room, 10);
        expect(lastRoom->isVisible() && lastRoom->getBottom() <= room->getHeight(), "to its end: the last room whole, " + lastRoom->getBounds().toString());
        logMessage("Room scrolled to its end: the last room at " + lastRoom->getBounds().toString() + " in " + juce::String(room->getHeight()));
        wheel(*room, -20);
        expect(allRooms->isVisible() && allRooms->getY() == 0, "back up: All rooms at the top");
        auto* allKinds = map.find("browser.kind.All kinds");
        wheel(*kind, 3);
        expect(allKinds->isVisible() && allKinds->getY() == 0, "Kind holds all its rows: the wheel moves nothing");

        beginTest("The table scrolls by the wheel and loads nothing");
        const auto loaded = synth.getPatchName();
        browser.scrollTo(0);
        wheel(*table, 2);
        expectEquals(browser.firstShown(), 2, "two notches, two rows");
        wheel(*table, -5);
        expectEquals(browser.firstShown(), 0, "kept inside the list");
        expectEquals(synth.getPatchName(), loaded, "the wheel loads nothing");

        beginTest("At 537, Keys hidden (Play alone): the browser the window's height, 11 sound rows; Room scrolls, Kind and Made with fit");
        // 0.25.0 (D604): the keys' fold became the view switch's Keys
        expect(panel.clickForMcp("view.keys").startsWith("Clicked view.keys"));
        panel.frameNow();
        expectEquals(board.getHeight(), 537, "Play alone (0.29.0: 279 + 214 + 38 + 6)");
        logMessage("the browser at 537: the plate " + browser.plateArea().toString());
        expectEquals(browser.plateArea().getHeight(), 503.0f, "537 less 17 at each end");
        measure(537);
        expectEquals(browser.rowsInView(), 11, "11 whole sound rows at 537 (308 in 309)");
        expectEquals(table->getHeight(), 309);
        expectEquals(room->getHeight(), 309, "Room in the rows' room");
        expectEquals(kind->getHeight(), 308, "Kind's 11 rows fit at 537 (308 in 309)");
        expectEquals(made->getHeight(), 280, "Made with's 10 rows fit at 537 too (280 in 309)");
        auto* filterRow = map.find("browser.madeWith.Filter");
        expect(filterRow != nullptr && filterRow->isVisible() && filterRow->getBottom() <= made->getHeight(), "Made with's last row, Filter, whole");
        auto* anything = map.find("browser.madeWith.Anything");
        wheel(*made, 3);
        expect(anything != nullptr && anything->isVisible() && anything->getY() == 0, "Made with holds all its rows: the wheel moves nothing");
        expect(panel.clickForMcp("view.keys").startsWith("Clicked view.keys"));
        panel.frameNow();
        expectEquals(board.getHeight(), 599, "Keys shown again");
        expectEquals(browser.rowsInView(), 13);
        browser.hide();
    }

    BROWSER_TEST_APART void lines(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Lines (D406, WP41): the filter rows on the table's row lines; the head's caps on one line 11 in; the foot's caps 11 in");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        open(panel);
        const auto plate = browser.plateArea();
        const auto kinds = coolsynth::presets::soundKinds();
        const auto rooms = bankRooms();
        const juce::StringArray made { "Anything", "VA", "FM", "WT", "Sample", "Grain", "Physical", "Chip", "Noise", "Filter" };
        const auto offsets = [&](const juce::String& prefix, const juce::StringArray& words, int rows)
        {
            juce::StringArray said;
            int worst = 0;
            for (int i = 0; i < rows && i < words.size(); ++i)
            {
                auto* f = map.find(prefix + words[i]);
                auto* t = map.find(rowName(i));
                if (f == nullptr || t == nullptr || ! f->isVisible() || ! t->isVisible())
                    continue;
                const int off = onBoard(panel, f).getY() - onBoard(panel, t).getY();
                said.add(juce::String(off));
                worst = juce::jmax(worst, std::abs(off));
                expectEquals(off, 0, prefix + words[i] + " on the table's row " + juce::String(i + 1) + "'s line");
                expectEquals(f->getHeight(), t->getHeight(), "a filter row as tall as a table row");
            }
            logMessage(prefix + "*: the offsets from the table's rows " + said.joinIntoString(" ") + " (worst " + juce::String(worst) + ")");
        };
        juce::StringArray roomRows { "All rooms" };
        roomRows.addArray(rooms);
        juce::StringArray kindRows { "All kinds" };
        kindRows.addArray(kinds);
        offsets("browser.room.", roomRows, 13);
        offsets("browser.kind.", kindRows, 11);
        offsets("browser.madeWith.", made, 13);

        // the head: the caps 28 high at 11 in the plate (WP41: the designer's control 28 on the head's old middle), the search's
        // well on their middle
        juce::StringArray headSaid;
        for (const char* what : { "browser.tab.sounds", "browser.tab.mine", "browser.tab.samples", "browser.intoWhole", "browser.intoA", "browser.intoB", "browser.close" })
        {
            const auto at = onBoard(panel, map.find(what));
            headSaid.add(juce::String(what).fromFirstOccurrenceOf("browser.", false, false) + " " + at.toString());
            expectEquals(static_cast<float>(at.getY()) - plate.getY(), 11.0f, juce::String(what) + ": 11 in the plate");
            expectEquals(at.getHeight(), 28, juce::String(what) + ": 28 high");
        }
        const auto search = onBoard(panel, map.find("browser.search"));
        const auto close = onBoard(panel, map.find("browser.close"));
        headSaid.add("search " + search.toString());
        logMessage("the head's caps: " + headSaid.joinIntoString(", "));
        expectEquals(search.getCentreY(), close.getCentreY(), "the search's well on the caps' middle");
        expectEquals(static_cast<float>(close.getRight()), plate.getRight() - 17.0f, "Close 16 and the edge in from the right");

        // the hint line under its rule, 26 above the foot; the foot's caps 11 in (WP41: 28 high on the foot's middle), Clear at
        // the right, Undo 8 before it
        const auto hint = onBoard(panel, map.find("browser.hint"));
        expectEquals(static_cast<float>(hint.getY()), plate.getBottom() - 1.0f - 50.0f - 26.0f + 1.0f, "the hint line under its rule");
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        const int other = otherRow(browser, synth.getPatchName());
        expect(panel.clickForMcp(rowName(other)).startsWith("Clicked"), "a load keeps the edit: Undo shows");
        panel.frameNow();
        auto* undo = map.find("browser.undo");
        expect(undo != nullptr && undo->isVisible(), "Undo shown while an edit is kept (D225)");
        const auto clear = onBoard(panel, map.find("browser.clear"));
        const auto stop = onBoard(panel, map.find("browser.foot.stop"));
        const float footCaps = plate.getBottom() - 1.0f - 50.0f + 11.0f;
        logMessage("the foot: play " + stop.toString() + ", Clear " + clear.toString() + (undo != nullptr ? ", Undo " + onBoard(panel, undo).toString() : juce::String())
                   + ", the caps' line " + juce::String(footCaps, 1) + ", the hint line " + hint.toString());
        expectEquals(static_cast<float>(clear.getY()), footCaps, "Clear 11 into the foot");
        expectEquals(stop.getY(), clear.getY(), "the play button on Clear's line");
        expectEquals(stop.getHeight(), 28);
        expectEquals(clear.getHeight(), 28);
        expectEquals(static_cast<float>(clear.getRight()), plate.getRight() - 17.0f, "Clear 16 and the edge in from the right");
        if (undo != nullptr)
        {
            const auto u = onBoard(panel, undo);
            expectEquals(u.getY(), clear.getY(), "Undo on Clear's line");
            expectEquals(clear.getX() - u.getRight(), 8, "Undo 8 before Clear");
        }
        expect(synth.restoreEditRecall(), "the edit back");
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        browser.hide();
    }

    /** WP10 chunk 11 (questions-10.html's cardSamples, D442 view 3): from a Sample card, "For A · G1 Sample" after the
        tabs on their line and by their gap, the search after it as after the tabs; the Samples table's rows under their
        heads (Style 110, Family 130, Rating where the Sounds tab has it), the Source and Family rows on the row lines. */
    BROWSER_TEST_APART void samplesLines(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Lines on Samples (D406, D442): \"For A G1 Sample\" on the tabs' line, by their gap; the rows' cells under their heads");
        namespace pv3 = coolsynth::parameters::v3;
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();

        // the sound's browser on Sounds: the tabs' gap, the search after the tabs, a row's play button and first star
        open(panel);
        const int tabsGap = onBoard(panel, map.find("browser.tab.mine")).getX() - onBoard(panel, map.find("browser.tab.sounds")).getRight();
        const int searchAfterTabs = onBoard(panel, map.find("browser.search")).getX() - onBoard(panel, map.find("browser.tab.samples")).getRight();
        const auto soundsPlay = onBoard(panel, map.find(rowName(0) + ".play"));
        const auto soundsStar = onBoard(panel, map.find(rowName(0) + ".star.1"));
        float soundsName = -1.0f; // the Samples tab has two filter columns, so its table starts further left
        for (const auto& [word, x] : browser.headColumns())
            if (word == "Name")
                soundsName = x;
        browser.hide();

        // A G1 made a Sample card, the browser opened from it
        synth.setCurrentProgram(presetIndex("Supersaw"));
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(
                synth.getValueTreeState().getParameter(pv3::typeParameterId({ pv3::Part::a, pv3::SlotKind::generator, 1 }))))
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
        panel.frameNow();
        browser.showForCard(0, 1);
        panel.frameNow();
        expect(browser.showing() && browser.tab() == Tab::samples, "the browser on Samples, the card's");
        auto* forSpot = map.find("browser.for");
        expect(forSpot != nullptr && forSpot->isVisible(), "For A G1 Sample named and shown");
        if (forSpot == nullptr)
        {
            browser.hide();
            return;
        }
        const auto tab = onBoard(panel, map.find("browser.tab.samples"));
        const auto forAt = onBoard(panel, forSpot);
        const auto search = onBoard(panel, map.find("browser.search"));
        logMessage("For A G1 Sample: " + forAt.toString() + "; the Samples tab " + tab.toString() + ", the search " + search.toString()
                   + "; offsets: top " + juce::String(forAt.getY() - tab.getY()) + ", middle " + juce::String(forAt.getCentreY() - tab.getCentreY())
                   + ", after the tab " + juce::String(forAt.getX() - tab.getRight()) + " (the tabs' gap " + juce::String(tabsGap) + "), the search after it "
                   + juce::String(search.getX() - forAt.getRight()) + " (after the tabs " + juce::String(searchAfterTabs) + ")");
        expectEquals(forAt.getY(), tab.getY(), "on the tabs' line");
        expectEquals(forAt.getHeight(), tab.getHeight(), "the caps' height");
        expectEquals(forAt.getX() - tab.getRight(), tabsGap, "after the tabs by their own gap");
        expectEquals(search.getX() - forAt.getRight(), searchAfterTabs, "the search after it as after the tabs in the sound's browser");
        expectEquals(search.getCentreY(), tab.getCentreY(), "the search's well on the same middle");
        expect(map.find("browser.intoA") == nullptr && map.find("browser.intoB") == nullptr && map.find("browser.intoWhole") == nullptr, "no Load into from a card");

        // the table's heads, and a row's cells under them
        juce::StringArray said;
        float what = -1.0f, style = -1.0f, family = -1.0f, rating = -1.0f;
        for (const auto& [word, x] : browser.headColumns())
        {
            said.add(word + " " + juce::String(x, 1));
            if (word == "Name")
                what = x;
            else if (word == "Style")
                style = x;
            else if (word == "Family")
                family = x;
            else if (word == "Rating")
                rating = x;
        }
        logMessage("the Samples table's heads: " + said.joinIntoString(", "));
        expectEquals(said.size(), 4, "Name, Style, Family, Rating: " + said.joinIntoString(", "));
        expect(what < style && style < family && family < rating, "in the drawing's order");
        expectEquals(family - style, 120.0f, "Style 110 wide and the cells' gap of 10 (questions-10.html)");
        expectEquals(rating - family, 140.0f, "Family 130 wide and the gap");
        const auto play = onBoard(panel, map.find(rowName(0) + ".play"));
        const auto star = onBoard(panel, map.find(rowName(0) + ".star.1"));
        logMessage("a sample's row: play " + play.toString() + " (Sounds " + soundsPlay.toString() + "), first star " + star.toString() + " (Sounds "
                   + soundsStar.toString() + "), Rating at " + juce::String(rating, 1) + ": offset " + juce::String(static_cast<float>(star.getX()) - rating, 1));
        expectEquals(star.getX(), juce::roundToInt(rating), "a row's first star under Rating");
        expectEquals(star.getX(), soundsStar.getX(), "Rating where the Sounds tab has it");
        logMessage("the play button before NAME: " + juce::String(what - static_cast<float>(play.getX()), 1) + " (Sounds "
                   + juce::String(soundsName - static_cast<float>(soundsPlay.getX()), 1) + ")");
        expectWithinAbsoluteError(what - static_cast<float>(play.getX()), soundsName - static_cast<float>(soundsPlay.getX()), 0.5f,
                                  "the play button as far before the name as on the Sounds tab");
        expect(static_cast<float>(play.getRight()) < what, "the name after the play button");

        // Source's three and Family's rows on the table's row lines
        const auto offsets = [&](const juce::String& prefix, const juce::StringArray& words)
        {
            juce::StringArray offs;
            for (int i = 0; i < words.size() && i < browser.rowsInView(); ++i)
            {
                auto* f = map.find(prefix + words[i]);
                auto* t = map.find(rowName(i));
                expect(f != nullptr && t != nullptr, prefix + words[i] + " named");
                if (f == nullptr || t == nullptr)
                    continue;
                const int off = onBoard(panel, f).getY() - onBoard(panel, t).getY();
                offs.add(juce::String(off));
                expectEquals(off, 0, prefix + words[i] + " on the table's row " + juce::String(i + 1) + "'s line");
                expectEquals(f->getHeight(), t->getHeight(), "a filter row as tall as a table row");
            }
            logMessage(prefix + "*: the offsets from the table's rows " + offs.joinIntoString(" "));
        };
        offsets("browser.source.", coolsynth::samples::sources);
        juce::StringArray familyRows { "All families" };
        familyRows.addArray(coolsynth::samples::familyOrder);
        offsets("browser.family.", familyRows);

        browser.hide();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    BROWSER_TEST_APART void picks(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("A click on a row loads it at once into the Into layer, one undo step; the browser stays (D389, D415)");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        auto& model = synth.getInterfaceModel();
        const int total = coolsynth::presets::getFactorySoundCount(); // the places kept for sounds that left (D590) are in no list
        open(panel);
        expectEquals(browser.listSize(), total, "every factory sound on Sounds");
        expect(browser.namesShown().contains("Supersaw"), "the loaded sound's row in view: " + browser.namesShown().joinIntoString(", "));
        const int slot = otherRow(browser, "Supersaw");
        const auto what = browser.namesShown()[slot];
        if (auto* row = map.find(rowName(slot)))
            expectEquals(row->getHelpText(), what + dot + "click: load" + dot + "double-click: load and close" + dot + "right-click: menu", "WP11's hint");
        expect(panel.clickForMcp(rowName(slot)).startsWith("Clicked"));
        panel.frameNow();
        expectEquals(synth.layerSound(0).name, what, "loaded into layer A");
        expect(browser.showing(), "the browser stays open");
        expect(browser.says().contains("> " + what), "the cursor on its row: " + browser.says());
        expect(synth.undo(), "one undo step");
        panel.frameNow();

        beginTest("Load into B: a sound of one layer loads into layer B; Clear layer follows Load into (WP14)");
        expect(panel.clickForMcp("browser.intoB").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(model.loadTarget(), 1);
        if (auto* clear = map.find("browser.clear"))
            expectEquals(clear->getHelpText(), "Clear layer B" + dot + "click");
        expect(panel.clickForMcp(rowName(slot)).startsWith("Clicked"));
        expectEquals(synth.layerSound(1).name, what, "loaded into layer B");
        expect(synth.undo());
        expect(panel.clickForMcp("browser.intoWhole").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(model.loadTarget(), -1);

        beginTest("The filters: each Room, Kind and Made with row leaves its sounds; its \"All\" row all of them");
        const auto countWhere = [&](const std::function<bool(int)>& passes)
        {
            int n = 0;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (! coolsynth::presets::getFactoryPreset(i).retired && passes(i))
                    ++n;
            return n;
        };
        juce::StringArray said;
        for (const auto& r : bankRooms())
        {
            expect(panel.clickForMcp("browser.room." + r).startsWith("Clicked"), r);
            expectEquals(browser.listSize(), countWhere([&](int i) { return coolsynth::presets::getFactoryPreset(i).category == r; }), "Room: " + r);
            said.add(r + " " + juce::String(browser.listSize()));
        }
        expect(panel.clickForMcp("browser.room.All rooms").startsWith("Clicked"));
        expectEquals(browser.listSize(), total);
        for (const auto& k : coolsynth::presets::soundKinds())
        {
            expect(panel.clickForMcp("browser.kind." + k).startsWith("Clicked"), k);
            expectEquals(browser.listSize(), countWhere([&](int i) { return coolsynth::presets::getFactoryPreset(i).kind == k; }), "Kind: " + k);
            said.add(k + " " + juce::String(browser.listSize()));
        }
        expect(panel.clickForMcp("browser.kind.All kinds").startsWith("Clicked"));
        expectEquals(browser.listSize(), total);
        for (const char* engine : { "VA", "FM", "WT", "Sample", "Grain", "Physical", "Chip", "Noise", "Filter" })
        {
            const juce::String e(engine);
            expect(panel.clickForMcp("browser.madeWith." + e).startsWith("Clicked"), e);
            expectEquals(browser.listSize(), countWhere([&](int i) { return coolsynth::ui::enginePills(i).contains(e); }), "Made with: " + e);
            said.add(e + " " + juce::String(browser.listSize()));
        }
        expect(panel.clickForMcp("browser.madeWith.Anything").startsWith("Clicked"));
        expectEquals(browser.listSize(), total);
        logMessage("the filters' counts: " + said.joinIntoString(", "));
        if (auto* chosen = map.find("browser.madeWith.Anything"))
            expectEquals(chosen->getHelpText(), "Anything" + dot + "click: clear filter", "WP11's hint");

        beginTest("A filter keeps the loaded sound's row in view; filters add up; the search narrows Sounds to the factory's names");
        const auto& saw = coolsynth::presets::getFactoryPreset(presetIndex("Supersaw"));
        browser.chooseFilter(1, saw.kind);
        expect(browser.namesShown().contains("Supersaw"), "Supersaw in view under its kind");
        browser.chooseFilter(0, saw.category);
        expectEquals(browser.listSize(), countWhere([&](int i)
        {
            const auto& p = coolsynth::presets::getFactoryPreset(i);
            return p.kind == saw.kind && p.category == saw.category;
        }), "its room and its kind");
        browser.chooseFilter(0, {});
        browser.chooseFilter(1, {});
        browser.typeSearch("pad");
        expectEquals(browser.listSize(), countWhere([](int i) { return coolsynth::presets::getFactoryPreset(i).name.containsIgnoreCase("pad"); }),
                     "the names with \"pad\"");
        for (const auto& n : browser.namesShown())
            expect(n.containsIgnoreCase("pad"), n);
        expect(browser.says().contains("searched for \"pad\""), browser.says().upToFirstOccurrenceOf("\n", false, false));
        browser.typeSearch({});
        expectEquals(browser.listSize(), total);
        browser.hide();
    }

    BROWSER_TEST_APART void keys(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Keys (D415, D429): up and down load the row above or below; Ctrl+F the search; Ctrl+Z reaches the editor, nothing else does");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        auto& menu = board.menu();
        auto& editor = static_cast<juce::Component&>(panel);
        const int saw = presetIndex("Supersaw");
        synth.setCurrentProgram(saw);
        open(panel);
        expect(saw + 1 < coolsynth::presets::getFactoryPresetCount(), "a sound after Supersaw");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::downKey)), "Down");
        expectEquals(synth.layerSound(0).program, saw + 1, "Down loads the row below");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::upKey)), "Up");
        expectEquals(synth.layerSound(0).program, saw, "Up loads the row above");
        expect(editor.keyPressed(juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0)), "Ctrl+F reaches the browser's search");
        expect(! editor.keyPressed(juce::KeyPress('a')), "the closed list's keys never: a letter is not the panel's");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::downKey)));
        expect(editor.keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)), "Ctrl+Z");
        expectEquals(synth.layerSound(0).program, saw, "Ctrl+Z took the load back");
        expect(browser.showing(), "and the browser stays");

        beginTest("Enter and Escape close it; a double-click loads and closes; a click on the dimmed panel closes, one on the plate does not");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::returnKey)) && ! browser.showing(), "Enter closes, the cursor's sound loaded");
        expectEquals(synth.layerSound(0).program, saw);
        open(panel);
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! browser.showing(), "Escape closes");
        open(panel);
        const int slot = otherRow(browser, "Supersaw");
        const auto what = browser.namesShown()[slot];
        if (auto* row = map.find(rowName(slot)))
        {
            row->mouseDoubleClick(mouseAt(*row, { 200.0f, 14.0f }, {}, 2));
            expect(! browser.showing(), "a double-click closes");
            expectEquals(synth.layerSound(0).name, what, "and loads");
            expect(synth.undo());
            synth.setCurrentProgram(saw);
        }
        open(panel);
        const auto inside = browser.plateArea().getCentre() - browser.getPosition().toFloat();
        browser.mouseDown(mouseAt(browser, inside, {}));
        expect(browser.showing(), "a click on the plate leaves it open");
        browser.mouseDown(mouseAt(browser, { 4.0f, 4.0f }, {}));
        expect(! browser.showing(), "a click on the dimmed panel closes it (D425)");

        beginTest("A right-click on a row opens the list's row menu without Back, 16 after the name, on the row's middle (D415)");
        open(panel);
        auto* row = map.find(rowName(slot));
        expect(row != nullptr);
        if (row == nullptr)
            return;
        row->mouseDown(mouseAt(*row, { 200.0f, 14.0f }, juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier)));
        expect(menu.showing(), "open");
        expectEquals(menu.spec().head, what, "the sound's name as its head");
        juce::StringArray texts;
        for (const auto& r : menu.rows())
            if (r.text.isNotEmpty())
                texts.add(r.text + (r.enabled ? "" : " (dim)"));
        expectEquals(texts.joinIntoString("|"), "Load into layer A|Load into layer B|Rename" + dots + " (dim)|Kind (dim)|Delete" + dots + " (dim)|Show in folder (dim)",
                     "a factory sound of one layer: no Back, Rename, Kind (0.22.0), Delete and Show in folder dim");
        const auto rowAt = onBoard(panel, row);
        const float nameEnd = 12.0f + 14.0f + 10.0f + 26.0f + 10.0f + coolsynth::panel::widthOf(coolsynth::panel::type::item(), what);
        const auto plate = menu.plateArea();
        const float middle = std::round(static_cast<float>(rowAt.getY()) + 14.0f);
        const bool upward = middle + plate.getHeight() > static_cast<float>(board.getHeight()) - 8.0f;
        logMessage("the browser's row menu: the row " + rowAt.toString() + ", the name ending at " + juce::String(nameEnd, 1) + ", the plate " + plate.toString());
        expectWithinAbsoluteError(plate.getX(), std::round(static_cast<float>(rowAt.getX()) + nameEnd + 16.0f), 1.0f, "16 after the name");
        expectWithinAbsoluteError(upward ? plate.getBottom() : plate.getY(), middle, 1.0f, "on the row's middle");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! menu.showing() && browser.showing(), "Escape closes the menu first");
        browser.hide();
    }

    /** The sound in work as a preview must give it back. */
    struct Work
    {
        juce::String name, a, b, undoLabel, recallName, kind;
        bool dirty = false, canUndo = false, recall = false, keptMacros = false;
        unsigned parts = 0;
        float heldB = 0.0f, p1 = 0.0f, five = 0.0f;
    };

    static Work workOf(SynthAudioProcessor& synth)
    {
        Work w;
        w.name = synth.getPatchName();
        w.a = synth.layerSound(0).name;
        w.b = synth.layerSound(1).name;
        w.undoLabel = synth.getUndoLabel();
        w.recallName = synth.editRecallName();
        w.kind = synth.soundKind();
        w.dirty = synth.isPatchDirty();
        w.canUndo = synth.canUndo();
        w.recall = synth.hasEditRecall();
        w.keptMacros = synth.lastLoadKeptMacros();
        w.parts = synth.editedParts();
        w.heldB = synth.heldMacro(1, 0);
        w.p1 = valueOf(synth, "pA.g1.p1");
        w.five = valueOf(synth, coolsynth::parameters::v3::macroParameterId(5));
        return w;
    }

    void sameWork(const Work& before, SynthAudioProcessor& synth, const juce::String& when)
    {
        const auto now = workOf(synth);
        expectEquals(now.name, before.name, when + ": the name");
        expectEquals(now.a, before.a, when + ": layer A's sound");
        expectEquals(now.b, before.b, when + ": layer B's sound");
        expect(now.dirty == before.dirty && now.parts == before.parts, when + ": \"(edited)\" per layer, " + juce::String(static_cast<int>(now.parts)));
        expect(now.canUndo == before.canUndo, when + ": the undo steps");
        expectEquals(now.undoLabel, before.undoLabel, when + ": the undo step's label");
        expect(now.recall == before.recall, when + ": the kept edit");
        expectEquals(now.recallName, before.recallName, when + ": the kept edit's name");
        expectEquals(now.kind, before.kind, when + ": the kind");
        expect(now.keptMacros == before.keptMacros, when + ": the last load kept layer A's macros");
        expect((std::isnan(now.heldB) && std::isnan(before.heldB)) || std::abs(now.heldB - before.heldB) < 1.0e-4f, when + ": B's held macro");
        expectWithinAbsoluteError(now.p1, before.p1, 1.0e-4f, when + ": layer A's edit");
        expectWithinAbsoluteError(now.five, before.five, 1.0e-4f, when + ": knob 5");
    }

    BROWSER_TEST_APART void previews(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace sv3 = coolsynth::synth::v3;
        namespace pv = coolsynth::parameters::v3;
        beginTest("The preview (D390, D415): a row's play button loads it with its kind's phrase; leaving the row gives the sound in work back whole");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        auto& model = synth.getInterfaceModel();
        const int saw = presetIndex("Supersaw"), keysSound = presetIndex("Cassette Keys"), bass = presetIndex("Moog Bass");
        expect(keysSound >= 0 && bass >= 0, "Cassette Keys and Moog Bass");
        // a sound in work with everything a preview must keep: an edit kept for Undo, layer A reading macro 5, Moog Bass in
        // B holding its own macros (D390), layer A edited after
        synth.setCurrentProgram(saw);
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        model.loadSoundInto(keysSound, 0);
        expect(synth.getModRoutings().add(0, static_cast<int>(sv3::macroSource(4)), "pA.g1.p1", 0.3f) >= 0, "layer A reads macro 5");
        gestured(synth, pv::macroParameterId(5), 0.6f);
        model.loadSoundInto(bass, 1);
        expect(synth.lastLoadKeptMacros() && ! std::isnan(synth.heldMacro(1, 0)), "B holds its own macros");
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        model.setLoadLayer(0);
        panel.frameNow();
        const auto before = workOf(synth);
        expect(before.dirty && before.recall && before.canUndo, "edited, an edit kept, undo steps");
        logMessage("the sound in work: " + before.name + ", parts " + juce::String(static_cast<int>(before.parts)) + ", undo \"" + before.undoLabel
                   + "\", the kept edit \"" + before.recallName + "\"");

        board.openFullBrowser();
        browser.chooseTab(Tab::sounds);
        panel.frameNow();
        const int first = otherRow(browser, before.a);
        const auto firstName = browser.namesShown()[first];
        expect(panel.clickForMcp(rowName(first) + ".play").startsWith("Clicked"));
        panel.frameNow();
        expect(browser.previewSound() == presetIndex(firstName), "in for an audition");
        expect(synth.previewKeeps() && synth.phrasePlaying(), "the sound in work kept, the phrase playing");
        expectEquals(synth.layerSound(0).name, firstName, "into the Into layer");
        expect(browser.says().contains("(auditioning"), "read_screen says it");
        // WP14: the audition leaves every name and mark on the sound loaded
        expectEquals(synth.nameInWork(), before.name, "the top bar's name stays");
        expect(browser.says().contains("loaded into layer A: " + before.a), "the foot stays: " + browser.says());
        expect(browser.layerLineText(0).startsWith("A  " + before.a), "the head stays: " + browser.layerLineText(0));
        if (auto* play = map.find(rowName(first) + ".play"))
            expectEquals(play->getHelpText(), "Preview: " + firstName + dot + "click: stop", "lit: a click stops");
        // previews in a row keep the first sound in work
        int second = first + 1;
        while (second < browser.rowsInView() && (browser.namesShown()[second] == before.a || SynthAudioProcessor::isCombination(presetIndex(browser.namesShown()[second]))))
            ++second;
        expect(second < browser.rowsInView(), "a second row");
        expect(panel.clickForMcp(rowName(second) + ".play").startsWith("Clicked"));
        panel.frameNow();
        expect(browser.previewSound() == presetIndex(browser.namesShown()[second]), "the second row's sound");
        browser.pointTo(map.find(rowName(second) + ".star.2"));
        expect(browser.previewSound() >= 0, "the pointer on its own row's star: the preview goes on");
        browser.pointTo(map.find("browser.search"));
        panel.frameNow();
        expect(browser.previewSound() >= 0 && synth.previewKeeps(), "the pointer left the row: the audition goes on (WP14)");
        expect(panel.clickForMcp(rowName(second) + ".play").startsWith("Clicked"));
        panel.frameNow();
        expect(browser.previewSound() < 0 && ! synth.previewKeeps() && ! synth.phrasePlaying(), "a second play on its row ends it");
        sameWork(before, synth, "a second play");

        beginTest("The audition ends the same way on Escape (the browser stays), Close and a click on the dimmed panel");
        for (int way = 0; way < 3; ++way)
        {
            if (! browser.showing())
                board.openFullBrowser();
            panel.frameNow();
            expect(panel.clickForMcp(rowName(first) + ".play").startsWith("Clicked"));
            expect(browser.previewSound() >= 0);
            if (way == 0)
                expect(static_cast<juce::Component&>(panel).keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
            else if (way == 1)
                expect(panel.clickForMcp("browser.close").startsWith("Clicked"));
            else
                browser.mouseDown(mouseAt(browser, { 4.0f, 4.0f }, {}));
            panel.frameNow();
            expect(browser.showing() == (way == 0) && ! synth.previewKeeps(), "Escape ends the audition first, then closes");
            sameWork(before, synth, way == 0 ? "Escape" : way == 1 ? "Close" : "a click on the dimmed panel");
            if (way == 0)
            {
                expect(static_cast<juce::Component&>(panel).keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
                expect(! browser.showing(), "a second Escape closes");
            }
        }

        beginTest("Revert after a preview loads the sound as loaded: the record of loads came back with it (D430)");
        expect(synth.revertToLoaded(), "Revert");
        expectEquals(synth.layerSound(0).name, juce::String("Cassette Keys"));
        expectEquals(synth.layerSound(1).name, juce::String("Moog Bass"));
        expect(! synth.isPatchDirty());
        expect(synth.undo(), "Revert is one undo step");
        panel.frameNow();
        expectEquals(synth.layerSound(0).name, before.a, "Revert undone: layer A's sound");
        expectEquals(synth.layerSound(1).name, before.b, "and layer B's");
        expectWithinAbsoluteError(valueOf(synth, "pA.g1.p1"), before.p1, 1.0e-4f, "and layer A's edit");

        beginTest("Enter during a preview keeps the previewed sound, loaded as a pick: the edit kept for Undo, one undo step");
        board.openFullBrowser();
        panel.frameNow();
        expect(panel.clickForMcp(rowName(first) + ".play").startsWith("Clicked"));
        expect(static_cast<juce::Component&>(panel).keyPressed(juce::KeyPress(juce::KeyPress::returnKey)));
        expect(! browser.showing() && ! synth.previewKeeps());
        expectEquals(synth.layerSound(0).name, firstName, "the previewed sound kept");
        expect(synth.hasEditRecall() && synth.editRecallName() == before.name, "the edit kept for Undo: " + synth.editRecallName());
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(synth.layerSound(0).name, before.a, "undone: layer A's sound back");

        beginTest("The loaded sound's play button plays its phrase alone; a click on the lit button stops it; the foot's too");
        board.openFullBrowser();
        panel.frameNow();
        const auto playing = workOf(synth);
        const int loadedSlot = browser.namesShown().indexOf(synth.layerSound(0).name);
        expect(loadedSlot >= 0, "the loaded sound's row in view");
        if (loadedSlot >= 0)
        {
            expect(panel.clickForMcp(rowName(loadedSlot) + ".play").startsWith("Clicked"));
            panel.frameNow();
            expect(synth.phrasePlaying() && browser.previewSound() < 0 && ! synth.previewKeeps(), "the phrase alone, nothing kept");
            expect(panel.clickForMcp(rowName(loadedSlot) + ".play").startsWith("Clicked"));
            expect(! synth.phrasePlaying(), "stopped");
        }
        expect(panel.clickForMcp("browser.foot.stop").startsWith("Clicked"));
        panel.frameNow();
        expect(synth.phrasePlaying(), "the foot's button plays the loaded sound's phrase");
        if (auto* stop = map.find("browser.foot.stop"))
            expectEquals(stop->getHelpText(), "Preview: " + synth.layerSound(0).name + dot + "click: stop");
        expect(panel.clickForMcp("browser.foot.stop").startsWith("Clicked"));
        expect(! synth.phrasePlaying(), "and stops it");
        sameWork(playing, synth, "phrases alone load nothing");
        browser.hide();
        synth.setCurrentProgram(saw);
        panel.frameNow();
    }

    BROWSER_TEST_APART void rated(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Stars (D412, D415): a click on a row's star sets that many, on the stars it has clears them; the foot's rate the loaded sound");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        const int saw = presetIndex("Supersaw");
        synth.setCurrentProgram(saw);
        open(panel);
        const int slot = otherRow(browser, "Supersaw");
        const auto what = browser.namesShown()[slot];
        const auto key = Ratings::factoryKey(coolsynth::presets::getFactoryPreset(presetIndex(what)).category, what);
        expectEquals(Ratings::stars(key), 0, "no rating yet");
        expect(panel.clickForMcp(rowName(slot) + ".star.4").startsWith("Clicked"));
        expectEquals(Ratings::stars(key), 4);
        if (auto* star = map.find(rowName(slot) + ".star.4"))
            expectEquals(star->getHelpText(), what + dot + "Rating: 4 stars" + dot + "click: clear", "WP11's hint");
        expect(panel.clickForMcp(rowName(slot) + ".star.2").startsWith("Clicked"));
        expectEquals(Ratings::stars(key), 2, "another star: that many");
        expect(panel.clickForMcp(rowName(slot) + ".star.2").startsWith("Clicked"));
        expectEquals(Ratings::stars(key), 0, "the stars it has: cleared");
        expectEquals(synth.getPatchName(), juce::String("Supersaw"), "a star loads nothing");
        const auto sawKey = Ratings::factoryKey(coolsynth::presets::getFactoryPreset(saw).category, "Supersaw");
        expect(panel.clickForMcp("browser.foot.star.5").startsWith("Clicked"));
        expectEquals(Ratings::stars(sawKey), 5, "the foot's stars rate the loaded sound");
        expect(browser.says().contains("loaded into layer A: Supersaw, Rating: 5 stars"), browser.says());
        expect(panel.clickForMcp("browser.foot.star.5").startsWith("Clicked"));
        expectEquals(Ratings::stars(sawKey), 0);
        expect(Ratings::file().existsAsFile(), "kept in the test's own file");

        beginTest("Clear layer empties the Load into layer, on Whole B while B plays; Undo shows only while an edit is kept and takes it back (D225, D417, WP14)");
        expect((map.find("browser.undo") != nullptr) == synth.hasEditRecall(), "Undo named exactly while an edit is kept");
        if (auto* clear = map.find("browser.clear"))
            expect(clear->getHelpText().startsWith("Clear layer B"), "on Whole, Supersaw filling B: " + clear->getHelpText());
        expect(panel.clickForMcp("browser.intoA").startsWith("Clicked"));
        expect(panel.clickForMcp("browser.clear").startsWith("Clicked"));
        panel.frameNow();
        expect(synth.layerSound(0).name.isEmpty(), "layer A empty");
        expect(browser.says().contains("loaded into layer A: nothing"), browser.says());
        expect(panel.clickForMcp("browser.intoWhole").startsWith("Clicked"));
        synth.setCurrentProgram(saw);
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        const float edited = valueOf(synth, "pA.g1.p1");
        expect(panel.clickForMcp(rowName(slot)).startsWith("Clicked"));
        panel.frameNow();
        auto* undo = map.find("browser.undo");
        expect(undo != nullptr && undo->isVisible(), "Undo while the edit is kept");
        if (undo != nullptr)
            expectEquals(undo->getHelpText(), "Undo: back to Supersaw (edited)" + dot + "click", "WP11's words");
        expect(panel.clickForMcp("browser.undo").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(synth.getPatchName(), juce::String("Supersaw"));
        expect(synth.isPatchDirty(), "the edit back");
        expectWithinAbsoluteError(valueOf(synth, "pA.g1.p1"), edited, 1.0e-4f);
        expect(map.find("browser.undo") == nullptr, "nothing kept now: Undo gone");
        browser.hide();
        synth.setCurrentProgram(saw);
        panel.frameNow();
    }

    BROWSER_TEST_APART void mine(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("My sounds (D415): its own list, no Room column, its own search; Sounds' search the factory's alone");
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        auto& box = board.smallBox();
        auto& menu = board.menu();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        synth.getInterfaceModel().clearLayer(1);
        expect(synth.saveMySound("Browse A", false) == SynthAudioProcessor::SaveResult::saved);
        // the other one not the same values: a load that changes no value leaves no undo step (ParameterUndoHistory
        // keeps only a change), as in chunk 6's test
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        expect(synth.saveMySound("Browse B", false) == SynthAudioProcessor::SaveResult::saved);
        open(panel);
        browser.typeSearch("Browse");
        expectEquals(browser.listSize(), 0, "Sounds searches the factory bank only (the lead's answer)");
        browser.typeSearch({});
        browser.chooseTab(Tab::mine);
        panel.frameNow();
        expect(map.find("browser.room.All rooms") == nullptr, "no Room column on My sounds");
        expectEquals(browser.namesShown().joinIntoString("|"), juce::String("Browse A|Browse B"));
        browser.typeSearch("browse");
        expectEquals(browser.listSize(), 2, "both, whatever the case");
        browser.typeSearch("Browse A");
        expectEquals(browser.listSize(), 1);
        browser.typeSearch("Supersaw");
        expectEquals(browser.listSize(), 0, "My sounds searches its own");
        browser.typeSearch({});

        beginTest("My sounds' row menu: every row applies; Rename opens under its row, 13 before the name, 4 below; a rename keeps the stars");
        const juce::String opener = "browser.row.1.menu";
        expect(panel.clickForMcp(opener).startsWith("Clicked"));
        expect(menu.showing());
        juce::StringArray texts;
        for (const auto& r : menu.rows())
            if (r.text.isNotEmpty())
                texts.add(r.text + (r.enabled ? "" : " (dim)"));
        expectEquals(texts.joinIntoString("|"), "Load into layer A|Load into layer B|Rename" + dots + "|Kind|Delete" + dots + "|Show in folder", "no Back (D415); Kind (0.22.0)");
        expect(Ratings::setStars(Ratings::mineKey("Browse A"), 3));
        expect(panel.clickForMcp(opener + ".Rename" + dots).startsWith("Clicked"));
        expect(box.showing() && box.mode() == Mode::rename, "the Rename box");
        const auto row = onBoard(panel, map.find("browser.row.1"));
        const auto plate = box.plateArea();
        logMessage("the Rename box under its row: the row " + row.toString() + ", the plate " + plate.toString());
        expectWithinAbsoluteError(plate.getY(), static_cast<float>(row.getBottom()) + 4.0f, 0.5f, "4 below the row");
        expectWithinAbsoluteError(plate.getX(), static_cast<float>(row.getX()) + 12.0f + 14.0f + 10.0f + 26.0f + 10.0f - 13.0f, 0.5f, "13 before the name");
        expect(panel.clickForMcp("rename.field", std::nullopt, "Browse B").startsWith("Clicked"));
        expectEquals(box.warning(), juce::String("Name already in use"));
        expect(panel.clickForMcp("rename.field", std::nullopt, "Browse C").startsWith("Clicked"));
        expect(panel.clickForMcp("rename.Rename").startsWith("Clicked"));
        panel.frameNow();
        browser.lookAgain();
        expect(MySounds::fileFor("Browse C").existsAsFile() && ! MySounds::fileFor("Browse A").existsAsFile(), "renamed");
        expect(browser.namesShown().contains("Browse C"), browser.namesShown().joinIntoString(", "));
        expectEquals(Ratings::stars(Ratings::mineKey("Browse C")), 3, "the stars moved with the name");
        expectEquals(Ratings::stars(Ratings::mineKey("Browse A")), 0);
        expect(synth.renameMySound(MySounds::fileFor("Browse C"), "Browse A", false) == SynthAudioProcessor::SaveResult::saved, "renamed back");
        browser.lookAgain();

        beginTest("My sounds' Delete box in the browser's middle; Load into layer A from the menu");
        expect(panel.clickForMcp(opener).startsWith("Clicked"));
        expect(panel.clickForMcp(opener + ".Delete" + dots).startsWith("Clicked"));
        expect(box.showing() && box.mode() == Mode::remove, "the Delete box");
        logMessage("the Delete box " + box.plateArea().toString() + " in the browser " + browser.plateArea().toString());
        expectWithinAbsoluteError(box.plateArea().getCentreX(), browser.plateArea().getCentreX(), 1.0f, "in the browser's middle");
        expectWithinAbsoluteError(box.plateArea().getCentreY(), browser.plateArea().getCentreY(), 1.0f);
        expect(panel.clickForMcp("delete.Cancel").startsWith("Clicked"));
        expect(MySounds::fileFor("Browse A").existsAsFile(), "Cancel deletes nothing");
        expect(panel.clickForMcp(opener).startsWith("Clicked"));
        expect(panel.clickForMcp(opener + ".Load into layer A").startsWith("Clicked"));
        expect(synth.layerSound(0).mySound == MySounds::fileFor("Browse A"), "Browse A in layer A");
        expect(synth.undo());

        beginTest("My sounds empty: \"No saved sounds yet\" and Show folder, named (never clicked here: it opens a window)");
        const auto empty = folder.getChildFile("Empty");
        MySounds::setFolderForTesting(empty);
        browser.lookAgain();
        panel.frameNow();
        expect(browser.says().contains("No saved sounds yet (Show folder)"), browser.says());
        auto* show = map.find("browser.showFolder");
        expect(show != nullptr && show->isVisible(), "Show folder named and shown");
        if (show != nullptr)
            expectEquals(show->getHelpText(), "Show folder" + dot + "click");
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        browser.lookAgain();
        expect(map.find("browser.showFolder") == nullptr, "two sounds again: no Show folder");
        browser.chooseTab(Tab::sounds);
        browser.hide();
        (void) MySounds::fileFor("Browse A").deleteFile();
        (void) MySounds::fileFor("Browse B").deleteFile();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    BROWSER_TEST_APART void saving(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Save sound (D417, D427): from Preferences, the name selected, the sound's kind; a click beside does nothing; an empty name saves nothing");
        auto& board = panel.board();
        auto& save = board.saveSound();
        auto& menu = board.menu();
        auto& editor = static_cast<juce::Component&>(panel);
        const int saw = presetIndex("Supersaw");
        synth.setCurrentProgram(saw);
        panel.frameNow();
        juce::String said;
        const auto keptNotice = save.actions.notice;
        save.actions.notice = [&said, keptNotice](const juce::String& text)
        {
            said = text;
            if (keptNotice)
                keptNotice(text);
        };
        openSaveSound(panel);
        expect(save.showing(), "Preferences' Save sound opens the box");
        expect(! board.prefs().showing(), "and closes Preferences (Prefs.cpp)");
        expectEquals(save.nameText(), juce::String("Supersaw 2"), "a factory name with a number (K7)");
        expectEquals(save.nameField().getHighlightedRegion().getLength(), juce::String("Supersaw 2").length(), "the name selected");
        const auto sawKind = coolsynth::presets::getFactoryPreset(saw).kind;
        expectEquals(save.kindShown(), sawKind.isEmpty() ? juce::String("No kind") : sawKind, "the sound's kind (D427)");
        save.mouseDown(mouseAt(save, { 2.0f, 2.0f }, {}));
        expect(save.showing(), "a click beside it does nothing (D425)");
        save.typeName({});
        save.pressSave();
        expect(save.showing(), "an empty name: nothing saved, it stays");

        beginTest("Save sound: the Kind menu of the ten kinds, the kind ticked; a name and a kind saved, Enter saves");
        expect(panel.clickForMcp("saveSound.kind").startsWith("Clicked"));
        expect(menu.showing(), "the Kind menu open");
        juce::StringArray texts, ticked;
        for (const auto& r : menu.rows())
        {
            texts.add(r.text);
            if (r.ticked)
                ticked.add(r.text);
        }
        expectEquals(texts.joinIntoString("|"), coolsynth::presets::soundKinds().joinIntoString("|"), "the ten kinds, no \"No kind\" row (D442)");
        expectEquals(ticked.joinIntoString("|"), sawKind, "the kind ticked");
        expect(panel.clickForMcp("saveSound.kind.menu.Pad").startsWith("Clicked"));
        expect(! menu.showing());
        expectEquals(save.kindShown(), juce::String("Pad"));
        expect(panel.clickForMcp("saveSound.kind", std::nullopt, "Lead").startsWith("Clicked"), "a choice by name");
        expectEquals(save.kindShown(), juce::String("Lead"));
        expect(panel.clickForMcp("saveSound.name", std::nullopt, "Saved One").startsWith("Clicked"));
        expect(! save.nameTaken());
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter");
        expect(! save.showing(), "saved, closed");
        const auto file = MySounds::fileFor("Saved One");
        expect(file.existsAsFile(), "saved in My Sounds");
        if (auto xml = juce::parseXML(file))
            expectEquals(xml->getStringAttribute("kind"), juce::String("Lead"), "with its kind");
        expectEquals(synth.getPatchName(), juce::String("Saved One"), "the saved sound plays now");

        beginTest("Save sound: a name in use, \"Name already in use\", Save asks Replace; Cancel and typing go back to the name; Replace moves the old to the Bin");
        openSaveSound(panel);
        expect(save.nameTaken(), "its own name is in use");
        expect(save.says().contains("Name already in use"), save.says());
        save.pressSave();
        expect(save.askingToReplace(), "the Replace step");
        expect(board.map().find("saveSound.replace") != nullptr && board.map().find("saveSound.save") == nullptr, "Replace named in Save's place");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape");
        expect(save.showing() && ! save.askingToReplace(), "Escape in the step: back to the name");
        expect(board.map().find("saveSound.save") != nullptr && board.map().find("saveSound.replace") == nullptr, "Save named again");
        save.pressSave();
        expect(save.askingToReplace());
        expect(panel.clickForMcp("saveSound.name", std::nullopt, "Saved One").startsWith("Clicked"));
        expect(! save.askingToReplace(), "typing leaves the step");
        expect(board.map().find("saveSound.save") != nullptr && board.map().find("saveSound.replace") == nullptr, "and Save is named again");
        save.pressSave();
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter replaces");
        expect(! save.showing() && inBin("Saved One").existsAsFile() && file.existsAsFile(), "the old one in the Bin, the new one saved");
        (void) inBin("Saved One").deleteFile();

        beginTest("Save sound: a Bin that fails keeps the old one and says so; a folder that cannot be written says so; the box stays");
        binWorks = false;
        openSaveSound(panel);
        save.pressSave();
        save.pressSave();
        expect(said.startsWith("Could not move \"Saved One\" to the "), said);
        expect(save.showing() && ! save.askingToReplace() && file.existsAsFile(), "the file kept, back to the name");
        binWorks = true;
        save.hide();
        const auto blocker = folder.getChildFile("blocker");
        expect(blocker.replaceWithText("a file where a folder would be"));
        MySounds::setFolderForTesting(blocker.getChildFile("My Sounds"));
        said = {};
        openSaveSound(panel);
        save.typeName("Cannot Save");
        save.pressSave();
        expect(said.startsWith("Could not save \"Cannot Save\" to "), said);
        expect(save.showing(), "the box stays");
        save.hide();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));

        beginTest("Save sound on a sound with no kind: \"No kind\", saved with none (D442); Close and Escape save nothing");
        synth.setCurrentProgram(saw);
        synth.setSoundKind({});
        openSaveSound(panel);
        expectEquals(save.kindShown(), juce::String("No kind"));
        save.typeName("No Kind Saved");
        save.pressSave();
        expect(! save.showing());
        if (auto xml = juce::parseXML(MySounds::fileFor("No Kind Saved")))
            expect(xml->getStringAttribute("kind").isEmpty(), "saved with no kind");
        else
            expect(false, "No Kind Saved saved");
        openSaveSound(panel);
        save.typeName("Not Saved");
        expect(panel.clickForMcp("saveSound.close").startsWith("Clicked"));
        expect(! save.showing() && ! MySounds::fileFor("Not Saved").existsAsFile(), "Close saves nothing");
        openSaveSound(panel);
        save.typeName("Not Saved");
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
        expect(! save.showing() && ! MySounds::fileFor("Not Saved").existsAsFile(), "Escape saves nothing");
        expect(! board.prefs().showing(), "Preferences stays closed");
        save.actions.notice = keptNotice;
        (void) MySounds::fileFor("Saved One").deleteFile();
        (void) MySounds::fileFor("No Kind Saved").deleteFile();
        synth.setCurrentProgram(saw);
        panel.frameNow();
    }
};

static PanelBrowserPanelTests panelBrowserPanelTests;
