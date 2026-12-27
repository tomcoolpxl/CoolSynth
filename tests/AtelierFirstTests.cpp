// The editing review's bundle 8 (WP15, D469): the Atelier is the first room wherever rooms are listed, the Workshop
// after it, the other rooms in their order; the sound list's rooms, its search and its kinds, the arrow keys over them.
// The host's program numbers of 0.9.0's sounds stay what they were at the v0.9.0 tag (K17), and a new CoolSynth opens
// on the same sound. Group "Interface". The processors live on the heap (MSVC Debug frames); the saved sounds and the
// ratings are the test's own.

#include <algorithm>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"

#if JUCE_MSVC
 #define ATELIER_FIRST_APART __declspec(noinline)
#else
 #define ATELIER_FIRST_APART
#endif

namespace
{
    /** The rooms as the panel lists them now: the Atelier, the Workshop, then the bank's order. */
    const juce::StringArray& shownRooms()
    {
        static const juce::StringArray rooms { "Atelier", "Workshop", "Bedroom", "Arcade", "Outrun", "Observatory", "Greenhouse", "Basement",
                                               "Studio 1982", "Main Stage", "Engine Room", "Clock Tower", "Conservatory", "Museum", "Night Bus" };
        return rooms;
    }

    /** The host's program numbers at the v0.9.0 tag (`git show v0.9.0:resources/presets/`, the files in name order): each
        room's first number and its count. */
    struct RoomAt090
    {
        const char* room;
        int first, count;
    };
    constexpr RoomAt090 programsAt090[] = {
        { "Workshop", 0, 15 },     { "Atelier", 15, 62 },     { "Bedroom", 77, 5 },       { "Arcade", 82, 6 },     { "Outrun", 88, 6 },
        { "Observatory", 94, 8 },  { "Greenhouse", 102, 6 },  { "Basement", 108, 6 },     { "Studio 1982", 114, 8 }, { "Main Stage", 122, 7 },
        { "Engine Room", 129, 7 }, { "Clock Tower", 136, 6 }, { "Conservatory", 142, 40 }, { "Museum", 182, 10 },   { "Night Bus", 192, 17 },
    };

    /** And a sound at each room's edges, by its number at v0.9.0. */
    struct SoundAt090
    {
        int program;
        const char* room;
        const char* name;
    };
    constexpr SoundAt090 soundsAt090[] = {
        { 0, "Workshop", "Basic Saw" },          { 14, "Workshop", "Basic Kit" },      { 15, "Atelier", "Chip Bounce" },
        { 76, "Atelier", "Rolling Tines" },      { 77, "Bedroom", "Vinyl Choir" },     { 122, "Main Stage", "Reese" },
        { 142, "Conservatory", "Steinway Grand" }, { 181, "Conservatory", "Timpani" }, { 208, "Night Bus", "Glitch Pad" },
    };

    int presetNamed(const juce::String& room, const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).category == room && coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** The rooms of a list of rooms' rows: the rows after "Show by kind". */
    juce::StringArray roomsOf(const juce::StringArray& rows)
    {
        juce::StringArray out;
        const int from = rows.indexOf("Show by kind");
        for (int i = from + 1; from >= 0 && i < rows.size(); ++i)
            out.add(rows[i]);
        return out;
    }
}

class AtelierFirstTests final : public juce::UnitTest
{
public:
    AtelierFirstTests() : juce::UnitTest("Editing (WP15 bundle 8): Atelier first", "Interface") {}

    using MySounds = coolsynth::presets::MySounds;
    using Ratings = coolsynth::presets::Ratings;

    ATELIER_FIRST_APART void programNumbers()
    {
        beginTest("The host's program numbers of 0.9.0's sounds are the v0.9.0 tag's (K17): the order shown moves, the numbers do not");
        namespace p = coolsynth::presets;
        expect(p::getFactoryPresetCount() >= 209, "0.9.0's 209 places all there (two keep the kits that left in 0.21.0, D590)");
        expect(p::getFactoryPreset(14).retired && p::getFactoryPreset(121).retired, "Basic Kit's and 808 Kit's places, kept and retired");
        expect(p::getFactoryPreset(135).retired, "Succession 808's place, kept and retired (0.26.0, D607)");
        expectEquals(p::getFactorySoundCount(), p::getFactoryPresetCount() - 3, "every other place a sound");
        for (const auto& r : programsAt090)
            for (int i = r.first; i < r.first + r.count; ++i)
                expectEquals(p::getFactoryPreset(i).category, juce::String(r.room), "program " + juce::String(i) + "'s room");
        for (const auto& s : soundsAt090)
        {
            expectEquals(p::getFactoryPreset(s.program).category + "/" + p::getFactoryPreset(s.program).name, juce::String(s.room) + "/" + s.name,
                         "program " + juce::String(s.program));
        }
        const auto order = p::programOrder090();
        expectEquals(order.size(), 209);
        for (int i = 0; i < order.size(); ++i)
            expectEquals(p::getFactoryPreset(i).category + "/" + p::getFactoryPreset(i).name, order[i], "program " + juce::String(i) + " as ProgramOrder090.inc");

        // the host's own list: the processor's programs, by the same numbers
        auto synth = std::make_unique<SynthAudioProcessor>();
        expectEquals(synth->getNumPrograms(), p::getFactoryPresetCount() + 1, "the factory's, then the own sound's entry (0.9.3)");
        for (const auto& s : soundsAt090)
        {
            const auto nameText = synth->getProgramName(s.program);
            expect(nameText.startsWith(juce::String(s.room) + ": ") && nameText.endsWith(s.name), "the host's program " + juce::String(s.program) + ": " + nameText);
        }
        synth->setCurrentProgram(15);
        expectEquals(synth->getPatchName(), juce::String("Chip Bounce"), "a program change to 15 loads Chip Bounce, as in 0.9.0");
        synth->setCurrentProgram(0);
        expectEquals(synth->getPatchName(), juce::String("Basic Saw"), "and 0 Basic Saw");

        // the order shown: every sound once, the Atelier's first, then the Workshop's, then the rest in number order
        const auto& shown = p::factoryShownOrder();
        expectEquals(static_cast<int>(shown.size()), p::getFactorySoundCount(), "every sound shown once");
        auto sorted = shown;
        std::sort(sorted.begin(), sorted.end());
        expect(std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end() && (sorted.empty() || (sorted.front() == 0 && sorted.back() == p::getFactoryPresetCount() - 1)),
               "a permutation of the numbers");
        expect(std::none_of(shown.begin(), shown.end(), [](int i) { return p::getFactoryPreset(i).retired; }),
               "none of the places kept for the kits that left (0.21.0, D590)");
        juce::StringArray rooms;
        for (int i : shown)
            rooms.addIfNotAlreadyThere(p::getFactoryPreset(i).category);
        expectEquals(rooms.joinIntoString(", "), shownRooms().joinIntoString(", "), "the rooms in the order shown");
        expect(! shown.empty() && shown.front() == 15, "Chip Bounce, the Atelier's first, shown first");
    }

    ATELIER_FIRST_APART void opening()
    {
        beginTest("A new CoolSynth, app or plugin, opens on Atelier's Quill Tines (0.9.5, D474; was Reese, D212); Reese keeps 122 (K17)");
        const int start = SynthAudioProcessor::startSoundIndex();
        expectEquals(start, presetNamed("Atelier", "Quill Tines"), "the start sound's number");
        expectEquals(presetNamed("Main Stage", "Reese"), 122, "Reese's program number unchanged");
        expectEquals(coolsynth::presets::getFactoryPreset(start).name, juce::String("Quill Tines"));
        expectEquals(coolsynth::presets::getFactoryPreset(start).category, juce::String("Atelier"));
        // Home opens on the playing sound's room and row, whatever the rooms' order
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(start);
        auto& model = synth->getInterfaceModel();
        model.openHomeFor(0);
        const auto list = model.browserList();
        expectEquals(list.title, juce::String("ATELIER"), "Home in the Atelier");
        expect(juce::isPositiveAndBelow(list.used, list.rows.size()) && list.rows[list.used] == "Quill Tines", "on Quill Tines");
    }

    ATELIER_FIRST_APART void soundList()
    {
        beginTest("The sound list: the Atelier the first room, the Workshop second; the arrow keys go down them in that order");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Main Stage", "Reese"));
        auto& model = synth->getInterfaceModel();
        model.openHomeFor(0);
        model.browserBack();
        auto list = model.browserList();
        expectEquals(list.title, juce::String("CATEGORIES"));
        expectEquals(roomsOf(list.rows).joinIntoString(", "), shownRooms().joinIntoString(", "), "the rooms' rows");
        expect(! model.categories().empty() && model.categories().front().name == "Atelier" && ! model.categories().front().presets.empty()
                   && model.categories().front().presets.front() == 15,
               "the first room the Atelier, from Chip Bounce");

        // the arrow keys from the top: Clear layer, Show by kind, the Atelier, the Workshop
        expect(! synth->hasEditRecall());
        model.cursorBrowser(-100);
        model.cursorBrowser(2);
        list = model.browserList();
        expectEquals(list.rows[list.cursor], juce::String("Atelier"), "two down from the top: the Atelier");
        model.cursorBrowser(1);
        list = model.browserList();
        expectEquals(list.rows[list.cursor], juce::String("Workshop"), "one more: the Workshop");
        model.cursorBrowser(1);
        list = model.browserList();
        expectEquals(list.rows[list.cursor], juce::String("Bedroom"), "then the Bedroom, as before");
        expectEquals(synth->getPatchName(), juce::String("Reese"), "moving over the rooms loads nothing");
        model.cursorBrowser(-2);
        model.pressBrowser();
        list = model.browserList();
        expectEquals(list.title, juce::String("ATELIER"), "Enter opens the Atelier");
        expect(list.rows.size() > 1 && list.rows[1] == "Chip Bounce", "its first sound");

        beginTest("The sound list: a room's sounds and the top bar's arrows as before; a search and the kinds list the Atelier's sounds first");
        synth->setCurrentProgram(15);
        model.stepSound(1);
        expectEquals(synth->getPatchName(), juce::String("Pressure Reese"), "the next sound: the Atelier's second");
        model.stepSound(-1);
        model.stepSound(-1);
        expectEquals(synth->getPatchName(), juce::String("Chip Bounce"), "at the room's start the arrows stop (D377)");
        synth->setCurrentProgram(0);
        model.stepSound(-1);
        expectEquals(synth->getPatchName(), juce::String("Basic Saw"), "the Workshop's start: stopped, not the Atelier's last");

        model.setSearch("i");
        list = model.browserList();
        expect(list.rows.size() > 2 && list.rows[1] == "Chip Bounce", "a search lists the Atelier's first: " + list.rows[1]);
        model.setSearch({});

        // by kind: the same kinds, each with the Atelier's sounds before the Workshop's
        model.openHomeFor(0);
        model.browserBack();
        model.cursorBrowser(-100);
        model.cursorBrowser(1);
        model.pressBrowser();
        expect(model.listedByKind(), "Show by kind");
        int kindsChecked = 0;
        for (const auto& kind : model.categories())
        {
            int lastAtelier = -1, firstWorkshop = 1 << 20;
            for (int at = 0; at < static_cast<int>(kind.presets.size()); ++at)
            {
                const auto& room = coolsynth::presets::getFactoryPreset(kind.presets[static_cast<std::size_t>(at)]).category;
                if (room == "Atelier")
                    lastAtelier = at;
                else if (room == "Workshop")
                    firstWorkshop = juce::jmin(firstWorkshop, at);
            }
            if (lastAtelier >= 0 && firstWorkshop < (1 << 20))
            {
                ++kindsChecked;
                expect(lastAtelier < firstWorkshop, kind.name + ": the Atelier's sounds before the Workshop's");
            }
        }
        expect(kindsChecked >= 3, "kinds holding both: " + juce::String(kindsChecked));
        model.cursorBrowser(-100);
        model.cursorBrowser(1);
        model.pressBrowser();
        expect(! model.listedByKind(), "by room again");
    }

    void runTest() override
    {
        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth atelier first test");
        (void) temp.deleteRecursively();
        MySounds::setFolderForTesting(temp.getChildFile("My Sounds"));
        Ratings::setFileForTesting(temp.getChildFile("ratings.json"));
        programNumbers();
        opening();
        soundList();
        Ratings::setFileForTesting({});
        MySounds::setFolderForTesting({});
        (void) temp.deleteRecursively();
    }
};

static AtelierFirstTests atelierFirstTests;
