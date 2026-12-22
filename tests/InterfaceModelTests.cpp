#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <thread>
#include <tuple>
#include <vector>

#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "BuildInfo.h"
#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "plugin/PanelEditor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/TopLayout.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"
#include "synth/EuclideanRhythm.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/SampleLibrary.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Text.h"
#include "synth/v3/UserLibrary.h"

namespace
{
    /** 0.32.0 (D647): Play and Editor one pair, a click on the lit one keeps it; "lid" once hid or showed the Editor,
        so these pictures switch the pair to its other view, as the board's own toggle does. */
    juce::String pairClick(PanelEditor& panel)
    {
        panel.board().toggleLid();
        return "Clicked";
    }

    /** A section of the model, on its slot, as a click on a card puts it there (D406: no pad does); the section already
        open: its next slot. */
    void toSection(coolsynth::ui::InterfaceModel& model, int section)
    {
        const int layer = model.part();
        const int count = static_cast<int>(model.slotsOf(section).size());
        const bool there = model.view() == coolsynth::ui::InterfaceModel::View::section && model.section() == section;
        model.openSlot(layer, section, there ? (model.slotIndex(section) + 1) % count : model.slotIndex(section));
    }

    /** Home, on the layer a controller's knobs are on. */
    void toHome(coolsynth::ui::InterfaceModel& model) { model.openHomeFor(model.part()); }
}

/*
    The V3 interface's logic (docs/interface-v3.md): navigation E, Home as browser and live page,
    the type list with its ‹ Back row, knobs, faders with pickup, the MiniLab's screen. The processor
    lives on the heap (MSVC Debug stack frames, see ProcessorUxTests).
*/
class InterfaceModelTests final : public juce::UnitTest
{
public:
    InterfaceModelTests() : juce::UnitTest("InterfaceModel", "CoolSynth") {}

    void runTest() override
    {
        using coolsynth::ui::InterfaceModel;

        beginTest("Starts in Home on the sound playing; the Sound section opens on G1, with knobs on its first page");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            expect(model->view() == InterfaceModel::View::home, "CoolSynth opens in Home (D186)");
            toSection(*model, 0);
            expect(model->view() == InterfaceModel::View::section);
            expectEquals(model->section(), 0);
            expectEquals(model->currentSlot().code, juce::String("G1"));
            expect(! model->currentSlot().empty);
            expect(model->knob(1).active);
            expectEquals(model->mainTurnRole(), juce::String("Slot"));
            expectEquals(model->mainPressRole(), juce::String("Type"));
        }

        beginTest("The main knob and the lit pad move between slots; other pads open their section");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            toSection(*model, 0); // the Sound section (CoolSynth opens in Home, D186)
            model->turnMain(1);
            expectEquals(model->currentSlot().code, juce::String("G2"));
            model->turnMain(10);
            expectEquals(model->currentSlot().code, juce::String("G3"));
            toSection(*model, 0);
            expectEquals(model->currentSlot().code, juce::String("G1"));
            toSection(*model, 3);
            expectEquals(model->section(), 3);
            expectEquals(model->currentSlot().code, juce::String("I1"));
            expectEquals(static_cast<int>(model->slotsOf(3).size()), 12); // six layer slots (D194) and F1-F6
            expectEquals(static_cast<int>(model->slotsOf(2).size()), 5);
        }

        beginTest("A page chosen stays the slot's page");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            const auto first = model->currentPage().name;
            model->clickPage(1);
            const auto second = model->currentPage().name;
            expect(first != second);
            model->turnMain(1);
            model->turnMain(-1);
            expectEquals(model->currentPage().name, second);
        }

        beginTest("A slot's pages are its card's: the four main knobs first, the rest in rows of four as the unfolded card (WP06, D379)");
        {
            // Before: the Mixer first on every generator (D373), the type's settings in fours, then Mix and Link. Now the
            // card's order from the one table (MainKnobs); the Mixer page is gone.
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            auto raw = [&](const juce::String& id) { return synth->getValueTreeState().getRawParameterValue(id)->load(); };
            auto set = [&](const juce::String& id, float value)
            {
                auto* p = synth->getValueTreeState().getParameter(id);
                p->setValueNotifyingHost(p->convertTo0to1(value));
            };
            set("pA.g1.type", 1.0f); // VA in G1 and G2
            set("pA.g2.type", 1.0f);
            set("pA.g3.type", 0.0f);
            toSection(*model, 0); // the Sound section, on G1
            expectEquals(model->currentSlot().code, juce::String("G1"));
            auto page = model->currentPage();
            expectEquals(page.name, juce::String("Shape"), "named after its first setting");
            expectEquals(page.ids[0], juce::String("pA.g1.p1"));
            // 0.12.0 (WP38, Q4 B): VA's order Shape, Semitone, Fine, Octave, then Level, Pan, Unison, Detune, then the rest
            expectEquals(page.ids[1], juce::String("pA.g1.semi"), "Semitone");
            expectEquals(page.ids[2], juce::String("pA.g1.fine"), "Fine");
            expectEquals(page.ids[3], juce::String("pA.g1.oct"), "Octave");
            expectEquals(model->knob(4).name, juce::String("Octave"));
            const auto second = model->currentSlot().pages[1];
            expectEquals(second.ids[0], juce::String("pA.g1.level"), "Level first on the second page");
            expectEquals(second.ids[1], juce::String("pA.g1.pan"), "then Pan");
            expectEquals(second.ids[2], juce::String("pA.g1.p3"), "then Unison");
            expectEquals(second.ids[3], juce::String("pA.g1.p4"), "then Detune");
            const float before = raw("pA.g1.oct");
            model->turnKnob(4, -5, false);
            expect(raw("pA.g1.oct") < before, "knob 4 turns the octave down");
            // the rest: the type's own others, then Key Track; G1 has no link
            juce::StringArray names;
            for (const auto& p : model->currentSlot().pages)
                names.add(p.name);
            expectEquals(names.joinIntoString(", "), juce::String("Shape, Level, Pulse Width, Sub"));
            const auto last = model->currentSlot().pages.back();
            expectEquals(last.ids[0], juce::String("pA.g1.p8"));
            juce::StringArray all;
            for (const auto& p : model->currentSlot().pages)
                for (const auto& id : p.ids)
                    if (id.isNotEmpty())
                        all.add(id);
            expect(all.contains("pA.g1.key"), "Key Track on a page");
            juce::StringArray once(all);
            once.removeDuplicates(false);
            expectEquals(once.size(), all.size(), "each setting on one page only");
            model->turnMain(1); // G2: its link last
            expectEquals(model->currentSlot().code, juce::String("G2"));
            const auto link = model->currentSlot().pages.back();
            expectEquals(link.ids[2], juce::String("pA.g2.combine"));
            expectEquals(link.ids[3], juce::String("pA.g2.amount"));
            for (const auto& p : model->currentSlot().pages)
                expect(p.name != "Mixer", "no Mixer page");
        }

        beginTest("An envelope's pages: Envelope, Timing, then Times on its own, then Curves (D388)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            for (int part = 0; part < 2; ++part)
            {
                const auto slots = model->slotsOf(2);
                for (int e = 0; e < 3; ++e)
                {
                    const auto& slot = slots[static_cast<std::size_t>(e)];
                    juce::StringArray names;
                    for (const auto& p : slot.pages)
                        names.add(p.name);
                    expectEquals(names.joinIntoString(", "), juce::String("Envelope, Timing, Times, Curves"), slot.code);
                    const auto& times = slot.pages[2];
                    expectEquals(times.ids[0], juce::String(part == 0 ? "pA" : "pB") + ".env" + juce::String(e + 1) + ".times");
                    expect(times.ids[1].isEmpty() && times.ids[2].isEmpty() && times.ids[3].isEmpty(), "Times alone");
                }
                if (part == 0)
                {
                    model->openHomeFor(1); // layer B
                    expectEquals(model->part(), 1);
                }
            }
            // Turned to on a controller: knob 1 is Times, reading as a percentage.
            toSection(*model, 2);
            expectEquals(model->currentSlot().code, juce::String("E1"));
            model->clickPage(2);
            expectEquals(model->currentPage().name, juce::String("Times"));
            expectEquals(model->knob(1).value, juce::String("100 %"));
            model->turnKnob(1, 5, false);
            expect(synth->getValueTreeState().getRawParameterValue(model->currentPage().ids[0])->load() > 1.0f, "knob 1 lengthens it");
        }

        beginTest("Home lists the sounds by room or by kind, and finds them by name (D373)");
        {
            // Every factory sound has one of the ten kinds; a bank file cannot name another.
            const auto& kinds = coolsynth::presets::soundKinds();
            expectEquals(kinds.size(), 10);
            const int count = coolsynth::presets::getFactoryPresetCount();
            for (int i = 0; i < count; ++i)
                expect(kinds.contains(coolsynth::presets::getFactoryPreset(i).kind), coolsynth::presets::getFactoryPreset(i).name);
            expect(! coolsynth::presets::parseBankFile("[X]\nroom = R\nkind = Wobbly\ng1 = VA\n", "t.csbank").errors.isEmpty(),
                   "an unknown kind is refused");

            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            auto press = [&](const juce::String& row)
            {
                const auto l = model->list();
                const int at = l.rows.indexOf(row);
                expect(at >= 0, row);
                model->turnMain(at - l.cursor);
                model->pressMain();
            };
            auto factoryListed = [&]
            {
                int listed = 0;
                for (const auto& group : model->categories())
                    if (group.name != "My Sounds")
                        listed += static_cast<int>(group.presets.size());
                return listed;
            };
            model->back(); // up to the rooms
            expectEquals(model->list().title, juce::String("CATEGORIES"));
            expectEquals(model->list().rows[0], juce::String("Clear layer A"));
            expectEquals(model->list().rows[1], juce::String("Show by kind"), "the switch, above the rooms");
            expect(model->list().rows.contains("Workshop") && ! model->list().rows.contains("Bass"));
            const int listedCount = coolsynth::presets::getFactorySoundCount(); // 0.21.0 (D590): the two kits left the lists
            expectEquals(factoryListed(), listedCount);

            // The switch: the same sounds by what they are, each in one kind.
            model->turnMain(-1000);
            model->turnMain(1);
            expectEquals(model->mainPressRole(), juce::String("Switch"));
            model->pressMain();
            expect(model->listedByKind());
            expectEquals(model->list().title, juce::String("KINDS"));
            expectEquals(model->list().rows[1], juce::String("Show by room"));
            expectEquals(model->list().cursor, 1, "still on the switch");
            expect(model->list().rows.contains("Bass") && model->list().rows.contains("Texture & FX")
                   && ! model->list().rows.contains("Workshop"));
            expectEquals(factoryListed(), listedCount, "every sound in one kind");
            press("Bass"); // a kind opens its sounds, as a room does
            expectEquals(model->list().title, juce::String("BASS"));
            expect(model->list().firstRowIsBack && model->list().rows.contains("Pure Sub") && model->list().rows.contains("Moog Bass"));
            press("Pure Sub");
            expectEquals(synth->layerSound(0).name, juce::String("Pure Sub"));
            model->back();
            press("Show by room");
            expectEquals(model->list().title, juce::String("CATEGORIES"));
            expect(model->list().rows.contains("Workshop"));

            // A search: every sound whose name holds the text, with its room beside it.
            model->setSearch("juno");
            auto found = model->list();
            expectEquals(found.title, juce::String("SEARCH"));
            expect(found.firstRowIsBack && found.rows.contains("Juno Pad"));
            for (int row = 1; row < found.rows.size(); ++row)
                expect(found.rows[row].containsIgnoreCase("juno"), found.rows[row]);
            expectEquals(found.cursor, 1, "on the first sound found");
            expect(found.pills[static_cast<std::size_t>(found.rows.indexOf("Juno Pad"))].contains("Studio 1982"));
            model->pressMain();
            expectEquals(synth->layerSound(0).name, found.rows[1], "a press loads it");
            model->setSearch("bass");
            expect(model->list().rows.size() > 8, "basses from several rooms");
            // Nothing found: only the way back, which ends the search.
            model->setSearch("zzzz");
            expectEquals(model->list().rows.size(), 1);
            expectEquals(model->mainPressRole(), juce::String("Back"));
            model->pressMain();
            expect(model->searchText().isEmpty());
            expectEquals(model->list().title, juce::String("CATEGORIES"));
            // Home pressed ends a search too.
            model->setSearch("pad");
            toSection(*model, 0);
            toHome(*model);
            expect(model->searchText().isEmpty());
        }

        beginTest("Knobs 1-4 change the page's parameters and raise a pop-up");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            toSection(*model, 1); // Shape: P1 is the ladder
            const auto id = model->currentPage().ids[0];
            auto* p = synth->getValueTreeState().getParameter(id);
            expect(p != nullptr);
            const float before = p->getValue();
            const int serial = model->popup().serial;
            model->turnKnob(1, 5, false);
            expectWithinAbsoluteError(p->getValue(), juce::jmin(1.0f, before + 0.05f), 1.0e-4f);
            expect(model->popup().serial > serial);
            expectEquals(model->popup().name, model->knob(1).name);
        }

        beginTest("A shift in semitones steps by whole semitones, a tenth with Shift (D205)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            toSection(*model, 3); // Effects: I1
            auto* type = synth->getValueTreeState().getParameter("pA.i1.type");
            type->setValueNotifyingHost(type->getValueForText("Pitch"));
            const auto id = model->currentPage().ids[0];
            expect(id.endsWith("i1.p1"));
            auto* shift = synth->getValueTreeState().getParameter(id);
            const auto semitones = [&] { return shift->getValue() * 48.0f - 24.0f; };
            shift->setValueNotifyingHost(0.75f); // an octave up
            expectWithinAbsoluteError(semitones(), 12.0f, 1.0e-4f);
            model->turnKnob(1, 1, false);
            expectWithinAbsoluteError(semitones(), 13.0f, 1.0e-4f);
            model->turnKnob(1, -6, false);
            expectWithinAbsoluteError(semitones(), 7.0f, 1.0e-4f);
            model->turnKnob(1, 1, true);
            expectWithinAbsoluteError(semitones(), 7.1f, 1.0e-4f);
            synth->getViewState().lidOpen = true; // a controller's knob 1 on I1's first setting (WP11 bundle 4)
            expectEquals(model->controllerPage().ids[0], id);
            model->turnKnobFromDevice(1, 5, false); // a step every six counts, as a list
            expectWithinAbsoluteError(semitones(), 7.1f, 1.0e-4f);
            model->turnKnobFromDevice(1, 1, false);
            expectWithinAbsoluteError(semitones(), 8.0f, 1.0e-4f); // back on a whole semitone
            model->turnKnob(1, 40, false);
            expectWithinAbsoluteError(semitones(), 24.0f, 1.0e-4f);
        }

        beginTest("Past the instruments the Sample knob lists your files and kits; a press loads one (D207)");
        {
            const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                    .getChildFile("CoolSynthBrowseTests_" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt()));
            auto& library = coolsynth::synth::v3::UserLibrary::instance();
            library.setFolder(folder);
            {
                auto synth = std::make_unique<SynthAudioProcessor>();
                auto model = std::make_unique<InterfaceModel>(*synth);
                toSection(*model, 0); // Sound: G1
                // the card's four are the first page (D379): the Sample is knob 1 there
                auto* type = synth->getValueTreeState().getParameter("pA.g1.type");
                type->setValueNotifyingHost(type->getValueForText("Sample"));
                model->turnKnob(1, 500, false); // to the end of the list
                expect(model->knob(1).value.startsWith("No files yet: put WAV files in "), model->knob(1).value);
                expect(folder.isDirectory(), "the User folder is made, so there is a place for files");
                model->pressKnob(1);
                expect(synth->getUserFile(0, 1).isEmpty(), "the hint line loads nothing");

                folder.getChildFile("Breaks").createDirectory();
                folder.getChildFile("Breaks/amen.wav").replaceWithText("not audio, but a name");
                folder.getChildFile("vox.wav").replaceWithText("not audio, but a name");
                model->turnKnob(1, 500, false);
                // Two lines (D225): where the file is, then its name without the extension; a kit says so.
                expectEquals(model->knob(1).value, juce::String("vox"), "the last of the user's entries");
                expectEquals(model->knob(1).name, juce::String("Your files"));
                model->turnKnob(1, -1, false);
                expectEquals(model->knob(1).value, juce::String("amen"));
                expectEquals(model->knob(1).name, juce::String("Breaks/"), "a file in a folder: the folder on its own line");
                model->turnKnob(1, -1, false);
                expectEquals(model->knob(1).name, juce::String("Kit: Breaks"), "a folder plays as a kit");
                expectEquals(model->knob(1).value, juce::String("1 file"));
                model->pressKnob(1);
                expectEquals(synth->getUserFile(0, 1), juce::String("Breaks"));
                expectEquals(model->knob(1).name, juce::String("Kit: Breaks"), "the knob names what plays");

                model->turnKnob(1, -1, false); // back onto the last instrument
                expect(! model->knob(1).value.contains("/"), model->knob(1).value);
                model->pressKnob(1);
                expect(synth->getUserFile(0, 1).isEmpty(), "an instrument again lets the file go");
            }
            library.setFolder(juce::File());
            folder.deleteRecursively();
        }

        beginTest("A sampled slot's instrument knob only shows the choice; a press loads it (D156)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            toSection(*model, 0); // the Sound section (CoolSynth opens in Home, D186)
            // the card's four are the first page (D379): the Sample is knob 1 there
            auto* type = synth->getValueTreeState().getParameter("pA.g1.type");
            expect(type != nullptr);
            type->setValueNotifyingHost(type->getValueForText("Sample"));
            const auto id = model->currentPage().ids[0];
            expect(id.endsWith(".p1"));
            auto* instrument = synth->getValueTreeState().getParameter(id);
            const float before = instrument->getValue();
            model->turnKnob(1, 3, false);
            expectWithinAbsoluteError(instrument->getValue(), before, 1.0e-6f); // nothing read in while browsing
            expect(model->knob(1).pending);
            expect(model->choicePending());
            expectEquals(model->deviceScreen().line1, juce::String("Press to load"));
            expectEquals(model->mainPressRole(), juce::String("Load"));
            model->pressMain();
            expect(! model->choicePending());
            expect(std::abs(instrument->getValue() - before) > 1.0e-4f);
            expect(! model->typeListOpen()); // the press loaded; it did not open the type list

            model->turnKnob(1, 2, false);
            toSection(*model, 1); // leaving drops the choice
            expect(! model->choicePending());
            toSection(*model, 0);
            model->turnKnob(1, 1, false);
            model->pressKnob(1); // a click on the knob loads too
            expect(! model->choicePending());
        }

        beginTest("The type list opens on the current type; its ‹ Back row keeps the type");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            toSection(*model, 0); // the Sound section (CoolSynth opens in Home, D186)
            model->pressMain();
            expect(model->typeListOpen());
            auto list = model->list();
            expect(list.firstRowIsBack);
            expectEquals(list.cursor, list.used);
            expectEquals(list.rows[list.cursor], juce::String("VA"));
            model->turnMain(-20);
            expectEquals(model->mainPressRole(), juce::String("Back"));
            model->pressMain();
            expect(! model->typeListOpen());
            expectEquals(model->currentSlot().typeName, juce::String("VA"));
        }

        beginTest("Choosing a type sets it and gives the slot that type's defaults");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            toSection(*model, 0); // the Sound section (CoolSynth opens in Home, D186)
            model->turnMain(2); // G3, empty by default
            expect(model->currentSlot().empty);
            expect(! model->knob(1).active);
            model->pressMain();
            const auto rows = model->list().rows;
            model->turnMain(rows.indexOf("FM2") - model->list().cursor);
            model->pressMain();
            expectEquals(model->currentSlot().typeName, juce::String("FM2"));
            expect(! model->currentSlot().empty);
            expect(model->knob(1).active);
        }

        beginTest("Home opens on the playing sound; ‹ Back leads to the categories; a press loads");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(0);
            // 0.25.0 (D604): the closed lid's face is the Editor hidden; the app now starts with it shown, where the
            // browse knob steps the cards, so hide it to read Home's list
            synth->getViewState().lidOpen = false;
            auto model = std::make_unique<InterfaceModel>(*synth); // it opens in Home (D186); Home again would switch the layer
            expect(model->view() == InterfaceModel::View::home);
            expect(model->inCategory());
            auto list = model->list();
            expectEquals(list.cursor, list.used);
            expectEquals(model->mainPressRole(), juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")));
            expect(model->deviceScreen().line2.endsWith(" *"));

            model->turnMain(1);
            expectEquals(model->mainPressRole(), juce::String("Load"));
            model->pressMain();
            expectEquals(synth->getCurrentProgram(), 1);

            model->turnMain(-10);
            expectEquals(model->deviceScreen().line2, juce::String("< Back"));
            model->pressMain();
            expect(! model->inCategory());
            expectEquals(model->deviceScreen().line1, juce::String("Categories"));
            // the cursor on the playing sound's room, the Workshop, second since the Atelier went first (D469)
            int workshop = -1;
            for (int c = 0; c < static_cast<int>(model->categories().size()); ++c)
                if (model->categories()[static_cast<std::size_t>(c)].name == "Workshop")
                    workshop = c;
            expectEquals(workshop, 1, "the Workshop second");
            model->turnMain(3);
            model->pressMain();
            expect(model->inCategory());
            expectEquals(model->list().title, model->categories()[static_cast<std::size_t>(juce::jmax(0, workshop) + 3)].name.toUpperCase());
        }

        beginTest("Home's live pages: macros 1 to 4, 5 to 8, then the arpeggiator");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            // CoolSynth opens in Home (D186); pressing Home there would switch to layer B, empty (D185, D190)
            expectEquals(model->knob(1).role, juce::String("Tone"));
            expectEquals(model->currentPage().ids[0], juce::String("macro1"));
            expect(model->pageTint() == coolsynth::ui::Tint::home);
            model->clickPage(InterfaceModel::moreMacrosPage); // the second Macros page, for the sound's macros 5 to 8 (D380)
            expectEquals(model->currentPage().ids[0], juce::String("macro5"));
            expectEquals(model->currentPage().ids[3], juce::String("macro8"));
            expect(model->pageTint() == coolsynth::ui::Tint::home);
            model->clickPage(InterfaceModel::arpPage);
            // the sound's arp, the only one (0.29.0): Arp, Div, Pattern, Oct
            expectEquals(model->currentPage().ids[0], juce::String(coolsynth::parameters::ids::arpEnabled));
            expectEquals(model->currentPage().ids[1], juce::String(coolsynth::parameters::ids::arpRateDivision));
            expect(model->pageTint() == coolsynth::ui::Tint::perform);
            synth->getValueTreeState().getParameter(coolsynth::parameters::ids::arpLayers)->setValueNotifyingHost(0.5f); // B (0.31.0)
            expectEquals(model->currentPage().ids[0], juce::String(coolsynth::parameters::ids::arpEnabled), "the arp's Layers on B: the same page");
        }

        beginTest("Home on a layer is the part the sections edit (D185; no pad switches it since D406)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            expectEquals(model->currentPage().ids[0], juce::String("macro1"), "Home's macros are the sound's (D380)");
            toSection(*model, 0); // a section first: CoolSynth opens in Home (D186)
            expect(model->currentPage().ids[0].startsWith("pA."), "the sections edit layer A");
            toHome(*model); // opens Home
            expectEquals(model->part(), 0);
            model->openHomeFor(1); // Home on part B
            expectEquals(model->part(), 1);
            toSection(*model, 1);
            expectEquals(model->currentPage().name, juce::String("empty"), "layer B starts empty: Shape has no slot in use (D190)");
            toSection(*model, 2); // Motion: an empty layer still has its envelopes
            expect(model->currentPage().ids[0].startsWith("pB."), model->currentPage().ids[0]);
            toHome(*model); // from a section, Home on the same part
            expectEquals(model->part(), 1);
        }

        beginTest("A new CoolSynth starts on Quill Tines (0.9.5, D474; Reese before, D212); the Workshop's plain sounds are Basic (D193)");
        {
            const int start = SynthAudioProcessor::startSoundIndex();
            expect(start >= 0, "the start sound is in the bank");
            if (start >= 0)
                expectEquals(coolsynth::presets::getFactoryPreset(start).name, juce::String("Quill Tines"));
            bool init = false, basic = false;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                init = init || coolsynth::presets::getFactoryPreset(i).name.startsWith("Init ");
                basic = basic || coolsynth::presets::getFactoryPreset(i).name == "Basic Saw";
            }
            expect(! init && basic);
            // An untouched "Init" state an older version saved gives way to the start sound (D198); an edited one stays.
            expect(SynthAudioProcessor::isUntouchedDefault("Init", false));
            expect(! SynthAudioProcessor::isUntouchedDefault("Init", true));
            expect(! SynthAudioProcessor::isUntouchedDefault("Reese", false));

            // Reset the sound (D199): the start sound on A, B empty, faders at the top, the Layers page centred.
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->loadSoundIntoLayer(start >= 0 ? (start == 0 ? 1 : 0) : 0, 0);
            synth->loadSoundIntoLayer(start >= 0 ? (start == 0 ? 1 : 0) : 0, 1);
            auto set = [&](const char* id, float normalised) { synth->getValueTreeState().getParameter(id)->setValueNotifyingHost(normalised); };
            set(coolsynth::parameters::ids::layerVolumeA, 0.3f);
            set(coolsynth::parameters::ids::volumeFx, 0.3f);
            set("part.balance", 0.9f);
            synth->setSoloLayer(1);
            synth->resetSound();
            auto raw = [&](const char* id) { return synth->getValueTreeState().getRawParameterValue(id)->load(); };
            expect(synth->layerSound(0).name == "Quill Tines", "RESET SOUND loads the start sound: " + synth->layerSound(0).name);
            expectEquals(raw("pB.g1.type"), 0.0f, "layer B empty");
            expectEquals(synth->getValueTreeState().getParameter(coolsynth::parameters::ids::volumeFx)->getValue(), 1.0f, "faders at the top");
            {
                // 0.34.0 (D664): the layer fader is the layer's Layer Volume, the start sound's own
                auto fresh = std::make_unique<SynthAudioProcessor>();
                if (start >= 0)
                    fresh->setCurrentProgram(start);
                expectWithinAbsoluteError(synth->getValueTreeState().getParameter(coolsynth::parameters::ids::layerVolumeA)->getValue(),
                                          fresh->getValueTreeState().getParameter(coolsynth::parameters::ids::layerVolumeA)->getValue(), 1.0e-5f,
                                          "Layer Volume as the start sound has it");
            }
            expectEquals(raw("part.balance"), 0.0f);
            expectEquals(synth->soloLayer(), -1);
        }

        beginTest("A saved state brings back the sound it holds, under its new name if renamed (D193)");
        {
            auto indexOf = [](const juce::String& nameText)
            {
                for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                    if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                        return i;
                return -1;
            };
            auto source = std::make_unique<SynthAudioProcessor>();
            const int juno = indexOf("Juno Pad");
            source->setCurrentProgram(juno);
            juce::MemoryBlock state;
            source->getStateInformation(state);

            auto target = std::make_unique<SynthAudioProcessor>();
            target->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(target->playingFactoryProgram(), juno, "the screen names what plays, not program 0");
            expect(target->macroNames() == source->macroNames(), "with its macro names");

            auto withName = [&](const juce::String& nameText)
            {
                auto root = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
                root->setAttribute("patchName", nameText);
                for (const char* key : { "layerA", "layerAFile", "layerB", "layerBFile" })
                    root->removeAttribute(key); // a state from before D194 names only the whole sound
                juce::MemoryBlock changed;
                juce::AudioProcessor::copyXmlToBinary(*root, changed);
                target->setStateInformation(changed.getData(), static_cast<int>(changed.getSize()));
            };
            withName("Init Saw");
            expectEquals(target->playingFactoryProgram(), indexOf("Basic Saw"));
            expectEquals(target->getPatchName(), juce::String("Basic Saw"));
            withName("Contact Opening II Grit");
            expectEquals(target->playingFactoryProgram(), indexOf("Contact"));
            withName("A sound the bank lacks");
            expectEquals(target->playingFactoryProgram(), -1, "no factory sound, rather than the wrong one");
            expect(target->macroNames() == source->macroNames(), "the macro names the state keeps (D380), whatever the sound's name");
        }

        beginTest("Each layer holds a sound: a pick fills the layer Home is on; a combination loads whole (D194)");
        {
            auto indexOf = [](const juce::String& nameText)
            {
                for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                    if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                        return i;
                return -1;
            };
            auto value = [](SynthAudioProcessor& p, const juce::String& id) { return p.getValueTreeState().getRawParameterValue(id)->load(); };
            auto synth = std::make_unique<SynthAudioProcessor>();
            const int keys = indexOf("Cassette Keys"), bass = indexOf("Moog Bass"), juno = indexOf("Juno Pad");
            expect(keys >= 0 && bass >= 0 && juno >= 0);
            expect(SynthAudioProcessor::isCombination(juno) && ! SynthAudioProcessor::isCombination(keys));

            synth->loadSoundIntoLayer(keys, 0);
            const float keysLevel = value(*synth, "pA.mix.level");
            const float keysType = value(*synth, "pA.g1.type");
            synth->loadSoundIntoLayer(bass, 1);
            expectEquals(value(*synth, "pA.mix.level"), keysLevel, "layer A keeps its sound");
            expectEquals(value(*synth, "pA.g1.type"), keysType);
            expect(value(*synth, "pB.g1.type") != 0.0f, "layer B plays the bass");
            expect(synth->layerSound(0).name == "Cassette Keys" && synth->layerSound(1).name == "Moog Bass");
            for (std::size_t m = 0; m < 4; ++m)
            {
                expectEquals(synth->macroNames()[m + 4], coolsynth::presets::getFactoryPreset(bass).macroNames[m], "knobs 5 to 8 show the bass's macros (D380)");
                expectEquals(synth->macroNames()[m], coolsynth::presets::getFactoryPreset(keys).macroNames[m], "1 to 4 the keys'");
            }
            expectEquals(synth->getPatchName(), juce::String("Cassette Keys + Moog Bass"));

            // The state keeps both layers' sounds.
            juce::MemoryBlock state;
            synth->getStateInformation(state);
            auto restored = std::make_unique<SynthAudioProcessor>();
            restored->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expect(restored->layerSound(0).program == keys && restored->layerSound(1).program == bass);

            // A combination loads whole, from either layer; a single pick then leaves its other layer playing (D373).
            synth->loadSoundIntoLayer(juno, 1);
            expect(synth->layerSound(0).program == juno && synth->layerSound(1).program == juno);
            const float junoType = value(*synth, "pB.g1.type"), junoLevel = value(*synth, "pB.mix.level");
            const float junoMaster = value(*synth, "f1.type");
            expect(junoType != 0.0f);
            synth->loadSoundIntoLayer(bass, 0);
            expectEquals(value(*synth, "pB.g1.type"), junoType, "the combination's other layer plays on");
            expectEquals(value(*synth, "pB.mix.level"), junoLevel);
            expectEquals(value(*synth, "f1.type"), junoMaster, "and the chain at the end stays");
            expect(synth->layerSound(1).name == "Juno Pad" && ! synth->layerSound(1).combination, "a sound of its own now");
            expectEquals(synth->getPatchName(), juce::String("Moog Bass + Juno Pad"));

            // Picked from the list, a sound loads whole (WP14): nothing to say, as nothing kept was replaced; a single
            // sound empties layer B. The notice "uses both layers" is for a load into one layer (LoadingReviewTests).
            {
                auto picker = std::make_unique<InterfaceModel>(*synth);
                auto press = [&](const juce::String& row)
                {
                    const auto l = picker->list();
                    const int at = l.rows.indexOf(row);
                    expect(at >= 0, row);
                    picker->turnMain(at - l.cursor);
                    picker->pressMain();
                };
                picker->back(); // up to the categories
                press(coolsynth::presets::getFactoryPreset(juno).category);
                const int said = picker->noticeSerial();
                press("Juno Pad");
                expect(synth->layerSound(0).program == juno && synth->layerSound(1).program == juno, "picked from the list");
                expectEquals(picker->noticeSerial(), said, "nothing said for a whole load");
                picker->back();
                press(coolsynth::presets::getFactoryPreset(bass).category);
                press("Moog Bass");
                expect(synth->layerSound(0).program == bass && synth->layerSound(1).name.isEmpty(), "the whole sound: " + synth->layerSound(1).name);
                expectEquals(picker->noticeSerial(), said, "nothing said for a single sound");
            }

            // Home: the first row of the categories empties the layer it is on.
            synth->loadSoundIntoLayer(keys, 1);
            auto model = std::make_unique<InterfaceModel>(*synth);
            model->back();       // up to the categories: B has a sound, so the first row empties B (WP14)
            expectEquals(model->list().rows[0], juce::String("Clear layer B"));
            model->turnMain(-1000);
            model->pressMain();
            expectEquals(value(*synth, "pB.g1.type"), 0.0f, "layer B emptied");
            expect(value(*synth, "pA.g1.type") != 0.0f, "layer A plays on");
        }

        beginTest("The Layers page: balance, detune, transpose, spread; copy, swap, double, octave, solo, empty (D196)");
        {
            auto indexOf = [](const juce::String& nameText)
            {
                for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                    if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                        return i;
                return -1;
            };
            auto value = [](SynthAudioProcessor& p, const juce::String& id) { return p.getValueTreeState().getRawParameterValue(id)->load(); };
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->loadSoundIntoLayer(indexOf("Cassette Keys"), 0);
            auto model = std::make_unique<InterfaceModel>(*synth);
            model->clickPage(InterfaceModel::layersPage);
            expectEquals(model->currentPage().name, juce::String("Layers"));
            expectEquals(model->currentPage().ids[0], juce::String("part.balance"));
            expectEquals(model->currentPage().ids[2], juce::String("pB.mix.transpose"), "the other layer's transposition");
            expectEquals(model->list().title, juce::String("LAYERS"));
            expectEquals(model->list().rows[0], juce::String("Copy A to B"));

            auto doAction = [&](int row)
            {
                model->turnMain(-100);
                model->turnMain(row);
                model->pressMain();
            };
            doAction(0); // copy A to B
            expectEquals(value(*synth, "pB.g1.type"), value(*synth, "pA.g1.type"));
            expect(synth->layerSound(1).name == "Cassette Keys");

            const float levelA = value(*synth, "pA.mix.level");
            doAction(3); // double A onto B
            expectWithinAbsoluteError(value(*synth, "pA.mix.level"), levelA - 3.0f, 0.01f, "each copy 3 dB down");
            expectWithinAbsoluteError(value(*synth, "part.detune"), 14.0f, 0.01f);
            expectWithinAbsoluteError(value(*synth, "part.spread"), 0.5f, 0.01f);

            doAction(4); // an octave lower on B
            expectEquals(value(*synth, "pB.mix.transpose"), value(*synth, "pA.mix.transpose") - 12.0f);

            synth->loadSoundIntoLayer(indexOf("Moog Bass"), 1);
            doAction(2); // swap
            expect(synth->layerSound(0).name == "Moog Bass" && synth->layerSound(1).name == "Cassette Keys");

            doAction(6); // solo A
            expectEquals(synth->soloLayer(), 0);
            expectEquals(model->list().rows[6], juce::String("Solo A: on"));
            doAction(6);
            expectEquals(synth->soloLayer(), -1);

            doAction(7); // empty B
            expectEquals(value(*synth, "pB.g1.type"), 0.0f);
        }

        beginTest("A MiniLab knob moves a switch or a list a step per few counts, a number per count (D200)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            // A Sample source's card (WP11 bundle 4: a controller's knobs on the open card, eight a page): its Normalize, a
            // switch, on some knob of some page; the macros with the lid closed, numbers
            synth->getViewState().lidOpen = true;
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g1.type"));
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
            model->openSlot(0, 0, 0);
            int knob = 0;
            for (int page = 0; page < model->controllerPageCount() && knob == 0; ++page)
            {
                for (int k = 1; k <= 8; ++k)
                    if (model->controllerPage().ids[static_cast<std::size_t>(k - 1)] == "pA.g1.norm")
                        knob = k;
                if (knob == 0)
                    model->stepControllerPage(1, false);
            }
            expect(knob > 0, "Normalize on a knob");
            auto* norm = synth->getValueTreeState().getParameter("pA.g1.norm");
            const float off = norm->getValue();
            const int way = off < 0.5f ? 1 : -1;
            model->turnKnobFromDevice(knob, way * (InterfaceModel::countsPerSwitchStep - 1), false);
            expectEquals(norm->getValue(), off, "not yet");
            model->turnKnobFromDevice(knob, way, false);
            expectEquals(norm->getValue(), 1.0f - off, "a switch takes ten counts");
            model->turnKnobFromDevice(knob, -3 * way, false);
            model->turnKnobFromDevice(knob, 3 * way, false); // the other way and back: no step, no lingering count
            expectEquals(norm->getValue(), 1.0f - off);

            synth->getViewState().lidOpen = false; // the macros: knob 3, a number, a step per count
            auto* macro = synth->getValueTreeState().getParameter("macro3");
            macro->setValueNotifyingHost(0.5f);
            model->turnKnobFromDevice(3, -1, false);
            expect(macro->getValue() < 0.5f, "a number moves at once");
        }

        beginTest("A knob that does nothing now shows dimmed, with the reason, and still turns (D201)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth); // layer B empty
            model->clickPage(InterfaceModel::layersPage);
            expect(model->knob(2).idle, "Detune does nothing beside an empty layer");
            expectEquals(model->knob(3).why, juce::String("layer empty"), "B's transpose, on an empty layer B (D404's words)");
            expectEquals(model->knob(2).why, juce::String("layer B empty"));
            const float before = synth->getValueTreeState().getParameter("part.detune")->getValue();
            model->turnKnob(2, 5, false);
            expect(synth->getValueTreeState().getParameter("part.detune")->getValue() > before, "but it still turns");

            model->clickPage(InterfaceModel::arpPage);
            expect(! model->knob(1).idle, "the arp switch itself always acts");
            expectEquals(model->knob(2).why, juce::String("arp off"));
            model->turnKnob(1, 1, false); // the arp on
            expect(! model->knob(2).idle);
            expect(model->knob(6).why.isEmpty(), "Glide acts on a layer that plays");
        }

        beginTest("An empty layer's Home shows the sound's macros; the MiniLab's keys follow the notes it plays (D192, D380)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            expect(! model->currentLayerEmpty(), "layer A plays");
            model->openHomeFor(1);
            expect(model->currentLayerEmpty(), "layer B starts empty (D190)");
            // The macros are the sound's since D380, not the layer's (D192's "Layer B is empty" page is gone)
            expectEquals(model->currentPage().name, juce::String("Macros"));
            expectEquals(model->currentPage().ids[0], juce::String("macro1"));
            expect(model->knob(1).active);

            model->setHardwareConnected(true); // the MiniLab: 25 keys, whatever Preferences says
            expectEquals(model->keyboardKeys(), 25);
            expectEquals(model->keyboardLowKey(), 48, "C3 to C5 until a key says otherwise");
            model->keyPlayed(60);
            expectEquals(model->keyboardLowKey(), 48, "inside: nothing moves");
            model->keyPlayed(80);
            expectEquals(model->keyboardLowKey(), 60, "one octave up holds it");
            model->keyPlayed(40);
            expectEquals(model->keyboardLowKey(), 36, "down as little as holds it");
            model->keyPlayed(0);
            expectEquals(model->keyboardLowKey(), 0, "four octaves down at most");
        }

        beginTest("An edited sound another replaced comes back from the top of the list of rooms (D225)");
        {
            // The user's test pass: looking for Mono, three presets loaded over an edited sound and it was gone.
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            auto* mode = synth->getValueTreeState().getParameter("pA.play.mode");
            mode->setValueNotifyingHost(mode->getValueForText("Mono"));
            expect(synth->isPatchDirty(), "an edit");
            const auto edited = synth->getPatchName();
            // Another sound of the room Home shows, clicked: it loads over the edit.
            const auto room = model->list();
            const int other = room.used == 1 ? 2 : 1;
            model->clickListRow(other);
            expect(synth->hasEditRecall(), "the edit is kept");
            // the first room is the Atelier's since D469, whose first sounds are Mono: the row's sound plays, not the edit
            expectEquals(synth->getPatchName(), room.rows[other], "another sound plays");
            expect(! synth->isPatchDirty(), "as it comes");
            // Back to the rooms: the edit is the first row.
            model->clickListRow(0); // "Back to categories"
            const auto rooms = model->list();
            expect(rooms.rows[0] == "Undo: back to " + edited + " (edited)", rooms.rows[0]);
            expectEquals(model->mainPressRole(), juce::String("Open"));
            model->turnMain(-100); // to the top
            expectEquals(model->mainPressRole(), juce::String("Restore"));
            model->pressMain();
            expectEquals(mode->getCurrentValueAsText(), juce::String("Mono"), "the edit is back");
            expect(synth->getPatchName() == edited && synth->isPatchDirty(), "the edited sound, edited: " + synth->getPatchName());
            expect(! synth->hasEditRecall(), "and no longer kept");
            expect(! model->list().rows[0].startsWith("Undo: back to"), "the row is gone");
        }

        beginTest("The Master's boost above its top: 6 dB doubles the output; below the top it is gone (D225)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setPlayConfigDetails(0, 2, 48000.0, 256);
            synth->prepareToPlay(48000.0, 256);
            auto model = std::make_unique<InterfaceModel>(*synth);
            synth->setCurrentProgram(0); // Basic Saw: quiet enough that 6 dB more stays clear of the clipper
            const auto peak = [&]
            {
                synth->reset();
                juce::AudioBuffer<float> buffer(2, 256);
                float loudest = 0.0f;
                for (int b = 0; b < 60; ++b)
                {
                    juce::MidiBuffer midi;
                    if (b == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    buffer.clear();
                    synth->processBlock(buffer, midi);
                    loudest = std::max(loudest, buffer.getMagnitude(0, 256));
                }
                return loudest;
            };
            expectEquals(model->masterBoostDb(), 0.0f, "no boost to begin with");
            const float designed = peak();
            model->setMasterBoost(6.0f);
            const float boosted = peak();
            expectWithinAbsoluteError(juce::Decibels::gainToDecibels(boosted / designed), 6.0f, 0.05f, "6 dB louder");
            model->moveFader(3, 1.0f, true); // the MiniLab's fader at its top: the boost stays
            expectWithinAbsoluteError(model->masterBoostDb(), 6.0f, 0.01f);
            model->moveFader(3, 0.9f, true); // below the top: gone
            expectEquals(model->masterBoostDb(), 0.0f, "below the top, no boost");

            // A controller's fader 4 runs along the Master's whole travel (D228, the user's choice): 0 dB at four fifths
            // of its throw, +12 dB at its top, as the screen's fader.
            model->moveFaderFromController(3, 1.0f);
            expectWithinAbsoluteError(model->faderValue(3), 1.0f, 0.001f, "at its top the Master is at its own top");
            expectWithinAbsoluteError(model->masterBoostDb(), 12.0f, 0.01f, "and +12 dB beyond it");
            model->moveFaderFromController(3, 0.9f);
            expectWithinAbsoluteError(model->masterBoostDb(), 6.0f, 0.05f, "half way above 0 dB: +6 dB");
            model->moveFaderFromController(3, 0.8f);
            expectWithinAbsoluteError(model->faderValue(3), 1.0f, 0.001f, "four fifths: 0 dB");
            expectEquals(model->masterBoostDb(), 0.0f, "no boost there");
            model->moveFaderFromController(3, 0.4f);
            expectWithinAbsoluteError(model->faderValue(3), 0.5f, 0.001f, "below it, the fader's own travel");
            expectWithinAbsoluteError(model->controllerFaderPosition(3), 0.4f, 0.001f, "and its place read back");
            model->moveFaderFromController(0, 0.4f);
            expectWithinAbsoluteError(model->faderValue(0), 0.4f, 0.001f, "the other faders as they were");
        }

        beginTest("Any keyboard's line: the size chosen in Preferences, placed by its notes (D218)");
        {
            auto& setup = coolsynth::midi::ControllerSetup::instance();
            setup.useForTesting({});
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            expectEquals(model->keyboardKeys(), 0, "no size chosen: no line");
            model->keyPlayed(100);
            expectEquals(model->keyboardKeySpan(), 0);

            setup.setKeyboardKeys(61);
            expectEquals(model->keyboardKeys(), 61);
            expectEquals(model->keyboardLowKey(), 36, "61 keys: C2 to C7 until a key says otherwise");
            model->keyPlayed(90);
            expectEquals(model->keyboardLowKey(), 36, "inside: nothing moves");
            model->keyPlayed(100);
            expectEquals(model->keyboardLowKey(), 48, "one octave up holds it");
            model->keyPlayed(20);
            expectEquals(model->keyboardLowKey(), 12, "down as little as holds it");

            setup.setKeyboardKeys(88);
            expectEquals(model->keyboardLowKey(), 21, "another size starts at its home: A0");
            model->keyPlayed(21);
            model->keyPlayed(108);
            expectEquals(model->keyboardLowKey(), 21, "a full piano never moves");
            expectEquals(model->keyboardKeySpan(), 87);

            setup.setKeyboardKeys(50);
            expectEquals(model->keyboardKeys(), 88, "a size CoolSynth does not offer is ignored");
            model->setHardwareConnected(true);
            expectEquals(model->keyboardKeys(), 25, "the MiniLab connected: its own 25 keys");
            setup.useForTesting({});
        }

        beginTest("The faders are volumes over the sound: at the top, taken as they are, kept across sounds (D184)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            for (int f = 2; f < 4; ++f)
                expectWithinAbsoluteError(model->faderValue(f), 1.0f, 1.0e-6f, "FX Mix and Volume start at the top: the sound as designed");
            // 0.34.0 (D664): the layer faders are the layers' Layer Volume, each where the sound has it
            auto* volume = synth->getValueTreeState().getParameter(coolsynth::parameters::ids::layerVolumeA);
            auto* volumeB = synth->getValueTreeState().getParameter(coolsynth::parameters::ids::layerVolumeB);
            expectWithinAbsoluteError(model->faderValue(0), volume->getValue(), 1.0e-6f, "fader A: A's Layer Volume");
            expectWithinAbsoluteError(model->faderValue(1), volumeB->getValue(), 1.0e-6f, "fader B: B's Layer Volume");
            model->moveFader(3, 0.05f, true); // the MiniLab's fader, far from the top: taken as it is
            expectWithinAbsoluteError(model->faderValue(3), 0.05f, 1.0e-3f);
            model->moveFader(0, 0.5f, false);
            expectWithinAbsoluteError(volume->getValue(), 0.5f, 1.0e-3f, "fader A moves A's Layer Volume");
            synth->setCurrentProgram(3); // another sound
            auto other = std::make_unique<SynthAudioProcessor>();
            other->setCurrentProgram(3);
            expectWithinAbsoluteError(model->faderValue(0), other->getValueTreeState().getParameter(coolsynth::parameters::ids::layerVolumeA)->getValue(), 1.0e-5f,
                                      "a sound brings its own Layer Volume");
            expectWithinAbsoluteError(model->faderValue(3), 0.05f, 1.0e-3f, "a sound does not move the Volume fader");
            volume->setValueNotifyingHost(0.5f);
            expectEquals(volume->getCurrentValueAsText(), juce::String("-12.0 dB"), "half way, as the fader's taper: 2 x 0.5 cubed");
            volume->setValueNotifyingHost(volume->convertTo0to1(0.0f));
            expectEquals(volume->getCurrentValueAsText(), juce::String("0.0 dB"));
            volume->setValueNotifyingHost(1.0f);
            expectEquals(volume->getCurrentValueAsText(), juce::String("6.0 dB"), "6 dB over at the top");
            volume->setValueNotifyingHost(0.0f);
            expectEquals(volume->getCurrentValueAsText(), juce::String("off"));
        }

        beginTest("Hold and the octave work on screen without a MiniLab, not with one (D184)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            expect(! model->hardwareConnected());
            model->toggleHold();
            expect(model->holdOn());
            model->shiftOctave(1);
            model->shiftOctave(5); // held at +3
            expectEquals(model->octaveShift(), InterfaceModel::maxOctaveShift);
            model->setHardwareConnected(true);
            expect(! model->holdOn(), "the MiniLab has its own Hold: the screen's lets go");
            expectEquals(model->octaveShift(), 0);
        }

        beginTest("The MiniLab screen with the lid open: the card and its page small, the setting turning or the slot big (D448)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            synth->getViewState().lidOpen = true;
            model->openSlot(0, 0, 0); // G1, a VA of two pages
            auto screen = model->deviceScreen();
            expectEquals(screen.line1, "A" + dot + "VA 1/2");
            expectEquals(screen.line2, juce::String("VA"), "the slot by the panel's name, no slot code (0.30.0)");
            expectEquals(screen.position, 0);
            expect(! screen.line1.contains("Sound"), "no section name");
            model->turnControllerKnob(1, 1, false);
            screen = model->deviceScreen();
            expectEquals(screen.line2, model->controllerKnob(1).name + " " + model->controllerKnob(1).value, "a knob turning: its setting and value");
            model->forgetTurnForTesting();
            expectEquals(model->deviceScreen().line2, juce::String("VA"), "then the slot again");
            model->stepControllerPage(1, false);
            expectEquals(model->deviceScreen().line1, "A" + dot + "VA 2/2");
            model->browseKnob(1); // the Amp card: 0.11.0 (WP34, D522) Amp EG, its page count after the name; Amp Env (0.34.0, D664)
            expect(model->deviceScreen().line1.startsWith("A" + dot + "Amp Env"), model->deviceScreen().line1);
            expectEquals(model->deviceScreen().line2, juce::String("Amp Env"));
            // every type's lines inside their widths, a long name and value cut, the page kept
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g1.type"));
            model->openSlot(0, 0, 0); // once: a click on the card it is on opens its type list
            for (int t = 1; t < type->choices.size(); ++t)
            {
                type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(t)));
                for (int k = 1; k <= 8; ++k)
                {
                    model->turnControllerKnob(k, 1, false);
                    const auto lines = model->deviceScreen();
                    expect(lines.line1.length() <= InterfaceModel::deviceLine1Chars && lines.line2.length() <= InterfaceModel::deviceLine2Chars,
                           lines.line1 + " / " + lines.line2);
                    if (model->choicePending()) // a knob that picks an instrument waits for the press
                    {
                        expectEquals(lines.line1, juce::String("Press to load"));
                        model->back(); // a pending choice is all Back undoes
                    }
                    else if (model->controllerPageCount() > 1)
                        expect(lines.line1.endsWith("/" + juce::String(model->controllerPageCount())), "the page kept: " + lines.line1);
                }
            }
            synth->getViewState().lidOpen = false;
            screen = model->deviceScreen();
            expect(! screen.line1.contains(dot) && screen.line2.isNotEmpty(), "the lid closed: the sound list, " + screen.line1 + " / " + screen.line2);
        }
    }
};

static InterfaceModelTests interfaceModelTests;

/* The MiniLab 3's DAW program: the bytes tested on the device (docs/minilab3-screen.md). */
class MiniLab3ProtocolTests final : public juce::UnitTest
{
public:
    MiniLab3ProtocolTests() : juce::UnitTest("MiniLab3Protocol", "CoolSynth") {}

    void runTest() override
    {
        namespace ml = coolsynth::midi::minilab3;
        auto bytes = [](const juce::MidiMessage& m)
        {
            juce::String s;
            for (int i = 0; i < m.getRawDataSize(); ++i)
                s << juce::String::toHexString(m.getRawData()[i]).paddedLeft('0', 2).toUpperCase() << " ";
            return s.trim();
        };

        beginTest("Connect, pad colour and the scroll screen are the bytes that worked on the device");
        expectEquals(bytes(ml::connect()), juce::String("F0 00 20 6B 7F 42 02 00 40 6A 21 F7"));
        expectEquals(bytes(ml::padColour(0, juce::Colour(0xff, 0xa2, 0x3a))), juce::String("F0 00 20 6B 7F 42 02 02 16 34 7F 51 1D F7"));
        expectEquals(bytes(ml::scrollScreen("Outrun", "Neon Brass *", 0)),
                     juce::String("F0 00 20 6B 7F 42 04 02 60 1F 06 00 00 00 7F 00 00 01 4F 75 74 72 75 6E 00 02 "
                                  "4E 65 6F 6E 20 42 72 61 73 73 20 2A 00 F7"));
        expect(bytes(ml::popup(false, "Cutoff", "1.2 kHz", 0.5f)).startsWith("F0 00 20 6B 7F 42 04 02 60 1F 03 02 40 00 00 01"));

        beginTest("Screen text keeps to printable ASCII and the line widths");
        const auto text = ml::screenText(juce::String(juce::CharPointer_UTF8("Sound \xc2\xb7 Wave and much more text")), 16);
        expectEquals(static_cast<int>(text.size()), 16);
        expectEquals(static_cast<int>(text[6]), static_cast<int>('-'));

        beginTest("Decoding: knobs, main knob, press, faders, pads on channel 10; keys pass through");
        auto kindOf = [](const juce::MidiMessage& m) { return ml::decode(m).kind; };
        using Kind = ml::Control::Kind;
        expect(kindOf(juce::MidiMessage::controllerEvent(1, 86, 40)) == Kind::knob);
        expectEquals(ml::decode(juce::MidiMessage::controllerEvent(1, 117, 40)).index, 7);
        expectEquals(ml::decode(juce::MidiMessage::controllerEvent(1, 28, 62)).value, -1); // one click left
        expectEquals(ml::decode(juce::MidiMessage::controllerEvent(1, 28, 61)).value, -2);
        expectEquals(ml::decode(juce::MidiMessage::controllerEvent(1, 28, 65)).value, 1);  // one click right
        expect(ml::decode(juce::MidiMessage::controllerEvent(1, 27, 127)).kind == Kind::shift);
        expect(kindOf(juce::MidiMessage::controllerEvent(1, 118, 127)) == Kind::mainPress);
        expectEquals(ml::decode(juce::MidiMessage::controllerEvent(1, 31, 100)).index, 3);
        expectEquals(ml::decode(juce::MidiMessage::noteOn(10, 43, 0.8f)).index, 7);
        expect(kindOf(juce::MidiMessage::noteOn(1, 43, 0.8f)) == Kind::other);   // a key
        expect(kindOf(juce::MidiMessage::controllerEvent(1, 1, 64)) == Kind::other); // mod wheel
        expect(kindOf(juce::MidiMessage::pitchWheel(1, 9000)) == Kind::other);
        beginTest("The program report: back in the DAW program, another program, anything else");
        auto report = [](std::initializer_list<juce::uint8> body)
        {
            std::vector<juce::uint8> data { 0x00, 0x20, 0x6B, 0x7F, 0x42 };
            data.insert(data.end(), body.begin(), body.end());
            return ml::programReport(juce::MidiMessage::createSysExMessage(data.data(), static_cast<int>(data.size())));
        };
        using Report = ml::ProgramReport;
        expect(report({ 0x02, 0x00, 0x40, 0x62, 0x02 }) == Report::daw);   // switched to the DAW program
        expect(report({ 0x02, 0x00, 0x40, 0x62, 0x01 }) == Report::other); // switched away
        expect(report({ 0x02, 0x00, 0x40, 0x01, 0x01 }) == Report::daw);   // the answer to "which program"
        expect(report({ 0x02, 0x00, 0x40, 0x63, 0x00 }) == Report::none);  // the answer to connect
        expect(ml::programReport(ml::connect()) == Report::none);
        expect(ml::programReport(juce::MidiMessage::controllerEvent(1, 86, 40)) == Report::none);

        expect(ml::isDawPort("Minilab3 MIDI"));
        expect(! ml::isDawPort("Minilab3 DIN THRU"));
        expect(! ml::isDawPort("Minilab3 ALV"));
    }
};

static MiniLab3ProtocolTests miniLab3ProtocolTests;

/* Draws the new panel (D375, WP04) in a few states to PNG files beside the test program, to lay beside the approved
   whole-window drawing (panel-*.png; each in graphite, and in silver as panel-*-ice.png). */
class PanelSnapshotTests final : public juce::UnitTest
{
public:
    PanelSnapshotTests() : juce::UnitTest("PanelSnapshot", "CoolSynth") {}

    void runTest() override
    {
        beginTest("The panel draws in its main states, in both themes");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        auto indexOf = [](const juce::String& nameText)
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                    return i;
            return -1;
        };
        // the drawing's sound, Home on it, its first four macros where the drawing has them
        const auto drawnSound = [&]
        {
            synth->setCurrentProgram(indexOf("Supersaw"));
            const std::array<float, 4> drawn { 0.42f, 0.2f, 0.0f, 0.3f };
            for (int m = 0; m < 4; ++m)
                if (auto* p = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::macroParameterId(m + 1)))
                    p->setValueNotifyingHost(drawn[static_cast<std::size_t>(m)]);
        };
        drawnSound();
        model.openHomeFor(0);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        // beside the test program, in the build folder, wherever it is run from (not the source tree)
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        auto shoot = [&](const juce::String& state)
        {
            // the board at its design size, whatever scale a screen shorter than the open lid gives the window
            panel->frameNow();
            auto& board = panel->board();
            auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + state + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid());
            expectEquals(image.getWidth(), PanelEditor::designWidth, "the board at its design size");
            expectEquals(image.getHeight(), panel->designHeight(), "and its height");
        };
        auto& map = panel->board().map();
        for (int t = 0; t < 2; ++t)
        {
            theme = t == 0 ? juce::String() : juce::String("-ice");
            synth->choosePanelTheme(t); // 0.16.1: the look and its setting together, so Preferences' Theme row shows the look pictured
            panel->board().setSkin(t, true);
            // the README's pictures: PanelReadmeSnapshotTests (0.10.4), from a board of their own with a sound playing
            model.openHomeFor(0);
            shoot("play"); // as it opens (0.25.0, D604: Controls, Editor and Keys shown)
            // 0.25.0 (D604): the closed lid became the Editor view hidden; hidden here, as the lid was closed before
            if (synth->getViewState().lidOpen)
                expect(pairClick(*panel).startsWith("Clicked"));
            {
                // 0.9.2, K10 and K11 (D467): the MiniLab on its driver; the Editor hidden, its badges on the macros and
                // the six sliders (0.25.0), FREE at full strength and "→ GLIDE"; the Editor shown, the card numbered and F1 to F4 kept
                model.setHardwareConnected(true);
                shoot("minilab-closed");
                expect(pairClick(*panel).startsWith("Clicked"));
                {
                const auto words = panel->clickForMcp("tab.layerA");
                expect(words.startsWith("Clicked"), "tab.layerA: " + words);
            }
                expect(panel->clickForMcp("card.A.P2").startsWith("Clicked"), "clicked: card.A.P2");
                {
                    // a learned single setting's mark (WP17's missing one): Space learned on CC 74
                    namespace cm = coolsynth::midi;
                    cm::ControllerMap learned;
                    learned.link(juce::String(coolsynth::parameters::ids::space), { cm::ControlId::Kind::cc, 1, 74 }, cm::Encoding::absolute);
                    cm::ControllerSetup::instance().useForTesting(learned);
                    shoot("minilab-lid");
                    cm::ControllerSetup::instance().useForTesting({});
                }
                expect(pairClick(*panel).startsWith("Clicked"));
                model.setHardwareConnected(false);
                model.openHomeFor(0);
            }
            {
                // D421: an edited sound in the top bar, "Supersaw (edited)", and the longest factory name, cut by the bar's
                // rule with "(edited)" whole
                const auto nameBefore = synth->getPatchName();
                const bool dirtyBefore = synth->isPatchDirty();
                const auto font = coolsynth::panel::type::wellName();
                juce::String longest;
                for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                    if (const auto& n = coolsynth::presets::getFactoryPreset(i).name; coolsynth::panel::widthOf(font, n) > coolsynth::panel::widthOf(font, longest))
                        longest = n;
                if (t == 0)
                    logMessage("the longest factory name: " + longest + ", " + juce::String(coolsynth::panel::widthOf(font, longest), 1) + " wide, with "
                               + "\" (edited)\" " + juce::String(coolsynth::panel::widthOf(font, longest + " (edited)"), 1) + " in a room of 200");
                synth->setPatchIdentity(nameBefore, true);
                shoot("play-edited");
                if (auto* shown = map.find("sound.name"))
                {
                    expectEquals(shown->getTitle(), "Sound: " + nameBefore + ", edited", "the screen reader's name (WP12)");
                    expectEquals(shown->getHelpText(), "Sound: " + nameBefore + " (edited)" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 click: browser")),
                                 "its hint (WP11: a click opens the browser)");
                }
                synth->setPatchIdentity(longest, true);
                shoot("play-edited-longest");
                synth->setPatchIdentity(nameBefore, false);
                panel->frameNow();
                if (auto* shown = map.find("sound.name"))
                    expectEquals(shown->getTitle(), "Sound: " + nameBefore, "not edited: the name alone (WP12)");
                synth->setPatchIdentity(nameBefore, dirtyBefore);
            }
            // WP29 bundle 2: the top strip's states, in their own block (topStates)
            topStates(*synth, *panel, shoot);
            // WP29 bundle 3: the lanes and cards' states, in their own block (laneStates)
            laneStates(*synth, *panel, shoot);
            drawnSound();
            // WP29 bundle 4: the modulation lane's states, in their own block (modLaneStates)
            modLaneStates(*synth, *panel, shoot);
            drawnSound();
            // WP29 bundle 5: the knob's states and the tab row, in their own block (knobStates)
            knobStates(*synth, *panel, shoot);
            drawnSound();
            // 0.10.1: TODO 66's loose ends, in their own block (looseEndStates)
            looseEndStates(*synth, *panel, shoot);
            drawnSound();
            // 0.10.2, WP32 bundle 2: the chips' level bars and the hint line, in their own block (barStates)
            barStates(*synth, *panel, shoot, t == 1);
            drawnSound();
            // 0.10.2, WP32 bundle 3: the scope's states, in their own block (scopeStates)
            scopeStates(*synth, *panel, shoot, t == 1);
            drawnSound();
            // 0.10.2, WP32 bundle 4: the faders' meters, in their own block (faderStates)
            faderStates(*panel, shoot, t == 1);
            drawnSound();
            // 0.10.2, WP32 bundle 5: the compressor's dot, in its own block (compressorStates)
            compressorStates(*synth, *panel, shoot, t == 1);
            drawnSound();
            // 0.10.3, WP31: the Pinned strip's states, in their own block (pinStates)
            pinStates(*synth, *panel, shoot);
            drawnSound();
            model.openHomeFor(0);
            // WP10 chunk 7: the Arp and Chord box's states, in their own block (arpStates)
            arpStates(*synth, *panel, shoot);
            // WP10 chunk 6: the row menu, the Rename, Replace and Delete boxes, Revert, in their own block (listStates)
            listStates(*synth, *panel, shoot, t == 0);
            // WP30 bundle 2: the Sounds lane's states and the names a row cuts, in their own block (soundStates)
            soundStates(*synth, *panel, shoot, t == 0);
            // WP10 chunks 8 to 10: the browser and Save sound, in their own block (browserStates)
            browserStates(*synth, *panel, shoot);
            drawnSound();
            model.openHomeFor(0);
            model.back();
            if (! panel->board().soundListOpen()) // 0.25.0 (D604): the list's popup
                expect(panel->clickForMcp("sound.name").startsWith("Clicked"), "clicked: sound.name");
            shoot("list"); // the rooms
            panel->typeSearch("pad");
            expectEquals(model.searchText(), juce::String("pad"), "typed in the field, searched in the list");
            shoot("search");
            panel->typeSearch({});
            expect(model.searchText().isEmpty());
            (void) panel->board().closeSoundList();
            panel->showPreferences(); // in the etched look, two columns (D399)
            shoot("prefs");
            expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape closes Preferences");
            // WP05: the lid open on the empty Layer A tab, the Matrix as a list and as a grid (0.25.0: the Editor view shown)
            if (! synth->getViewState().lidOpen)
                expect(pairClick(*panel).startsWith("Clicked"));
            {
                const auto words = panel->clickForMcp("tab.layerA");
                expect(words.startsWith("Clicked"), "tab.layerA: " + words);
            }
            shoot("open-a");
            // WP06: the rack. Layer A and B as they open; G1 unfolded; with it the box of P2's Cutoff, as the drawing's
            // "A card unfolded, a knob's box"; the lanes' cards folded by their strips (with the modulator row and the keys
            // folded too; WP39: compact went, the lanes keep their height)
            shoot("layer-a");
            // D431: Own arp on, its lens lit; off again. 0.29.0: Own arp went; 0.31.0: the arp's Layers on B (arp.layers.b)
            // in the Arp lane, for the picture, and A+B again; the Play view shown for it
            const bool playWasShown = synth->getViewState().playOpen;
            if (! playWasShown)
                expect(panel->clickForMcp("view.play").startsWith("Clicked"), "clicked: view.play");
            expect(panel->clickForMcp("arp.layers.b").startsWith("Clicked"), "clicked: arp.layers.b");
            shoot("layer-arp-b");
            expect(panel->clickForMcp("arp.layers.ab").startsWith("Clicked"), "clicked: arp.layers.ab");
            if (! playWasShown)
                expect(panel->clickForMcp("view.play").startsWith("Clicked"), "clicked: view.play");
            expect(panel->clickForMcp("tab.layerB").startsWith("Clicked"), "clicked: tab.layerB");
            shoot("layer-b");
            {
                const auto words = panel->clickForMcp("tab.layerA");
                expect(words.startsWith("Clicked"), "tab.layerA: " + words);
            }
            // 0.11.0 repair: the bigger arrow opens only a card that hides settings (WP39; then a side tab), and Supersaw's VA alone shows all 14; a VA in
            // G2 while G1 is opened (as PanelRackTests' "Unfold" does), G2 empty again after
            const auto secondVa = [&](bool on)
            {
                if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g2.type")))
                    synth->getInterfaceModel().setSlotType(0, 0, 1, on ? juce::jmax(0, t->choices.indexOf("VA")) : 0);
                panel->frameNow();
            };
            secondVa(true);
            expect(panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"), "clicked: card.A.G1.grow");
            shoot("card-unfolded");
            expect(panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"), "clicked: card.A.P2.knob.1.name");
            shoot("knob-box");
            expect(panel->clickForMcp("box.close").startsWith("Clicked"), "clicked: box.close");
            if (panel->board().rack().unfolded().source() != nullptr) // WP39: the opened card closed by its smaller arrow
                expect(panel->clickForMcp("card.A.G1.opened.shrink").startsWith("Clicked"), "clicked: card.A.G1.opened.shrink");
            secondVa(false);
            // WP09: modulated knobs, in their own block (modulationStates); each a card, twice its size
            modulationStates(*synth, *panel, [&](const juce::String& nameText, juce::Component* part)
            {
                panel->frameNow();
                auto& board = panel->board();
                expect(part != nullptr, nameText + ": its part");
                if (part == nullptr)
                    return;
                const auto area = board.getLocalArea(part, part->getLocalBounds()).expanded(10);
                auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
                const auto file = folder.getChildFile("panel-" + nameText + theme + ".png");
                file.deleteFile();
                juce::FileOutputStream out(file);
                juce::PNGImageFormat().writeImageToStream(image, out);
                expect(image.isValid(), nameText + ": a picture");
            });
            drawnSound();
            {
                const auto words = panel->clickForMcp("tab.layerA");
                expect(words.startsWith("Clicked"), "tab.layerA: " + words);
            }
            // WP09 bundle 2: a source dragged onto a knob, in its own block (dragStates)
            dragStates(*synth, *panel, shoot, [&](const juce::String& nameText, juce::Rectangle<int> area)
            {
                panel->frameNow();
                auto& board = panel->board();
                auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
                const auto file = folder.getChildFile("panel-" + nameText + theme + ".png");
                file.deleteFile();
                juce::FileOutputStream out(file);
                juce::PNGImageFormat().writeImageToStream(image, out);
                expect(image.isValid(), nameText + ": a picture");
            });
            drawnSound();
            {
                const auto words = panel->clickForMcp("tab.layerA");
                expect(words.startsWith("Clicked"), "tab.layerA: " + words);
            }
            {
                auto& view = synth->getViewState();
                expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"), "clicked: rack.A.sources");
                expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"), "clicked: rack.A.filters");
                expect(panel->clickForMcp("rack.A.effects").startsWith("Clicked"), "clicked: rack.A.effects");
                view.modulatorRowFolded = true;
                panel->board().toggleKeys();
                // WP39: each strip folds its lane's cards (was compact rows and the effects row to its line); the lanes
                // keep their 122, so only the modulator row's 86 and the keys' 68 come off
                shoot("lanes-folded");
                // 0.25.1 (D619): the Editor alone with Keys 908 (279, its lanes 523, 38 to the hint line's foot, the keys
                // 68, hidden 6); Controls 86 (the pinned row 76) and Play 202 more when shown
                // 0.29.0 (D634): the Mods lane hidden by its eye is 56 high, the Editor 102 shorter (was 72)
                // 0.34.0 (D666): the Editor alone with Keys 911, the eye's 98, Controls 76, Play 224
                panel->board().toggleKeys();
                view.modulatorRowFolded = false;
                expect(panel->clickForMcp("rack.A.effects").startsWith("Clicked"), "clicked: rack.A.effects");
                expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"), "clicked: rack.A.filters");
                expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"), "clicked: rack.A.sources");
                panel->board().viewChanged();
            }
            {
                // D381: the other 26 little screens (31 until the Kick, the TB-303 and the 808s left, D590) at their types' starting settings, three sources, three filters and
                // two master effects a picture (two effects keep their whole width), six pictures; the engine prepared,
                // so Sample and Grain show their recording
                synth->setRateAndBufferSizeDetails(48000.0, 512); // as a host does: the engine made its samples then
                const juce::StringArray sources { "Noise", "FM2", "FM4", "Wavetable", "String", "Modal", "Sample", "Grain", "Chip" };
                const juce::StringArray shapers { "Crusher", "Folder", "Drive", "Formant", "Comb" };
                const juce::StringArray effects { "Drive", "LoFi", "Phaser", "Flanger", "Chorus", "Compressor", "EQ", "Pump", "Grain", "Room", "Pitch", "Stutter" };
                const auto typeIndex = [&](int section, int slot, const juce::String& type)
                {
                    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(model.slotsOf(section, 0)[static_cast<std::size_t>(slot)].typeId));
                    return choice != nullptr ? choice->choices.indexOf(type) : 0;
                };
                for (int picture = 0; picture < 6; ++picture)
                {
                    for (int i = 0; i < 3; ++i)
                    {
                        const auto source = sources[picture * 3 + i], shaper = shapers[picture * 3 + i];
                        model.setSlotType(0, 0, i, source.isEmpty() ? 0 : typeIndex(0, i, source));
                        model.setSlotType(0, 1, i, shaper.isEmpty() ? 0 : typeIndex(1, i, shaper));
                    }
                    for (int i = 0; i < 12; ++i)
                    {
                        const auto effect = i >= 6 && i < 8 ? effects[picture * 2 + i - 6] : juce::String();
                        model.setSlotType(0, 3, i, effect.isEmpty() ? 0 : typeIndex(3, i, effect));
                    }
                    shoot("screens-" + juce::String(picture + 1));
                }
                {
                    // D381: the filter modes the drawing has no picture of, from their real response; P1 and P3 an SVF,
                    // P2 the Ladder. Mode, resonance and (P1's LP>HP) morph per picture
                    const auto set = [&](const juce::String& id, float plain)
                    {
                        if (auto* p = synth->getValueTreeState().getParameter(id))
                            p->setValueNotifyingHost(p->convertTo0to1(plain));
                    };
                    model.setSlotType(0, 1, 0, typeIndex(1, 0, "SVF"));
                    model.setSlotType(0, 1, 1, typeIndex(1, 1, "Ladder"));
                    model.setSlotType(0, 1, 2, typeIndex(1, 2, "SVF"));
                    struct Look { float mode1, res1, morph1, mode2, res2, mode3, res3; };
                    const std::array<Look, 3> looks { { { 2.0f, 0.5f, 0.0f, 2.0f, 0.5f, 3.0f, 0.3f },     // BP, the Ladder's BP, Notch
                                                        { 4.0f, 0.2f, 0.3f, 3.0f, 0.7f, 5.0f, 0.4f },     // LP>HP at 30 %, HP12, LP+BP
                                                        { 1.0f, 0.8f, 0.0f, 0.0f, 0.05f, 6.0f, 0.6f } } }; // HP's peak, LP24, BP+HP
                    for (std::size_t i = 0; i < looks.size(); ++i)
                    {
                        const auto& l = looks[i];
                        set("pA.p1.p5", l.mode1 / 6.0f); // a choice's place: the SVF's 7 modes, the Ladder's 4
                        set("pA.p1.p2", l.res1);
                        set("pA.p1.p6", l.morph1);
                        set("pA.p2.p5", l.mode2 / 3.0f);
                        set("pA.p2.p2", l.res2);
                        set("pA.p3.p5", l.mode3 / 6.0f);
                        set("pA.p3.p2", l.res3);
                        shoot("screens-filters-" + juce::String(static_cast<int>(i) + 1));
                    }
                }
                synth->setRateAndBufferSizeDetails(0.0, 0);
                drawnSound();
            }
            {
                // WP06 effects row (D382), WP29's lane: coolsynth-etched-effects-row.html's rows rebuilt on slots filled
                // here, each with the page's order of touching (newest first) and its kept cards (Keep this size)
                struct Row { const char* name; juce::StringArray types, newestFirst, pins; };
                const juce::StringArray twelve { "Drive", "LoFi", "Phaser", "Flanger", "Chorus", "Compressor", "Delay", "Reverb", "EQ", "Room", "Pitch", "Stutter" };
                const juce::StringArray twelveOrder { "F2", "F1", "I5", "F3", "F4", "I3", "I6", "I1", "I2", "I4", "F5", "F6" };
                const std::vector<Row> rows {
                    { "2", { "", "", "", "", "", "", "Delay", "Reverb" }, { "F2", "F1" }, {} },
                    { "3", { "", "Chorus", "", "", "", "", "Delay", "Reverb" }, { "I2", "F2", "F1" }, {} },
                    { "5", { "Drive", "Chorus", "", "", "", "", "Delay", "Reverb", "EQ" }, { "F2", "I2", "F3", "F1", "I1" }, {} },
                    { "5-kept", { "Drive", "Chorus", "", "", "", "", "Delay", "Reverb", "EQ" }, { "F2", "I2", "F3", "F1", "I1" }, { "F1" } },
                    { "8", { "Drive", "Chorus", "Phaser", "Compressor", "", "", "Delay", "Reverb", "EQ", "Room" },
                      { "F2", "F1", "I2", "F3", "F4", "I3", "I4", "I1" }, {} },
                    { "12", twelve, twelveOrder, {} },
                    { "12-kept", twelve, twelveOrder, { "F1", "F2", "I5", "F3" } },
                };
                auto& view = synth->getViewState();
                const auto cardOf = [](const juce::String& code) { return (code.startsWith("F") ? "M." : "A.") + code; };
                for (const auto& row : rows)
                {
                    for (int i = 0; i < 12; ++i)
                    {
                        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(model.slotsOf(3, 0)[static_cast<std::size_t>(i)].typeId));
                        const auto type = row.types[i];
                        model.setSlotType(0, 3, i, type.isEmpty() || choice == nullptr ? 0 : choice->choices.indexOf(type));
                    }
                    panel->frameNow();
                    view.touchedCards.clear();
                    for (const auto& c : row.newestFirst)
                        view.touchedCards.add(cardOf(c));
                    view.pinnedCards.clear();
                    for (const auto& c : row.pins)
                        view.pinnedCards.insert(cardOf(c));
                    view.cardSizes.clear();
                    panel->board().rack().row(2).lookAgain();
                    shoot("effects-" + juce::String(row.name));
                }
                view.touchedCards.clear();
                view.pinnedCards.clear();
                drawnSound();
                // 0.32.0 (D647): the master Delay's full view, Reverb beside it: its › widens it, then opens the full
                // view (Keep this size went with the click-only card sizes); × closes it
                panel->frameNow();
                if (panel->describeForMcp().contains("  card.M.F1.open: "))
                    (void) panel->clickForMcp("card.M.F1.open"); // folded as loaded: opened first
                for (int i = 0; i < 5 && panel->board().map().find("card.M.F1.opened") == nullptr; ++i)
                {
                    const auto words = panel->clickForMcp("card.M.F1.grow");
                    if (! words.startsWith("Clicked"))
                        break;
                    panel->frameNow();
                }
                if (panel->board().map().find("card.M.F1.opened") != nullptr)
                {
                    shoot("card-unfolded-effect");
                    expect(panel->clickForMcp("card.M.F1.opened.close").startsWith("Clicked"), "the full view closed by its ×");
                }
                else
                    logMessage("card-unfolded-effect: not shot, F1: " + panel->describeForMcp().fromFirstOccurrenceOf("  card.M.F1: ", false, false).upToFirstOccurrenceOf("\n", false, false));
                view.pinnedCards.clear();
                view.cardSizes.clear();
            }
            {
                // WP10: a card's lamp off, look B of coolsynth-etched-states.html (the lamp unlit, the name pale): G1, P2
                // and F1 whole; F1 folded (WP39; was very narrow); G1 folded (WP39; was compact) and unfolded.
                // Then the envelope marks from a made-up record: Env 1 chosen, held at the middle of its sustain and
                // mid-attack (its chip, the modulator row's picture, the Amp card's screen); the Global Env chosen, held.
                // 0.11.0 (WP34): Env 1 has no chip (its picture and mark are the Amp EG card's screen), so Env 3 is held
                // with it and chosen through "+ Add modulator", for the chip's mark and the modulator row's picture.
                auto& view = synth->getViewState();
                auto& board = panel->board();
                auto& rack = board.rack();
                const auto switchSlot = [&](const char* id, bool on)
                {
                    if (auto* p = synth->getValueTreeState().getParameter(id))
                        p->setValueNotifyingHost(on ? 1.0f : 0.0f);
                };
                for (const char* id : { "pA.g1.on", "pA.p2.on", "f1.on" })
                    switchSlot(id, false);
                shoot("lamp-off");
                view.cardSizes["M.F1"] = 2; // WP39: folded (was very narrow)
                rack.row(2).lookAgain();
                shoot("lamp-off-folded");
                view.cardSizes.clear();
                rack.row(2).lookAgain();
                // WP39: G1 folded by its smaller arrow and unfolded by its bigger one (was compact)
                expect(panel->clickForMcp("card.A.G1.shrink").startsWith("Clicked"), "clicked: card.A.G1.shrink");
                shoot("lamp-off-folded-g1");
                expect(panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"), "clicked: card.A.G1.grow");
                // 0.11.0 repair: the bigger arrow opens only a card that hides settings (WP39; then a side tab), and Supersaw's VA alone shows all 14; a
                // VA in G2 while G1 is opened, G2 empty again after
                auto* g2Type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g2.type"));
                if (g2Type != nullptr)
                    synth->getInterfaceModel().setSlotType(0, 0, 1, juce::jmax(0, g2Type->choices.indexOf("VA")));
                panel->frameNow();
                // 0.32.0 (D647): its › widens it while the row has room, then opens the full view; × closes it
                for (int i = 0; i < 5 && panel->board().map().find("card.A.G1.opened") == nullptr; ++i)
                {
                    if (! panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"))
                        break;
                    panel->frameNow();
                }
                expect(panel->board().map().find("card.A.G1.opened") != nullptr, "G1's full view open");
                shoot("lamp-off-unfolded");
                if (panel->board().map().find("card.A.G1.opened") != nullptr)
                    expect(panel->clickForMcp("card.A.G1.opened.close").startsWith("Clicked"), "clicked: card.A.G1.opened.close");
                if (g2Type != nullptr)
                    synth->getInterfaceModel().setSlotType(0, 0, 1, 0);
                panel->frameNow();
                for (const char* id : { "pA.g1.on", "pA.p2.on", "f1.on" })
                    switchSlot(id, true);
                panel->frameNow();

                if (const auto* genv = coolsynth::panel::sources::find("genv"))
                    (void) synth->getModRoutings().add(0, genv->id, "pA.g1.p1", 0.1f); // used, so its chip has a mark
                // 0.11.0 (WP34): Env 3's chip shown and chosen, as source.env1's click chose Env 1's before
                expect(panel->clickForMcp("source.add", std::nullopt, "Env 3").startsWith("Clicked"));
                coolsynth::synth::v3::LiveFrame f {};
                f.layers[0].voices = 1;
                f.layers[0].envelopeStage = { 5, 0, 5 }; // Env 1 (and Env 3, 0.11.0 (WP34)) held on its sustain
                f.layers[0].envelopeLevel = { 0.5f, 0.0f, 0.5f };
                f.layers[0].globalEnvelopeStage = 5;     // and the global envelope
                f.layers[0].globalEnvelope = 1.0f;
                board.showLive(f, 100.0 + t);
                shoot("envelope-mark-sustain");
                f.layers[0].envelopeStage = { 2, 0, 2 }; // Env 1 (and Env 3, 0.11.0 (WP34)) halfway up its attack
                f.layers[0].envelopeLevel = { 0.5f, 0.0f, 0.5f };
                board.showLive(f, 100.5 + t);
                shoot("envelope-mark-attack");
                expect(panel->clickForMcp("source.add", std::nullopt, "Layer Env").startsWith("Clicked")); // WP29: + Add modulator
                f.layers[0].envelopeStage = { 5, 0, 5 };
                board.showLive(f, 101.0 + t);
                shoot("envelope-mark-global");
                board.showLive(coolsynth::synth::v3::LiveFrame {}, 101.5 + t); // no note: the marks go
                // 0.11.0 (WP34): no Env 1 chip to choose again; the chosen chip left to the default, the first shown
                view.selectedModulator = {};
                drawnSound();
                panel->frameNow();
            }
            expect(panel->clickForMcp("tab.matrix").startsWith("Clicked"), "clicked: tab.matrix");
            expect(panel->clickForMcp("matrix.list").startsWith("Clicked"), "clicked: matrix.list");
            shoot("matrix-list"); // the connections the engine always makes folded, as at the start (D378)
            expect(panel->clickForMcp("matrix.fixed.A").startsWith("Clicked"), "clicked: matrix.fixed.A");
            shoot("matrix-list-fixed"); // layer A's open
            expect(panel->clickForMcp("matrix.fixed.A").startsWith("Clicked"), "clicked: matrix.fixed.A");
            expect(panel->clickForMcp("matrix.grid").startsWith("Clicked"), "clicked: matrix.grid");
            shoot("matrix-grid");
            {
                // WP16: the grid's states: a knob selected, its box open; that routing bypassed; layer A's fold open; layer
                // A's 24 rows in use (its sockets faded, the grid wider than its window: the worst case)
                auto& matrix = panel->board().matrix();
                expect(panel->clickForMcp("matrix.cell.Warmth.A.P2.Ladder.Cutoff").startsWith("Clicked"), "clicked: matrix.cell.Warmth.A.P2.Ladder.Cutoff");
                shoot("matrix-grid-selected");
                matrix.setBypass(matrix.selection(), true);
                shoot("matrix-grid-bypassed");
                expect(synth->undo());
                matrix.deselect();
                expect(panel->clickForMcp("matrix.fixed.A").startsWith("Clicked"), "clicked: matrix.fixed.A");
                shoot("matrix-grid-fixed");
                expect(panel->clickForMcp("matrix.fixed.A").startsWith("Clicked"), "clicked: matrix.fixed.A");
                auto& routings = synth->getModRoutings();
                for (int n = 0; routings.freeRows(0, coolsynth::ui::RoutingRow::Kind::matrix) > 0 && n < 200; ++n)
                    (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(1 + n / 29), 0.1f);
                shoot("matrix-grid-full");
                drawnSound();
                panel->frameNow();
            }
            expect(panel->clickForMcp("matrix.list").startsWith("Clicked"), "clicked: matrix.list");
            {
                // D431: each curve its own mark. Six rows more on layer A; every row listed takes a curve, the six in
                // turn, from the last row up so the first is in view
                const auto& all = coolsynth::panel::sources::all();
                const char* const targets[] { "pA.g1.p1", "pA.g1.p2", "pA.g1.p3", "pA.g1.p4", "pA.p1.p1", "pA.p1.p2" };
                for (int i = 0; i < 6; ++i)
                    (void) synth->getModRoutings().add(0, all[static_cast<std::size_t>(i)].id, targets[i], 0.1f * static_cast<float>(i + 1));
                panel->frameNow();
                const auto& curves = coolsynth::parameters::v3::modCurveNames();
                int curved = 0;
                for (int n = panel->board().matrix().rowsListed(); n >= 1; --n)
                    curved += panel->clickForMcp("matrix.row." + juce::String(n) + ".curve", std::nullopt, curves[(n - 1) % curves.size()]).startsWith("Clicked") ? 1 : 0;
                expect(curved >= curves.size(), "every curve on a row: " + juce::String(curved) + " rows");
                shoot("matrix-curves");
                drawnSound();
            }
            {
                const auto words = panel->clickForMcp("tab.layerA");
                expect(words.startsWith("Clicked"), "tab.layerA: " + words);
            }
            expect(pairClick(*panel).startsWith("Clicked"));
            expect(! synth->getViewState().lidOpen, "closed again");
            // WP07: all 8 macros alive, a one-layer sound in each layer (Cassette Keys on 1 to 4, Moog Bass on 5 to 8),
            // some turned
            synth->loadSoundIntoLayer(indexOf("Cassette Keys"), 0);
            synth->loadSoundIntoLayer(indexOf("Moog Bass"), 1);
            for (int m = 1; m <= 8; ++m)
                synth->getValueTreeState().getParameter("macro" + juce::String(m))->setValueNotifyingHost(0.1f * static_cast<float>(m));
            model.openHomeFor(0);
            shoot("play-eight");
            drawnSound();
        }
        theme = {};
        panel->board().setSkin(0, true);

        panel->showControllerSetup(); // the controller setup's card (D211)
        shoot("controller");
        panel->showControllerSetup(true); // its first step
        shoot("controller-step");
        coolsynth::midi::ControllerSetup::instance().stopAllLearning();
        panel->showControllerSetup(false);
        expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape closes the controller setup");

        // A 49-key keyboard chosen in Preferences, played an octave up: the line over its keys (D218).
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.useForTesting({});
        setup.setKeyboardKeys(49);
        model.keyPlayed(90);
        shoot("keyboard-line");
        theme = "-ice"; // D431: the line in the panel's orange, in silver too
        panel->board().setSkin(1, true);
        shoot("keyboard-line");
        theme = {};
        panel->board().setSkin(0, true);
        expect(map.find("keyboard") != nullptr);
        expect(panel->describeForMcp().contains("the line over your keyboard's 49 keys"), "the keys say where the line is");
        setup.useForTesting({});

        // D373: a sound of both layers loaded into one layer (a row's menu, Load into layer A) says on the hint line
        // that it replaced both; a click loads whole and says nothing (WP14).
        model.openHomeFor(0);
        auto pick = [&](const juce::String& row)
        {
            const auto l = model.list();
            const int at = l.rows.indexOf(row);
            expect(at >= 0, row);
            auto* r = map.find("row." + juce::String(at + 1));
            expect(r != nullptr, "the row is in the map");
            if (panel->clickForMcp("row." + juce::String(at + 1)).startsWith("Clicked"))
                return;
            model.clickListRow(at);
        };
        model.back();
        // 0.25.0 (D604): the list is the popup under the sound's name
        if (! panel->board().soundListOpen())
            expect(panel->clickForMcp("sound.name").startsWith("Clicked"), "clicked: sound.name");
        panel->frameNow();
        pick(coolsynth::presets::getFactoryPreset(indexOf("Juno Pad")).category);
        panel->frameNow();
        model.loadSoundInto(indexOf("Juno Pad"), 0);
        shoot("notice");
        expect(panel->board().hintLine().says().contains("uses both layers: A and B replaced."), panel->board().hintLine().says());

        // D373: the list by kind, through the panel's own button
        expect(panel->clickForMcp("list.byKind").startsWith("Clicked"), "clicked: list.byKind");
        expect(model.listedByKind());
        shoot("kinds");
        expect(panel->clickForMcp("list.byRoom").startsWith("Clicked"), "clicked: list.byRoom");
        expect(! model.listedByKind());
        (void) panel->board().closeSoundList();
    }

    /** WP10 chunk 6: a saved sound's row menu in My Sounds (questions-7.html?q=6 way A), the Rename box over the list with
        the name selected, with "Name already in use" (the drawing's "Big Room Stab" to "Reese Wide"), the Replace step and
        the Delete box (questions-3.html and -7.html); Revert after "Supersaw (edited)", after "Minimoog Trilogy Lead
        (edited)" and after "Reese + Glass Bell (edited)", the room line's place logged. Called once a theme: each picture
        with its -ice twin. Its saved sounds live in a folder of its own; the list reads the real folder again after. */
    void listStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot, bool log)
    {
        using coolsynth::presets::MySounds;
        auto& model = synth.getInterfaceModel();
        auto& board = panel.board();
        auto& map = board.map();
        const auto indexOf = [](const juce::String& nameText)
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                    return i;
            return -1;
        };
        const auto clicked = [&](const juce::String& nameText, const juce::String& choice = {})
        {
            const auto answer = panel.clickForMcp(nameText, std::nullopt, choice);
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            panel.frameNow();
        };
        const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth snapshot My Sounds");
        (void) folder.deleteRecursively();
        MySounds::setFolderForTesting(folder);
        // 0.25.0 (D604): the sound list is a popup under the sound's name, no longer a lane of the closed lid
        if (! board.soundListOpen())
            clicked("sound.name");
        expect(board.soundListOpen(), "the sound list's popup open");

        // the drawing's saved sounds, each of one layer
        synth.setCurrentProgram(indexOf("Supersaw"));
        model.clearLayer(1);
        for (const char* nameText : { "Acid Line 2", "Big Room Stab", "Night Drive Bass", "Reese Wide" })
            expect(synth.saveMySound(nameText, false) == SynthAudioProcessor::SaveResult::saved, nameText);
        panel.typeSearch("x"); // the list reads the folder again
        panel.typeSearch({});
        model.openHomeFor(0);
        if (model.inCategory())
            model.browserBack();
        const int room = model.browserList().rows.indexOf("My Sounds");
        expect(room >= 0, "My Sounds among the rooms: " + model.browserList().rows.joinIntoString(", "));
        model.clickBrowserRow(room);
        panel.frameNow();
        const int row = model.browserList().rows.indexOf("Big Room Stab");
        expect(row > 0, "Big Room Stab in My Sounds: " + model.browserList().rows.joinIntoString(", "));
        const juce::String opener = "list.row." + juce::String(row + 1) + ".menu";
        auto& box = board.smallBox();

        clicked(opener);
        expect(board.menu().showing(), "the row menu open");
        shoot("list-menu");
        clicked(opener + ".Rename" + dots);
        expect(box.showing() && box.mode() == coolsynth::panel::SmallBox::Mode::rename, "the Rename box");
        shoot("rename");
        clicked("rename.field", "Reese Wide");
        expectEquals(box.warning(), juce::String("Name already in use"));
        shoot("rename-taken");
        clicked("rename.Rename");
        expect(box.mode() == coolsynth::panel::SmallBox::Mode::replace, "the Replace step");
        shoot("replace");
        clicked("replace.Cancel");
        clicked(opener);
        clicked(opener + ".Delete" + dots);
        expect(box.showing() && box.mode() == coolsynth::panel::SmallBox::Mode::remove, "the Delete box");
        shoot("delete");
        clicked("delete.Cancel");
        expect(! box.showing() && MySounds::fileFor("Big Room Stab").existsAsFile(), "nothing deleted");
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
        panel.typeSearch("x"); // the real folder read again, as the panel opened with it
        panel.typeSearch({});

        // Revert after the name, its words dark while edited. 0.25.0 (D604): the room line left the bar for the sound
        // list's head (Board::roomLine), so no gap to it is measured; the room it names is logged
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto edited = [&](const juce::String& state, const juce::String& shown)
        {
            if (auto* p = synth.getValueTreeState().getParameter(coolsynth::parameters::v3::macroParameterId(1)))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.2f : 0.8f);
            shoot(state);
            auto* revert = map.find("play.revert");
            auto* nameText = map.find("sound.name");
            expect(revert != nullptr && revert->isVisible(), state + ": Revert shown");
            if (revert == nullptr || nameText == nullptr)
                return;
            expectEquals(nameText->getTitle(), "Sound: " + shown.upToLastOccurrenceOf(" (edited)", false, false) + ", edited", state + ": the name (WP12)");
            const auto revertLine = lineOf(panel.describeForMcp(), "  play.revert: ");
            expect(revertLine.contains("words light"), state + ": Revert's words light while edited: " + revertLine);
            expect(revert->getHelpText().startsWith("Revert: back to "), state + ": its tip names what it brings back: " + revert->getHelpText());
            if (log)
                logMessage(state + ": \"" + nameText->getTitle() + "\", Revert at " + revert->getBounds().toString() + ", the sound list's room line \""
                           + board.roomLine() + "\"");
        };
        synth.setCurrentProgram(indexOf("Supersaw"));
        edited("revert", "Supersaw (edited)");
        const int trilogy = indexOf("Minimoog Trilogy Lead");
        expect(trilogy >= 0, "Minimoog Trilogy Lead");
        if (trilogy >= 0)
        {
            synth.setCurrentProgram(trilogy);
            edited("revert-long", "Minimoog Trilogy Lead (edited)");
        }
        const int reese = indexOf("Reese"), bell = indexOf("Glass Bell");
        expect(reese >= 0 && bell >= 0, "Reese and Glass Bell");
        if (reese >= 0 && bell >= 0)
        {
            synth.setCurrentProgram(reese);
            synth.loadSoundIntoLayer(bell, 1);
            edited("revert-two-layers", "Reese + Glass Bell (edited)");
        }
        synth.setCurrentProgram(indexOf("Supersaw"));
        panel.frameNow();
        // 0.25.0 (D604): Revert always in the bar; a sound as loaded, its words grey and a click does nothing
        auto* revert = map.find("play.revert");
        expect(revert != nullptr && revert->isVisible(), "a sound as loaded: Revert still shown");
        if (revert != nullptr)
        {
            expect(lineOf(panel.describeForMcp(), "  play.revert: ").contains("words dim"), "its words dim: " + lineOf(panel.describeForMcp(), "  play.revert: "));
            expectEquals(revert->getHelpText(), juce::String("Nothing to revert: no edits yet"));
            const auto name = synth.getPatchName();
            const bool undoBefore = synth.canUndo();
            const auto label = synth.getUndoLabel();
            expect(panel.clickForMcp("play.revert").startsWith("Clicked"), "clicked: play.revert");
            panel.frameNow();
            expect(synth.getPatchName() == name && ! synth.isPatchDirty() && synth.canUndo() == undoBefore && synth.getUndoLabel() == label,
                   "a click on the grey Revert does nothing");
        }
        (void) board.closeSoundList();
    }

    /** WP10 chunks 8 to 10: the browser over the dimmed panel on Sounds, opened from the sound's name (questions-8.html
        ?q=1 way B, D427); My sounds empty; My sounds with the drawing's saved sounds and a row's menu open (D415); the
        Rename box under its row with "Name already in use" (questions-3.html ?q=7); the Delete box in the browser's middle
        (?q=8); chunk 11's browser opened from a Sample card, on Samples and on Sounds (D442 view 3); Save sound with its
        Kind menu open, and on a sound with no kind, "No kind" (?q=9, D442). Called once a
        theme: each picture with its -ice twin. Its saved sounds and ratings live in a folder of its own; the list reads
        the real folder again after. */
    void browserStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        using coolsynth::presets::MySounds;
        using coolsynth::presets::Ratings;
        using Tab = coolsynth::panel::Browser::Tab;
        using Mode = coolsynth::panel::SmallBox::Mode;
        auto& model = synth.getInterfaceModel();
        auto& board = panel.board();
        auto& browser = board.browser();
        auto& save = board.saveSound();
        auto& box = board.smallBox();
        const auto indexOf = [](const juce::String& nameText)
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                    return i;
            return -1;
        };
        const auto clicked = [&](const juce::String& nameText, const juce::String& choice = {})
        {
            const auto answer = panel.clickForMcp(nameText, std::nullopt, choice);
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            panel.frameNow();
        };
        const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth snapshot browser");
        (void) folder.deleteRecursively();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        Ratings::setFileForTesting(folder.getChildFile("ratings.json"));
        if (synth.getViewState().lidOpen)
            clicked("lid");
        synth.setCurrentProgram(indexOf("Supersaw"));
        model.openHomeFor(0);
        model.setLoadLayer(0);
        panel.frameNow();

        // the browser on Sounds, the loaded sound's row in view. 0.25.0 (D604): the sound's name opens the sound list's
        // popup, its foot's Browse… the browser
        (void) board.closeSoundList();
        clicked("sound.name");
        expect(board.soundListOpen(), "the sound's name opens the sound list");
        clicked("list.browse");
        expect(! board.soundListOpen(), "Browse… closes the list");
        expect(browser.showing() && browser.tab() == Tab::sounds, "the browser on Sounds");
        shoot("browser");

        // WP14 bundle 4: two sounds in the layers, Load into on B, a setting locked (the foot names it, left of Undo or
        // Clear), Steinway Grand greyed with no library; then Samples opened from the sound's name, its head naming the
        // slot a click fills
        {
            namespace sv3 = coolsynth::synth::v3;
            auto& library = sv3::SampleLibrary::instance();
            const auto root = library.root();
            const auto nowhere = folder.getChildFile("no library");
            (void) nowhere.createDirectory();
            library.setRoot(nowhere);
            model.loadSoundInto(indexOf("Glass Bell"), 1);
            synth.setLocked("pA.mix.level", true);
            clicked("browser.intoB");
            browser.typeSearch("Grand");
            panel.frameNow();
            expect(browser.says().upToFirstOccurrenceOf("\n", false, false).contains("Load into: B"), browser.says().upToFirstOccurrenceOf("\n", false, false));
            shoot("browser-into-b-locked");
            browser.typeSearch({});
            clicked("browser.intoWhole");
            browser.chooseTab(Tab::samples);
            panel.frameNow();
            shoot("browser-samples");
            browser.chooseTab(Tab::sounds);
            synth.setLocked("pA.mix.level", false);
            library.setRoot(root);
            synth.setCurrentProgram(indexOf("Supersaw"));
            panel.frameNow();
        }

        // My sounds with nothing saved: its three lines and Show folder
        browser.chooseTab(Tab::mine);
        panel.frameNow();
        expect(browser.says().contains("No saved sounds yet"), browser.says().upToFirstOccurrenceOf("\n", false, false));
        shoot("browser-mine-empty");

        // the drawing's saved sounds, each of one layer; a row's menu open (no "Back" here, D415)
        model.clearLayer(1);
        for (const char* nameText : { "Acid Line 2", "Big Room Stab", "Night Drive Bass", "Reese Wide" })
            expect(synth.saveMySound(nameText, false) == SynthAudioProcessor::SaveResult::saved, nameText);
        browser.lookAgain(); // the folder read again
        panel.frameNow();
        const int slot = browser.namesShown().indexOf("Big Room Stab");
        expect(slot >= 0, "Big Room Stab in My sounds: " + browser.namesShown().joinIntoString(", "));
        const juce::String opener = "browser.row." + juce::String(slot + 1) + ".menu";
        clicked(opener);
        expect(board.menu().showing(), "the row menu open");
        shoot("browser-mine-menu");

        // Rename under its row, "Name already in use" (the drawing's "Big Room Stab" to "Reese Wide")
        clicked(opener + ".Rename" + dots);
        expect(box.showing() && box.mode() == Mode::rename, "the Rename box");
        clicked("rename.field", "Reese Wide");
        expectEquals(box.warning(), juce::String("Name already in use"));
        shoot("browser-rename-in-use");
        clicked("rename.Cancel");

        // Delete in the browser's middle
        clicked(opener);
        clicked(opener + ".Delete" + dots);
        expect(box.showing() && box.mode() == Mode::remove, "the Delete box");
        shoot("browser-delete");
        clicked("delete.Cancel");
        expect(! box.showing() && MySounds::fileFor("Big Room Stab").existsAsFile(), "nothing deleted");
        browser.chooseTab(Tab::sounds);
        clicked("browser.close");
        expect(! browser.showing());

        // WP10 chunk 11 (D442 view 3): the browser opened from A G1 made a Sample card, the lid open on layer A; on
        // Samples, "For A · G1 Sample" after the tabs; on Sounds the same, no Into
        {
            namespace pv3 = coolsynth::parameters::v3;
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            synth.setCurrentProgram(indexOf("Supersaw"));
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(
                    synth.getValueTreeState().getParameter(pv3::typeParameterId({ pv3::Part::a, pv3::SlotKind::generator, 1 }))))
                type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
            if (! synth.getViewState().lidOpen)
                clicked("lid");
            clicked("tab.layerA");
            browser.showForCard(0, 1);
            panel.frameNow();
            const auto head = browser.says().upToFirstOccurrenceOf("\n", false, false);
            // 0.11.0 (WP34 bundle 3): "For A · Sample", the card by its name
            expect(browser.showing() && browser.tab() == Tab::samples && head.contains("tab Samples, For A" + dot + "Sample: "), head);
            shoot("browser-card-samples");
            browser.chooseTab(Tab::sounds);
            panel.frameNow();
            expect(browser.says().upToFirstOccurrenceOf("\n", false, false).contains("tab Sounds, For A" + dot + "Sample: "), // 0.11.0 (WP34 bundle 3)
                   browser.says().upToFirstOccurrenceOf("\n", false, false));
            shoot("browser-card-sounds");
            clicked("browser.close");
            clicked("lid");
            synth.setCurrentProgram(indexOf("Supersaw"));
            panel.frameNow();
        }

        // Save sound with its Kind menu open; then on a sound with no kind, "No kind" (D442)
        synth.setCurrentProgram(indexOf("Supersaw"));
        panel.frameNow();
        save.show();
        panel.frameNow();
        clicked("saveSound.kind");
        expect(board.menu().showing(), "the Kind menu open");
        shoot("save-kind-menu");
        board.menu().close();
        // 0.17.0 (WP41): its error state, a name in use, pictured too
        // 0.18.0: a name from My sounds (the folder of this test holds Big Room Stab), so the line shows
        expect(panel.clickForMcp("saveSound.name", std::nullopt, "Big Room Stab").startsWith("Clicked"), "typed as by the MCP: the field's check runs at once");
        panel.frameNow();
        expect(save.nameTaken(), "the name in use: its line shows");
        shoot("save-name-in-use");
        save.hide();
        const auto kind = synth.soundKind();
        synth.setSoundKind({});
        save.show();
        panel.frameNow();
        expectEquals(save.kindShown(), juce::String("No kind"));
        shoot("save-no-kind");
        save.hide();
        synth.setSoundKind(kind);

        MySounds::setFolderForTesting({});
        Ratings::setFileForTesting({});
        (void) folder.deleteRecursively();
        panel.typeSearch("x"); // the real folder read again, as the panel opened with it
        panel.typeSearch({});
    }

    /** WP30 bundle 2: the Sounds lane's states, each in both looks:
          sounds-typical   the sound's room, its lit row with the bar, the pills, the scroll mark
          sounds-scrolled  the wheel scrolled the room, the mark lower, the lit row out of view
          sounds-search    "pad" searched: the well's ring, the ×, a room's pill first on each row
          sounds-none      a search with no hit: ‹ Back and "No sounds found"
          sounds-top       the list at its top: the rows above the rooms, then the rooms
          sounds-missing   Steinway Grand with no library: greyed, "Not installed" rightmost
        With the first look it lists every name a row cuts: every room's rows, and each factory sound searched by its
        own name (a search row has its room's pill first, so less room). WP30 says the room lists cut none at 403. */
    void soundStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot, bool log)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& model = synth.getInterfaceModel();
        auto& list = panel.board().soundList();
        // 0.25.0 (D604): the sound list is the popup under the sound's name, opened by a click on it
        if (! panel.board().soundListOpen())
            expect(panel.clickForMcp("sound.name").startsWith("Clicked"), "clicked: sound.name");
        expect(panel.board().soundListOpen(), "the sound list's popup open");
        model.openHomeFor(0);
        panel.frameNow();
        shoot("sounds-typical");
        list.mouseWheelMove(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &list, &list,
                                             juce::Time::getCurrentTime(), {}, juce::Time::getCurrentTime(), 1, false),
                            juce::MouseWheelDetails { 0.0f, -10.0f, false, false, false });
        shoot("sounds-scrolled");
        model.openHomeFor(0);
        panel.typeSearch("pad");
        shoot("sounds-search");
        panel.typeSearch("zzqxw");
        expect(list.says().contains("No sounds found"), "no hit: the words");
        shoot("sounds-none");
        panel.typeSearch({});
        model.openHomeFor(0);
        model.back();
        shoot("sounds-top");
        {
            auto& library = sv3::SampleLibrary::instance();
            const auto root = library.root();
            const auto nowhere = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no library snapshot");
            (void) nowhere.createDirectory();
            library.setRoot(nowhere);
            panel.typeSearch("Steinway");
            shoot("sounds-missing");
            panel.typeSearch({});
            library.setRoot(root);
            (void) nowhere.deleteRecursively();
        }
        if (log)
        {
            // every room's rows (by room and by kind), then each factory sound searched by its own name
            juce::StringArray inRooms, inSearch;
            for (const bool byKind : { false, true })
            {
                model.openHomeFor(0);
                model.back();
                panel.frameNow();
                const auto top = model.browserList();
                if (const int sw = top.rows.indexOf(byKind ? "Show by kind" : "Show by room"); sw >= 0)
                    model.clickBrowserRow(sw);
                panel.frameNow();
                const auto rooms = model.browserList();
                for (int r = 0; r < rooms.rows.size(); ++r)
                {
                    if (rooms.rows[r].startsWith("Undo: ") || rooms.rows[r].startsWith("Clear layer ") || rooms.rows[r].startsWith("Show by "))
                        continue;
                    model.openHomeFor(0);
                    model.back();
                    panel.frameNow();
                    const int at = model.browserList().rows.indexOf(rooms.rows[r]);
                    if (at < 0)
                        continue;
                    model.clickBrowserRow(at);
                    panel.frameNow();
                    for (const auto& cut : list.cutNames())
                        inRooms.addIfNotAlreadyThere(rooms.rows[r] + ": " + cut);
                }
            }
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                const auto name = coolsynth::presets::getFactoryPreset(i).name;
                panel.typeSearch(name);
                for (const auto& cut : list.cutNames())
                    if (cut.startsWith(name))
                        inSearch.addIfNotAlreadyThere(cut);
            }
            panel.typeSearch({});
            logMessage("the Sounds lane cuts in a room's list " + juce::String(inRooms.size()) + " names" + (inRooms.isEmpty() ? juce::String() : ": " + inRooms.joinIntoString(" | ")));
            logMessage("the Sounds lane cuts in a search " + juce::String(inSearch.size()) + " names" + (inSearch.isEmpty() ? juce::String() : ": " + inSearch.joinIntoString(" | ")));
            expect(inRooms.isEmpty(), "no factory name cut in a room's list (WP30): " + inRooms.joinIntoString(" | "));
            // back to the rooms
            model.openHomeFor(0);
            model.back();
            panel.frameNow();
            if (const int sw = model.browserList().rows.indexOf("Show by room"); sw >= 0)
                model.clickBrowserRow(sw);
        }
        model.openHomeFor(0);
        (void) panel.board().closeSoundList();
        panel.frameNow();
    }

    /** WP10 chunk 7, the Arp and Chord box beside the list (coolsynth-etched-arp-box.html way A): folded, open with its nine
        knobs and New Patterns, on layer A's own arp with "On" lit (questions-3.html?q=10 way A), and Learn listening.
        Called once a theme: each picture with its -ice twin. What it sets it sets back. */
    void arpStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        // 0.29.0 (the designer's note of 20 December): one arp for the sound, the Arp lane's eleven knobs and three
        // switches, the Chord's switch and round Learn, the Voices lane's Arp switch. Each setting put back after.
        //   closed           the arp off: everything but its switch pale
        //   arp-on           the arp on, Euclid off: Offset, the loops and their captions pale
        //   arp-euclid       Arp and Euclid on: all in play; Offset -3, the loops 5 of 8 and 3 of 5
        //   arp-worst        the widest values: Random Walk at 1/16T, Gate, Swing and Chance at their most, 16 of 16
        //   chord-off        Chord off: Learn dimmed, Strum idle
        //   chord-major      Major: Learn dimmed (a built-in chord)
        //   chord-custom     Custom 1: Learn ready
        //   chord-learn      Custom 1, Learn listening: its lamp lit blue (held lit for the picture)
        //   split            Split on: the zone lines A and B under the keys, the split at C4
        //   layer-arp-b      the arp's Layers on B (0.31.0; layer A's Arp switch off before)
        namespace ids = coolsynth::parameters::ids;
        namespace pv = coolsynth::parameters::v3;
        auto& state = synth.getValueTreeState();
        const auto setTo = [&state](const juce::String& id, float value)
        {
            if (auto* p = state.getParameter(id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost(value);
                p->endChangeGesture();
            }
        };
        const auto plainOf = [&state](const juce::String& id) { auto* p = state.getParameter(id); return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f; };
        const auto setPlain = [&setTo, &state](const juce::String& id, float plain)
        {
            if (auto* p = state.getParameter(id))
                setTo(id, p->convertTo0to1(plain));
        };
        const int layerWas = synth.getInterfaceModel().loadLayer();
        synth.getInterfaceModel().setLoadLayer(0);
        if (synth.getViewState().lidOpen)
            expect(pairClick(panel).startsWith("Clicked"));
        // 0.25.0 (D604): the closed lid's lanes are the Play view's: shown here, hidden again at the end as they were
        const bool playWasShown = synth.getViewState().playOpen;
        if (! playWasShown)
            expect(panel.clickForMcp("view.play").startsWith("Clicked"), "clicked: view.play");
        expect(panel.board().arpBox().isVisible(), "the Play view's lanes shown");
        auto& box = panel.board().arpBox();
        const auto chordId = [](const char* field) { return pv::soundChordParameterId(field); };
        const juce::StringArray touched { juce::String(ids::arpEnabled), ids::arpPattern, ids::arpOctaveRange, ids::arpRhythm, ids::arpEuclideanPulses,
                                          ids::arpEuclideanSteps, ids::arpNotePulses, ids::arpNoteSteps, ids::arpOffset, ids::arpSwing,
                                          ids::arpRateDivision, ids::arpGate, ids::arpChance, ids::arpLayers, chordId("on"), chordId("type"), chordId("strum"),
                                          chordId("learn"), pv::partModeParameterId };
        std::vector<float> was;
        for (const auto& id : touched)
            was.push_back(plainOf(id));

        setPlain(ids::arpEnabled, 0.0f);
        shoot("closed");
        setPlain(ids::arpEnabled, 1.0f);
        setPlain(ids::arpRhythm, 0.0f);
        shoot("arp-on");
        expect(box.arpOnShown() && ! box.loopsShown(), "the arp on, Euclid off");
        setPlain(ids::arpRhythm, 1.0f);
        setPlain(ids::arpEuclideanPulses, 5.0f);
        setPlain(ids::arpEuclideanSteps, 8.0f);
        setPlain(ids::arpNotePulses, 3.0f);
        setPlain(ids::arpNoteSteps, 5.0f);
        setPlain(ids::arpOffset, -3.0f);
        shoot("arp-euclid");
        expect(box.loopsShown(), "Arp and Euclid on: the loops in play");
        setPlain(ids::arpPattern, 9.0f);
        setPlain(ids::arpRateDivision, 8.0f); // 1/16T
        setPlain(ids::arpGate, 1.0f);
        setPlain(ids::arpChance, 1.0f);
        setPlain(ids::arpSwing, 0.75f);
        setPlain(ids::arpEuclideanPulses, 16.0f);
        setPlain(ids::arpEuclideanSteps, 16.0f);
        setPlain(ids::arpNotePulses, 16.0f);
        setPlain(ids::arpNoteSteps, 16.0f);
        setPlain(ids::arpOffset, 8.0f);
        shoot("arp-worst");

        // 0.31.0: the Chord's own switch, its choices without Off (Major 2, Custom 1 12)
        setPlain(chordId("on"), 0.0f);
        setPlain(chordId("type"), 12.0f);
        shoot("chord-off");
        expect(box.learnState() == coolsynth::panel::ArpBox::Learn::dimmed, "Chord off: Learn dimmed, Custom 1 too");
        setPlain(chordId("on"), 1.0f);
        setPlain(chordId("type"), 2.0f);
        setPlain(chordId("strum"), -200.0f);
        shoot("chord-major");
        expect(box.learnState() == coolsynth::panel::ArpBox::Learn::dimmed, "Major: Learn dimmed");
        setPlain(chordId("type"), 12.0f);
        setPlain(chordId("strum"), 35.5f);
        shoot("chord-custom");
        expect(box.learnState() == coolsynth::panel::ArpBox::Learn::ready, "Custom 1: Learn ready");
        setPlain(chordId("learn"), 1.0f);
        panel.frameNow();
        box.holdLamp(true);
        shoot("chord-learn");
        expect(box.learnState() == coolsynth::panel::ArpBox::Learn::listening && box.lampLit(), "Learn listening, its lamp lit");
        box.holdLamp(std::nullopt);
        setPlain(chordId("learn"), 0.0f);
        setPlain(pv::partModeParameterId, 1.0f);
        shoot("split");
        setPlain(ids::arpLayers, 1.0f); // 0.31.0: the arp on layer B alone
        shoot("layer-arp-b");

        for (int i = 0; i < touched.size(); ++i)
            setPlain(touched[i], was[static_cast<std::size_t>(i)]);
        synth.getInterfaceModel().setLoadLayer(layerWas);
        if (! playWasShown)
            expect(panel.clickForMcp("view.play").startsWith("Clicked"), "clicked: view.play");
        panel.frameNow();
    }

    /** WP09: what a modulated knob shows (D420, D422, D425, D427, D444), each card shot twice its size:
          mod-ladder        P2 Ladder: LFO 1 on Cutoff both ways at 0.6 by 15 %, the macro 4 on Resonance at 0.3 by +30 %,
                            playing (the arc and dot), as modulation-explained.html?q=6's left card
          mod-count         G1 with one, two and four modulations on its first three knobs, the last "+2" (questions-2.html?q=4)
          mod-two-rings     the same playing: the arc on the first track (questions-6.html?q=3 way A)
        The lid open on layer A; the sound is the caller's to load again. */
    void modulationStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&, juce::Component*)>& shootPart)
    {
        namespace sv3 = coolsynth::synth::v3;
        namespace pv = coolsynth::parameters::v3;
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        auto& routings = synth.getModRoutings();
        auto& map = panel.board().map();
        const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
        const auto put = [&](int layer, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr && choice->choices.indexOf(type) >= 0, "the type " + type);
            if (choice != nullptr)
                model.setSlotType(layer, section, slot, std::max(0, choice->choices.indexOf(type)));
        };
        const auto clear = [&]
        {
            for (const auto& r : routings.rows())
                if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                    routings.remove(r);
        };
        const auto set = [&](const juce::String& id, float normalised)
        {
            if (auto* p = state.getParameter(id))
                p->setValueNotifyingHost(normalised);
        };
        // a knob's value in its slot's units, as the record carries it
        const auto units = [&](const juce::String& id, float normalised)
        {
            auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(id));
            const int n = id.fromLastOccurrenceOf(".p", false, false).getIntValue();
            return p != nullptr ? sv3::descriptorToUnits(p->currentDescriptor().params[static_cast<std::size_t>(n - 1)], normalised) : 0.0f;
        };
        const auto knobOn = [&](const juce::String& card, const juce::String& nameText) -> juce::String
        {
            for (int k = 1; k <= 4; ++k)
                if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(map.find(card + ".knob." + juce::String(k))); knob != nullptr && knob->name == nameText)
                    return knob->parameter() != nullptr ? knob->parameter()->getParameterID() : juce::String();
            expect(false, card + ": no " + nameText);
            return {};
        };
        // a row added, or what stopped it (the reach: 1 already, 2 full, 3 cannot)
        const auto adds = [&](int source, const juce::String& id, float amount)
        {
            const auto why = static_cast<int>(routings.reach(0, source, id));
            expect(routings.add(0, source, id, amount) >= 0, "source " + juce::String(source) + " on " + id + ": reach " + juce::String(why));
        };
        double now = 500.0;
        const auto live = [&](const sv3::LiveFrame& f)
        {
            panel.frameNow();
            now += 0.04;
            panel.board().showLive(f, now);
        };
        // each knob's marks (rings, count, the value in use), the count against its name (line, baseline, 3 after it,
        // whole pixels), and the room mark to mark between neighbours, every one carrying its most
        const auto marks = [&](const juce::String& picture, const juce::String& card)
        {
            auto* whole = map.find(card);
            juce::StringArray said;
            juce::Array<juce::Point<float>> middles;
            juce::Array<bool> smalls;
            juce::Array<float> bodies;
            for (int k = 1; k <= 4; ++k)
            {
                const auto nameText = card + ".knob." + juce::String(k);
                auto* knob = dynamic_cast<coolsynth::controls::Knob*>(map.find(nameText));
                if (knob == nullptr || ! knob->isVisible())
                    continue;
                const bool small = knob->look().size < 30.0f;
                auto line = knob->name + ": band, " + juce::String(static_cast<int>(knob->rings.size())) + " ring(s), "
                            + (knob->liveShown().has_value() ? "arc and dot" : "no arc") + ", count " + juce::String(knob->count);
                if (auto* count = map.find(nameText + ".count"); count != nullptr && count->isVisible() && whole != nullptr)
                {
                    const auto at = whole->getLocalArea(count->getParentComponent(), count->getBounds().toFloat()).reduced(2.0f, 0.0f);
                    const auto text = whole->getLocalArea(knob->getParentComponent(), coolsynth::panel::Rack::nameTextArea(*knob));
                    // its click spot, on whole pixels; the drawn count's line and baseline are "Panel: alignment"'s
                    line << " shown, its spot " << juce::String(at.getX() - text.getRight(), 2) << " after the name, its middle "
                         << juce::String(at.getCentreY() - text.getCentreY(), 2) << " from the name's";
                    expectWithinAbsoluteError(at.getCentreY(), text.getCentreY(), 0.5f, picture + ": the count's spot on its name's line");
                }
                else if (knob->count > 0)
                    line << " left out (no room)";
                if (! small && whole != nullptr)
                {
                    // the room "+2" would have here: 3 after the name, then 3 clear of the next name or 4 inside the card
                    const auto text = coolsynth::panel::Rack::nameTextArea(*knob);
                    const float needs = std::round(text.getRight() + 3.0f) + coolsynth::kit::shapedWidth(coolsynth::controls::Knob::nameFont(), "+2");
                    float limit = static_cast<float>(whole->getWidth()) - 4.0f; // the card's own: its knobs are its children
                    if (auto* next = dynamic_cast<coolsynth::controls::Knob*>(map.find(card + ".knob." + juce::String(k + 1))); next != nullptr && next->isVisible())
                        limit = coolsynth::panel::Rack::nameTextArea(*next).getX() - 3.0f;
                    expect(knob->getParentComponent() == whole, picture + ": " + knob->name + " on its card");
                    line << ", room for +2: " << juce::String(limit - needs, 2);
                }
                said.add(line);
                if (whole != nullptr)
                {
                    middles.add(whole->getLocalPoint(knob, knob->centre()));
                    smalls.add(small);
                    bodies.add(knob->look().size * 0.5f - 11.0f);
                }
            }
            // the tracks a knob's marks can lie on over its whole travel (-135 to +135 degrees), each with the half width
            // of its widest mark: the band; the first ring with the dot of the value in use (2.2, small 1.3); the second
            struct Track { float radius, half; };
            const auto tracksOf = [&](int i) -> std::vector<Track>
            {
                if (smalls[i])
                    return { { 7.0f, 1.1f }, { 10.5f, 1.3f } };
                const float r = bodies[i];
                return { { r + 2.7f, 1.7f }, { r + 7.5f, 2.2f }, { r + 10.5f, 1.3f } };
            };
            const auto apart = [&](int a, int b)
            {
                float least = 1.0e9f;
                for (const auto& ta : tracksOf(a))
                    for (const auto& tb : tracksOf(b))
                        for (int s = 0; s <= 270; ++s)
                            for (int t = 0; t <= 270; ++t)
                            {
                                const float u = juce::degreesToRadians(-135.0f + static_cast<float>(s)), v = juce::degreesToRadians(-135.0f + static_cast<float>(t));
                                const juce::Point<float> p { middles[a].x + ta.radius * std::sin(u), middles[a].y - ta.radius * std::cos(u) };
                                const juce::Point<float> q { middles[b].x + tb.radius * std::sin(v), middles[b].y - tb.radius * std::cos(v) };
                                least = std::min(least, p.getDistanceFrom(q) - ta.half - tb.half);
                            }
                return least;
            };
            for (int i = 1; i < middles.size(); ++i)
            {
                const float room = apart(i - 1, i);
                said.add("knobs " + juce::String(i) + " and " + juce::String(i + 1) + ": " + juce::String(room, 2) + " mark to mark");
                expect(room >= 0.0f, picture + ": knobs " + juce::String(i) + " and " + juce::String(i + 1) + " clear, " + juce::String(room, 2));
            }
            logMessage(picture + ": " + said.joinIntoString("; "));
        };
        // a record with every value in use where its knob is set: only the values a test moves then differ (a made-up
        // record's zeros would put an arc on every other knob)
        const auto asSet = [&]
        {
            sv3::LiveFrame f {};
            f.layers[0].voices = 1;
            for (int s = 0; s < 6; ++s)
            {
                const auto slot = "pA." + (s < 3 ? "g" + juce::String(s + 1) : "p" + juce::String(s - 2)) + ".";
                auto& live = f.layers[0].slots[static_cast<std::size_t>(s)];
                for (int n = 1; n <= 12; ++n)
                    if (auto* p = state.getParameter(slot + "p" + juce::String(n)))
                        live.value[static_cast<std::size_t>(n - 1)] = units(slot + "p" + juce::String(n), p->getValue());
                const auto plain = [&](const char* field, float& to)
                {
                    if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(slot + field)))
                        to = p->convertFrom0to1(p->getValue());
                };
                plain("level", live.level);
                plain("pan", live.pan);
                plain("amount", live.amount);
            }
            for (int s = 0; s < 6; ++s)
                for (int n = 1; n <= 12; ++n)
                {
                    if (auto* p = state.getParameter("f" + juce::String(s + 1) + ".p" + juce::String(n)))
                        f.master[static_cast<std::size_t>(s)][static_cast<std::size_t>(n - 1)] = p->getValue();
                    if (auto* p = state.getParameter("pA.i" + juce::String(s + 1) + ".p" + juce::String(n)))
                        f.layers[0].inserts[static_cast<std::size_t>(s)][static_cast<std::size_t>(n - 1)] = p->getValue();
                }
            return f;
        };

        clear();
        put(0, 1, 1, "Ladder");
        panel.frameNow();
        // P2 Ladder: Cutoff at 0.6, LFO 1 by 15 % both ways; Resonance at 0.3, the macro 4 by +30 %
        const auto cutoff = knobOn("card.A.P2", "Cutoff"), resonance = knobOn("card.A.P2", "Resonance");
        set(cutoff, 0.6f);
        set(resonance, 0.3f);
        adds(src(sv3::ModSource::lfo1), cutoff, 0.15f);
        adds(src(sv3::ModSource::macro4), resonance, 0.3f);
        // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // (mod-reverb-slim: a folded card has no small knobs to ring)
        auto f = asSet();
        f.layers[0].slots[4].value[0] = units(cutoff, 0.72f);   // P2's cutoff in use: 0.72 of its travel
        f.layers[0].slots[4].value[1] = units(resonance, 0.39f); // its resonance: 0.39
        live(f);
        shootPart("mod-ladder", map.find("card.A.P2"));
        marks("mod-ladder", "card.A.P2");

        // G1 with one, two and four modulations on its first three knobs
        clear();
        live({});
        juce::StringArray ids;
        // the first three a source can reach (a setting that does not move, as a voice count, takes none: WP09)
        // (0.12.0, WP38: VA's Semitone, Fine and Octave now come second to fourth, so the first three past them)
        for (int k = 1; k <= 8 && ids.size() < 3; ++k)
            if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(map.find("card.A.G1.knob." + juce::String(k)));
                knob != nullptr && knob->parameter() != nullptr
                && routings.reach(0, src(sv3::ModSource::env1), knob->parameter()->getParameterID()) == coolsynth::ui::ModRoutings::Reach::yes)
            {
                ids.add(knob->parameter()->getParameterID());
                knob->parameter()->setValueNotifyingHost(0.45f);
            }
        expectEquals(ids.size(), 3, "G1's first three knobs");
        logMessage("mod-count: " + ids.joinIntoString(", "));
        if (ids.size() == 3)
        {
            // the drawing's four on Detune (questions-2.html q4): Env 2 +40 %, LFO 1 +25 %, a macro +15 %, Velocity +10 %;
            // beside the next knob's name, where "+2" has room
            adds(src(sv3::ModSource::env1), ids[0], 0.25f);
            adds(src(sv3::ModSource::env2), ids[1], 0.4f);
            adds(src(sv3::ModSource::lfo1), ids[1], 0.25f);
            adds(src(sv3::ModSource::macro1), ids[1], 0.15f);
            adds(src(sv3::ModSource::velocity), ids[1], 0.1f);
            adds(src(sv3::ModSource::env1), ids[2], 0.25f);
            adds(src(sv3::ModSource::lfo1), ids[2], 0.15f);
        }
        panel.frameNow();
        shootPart("mod-count", map.find("card.A.G1"));
        marks("mod-count", "card.A.G1");
        auto two = asSet();
        for (int k = 0; k < 3 && k < ids.size(); ++k)
        {
            // a slot's value in its units; a generator's level, pan or amount as its setting's own number
            auto& slot = two.layers[0].slots[0];
            const auto field = ids[k].fromLastOccurrenceOf(".", false, false);
            auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(ids[k]));
            if (field.startsWith("p") && field.substring(1).containsOnly("0123456789"))
                slot.value[static_cast<std::size_t>(juce::jlimit(1, 12, field.substring(1).getIntValue()) - 1)] = units(ids[k], 0.62f);
            else if (p != nullptr && (field == "level" || field == "pan" || field == "amount"))
                (field == "level" ? slot.level : field == "pan" ? slot.pan : slot.amount) = p->convertFrom0to1(0.62f);
            else
                expect(false, ids[k] + ": no value in use in the record");
        }
        live(two);
        shootPart("mod-two-rings", map.find("card.A.G1"));
        marks("mod-two-rings", "card.A.G1");
        live({});
        // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // (mod-compact-bar: the compact card's bars went with it)
        clear();
        panel.frameNow();
    }

    /** WP09 bundle 2: a source dragged onto a knob (D420, D427, D444), as the drawings place the pointer:
          drag-env2        Env 2 in the air, lid open, the pointer 0.3 of the way from the chip to P2's Cutoff across and 0.55
                           down (questions-2.html?q=1 way A, questions-6.html?q=1 way A), the whole board; 0.11.0 (WP34):
                           Env 3's chip, Env 2 having none
          drag-step-seq    Step Seq over the filters folded, Chorus in I2, the master's Delay folded and Reverb normal
                           with two rings on Damping, the pointer at the top of the empty F3 (questions-6.html?q=2), the whole board
          drag-macro       macro 4's name in the air, the pointer at the top of G2 (questions-6.html?q=4 way A), the whole board
          play-grips       the Macros plate with each name's grip, twice its size (questions-2.html?q=2 way B)
          drop-box         LFO 1 dropped on P2's Cutoff: its box beside it, twice its size (questions-2.html?q=7 way A)
          drop-amp-level   LFO 1 dropped on the Amp's Level: its box at its left (questions-6.html?q=5 way A), twice its size;
                           0.11.0 (WP34): Level is behind Amp EG's bigger arrow (WP39), so on the opened Amp EG card
        The lid open on layer A; the sound is the caller's to load again. */
    void dragStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot,
                    const std::function<void(const juce::String&, juce::Rectangle<int>)>& shootArea)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        auto& routings = synth.getModRoutings();
        const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
        const auto onBoard = [&](const juce::String& nameText) -> juce::Rectangle<float>
        {
            auto* c = map.find(nameText);
            expect(c != nullptr, "no " + nameText);
            return c != nullptr ? board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat() : juce::Rectangle<float>();
        };
        const auto centreOf = [&](const juce::String& nameText) -> juce::Point<float>
        {
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(nameText)))
                return board.getLocalPoint(k, k->centre());
            return onBoard(nameText).getCentre();
        };
        // WP29 bundle 4: a source without a chip in the modulation lane gets one from "+ Add modulator", the chosen
        // source chosen again after it
        const auto showChip = [&](const juce::String& key)
        {
            if (map.find("source." + key) != nullptr)
                return;
            const auto chosen = synth.getViewState().selectedModulator;
            const auto* s = coolsynth::panel::sources::find(key);
            expect(s != nullptr && panel.clickForMcp("source.add", std::nullopt, s->name).startsWith("Clicked"), "+ Add modulator: " + key);
            (void) panel.clickForMcp("source." + chosen);
            panel.frameNow();
        };
        const auto inAir = [&](int source, const juce::String& from, juce::Point<float> tip, const juce::String& picture)
        {
            auto* start = map.find(from);
            expect(start != nullptr, "no " + from);
            if (start == nullptr)
                return;
            rack.startDrag(source, *start);
            rack.moveDrag(tip);
            board.hintDrag();
            panel.frameNow();
            logMessage(picture + ": " + rack.dragSays() + "; the hint line: " + board.hintLine().says() + "; the copy " + rack.dragLayer().copyArea().toString());
            shoot(picture);
            rack.cancelDrag();
            board.hintDrag();
        };
        const auto put = [&](int layer, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            const int index = choice == nullptr ? -1 : type.isEmpty() ? 0 : choice->choices.indexOf(type); // none: the empty slot
            expect(index >= 0, "the type " + type);
            if (choice != nullptr)
                model.setSlotType(layer, section, slot, std::max(0, index));
        };
        panel.frameNow();
        // Env 2 heading for P2's Cutoff. 0.11.0 (WP34): Env 2 has no chip (it is on the EG card), so Env 3's chip is the
        // envelope in the air; the picture keeps its name
        {
            showChip("env3");
            const auto chip = onBoard("source.env3");
            const auto target = centreOf("card.A.P2.knob.1");
            const juce::Point<float> tip { std::round(chip.getCentreX() + 0.3f * (target.x - chip.getCentreX())), std::round(chip.getY() + 0.55f * (target.y - chip.getY())) };
            inAir(src(sv3::ModSource::env3), "source.env3", tip, "drag-env2");
        }
        // Step Seq over folded filters and the drawing's effects row. WP39: the filters' lane strip folds its cards (was
        // compact). The master lane holds the drawing's two, Delay folded by its smaller arrow (was very narrow) and
        // Reverb a normal card: with five or six master effects in (the drawn sound's), the lane folded Reverb by itself
        // (the caller loads the sound again)
        {
            put(0, 3, 1, "Chorus");
            for (int i = 0; i < 6; ++i)
                put(0, 3, 6 + i, i == 0 ? juce::String("Delay") : i == 1 ? juce::String("Reverb") : juce::String());
            panel.frameNow();
            (void) panel.clickForMcp("rack.A.filters");
            (void) panel.clickForMcp("card.M.F1.shrink");
            panel.frameNow();
            const auto reverbLine = [&]
            {
                return panel.describeForMcp().fromFirstOccurrenceOf("  card.M.F2: ", false, false).upToFirstOccurrenceOf("\n", false, false);
            };
            if (reverbLine().contains("(folded"))
            {
                (void) panel.clickForMcp("card.M.F2.grow"); // WP39: the bigger arrow unfolds a folded card
                panel.frameNow();
            }
            expect(reverbLine().contains("(normal"), "drag-step-seq: Reverb a normal card: " + reverbLine());
            // Reverb's settings by name from its slot (f2), shown as knobs or behind its bigger arrow: beside the folded
            // Delay in the master's 266 (its "+" in), Reverb shows one knob (WP39's 14 column)
            const auto settingOf = [&](const juce::String& nameText) -> juce::String
            {
                for (int n = 1; n <= 12; ++n)
                    if (auto* p = state.getParameter("f2.p" + juce::String(n)); p != nullptr && p->getName(128).endsWith(nameText))
                        return "f2.p" + juce::String(n);
                return {};
            };
            const auto damping = settingOf("Damping"), size = settingOf("Size");
            expect(damping.isNotEmpty() && size.isNotEmpty(), "Reverb's Damping and Size");
            // the drawing's three rings on Reverb (macros 1 and 2 on Damping, 3 on Size), each unless it is there already
            juce::StringArray reaches;
            for (const auto& [m, id, amount] : { std::tuple<sv3::ModSource, juce::String, float> { sv3::ModSource::macro1, damping, 0.2f },
                                                 std::tuple<sv3::ModSource, juce::String, float> { sv3::ModSource::macro2, damping, 0.1f },
                                                 std::tuple<sv3::ModSource, juce::String, float> { sv3::ModSource::macro3, size, 0.1f } })
            {
                const auto reach = routings.reach(0, src(m), id);
                reaches.add(juce::String(static_cast<int>(reach)));
                if (reach == coolsynth::ui::ModRoutings::Reach::yes)
                    expect(routings.add(0, src(m), id, amount) >= 0, "a ring on Reverb");
                else
                    expect(reach == coolsynth::ui::ModRoutings::Reach::already, "a ring on Reverb: reach " + juce::String(static_cast<int>(reach)) + " for " + id);
            }
            logMessage("drag-step-seq: Reverb's rings, reach " + reaches.joinIntoString(", ") + " (0 yes, 1 already)");
            panel.frameNow();
            showChip("step");
            juce::Rectangle<float> f3; // the empty F3: laid out or not, else just past Reverb
            if (auto* c = map.find("card.M.F3"); c != nullptr && c->isVisible() && c->getParentComponent() != nullptr)
                f3 = board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat();
            if (f3.isEmpty())
                f3 = onBoard("card.M.F2").translated(onBoard("card.M.F2").getWidth() + 8.0f, 0.0f);
            inAir(src(sv3::ModSource::step), "source.step", { std::round(f3.getX() + 10.0f), std::round(f3.getY() + 4.0f) }, "drag-step-seq");
            for (const auto& id : { damping, size })
                for (const auto& r : routings.movers(id))
                    if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                        routings.remove(r);
            (void) panel.clickForMcp("card.M.F1.grow"); // Delay normal again (WP39: its bigger arrow unfolds it)
            (void) panel.clickForMcp("rack.A.filters");
            put(0, 3, 1, {}); // empty again
            panel.frameNow();
        }
        // macro 4's name heading for the rack (0.10.0: from the Macros strip, opened under the tab row)
        const bool macrosWereOpen = synth.getViewState().macrosOpen;
        if (! macrosWereOpen)
            (void) panel.clickForMcp("macros");
        panel.frameNow();
        {
            const auto g2 = onBoard("card.A.G2");
            inAir(src(sv3::ModSource::macro4), "macro.4.name", { std::round(g2.getX() + 30.0f), std::round(g2.getY() + 6.0f) }, "drag-macro");
        }
        // the Macros plate with its grips
        {
            auto& strip = board.playStrip();
            shootArea("play-grips", board.getLocalArea(&strip.macroStrip(), strip.macroNameArea(0).getUnion(strip.macroNameArea(7))
                                                                                 .expanded(14.0f, 14.0f).withBottom(strip.macroNameArea(0).getBottom() + 12.0f)).getSmallestIntegerContainer());
        }
        if (! macrosWereOpen)
            (void) panel.clickForMcp("macros");
        panel.frameNow();
        // LFO 1 dropped on P2's Cutoff, and on the Amp's Level
        // 0.11.0 (WP34): the Amp card is Amp EG (card.A.AMPEG); its four knobs are Env 1's A D S R and Level is a hidden
        // place, so the card is opened by its bigger arrow (WP39; 0.11.0 its side tab) and LFO 1 dropped on the opened card's Level
        // 0.34.0 (D664): Level left Amp Env (the Layer lane's Volume; its drop is checked in PanelRackTests): its picture went
        for (const auto& [target, card, picture] : { std::tuple<juce::String, juce::String, juce::String> { "card.A.P2.knob.1", "card.A.P2", "drop-box" } })
        {
            auto nameText = target;
            auto shown = card; // the card in the picture: the opened Amp EG card for its Level (0.11.0 (WP34))
            if (nameText.isEmpty())
            {
                expect(panel.clickForMcp(card + ".grow").startsWith("Clicked"), picture + ": Amp EG opened by its bigger arrow");
                panel.frameNow();
                shown = card + ".opened";
                for (int n = 1; n <= 17; ++n)
                    if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(card + ".opened.knob." + juce::String(n))); k != nullptr && k->parameter() != nullptr
                                                                                                                             && k->parameter()->getParameterID() == "pA.mix.level")
                        nameText = card + ".opened.knob." + juce::String(n);
            }
            auto* chip = map.find("source.lfo1");
            expect(chip != nullptr && nameText.isNotEmpty(), picture + ": the chip and the knob");
            if (chip == nullptr || nameText.isEmpty())
                continue;
            rack.startDrag(src(sv3::ModSource::lfo1), *chip);
            const auto said = rack.dropDrag(centreOf(nameText));
            board.hintDrag();
            panel.frameNow();
            expect(rack.box().isOpen(), picture + ": the box open");
            const auto box = board.getLocalArea(rack.box().getParentComponent(), rack.box().getBounds());
            logMessage(picture + ": " + said + "; the box at " + box.toString() + ", the card at " + onBoard(shown).toString());
            shootArea(picture, box.getUnion(onBoard(shown).getSmallestIntegerContainer()).expanded(12));
            expect(synth.undo(), picture + ": one undo step");
            (void) panel.clickForMcp("box.close");
            if (shown != card && rack.unfolded().source() != nullptr) // 0.11.0 (WP34): the opened Amp EG card closed again
                expect(panel.clickForMcp(card + ".opened.close").startsWith("Clicked"), picture + ": Amp EG's full view closed again by its × (0.32.0)");
            panel.frameNow();
        }
    }

    /** 0.10.2 (WP32 bundle 2): the chips' level bars in their states (lit, hard with its notch, a peak held, silent, at
        rest), the crowded chain's short chips, and the hint line pointing at a hard chip; each the whole board, and the
        chain twice its size beside it (panel-bars-*-chain.png) to set beside WP32's pictures. */
    void barStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot, bool ice)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        auto& board = panel.board();
        const auto put = [&](int layer, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            const bool inRange = slot >= 0 && slot < static_cast<int>(slots.size());
            expect(inRange, "slot " + juce::String(slot) + " of " + juce::String(static_cast<int>(slots.size())) + " in section " + juce::String(section) + ", layer " + juce::String(layer));
            if (! inRange)
                return;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr, "the type's setting " + slots[static_cast<std::size_t>(slot)].typeId);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        const auto layer = [&](int which, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
        {
            for (int i = 0; i < 3; ++i)
            {
                put(which, 0, i, sources[i]);
                put(which, 1, i, shapers[i]);
            }
            for (int i = 0; i < 6; ++i)
                put(which, 3, i, inserts[i]);
        };
        const auto master = [&](const juce::StringArray& effects)
        {
            for (int i = 0; i < 6; ++i)
                put(0, 3, 6 + i, effects[i]);
        };
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shootBoth = [&](const juce::String& nameText)
        {
            shoot(nameText);
            // the chain's plate twice its size, beside the whole board's picture (0.25.0: TopLayout's chain plate)
            auto image = board.createComponentSnapshot(coolsynth::panel::topLayout::chainPlate().getSmallestIntegerContainer(), true, 2.0f);
            const auto file = folder.getChildFile("panel-" + nameText + "-chain" + (ice ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        };
        // levels in dB, each stage's peak first, then its level 0.3 s on (a peak held above the bar); a voice stage's 0 dB
        // is 2.0, a bus stage's 1.0 (WP32's reference levels)
        static double now = 500.0; // on from the first look's pictures: the bars' clock never runs back
        struct Level
        {
            int layer, stage;
            float db, peak;
        };
        const auto play = [&](const std::vector<Level>& stages, const std::array<float, 6>& masterDb, const std::array<float, 6>& masterPeak, std::array<int, 2> voices)
        {
            const auto record = [&](bool peaks)
            {
                sv3::LiveFrame f {};
                f.layers[0].voices = voices[0];
                f.layers[1].voices = voices[1];
                for (const auto& s : stages)
                {
                    const float db = peaks ? s.peak : s.db;
                    const float full = s.stage < 6 ? coolsynth::panel::levels::voiceFullScale : coolsynth::panel::levels::busFullScale;
                    f.meters.layerStage[static_cast<std::size_t>(s.layer)][static_cast<std::size_t>(s.stage)] = db <= -99.0f ? 0.0f : full * juce::Decibels::decibelsToGain(db);
                }
                for (std::size_t i = 0; i < 6; ++i)
                {
                    const float db = peaks ? masterPeak[i] : masterDb[i];
                    f.meters.masterStage[i] = db <= -99.0f ? 0.0f : juce::Decibels::decibelsToGain(db);
                }
                return f;
            };
            panel.frameNow();
            board.showLive(record(true), now += 1.0);
            board.showLive(record(false), now += 0.3);
            board.showLive(record(false), now += 0.3); // a quiet stage silent after its half second
        };
        constexpr float none = -100.0f;
        // WP32's typical sound: A two VAs into a Ladder, its LoFi; B a VA into an SVF, its Chorus; the master's Delay and
        // Reverb; the drawing's levels (coolsynth-redesign-r3.html, typical())
        layer(0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        layer(1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        master({ "Delay", "Reverb", "", "", "", "" });
        const auto typical = [&](float ladder, float ladderPeak, float g2)
        {
            play({ { 0, 0, -13.0f, -11.0f }, { 0, 1, g2, g2 <= none ? none : g2 + 2.0f }, { 0, 3, ladder, ladderPeak }, { 0, 6, -12.0f, -9.0f }, { 0, 7, -13.0f, -10.0f },
                   { 1, 0, -15.0f, -13.0f }, { 1, 3, -17.0f, -15.0f }, { 1, 6, -19.0f, -16.0f }, { 1, 7, -18.0f, -15.0f } },
                 { -12.0f, -13.0f, none, none, none, none }, { -10.0f, -11.0f, none, none, none, none }, { 2, 2 });
        };
        auto& strip = board.playStrip();
        typical(-9.0f, -7.0f, -14.0f);
        expect(strip.barOf("A.P1").has_value() && strip.barOf("A.P1")->state == coolsynth::panel::LevelBar::State::lit, "the Ladder lit");
        shootBoth("bars-lit");
        typical(-3.0f, -1.0f, -14.0f);
        expect(strip.barOf("A.P1").has_value() && strip.barOf("A.P1")->state == coolsynth::panel::LevelBar::State::hard, "the Ladder hard");
        shootBoth("bars-hard");
        // the hint line pointing at the hard Ladder (WP32's words)
        board.pointAtForTesting(board.map().find("chain.A.P1"));
        expect(board.hintLine().says().startsWith("Ladder: -3 dB a voice, peak -1 dB: hot. Goes on to the Amp and LoFi"), board.hintLine().says());
        shootBoth("bars-hint");
        board.pointAtForTesting(nullptr);
        // VA 2 quiet while the notes play: dim, "Silent", its bar empty
        typical(-9.0f, -7.0f, none);
        expect(strip.barOf("A.G2").has_value() && strip.barOf("A.G2")->state == coolsynth::panel::LevelBar::State::silent, "A's second VA silent");
        shootBoth("bars-silent");
        // nothing playing, long after: the tracks only
        panel.frameNow();
        board.showLive(sv3::LiveFrame {}, now += 10.0);
        expect(strip.barOf("A.P1").has_value() && strip.barOf("A.P1")->state == coolsynth::panel::LevelBar::State::rest, "at rest");
        shootBoth("bars-rest");
        // the crowded chain (both layers full, six master effects), as WP32's: A's third source quiet (its bar dotted), the
        // Ladders hot, the master's Drive hard
        layer(0, { "Wavetable", "VA", "Sample" }, { "Ladder", "Drive", "Comb" }, { "LoFi", "Chorus", "Delay", "Reverb", "EQ", "Pump" });
        layer(1, { "Wavetable", "VA", "Sample" }, { "Ladder", "Drive", "Comb" }, { "LoFi", "Chorus", "Delay", "Reverb", "EQ", "Pump" });
        master({ "Compressor", "Delay", "Reverb", "Chorus", "EQ", "Drive" });
        {
            std::vector<Level> stages;
            const std::array<float, 13> levels { -12.0f, -16.0f, -20.0f, -4.0f, -8.0f, -11.0f, -7.0f, -10.0f, -11.0f, -12.0f, -13.0f, -14.0f, -15.0f };
            for (int l = 0; l < 2; ++l)
                for (int s = 0; s < 13; ++s)
                {
                    const float db = l == 0 && s == 2 ? none : levels[static_cast<std::size_t>(s)] - (l == 1 && s == 6 ? 7.0f : 0.0f);
                    stages.push_back({ l, s, db, db <= none ? none : db + 2.0f });
                }
            play(stages, { -9.0f, -10.0f, -11.0f, -12.0f, -13.0f, -3.0f }, { -7.0f, -8.0f, -9.0f, -10.0f, -11.0f, -1.0f }, { 2, 2 });
        }
        expect(strip.chainShown().crowded, "every slot filled: crowded");
        expect(strip.barOf("A.G3").has_value() && strip.barOf("A.G3")->state == coolsynth::panel::LevelBar::State::silent, "A's Sample silent");
        expect(strip.barOf("M.F6").has_value() && strip.barOf("M.F6")->state == coolsynth::panel::LevelBar::State::hard, "the master's Drive hard");
        shootBoth("bars-crowded");
        board.showLive(sv3::LiveFrame {}, now += 10.0);
        panel.frameNow();
    }

    /** 0.10.2 (WP32 bundle 3): the scope's states on WP32's typical sound, each the whole board and the strip twice its
        size beside it (panel-scope-*-chain.png): the default (nothing chosen, the newest voice after A's Amp), "→ Out"
        (the main output, all voices), a stage (the Ladder), a pitched source (VA 1), a noise (free-running), a sample, an
        effect (B's Chorus, all voices) and at rest. The records made up as WP32's drawing makes them (its waveAt): 192
        columns of two cycles, each the smallest and largest of six points, at the window's peak. */
    /** 0.10.2 (WP32 bundle 4): the four faders' meters at rest, moving (Layer A past -6 dB with its peak held, Effects
        low) and clipped (Volume's cell red and "Clip", Layer A over 0 dBFS with its triangle amber), WP32's levels; each
        the whole board, and the faders plate (0.25.0; was the Always plate) twice its size beside it (panel-faders-*-plate.png). */
    void faderStates(PanelEditor& panel, const std::function<void(const juce::String&)>& shoot, bool ice)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& board = panel.board();
        auto& strip = board.playStrip();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shootBoth = [&](const juce::String& nameText)
        {
            shoot(nameText);
            // 0.25.0: TopLayout's faders plate
            auto image = board.createComponentSnapshot(coolsynth::panel::topLayout::fadersPlate().getSmallestIntegerContainer(), true, 2.0f);
            const auto file = folder.getChildFile("panel-" + nameText + "-plate" + (ice ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        };
        // each meter's left and right level and peak in dBFS (WP32's drawing, states()); none: -100
        struct Columns
        {
            float l = -100.0f, r = -100.0f, pl = -100.0f, pr = -100.0f;
        };
        static double now = 1300.0; // on from the first look's pictures: the meters' clock never runs back
        const auto play = [&](const std::array<Columns, 4>& m, bool clipped)
        {
            const auto gain = [](float db) { return db <= -99.0f ? 0.0f : juce::Decibels::decibelsToGain(db); };
            const auto record = [&](bool peaks)
            {
                sv3::LiveFrame f {};
                const auto side = [&](const Columns& c) { return std::array<float, 2> { gain(peaks ? c.pl : c.l), gain(peaks ? c.pr : c.r) }; };
                f.meters.layerFader[0] = side(m[0]);
                f.meters.layerFader[1] = side(m[1]);
                f.meters.effects = side(m[2]);
                const auto out = side(m[3]);
                f.outputPeakLeft = out[0];
                f.outputPeakRight = out[1];
                f.outputClipped = clipped && peaks ? 1 : 0;
                return f;
            };
            panel.frameNow();
            board.showLive(sv3::LiveFrame {}, now += 10.0);
            board.showLive(record(true), now += 0.1);
            board.showLive(record(false), now += 0.3); // the peaks held above the levels
        };
        play({}, false);
        for (int j = 0; j < 4; ++j)
            expect(strip.meterOf(j).fillTop[0] < 0 && strip.meterOf(j).tickTop[0] < 0 && ! strip.meterOf(j).lamp, "at rest: the columns dark");
        shootBoth("faders-rest");
        // WP32's moving: Layer A past -6 dB, its peak held; Layer B and Volume as the typical sound; Effects low
        play({ Columns { -4.0f, -5.0f, -2.0f, -3.0f }, Columns { -19.0f, -18.0f, -16.0f, -15.0f }, Columns { -26.0f, -24.0f, -26.0f, -24.0f },
               Columns { -9.0f, -10.0f, -7.0f, -8.0f } },
             false);
        expect(strip.meterOf(0).fillTop[0] < strip.meterOf(0).amberFrom, "Layer A amber");
        expect(strip.meterOf(0).tickTop[0] >= 0, "its tick");
        shootBoth("faders-moving");
        // WP32's clip: Volume's red cell and "Clip"; Layer A over 0 dBFS, its triangle amber
        play({ Columns { 1.0f, -1.0f, 1.0f, 0.0f }, Columns { -19.0f, -18.0f, -16.0f, -15.0f }, Columns { -26.0f, -24.0f, -26.0f, -24.0f },
               Columns { -1.0f, -1.5f, -0.5f, -0.5f } },
             true);
        expect(strip.meterClipLit() && strip.meterOf(0).lamp && ! strip.meterOf(1).lamp && ! strip.meterOf(2).lamp, "Volume clipped, Layer A over");
        shootBoth("faders-clip");
        board.showLive(sv3::LiveFrame {}, now += 10.0);
        panel.frameNow();
    }

    /** 0.10.2 (WP32 bundle 5): the compressor's dot on its card's little screen, Amount 40 %, Mix 100 % in layer A's
        I1, as WP32's three cards: at rest (no dot), under the knee (input -22 dB, the dot on the straight line) and over
        it (input -4 dB, the dot on the bend, turned down 3.7 dB), and over it with the hint line pointing at the card
        (WP32's words); each the whole board and the card three times its size (panel-compressor-*-card.png). */
    /** 0.10.3, WP31: the Pinned strip with pins, macros and defaults (the badge on the card's knob below it), Pin to knob ›
        open, the strip knob's menu, the unpin notice, a type change's notice, the lid closed with the strip shown and
        hidden, a sound with a free knob. Leaves the pins let go and the lid open. */
    void pinStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        using Kind = coolsynth::ui::InterfaceModel::KnobKind;
        auto& model = synth.getInterfaceModel();
        auto& map = panel.board().map();
        panel.frameNow();
        if (! synth.getViewState().lidOpen)
            (void) pairClick(panel);
        (void) panel.clickForMcp("tab.layerA");
        if (! synth.getViewState().macrosOpen)
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
        auto* first = dynamic_cast<coolsynth::controls::Knob*>(map.find("card.A.P1.knob.1"));
        auto* other = dynamic_cast<coolsynth::controls::Knob*>(map.find("card.A.G1.knob.2"));
        expect(first != nullptr && first->parameter() != nullptr, "layer A's P1 shows");
        if (first == nullptr || first->parameter() == nullptr)
            return;
        synth.pinToKnob(first->parameter()->getParameterID(), 0);
        if (other != nullptr && other->parameter() != nullptr && synth.canPin(other->parameter()->getParameterID()))
            synth.pinToKnob(other->parameter()->getParameterID(), 2);
        panel.frameNow();
        shoot("pins-strip"); // with the badge on P1's first knob
        {
            // 0.10.4, WP33: the hover ring from strip knob 1 (on it and on P1's first knob), then from the card's knob;
            // a learned mark beside the square, and left out on the card in hand where the controller's circle stands
            auto& board = panel.board();
            board.pointAtForTesting(map.find("macro.1"));
            expect(board.hoverRingsShown().startsWith("hover ring: knob 1 (its place lit) and "), "the strip knob's place lit (WP36: no ring): " + board.hoverRingsShown());
            shoot("pins-hover-strip");
            board.pointAtForTesting(first);
            expect(board.hoverRingsShown().startsWith("hover ring: knob 1 (its place lit) and "), "the card's knob: the strip place lit (WP36: no ring): " + board.hoverRingsShown());
            shoot("pins-hover-card");
            board.pointAtForTesting(nullptr);
            namespace cm = coolsynth::midi;
            cm::ControllerMap learned;
            learned.link(first->parameter()->getParameterID(), { cm::ControlId::Kind::cc, 1, 74 }, cm::Encoding::absolute);
            if (other != nullptr && other->parameter() != nullptr)
                learned.link(other->parameter()->getParameterID(), { cm::ControlId::Kind::cc, 1, 1 }, cm::Encoding::absolute);
            cm::ControllerSetup::instance().useForTesting(learned);
            model.setHardwareConnected(true);
            (void) panel.clickForMcp("card.A.G1"); // G1 in hand: its pinned knob 2 wears the circle, its CC1 left out
            panel.frameNow();
            shoot("pins-marks");
            model.setHardwareConnected(false);
            cm::ControllerSetup::instance().useForTesting({});
            panel.frameNow();
        }
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"), "clicked: card.A.P1.knob.1.menu");
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.pin").startsWith("Clicked"), "clicked: card.A.P1.knob.1.menu.pin");
        shoot("pins-pin-menu");
        (void) panel.clickForMcp("escape");
        (void) panel.clickForMcp("escape");
        expect(panel.clickForMcp("macro.1.menu").startsWith("Clicked"), "clicked: macro.1.menu");
        shoot("pins-strip-menu");
        expect(panel.clickForMcp("macro.1.menu.unpin").startsWith("Clicked"), "clicked: macro.1.menu.unpin");
        shoot("pins-unpinned");
        synth.pinToKnob(first->parameter()->getParameterID(), 0);
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.p1.type")))
            (void) model.changeType("pA.p1.type", (type->getIndex() + 1) % type->choices.size() == 0 ? 1 : (type->getIndex() + 1) % type->choices.size(), "Type");
        panel.frameNow();
        shoot("pins-type-change");
        (void) synth.undo();
        (void) pairClick(panel);
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned");
        shoot("pins-closed");
        (void) panel.clickForMcp("pinned");
        shoot("pins-closed-hidden");
        (void) panel.clickForMcp("pinned");
        (void) pairClick(panel);
        for (int k = 0; k < 8; ++k)
            synth.unpinKnob(k);
        // a factory sound with a free knob 1 to 4: the dashed "+"
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            synth.setCurrentProgram(i);
            bool free = false;
            for (int k = 1; k <= 4; ++k)
                free = free || model.knobKind(k) == Kind::free;
            if (free)
            {
                panel.frameNow();
                shoot("pins-free");
                break;
            }
        }
        if (synth.getViewState().macrosOpen)
            (void) panel.clickForMcp("pinned");
    }

    void compressorStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot, bool ice)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        auto& board = panel.board();
        const bool lidWas = synth.getViewState().lidOpen;
        if (! lidWas)
            expect(pairClick(panel).startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        const auto slots = model.slotsOf(3, 0);
        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[0].typeId));
        expect(choice != nullptr && choice->choices.contains("Compressor"), "I1 takes a Compressor");
        if (choice == nullptr)
            return;
        model.setSlotType(0, 3, 0, choice->choices.indexOf("Compressor"));
        const auto prefix = slots[0].typeId.upToLastOccurrenceOf(".", false, false);
        if (auto* p = state.getParameter(prefix + ".p1"))
            p->setValueNotifyingHost(p->convertTo0to1(0.4f)); // Amount 40 %
        if (auto* p = state.getParameter(prefix + ".p2"))
            p->setValueNotifyingHost(p->convertTo0to1(1.0f)); // Mix 100 %
        panel.frameNow();
        panel.frameNow();
        auto* card = board.map().find("card.A.I1");
        expect(card != nullptr, "card.A.I1 in the map");
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shootBoth = [&](const juce::String& nameText)
        {
            shoot(nameText);
            if (card == nullptr)
                return;
            auto image = board.createComponentSnapshot(board.getLocalArea(card, card->getLocalBounds()), true, 3.0f);
            const auto file = folder.getChildFile("panel-" + nameText + "-card" + (ice ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        };
        static double now = 2600.0; // on from the first look's pictures: the dot's clock never runs back
        const auto play = [&](float inDb)
        {
            sv3::LiveFrame f {};
            f.layers[0].voices = 2;
            f.meters.compressorIn[0][0] = inDb <= -99.0f ? 0.0f : juce::Decibels::decibelsToGain(inDb);
            panel.frameNow();
            board.showLive(sv3::LiveFrame {}, now += 10.0);
            board.showLive(f, now += 0.05);
        };
        auto& rack = board.rack();
        int place = 0;
        while (place < 12 && rack.viewOf(2, place).code != "I1")
            ++place;
        expect(place < 12, "I1's card on the effects row");
        const auto said = [&] { return rack.compressorSaysOf(2, place); };
        play(-100.0f);
        expect(said().contains("no input (no dot)"), said());
        shootBoth("compressor-rest");
        play(-22.0f);
        expect(said().contains("input peak -22.0 dB, turned down 0.0 dB"), said());
        shootBoth("compressor-under");
        play(-4.0f);
        expect(said().contains("input peak -4.0 dB, turned down 3.7 dB"), said());
        shootBoth("compressor-over");
        board.pointAtForTesting(card);
        expect(board.hintLine().says().startsWith("Compressor: input peak -4 dB, turned down 3.7 dB (Amount 40 %: threshold -9.6 dB, ratio 3:1)."),
               board.hintLine().says());
        shootBoth("compressor-hint");
        board.pointAtForTesting(nullptr);
        board.showLive(sv3::LiveFrame {}, now += 10.0);
        panel.frameNow();
        if (! lidWas)
            expect(pairClick(panel).startsWith("Clicked"));
    }

    void scopeStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot, bool ice)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        auto& board = panel.board();
        auto& strip = board.playStrip();
        const auto put = [&](int layer, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            const bool inRange = slot >= 0 && slot < static_cast<int>(slots.size());
            expect(inRange, "slot " + juce::String(slot) + " of " + juce::String(static_cast<int>(slots.size())) + " in section " + juce::String(section) + ", layer " + juce::String(layer));
            if (! inRange)
                return;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr, "the type's setting " + slots[static_cast<std::size_t>(slot)].typeId);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        const auto layer = [&](int which, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
        {
            for (int i = 0; i < 3; ++i)
            {
                put(which, 0, i, sources[i]);
                put(which, 1, i, shapers[i]);
            }
            for (int i = 0; i < 6; ++i)
                put(which, 3, i, inserts[i]);
        };
        const auto master = [&](const juce::StringArray& effects)
        {
            for (int i = 0; i < 6; ++i)
                put(0, 3, 6 + i, effects[i]);
        };
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shootBoth = [&](const juce::String& nameText)
        {
            shoot(nameText);
            // 0.25.0: TopLayout's chain plate, the scope at its right
            auto image = board.createComponentSnapshot(coolsynth::panel::topLayout::chainPlate().getSmallestIntegerContainer(), true, 2.0f);
            const auto file = folder.getChildFile("panel-" + nameText + "-chain" + (ice ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        };
        // WP32's waveAt: a saw, the Ladder's low-passed saw, a sample's partials, a chord's busy sum; a noise's 10 ms
        const auto waveAt = [](const juce::String& kind, double t)
        {
            constexpr double tau = juce::MathConstants<double>::twoPi;
            double v = 0.0;
            if (kind == "saw")
            {
                for (int k = 1; k <= 28; ++k)
                    v += std::sin(tau * k * t) / k;
                return -v * 0.62;
            }
            if (kind == "lp")
            {
                for (int k = 1; k <= 28; ++k)
                    v += std::sin(tau * k * t) / k / std::sqrt(1.0 + std::pow(k / 3.2, 4.0)) * (k == 4 ? 1.6 : 1.0);
                return -v * 0.95;
            }
            if (kind == "smp")
                return 0.62 * std::sin(tau * t) + 0.24 * std::sin(2.0 * tau * t + 0.6) + 0.1 * std::sin(3.0 * tau * t + 1.1) + 0.05 * std::sin(tau * 7.03 * t);
            if (kind == "busy")
            {
                const double ratios[] { 1.0, 1.2599, 1.4983, 2.0 };
                for (int i = 0; i < 4; ++i)
                    for (int k = 1; k <= 10; ++k)
                        v += std::sin(tau * k * ratios[i] * t + i * 1.7 + k * 0.3) / k / (1.0 + k / 4.0);
                return v * 0.28 + 0.12 * std::sin(tau * 0.37 * t);
            }
            return 0.0;
        };
        const auto scopeOf = [&](int stage, int who, int note, float hz, const juce::String& kind, float peak)
        {
            sv3::LiveScope s;
            s.stage = stage;
            s.who = who;
            s.note = note;
            s.hz = hz;
            s.peak = peak;
            constexpr int n = sv3::liveScopeColumns;
            std::array<double, n> lo {}, hi {};
            std::uint32_t seed = 12345;
            const auto random = [&seed] { seed = (seed * 1103515245u + 12345u) & 0x7fffffffu; return static_cast<double>(seed) / 2147483647.0; };
            double largest = 0.0;
            for (int i = 0; i < n; ++i)
            {
                double a = 1.0e9, b = -1.0e9;
                for (int j = 0; j < 6; ++j)
                {
                    const double t = (i + j / 6.0) / n * 2.0;
                    const double v = kind == "noise" ? (random() * 2.0 - 1.0) * (0.55 + 0.35 * std::sin(i * 0.07)) : waveAt(kind, t);
                    a = std::min(a, v);
                    b = std::max(b, v);
                }
                lo[static_cast<std::size_t>(i)] = a;
                hi[static_cast<std::size_t>(i)] = b;
                largest = std::max({ largest, std::abs(a), std::abs(b) });
            }
            for (std::size_t i = 0; i < lo.size(); ++i)
            {
                s.minMax[2 * i] = static_cast<std::int8_t>(juce::roundToInt(127.0 * lo[i] / largest));
                s.minMax[2 * i + 1] = static_cast<std::int8_t>(juce::roundToInt(127.0 * hi[i] / largest));
            }
            return s;
        };
        // the typical sound's levels (barStates' typical), each layer playing
        const auto record = [&](const sv3::LiveScope& s, bool noise)
        {
            sv3::LiveFrame f {};
            f.layers[0].voices = f.layers[1].voices = 2;
            const auto voiceAt = [](float db) { return coolsynth::panel::levels::voiceFullScale * juce::Decibels::decibelsToGain(db); };
            auto& a = f.meters.layerStage[0];
            auto& b = f.meters.layerStage[1];
            a[0] = voiceAt(-13.0f);
            a[1] = voiceAt(noise ? -20.0f : -14.0f);
            a[3] = voiceAt(-9.0f);
            a[6] = juce::Decibels::decibelsToGain(-12.0f);
            a[7] = juce::Decibels::decibelsToGain(-13.0f);
            b[0] = voiceAt(-15.0f);
            b[3] = voiceAt(-17.0f);
            b[6] = juce::Decibels::decibelsToGain(-19.0f);
            b[7] = juce::Decibels::decibelsToGain(-18.0f);
            f.meters.masterStage[0] = juce::Decibels::decibelsToGain(-12.0f);
            f.meters.masterStage[1] = juce::Decibels::decibelsToGain(-13.0f);
            f.scope = s;
            return f;
        };
        static double now = 900.0; // on from the first look's pictures: the bars' clock never runs back
        const auto show = [&](const sv3::LiveScope& s, bool noise = false)
        {
            panel.frameNow();
            board.showLive(record(s, noise), now += 0.3);
            board.showLive(record(s, noise), now += 0.3);
        };
        const auto clickIt = [&](const juce::String& name)
        {
            expect(panel.clickForMcp(name).startsWith("Clicked"), name + " clicked");
            panel.frameNow();
        };
        const auto lidShut = [&]
        {
            if (synth.getViewState().lidOpen)
                expect(pairClick(panel).startsWith("Clicked"));
            panel.frameNow();
        };
        const auto expectScope = [&](const char* head, const char* who, const char* note, const char* sync)
        {
            const auto r = strip.scopeShown();
            expectEquals(r.head, juce::String(juce::CharPointer_UTF8(head)), "the head");
            expectEquals(r.whoWords, juce::String(who), "who");
            expectEquals(r.noteWords, juce::String(juce::CharPointer_UTF8(note)), "the note");
            expectEquals(r.syncWords, juce::String(sync), "synced or free");
        };
        const auto toLayerA = [&]
        {
            if (! synth.getViewState().lidOpen)
                expect(pairClick(panel).startsWith("Clicked"));
            expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
            lidShut();
        };
        const char* const synced = "synced to its pitch";

        // nothing chosen first: every chip gone takes the choice with it, then WP32's typical sound
        model.clearLayer(0);
        model.clearLayer(1);
        master({ "", "", "", "", "", "" });
        panel.frameNow();
        expect(strip.chosenStage().isEmpty(), "nothing chosen");
        layer(0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        layer(1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        master({ "Delay", "Reverb", "", "", "", "" });
        toLayerA();
        expect(strip.chosenStage().isEmpty(), "still nothing chosen");

        // the default: the newest voice after A's Amp, a chord, one clean cycle
        show(scopeOf(6, 1, 64, 329.63f, "lp", 0.3f));
        expectEquals(strip.scopeShown().asked, -1, "the default asked");
        expectScope("Scope \xc2\xb7 A \xc2\xb7 Amp", "Newest voice", "E4 \xc2\xb7 329.6 Hz", synced);
        shootBoth("scope-default");
        // at rest: the flat line, "No note" (0.25.0, D604: on the hint line and in the reading, no longer drawn)
        panel.frameNow();
        board.showLive(sv3::LiveFrame {}, now += 10.0);
        expect(strip.scopeShown().resting, "at rest");
        expectScope("Scope \xc2\xb7 A \xc2\xb7 Amp", "Newest voice", "No note", "");
        shootBoth("scope-rest");
        // the main output, all voices: 0.25.0 (D604) a click on the scope (was "→ Out", chain.out)
        expect(! strip.scopeLocked(), "the scope not locked");
        clickIt("scope");
        expectEquals(strip.chosenStage(), coolsynth::panel::PlayStrip::outputCard, "the scope's click chose the output");
        expectEquals(strip.scopeShown().asked, sv3::liveScopeOutput, "Out asks for the main output");
        show(scopeOf(48, 2, 64, 329.63f, "busy", 0.4f));
        expectScope("Scope \xc2\xb7 Output", "All voices", "on E4 \xc2\xb7 329.6 Hz", synced);
        shootBoth("scope-output");
        // a stage: the Ladder, the newest voice at its output
        clickIt("chain.A.P1");
        lidShut();
        expectEquals(strip.scopeShown().asked, 3, "A's P1");
        show(scopeOf(3, 1, 64, 329.63f, "lp", 0.5f));
        expectScope("Scope \xc2\xb7 A \xc2\xb7 Ladder", "Newest voice", "E4 \xc2\xb7 329.6 Hz", synced);
        shootBoth("scope-stage");
        // a pitched source: VA 1, its own pitch, two cycles of a saw
        clickIt("chain.A.G1");
        lidShut();
        expectEquals(strip.scopeShown().asked, 0, "A's G1");
        show(scopeOf(0, 1, 64, 329.63f, "saw", 0.4f));
        expectScope("Scope \xc2\xb7 A \xc2\xb7 VA", "Newest voice", "E4 \xc2\xb7 329.6 Hz", synced);
        shootBoth("scope-pitched");
        // a noise: no pitch, the newest 10 ms, free-running
        layer(0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        panel.frameNow();
        clickIt("chain.A.G2");
        lidShut();
        expectEquals(strip.scopeShown().asked, 1, "A's G2");
        show(scopeOf(1, 1, 64, 0.0f, "noise", 0.3f), true);
        expectScope("Scope \xc2\xb7 A \xc2\xb7 Noise", "Newest voice", "E4 \xc2\xb7 no pitch", "free-running");
        shootBoth("scope-noise");
        // a sample: synced to the note's pitch
        layer(0, { "VA", "Sample", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        panel.frameNow();
        // 0.29.0 (D634): G2 is still the chosen chip (only its type changed); a second click on it would show the output
        expectEquals(strip.scopeShown().asked, 1, "A's G2 still chosen");
        lidShut();
        show(scopeOf(1, 1, 48, 130.81f, "smp", 0.3f));
        expectScope("Scope \xc2\xb7 A \xc2\xb7 Sample", "Newest voice", "C3 \xc2\xb7 130.8 Hz", synced);
        shootBoth("scope-sample");
        // an effect: B's Chorus, all voices, framed on the newest voice's pitch
        layer(0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        panel.frameNow();
        clickIt("chain.B.I1");
        lidShut();
        expectEquals(strip.scopeShown().asked, 16 + sv3::liveTraceInsert(0), "B's I1");
        show(scopeOf(16 + sv3::liveTraceInsert(0), 2, 64, 329.63f, "busy", 0.4f));
        expectScope("Scope \xc2\xb7 B \xc2\xb7 Chorus", "All voices", "on E4 \xc2\xb7 329.6 Hz", synced);
        shootBoth("scope-effect");
        logMessage("the scope's states: " + strip.scopeSays());

        board.showLive(sv3::LiveFrame {}, now += 10.0);
        toLayerA();
    }


    /** WP29 bundle 2, the top strip with the scope's trace from a made-up record: the typical chain, a stage chosen, the
        middle and the crowded chain, a muted layer, a slot off, a missing file, an empty layer B, the clip on Volume's
        meter, the Macros strip open and the lid closed. Called once a theme: each picture with its -ice twin. */
    void topStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        const auto put = [&](int layer, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            const bool inRange = slot >= 0 && slot < static_cast<int>(slots.size());
            expect(inRange, "slot " + juce::String(slot) + " of " + juce::String(static_cast<int>(slots.size())) + " in section " + juce::String(section) + ", layer " + juce::String(layer));
            if (! inRange)
                return;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr, "the type's setting " + slots[static_cast<std::size_t>(slot)].typeId);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        // a layer's sources, filters and shapers and inserts by type, an empty name an empty slot; the master's six
        const auto layer = [&](int which, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
        {
            for (int i = 0; i < 3; ++i)
            {
                put(which, 0, i, sources[i]);
                put(which, 1, i, shapers[i]);
            }
            for (int i = 0; i < 6; ++i)
                put(which, 3, i, inserts[i]);
        };
        const auto master = [&](const juce::StringArray& effects)
        {
            for (int i = 0; i < 6; ++i)
                put(0, 3, 6 + i, effects[i]);
        };
        // a made-up waveform, two cycles from a rising zero: a saw, a sine, a soft square or a noise; `swing` of 127
        const auto wave = [](int shape, int swing)
        {
            sv3::LiveTrace t;
            t.peak = static_cast<float>(swing) / 127.0f;
            juce::Random noise(17);
            for (int i = 0; i < sv3::liveTracePoints; ++i)
            {
                const float x = 2.0f * static_cast<float>(i) / static_cast<float>(sv3::liveTracePoints);
                const float phase = x - std::floor(x);
                const float v = shape == 0 ? (phase < 0.5f ? 2.0f * phase : 2.0f * phase - 2.0f)
                              : shape == 1 ? std::sin(juce::MathConstants<float>::twoPi * x)
                              : shape == 2 ? std::tanh(3.0f * std::sin(juce::MathConstants<float>::twoPi * x)) / std::tanh(3.0f)
                                           : noise.nextFloat() * 2.0f - 1.0f;
                t.points[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(juce::roundToInt(static_cast<float>(swing) * juce::jlimit(-1.0f, 1.0f, v)));
            }
            return t;
        };
        // every trace of the record filled, by its slot's place; `swings` gives the swing of some, the rest 127
        const auto record = [&](const std::map<int, int>& layerASwings = {})
        {
            sv3::LiveFrame f {};
            f.outputPeakLeft = 0.63f;  // -4 dB: eight cells, as the drawing's
            f.outputPeakRight = 0.45f; // -7 dB: seven
            for (std::size_t l = 0; l < 2; ++l)
                for (std::size_t i = 0; i < f.layers[l].traces.size(); ++i)
                {
                    const auto found = l == 0 ? layerASwings.find(static_cast<int>(i)) : layerASwings.end();
                    f.layers[l].traces[i] = wave(static_cast<int>(i + l) % 4, found != layerASwings.end() ? found->second : 127);
                }
            for (std::size_t i = 0; i < f.masterTraces.size(); ++i)
                f.masterTraces[i] = wave(static_cast<int>(i + 1) % 4, 127);
            // 0.10.2 (WP32): the scope the record carries, the newest voice's E4, two cycles of a soft square
            f.scope.stage = 6;
            f.scope.who = 1;
            f.scope.note = 64;
            f.scope.hz = 329.63f;
            f.scope.peak = 0.5f;
            for (int c = 0; c < sv3::liveScopeColumns; ++c)
            {
                const float x = 2.0f * static_cast<float>(c) / static_cast<float>(sv3::liveScopeColumns);
                const auto v = static_cast<std::int8_t>(juce::roundToInt(127.0f * std::tanh(3.0f * std::sin(juce::MathConstants<float>::twoPi * x)) / std::tanh(3.0f)));
                f.scope.minMax[static_cast<std::size_t>(2 * c)] = f.scope.minMax[static_cast<std::size_t>(2 * c + 1)] = v;
            }
            return f;
        };
        static double now = 100.0; // on from the first theme's pictures: the meter's clock never runs back
        const auto shootLive = [&](const juce::String& nameText, const sv3::LiveFrame& f)
        {
            panel.frameNow();
            now += 0.04;
            panel.board().showLive(f, now);
            shoot(nameText);
        };

        // a filter's Mode by its list item's name, as the card's list has it (the setting its descriptor names "mode")
        const auto mode = [&](const juce::String& slot, const juce::String& item)
        {
            namespace pv = coolsynth::parameters::v3;
            for (int n = 1; n <= pv::genericParameterCount; ++n)
                if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(slot + ".p" + juce::String(n))))
                {
                    const auto& d = p->currentDescriptor();
                    const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                    if (n <= d.usedParams && one.options != nullptr && juce::String(one.id) == "mode")
                    {
                        p->setValueNotifyingHost(p->getValueForText(item));
                        expectEquals(p->getCurrentValueAsText(), item, slot + "'s Mode");
                        return;
                    }
                }
            expect(false, slot + ": no Mode");
        };

        // WP29 bundle 2 (0.10.0): the top strip's states, both looks. The typical chain: A VA into a Ladder, B a Wavetable
        // into an SVF, the master's Delay (the drawing's sound), its filters' modes after their names
        layer(0, { "VA", "", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        layer(1, { "Wavetable", "", "" }, { "SVF", "", "" }, { "", "", "", "", "", "" });
        master({ "Delay", "", "", "", "", "" });
        mode("pA.p1", "LP24");
        mode("pB.p1", "LP");
        shootLive("top-typical", record());
        logMessage("the typical chain: " + panel.board().playStrip().pictureSays());
        // a stage chosen: B's SVF in the scope, its chip filled, the lid open on B; back closed after
        expect(panel.clickForMcp("chain.B.P1").startsWith("Clicked"), "clicked: chain.B.P1");
        shootLive("top-scope-chosen", record());
        if (auto* scope = panel.board().map().find("scope"))
            logMessage("the scope: " + scope->getTitle());
        else
            expect(false, "the scope by name");
        expect(pairClick(panel).startsWith("Clicked"));
        // the middle case, and the crowded chain: every slot filled
        layer(0, { "VA", "Noise", "" }, { "SVF", "Ladder", "" }, { "Chorus", "", "", "", "", "" });
        layer(1, { "Wavetable", "", "" }, { "Formant", "", "" }, { "Drive", "Phaser", "Delay", "", "", "" });
        master({ "Compressor", "Delay", "Reverb", "", "", "" });
        shootLive("top-middle", record());
        logMessage("the middle case: " + panel.board().playStrip().pictureSays());
        layer(0, { "Wavetable", "FM4", "Noise" }, { "Ladder", "Formant", "Folder" }, { "Compressor", "Flanger", "Phaser", "Chorus", "Delay", "Reverb" });
        layer(1, { "Sample", "Grain", "Chip" }, { "SVF", "Comb", "Crusher" }, { "Drive", "LoFi", "Stutter", "Pitch", "Room", "Compressor" });
        master({ "EQ", "Compressor", "Flanger", "Stutter", "Delay", "Reverb" });
        shootLive("top-crowded", record());
        logMessage("the crowded chain: " + panel.board().playStrip().pictureSays());
        // 0.25.0 (D604): "narrowed: chips N wide, links L" (was "crowded: three short lines")
        expect(panel.board().playStrip().chainShown().crowded && panel.board().playStrip().pictureSays().contains("narrowed: chips "),
               "every slot filled: narrowed");
        // a muted layer: A soloed, B's row darkened with its tag
        layer(0, { "VA", "", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        layer(1, { "Wavetable", "", "" }, { "SVF", "", "" }, { "", "", "", "", "", "" });
        master({ "Delay", "", "", "", "", "" });
        synth.setSoloLayer(0);
        shootLive("top-muted", record());
        expect(panel.board().playStrip().pictureSays().contains("muted"), panel.board().playStrip().pictureSays());
        synth.setSoloLayer(-1);
        // a slot switched off: A's G2 left out
        layer(0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        auto* g2 = state.getParameter("pA.g2.on");
        expect(g2 != nullptr, "G2's switch");
        if (g2 != nullptr)
            g2->setValueNotifyingHost(0.0f);
        panel.frameNow();
        // 0.11.0 (WP34 bundle 3): the off list by names, "A · Noise", not "A G2 Noise"
        expect(panel.board().playStrip().pictureShown().off.contains(juce::String(juce::CharPointer_UTF8("A \xc2\xb7 Noise"))), panel.board().playStrip().pictureSays());
        if (g2 != nullptr)
            g2->setValueNotifyingHost(1.0f);
        // a sample's file missing: "! Missing" on A's G2 in the red
        {
            layer(0, { "VA", "Sample", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
            const juce::String nameText = "CoolSynth snapshot test/gone.wav";
            const auto path = coolsynth::synth::v3::UserLibrary::instance().folder().getChildFile(nameText);
            path.getParentDirectory().deleteRecursively();
            synth.setUserFile(0, 2, nameText); // G2: the slots counted from 1
            synth.followMissingFiles(true);
            shootLive("top-missing", record());
            // 0.11.0 (WP34 bundle 3): the chip by its name, no code; 0.25.0 (D604): marked by the designer's red dot
            expect(panel.board().playStrip().pictureSays().contains("Sample (a red dot, ") && ! panel.board().playStrip().pictureSays().contains("G2 Sample"),
                   panel.board().playStrip().pictureSays());
            synth.setUserFile(0, 2, {});
            synth.followMissingFiles(true);
        }
        // an empty layer B: its dashed box
        layer(0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "Delay", "", "", "", "", "" });
        master({ "Reverb", "", "", "", "", "" });
        model.clearLayer(1);
        shootLive("top-empty-b", record());
        // the clip on Volume's meter: "Clip" in its value line
        {
            auto clipped = record();
            clipped.outputPeakLeft = clipped.outputPeakRight = 1.12f;
            clipped.outputClipped = 1;
            shootLive("top-clip", clipped);
            expect(panel.board().playStrip().meterClipLit(), "the clip lit");
            now += 2.0; // past the clip's 1.5 s hold: the pictures after it without it
        }
        // the Macros strip open over the lanes, and the lid closed with its row, the strip and the list
        // (0.25.0, D604: the Editor view and Controls, "macros" its old name; Controls shown at first now)
        layer(1, { "Wavetable", "", "" }, { "SVF", "", "" }, { "", "", "", "", "", "" });
        if (! synth.getViewState().lidOpen)
            expect(pairClick(panel).startsWith("Clicked"));
        const auto said = [](const juce::String& s) { return s.startsWith("Clicked"); };
        auto words = panel.clickForMcp("tab.layerA");
        expect(said(words), "tab.layerA: " + words);
        const bool controlsWereShown = synth.getViewState().macrosShown();
        if (! controlsWereShown)
        {
            words = panel.clickForMcp("macros");
            expect(said(words), "macros: " + words);
        }
        expect(synth.getViewState().macrosShown(), "Controls shown");
        shootLive("top-macros-open", record());
        if (! controlsWereShown)
        {
            words = panel.clickForMcp("macros");
            expect(said(words), "macros again: " + words);
        }
        expect(pairClick(panel).startsWith("Clicked"));
        expect(! synth.getViewState().lidOpen, "the Editor hidden");
        shootLive("top-lid-closed", record());
    }

    /** WP29 bundle 3, the lanes and cards: the typical sound, the factory sound with the most modules (both tabs), one card
        in a row and an empty row, an empty layer B, a card unfolded, a drag in flight (the Swap state), a missing file.
        Called once a theme: each picture with its -ice twin. Leaves the lid closed. */
    void laneStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        const auto put = [&](int layer, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            const bool inRange = slot >= 0 && slot < static_cast<int>(slots.size());
            expect(inRange, "slot " + juce::String(slot) + " of " + juce::String(static_cast<int>(slots.size())) + " in section " + juce::String(section) + ", layer " + juce::String(layer));
            if (! inRange)
                return;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr, "the type's setting " + slots[static_cast<std::size_t>(slot)].typeId);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        const auto layer = [&](int which, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
        {
            for (int i = 0; i < 3; ++i)
            {
                put(which, 0, i, sources[i]);
                put(which, 1, i, shapers[i]);
            }
            for (int i = 0; i < 6; ++i)
                put(which, 3, i, inserts[i]);
        };
        const auto master = [&](const juce::StringArray& effects)
        {
            for (int i = 0; i < 6; ++i)
                put(0, 3, 6 + i, effects[i]);
        };
        const auto typical = [&]
        {
            layer(0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
            layer(1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
            master({ "Delay", "Reverb", "", "", "", "" });
            if (auto* off = state.getParameter("pA.i2.on")) // the drawing's Reverb switched off
                off->setValueNotifyingHost(0.0f);
        };
        if (! synth.getViewState().lidOpen)
            expect(pairClick(panel).startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        typical();
        panel.frameNow();
        shoot("lanes-typical");
        // a card unfolded: VA 2's further settings in rows of its own knob count
        // 0.32.0 (D647): its › widens it while the row has room, then opens its full view; × closes it
        for (int i = 0; i < 5 && panel.board().map().find("card.A.G2.opened") == nullptr; ++i)
        {
            const auto words = panel.clickForMcp("card.A.G2.grow");
            expect(words.startsWith("Clicked"), "VA 2's ›: " + words);
            if (! words.startsWith("Clicked"))
                break;
            panel.frameNow();
        }
        shoot("lanes-unfolded");
        if (panel.board().map().find("card.A.G2.opened") != nullptr)
            expect(panel.clickForMcp("card.A.G2.opened.close").startsWith("Clicked"), "VA 2's full view closed");
        // a drag in flight: VA 2 held by its head over VA 1, the Swap state
        {
            const auto said = panel.dragForMcp("card.A.G2.drag", "card.A.G1", false);
            expect(said.startsWith("In the air"), said);
            shoot("lanes-drag");
            (void) panel.clickForMcp("escape");
        }
        if (auto* on = state.getParameter("pA.i2.on"))
            on->setValueNotifyingHost(1.0f);
        // one card in a row and an empty row: a VA alone, no filter, no layer effect, one master effect
        layer(0, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        master({ "Reverb", "", "", "", "", "" });
        panel.frameNow();
        shoot("lanes-one-card");
        // an empty layer B on its tab
        typical();
        layer(1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" }); // nothing in layer B (Clear layer keeps a fresh layer's own)
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"), "clicked: tab.layerB");
        panel.frameNow();
        shoot("lanes-empty-b");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        // a file of the player's own that is not there: Missing with "!" in the Sample card's first place
        {
            layer(0, { "VA", "Sample", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
            const juce::String nameText = "CoolSynth snapshot test/gone.wav";
            const auto path = coolsynth::synth::v3::UserLibrary::instance().folder().getChildFile(nameText);
            path.getParentDirectory().deleteRecursively();
            synth.setUserFile(0, 2, nameText);
            synth.followMissingFiles(true);
            panel.frameNow();
            shoot("lanes-missing");
            synth.setUserFile(0, 2, {});
            synth.followMissingFiles(true);
        }
        // the factory sound with the most modules, both tabs: the worst case the bank has
        {
            int worst = 0, most = -1;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                synth.setCurrentProgram(i);
                int filled = 0;
                for (int l = 0; l < 2; ++l)
                    for (const int section : { 0, 1, 3 })
                        for (const auto& slot : model.slotsOf(section, l))
                            filled += slot.empty || (l == 1 && slot.code.startsWith("F")) ? 0 : 1;
                if (filled > most)
                {
                    most = filled;
                    worst = i;
                }
            }
            synth.setCurrentProgram(worst);
            logMessage("the factory sound with the most modules: " + coolsynth::presets::getFactoryPreset(worst).name + ", " + juce::String(most));
            expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
            panel.frameNow();
            shoot("lanes-worst");
            expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"), "clicked: tab.layerB");
            panel.frameNow();
            shoot("lanes-worst-b");
            expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        }
        expect(pairClick(panel).startsWith("Clicked"));
        panel.frameNow();
    }

    /** WP29 bundle 4: the modulation lane with 5 and with 13 sources in use (the second line), "+ Add modulator"'s menu
        open, a chip chosen; each with the drawing's sound's lanes. */
    void modLaneStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        namespace src = coolsynth::panel::sources;
        auto& board = panel.board();
        auto& map = board.map();
        const auto shownOnBoard = [&](const juce::Component* c)
        {
            for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return c != nullptr;
        };
        const auto chips = [&]
        {
            int n = 0;
            for (const auto& s : src::all())
                n += shownOnBoard(map.find("source." + s.key)) ? 1 : 0;
            return n;
        };
        const auto used = [&](const juce::String& key)
        {
            for (const auto& row : synth.getModRoutings().rows())
                if (row.layer == 0 && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f && row.source == src::find(key)->id)
                    return true;
            return false;
        };
        const auto route = [&](const juce::String& key)
        {
            for (const char* card : { "card.A.G1", "card.A.P1", "card.A.G2" })
                for (int k = 1; k <= 6; ++k)
                    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(map.find(juce::String(card) + ".knob." + juce::String(k)));
                        knob != nullptr && knob->parameter() != nullptr)
                        if (synth.getModRoutings().add(0, src::find(key)->id, knob->parameter()->getParameterID(), 0.25f) >= 0)
                            return;
        };
        // the drawing's worst case's order of sources, routed one by one until `count` chips show. 0.11.0 (WP34): Env 2
        // left out, as it has no chip (on the EG card), so twelve sources, each a chip
        const auto useUntil = [&](int count)
        {
            for (const char* key : { "env3", "genv", "lfo1", "lfo2", "glfo1", "step", "chaos", "velocity", "key", "random", "wheel", "bend" })
            {
                panel.frameNow();
                if (chips() >= count)
                    return;
                if (! used(key))
                    route(key);
            }
            panel.frameNow();
        };
        if (! synth.getViewState().lidOpen)
            expect(pairClick(panel).startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        // 0.11.0 (WP34): no Env 1 chip to choose (Env 1 is on the Amp EG card); the chosen chip left to the default, the
        // first shown, as a new sound's
        synth.getViewState().selectedModulator = {};
        synth.getViewState().modulatorRowFolded = false;
        board.viewChanged();
        useUntil(5);
        expectEquals(chips(), 5, "five chips");
        (void) panel.clickForMcp("source.lfo1");
        shoot("mods-5");
        // a chip chosen: Velocity, a playing source, filled in its colour with a 2 px edge
        expect(panel.clickForMcp("source.velocity").startsWith("Clicked"), "clicked: source.velocity");
        shoot("mods-chosen");
        // "+ Add modulator"'s menu: the sources without a chip in four groups, at the tile
        expect(panel.clickForMcp("source.add").startsWith("Clicked"), "clicked: source.add");
        expect(board.menu().showing(), "the menu open");
        shoot("mods-menu");
        (void) panel.clickForMcp("escape");
        // 0.11.0 (WP34): twelve, the drawing's thirteen less Env 1 and Env 2 (no chips; on the Amp EG and EG cards) with
        // Pitch Bend after Mod Wheel; still past the eleven a line holds, so the second line shows. The picture keeps its
        // name, and Env 3, the first envelope with a chip, is chosen where Env 2 was
        useUntil(12);
        expectEquals(chips(), 12, "twelve chips");
        (void) panel.clickForMcp("source.env3");
        shoot("mods-13");
        // 0.25.1 (D619): the Editor alone with Keys 908; Controls 86 (the pinned row 76) and Play 202 more when shown

        // 0.11.0 (WP34): the chosen chip back to the default, the first shown (was source.env1's click)
        synth.getViewState().selectedModulator = {};
        board.viewChanged();
        expect(pairClick(panel).startsWith("Clicked"));
        panel.frameNow();
    }

    /** 0.10.1, TODO 66's loose ends: Balance waiting for MIDI learn, Cutoff's "+1" beside Resonance, the type list's
        head by the module's name, an off card's screen, Velocity's words, Fizz Melody's effects with the room left given
        to the cards. Each with its -ice twin. The lid left closed. */
    void looseEndStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& board = panel.board();
        auto& map = board.map();
        auto& view = synth.getViewState();
        if (! view.lidOpen)
            expect(pairClick(panel).startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        panel.frameNow();
        expect(panel.clickForMcp("tab.balance.menu").startsWith("Clicked"), "clicked: tab.balance.menu");
        expect(panel.clickForMcp("tab.balance.menu.MIDI learn").startsWith("Clicked"), "clicked: tab.balance.menu.MIDI learn");
        shoot("learn-balance");
        (void) panel.clickForMcp("escape");
        if (auto* cutoff = dynamic_cast<coolsynth::controls::Knob*>(map.find("card.A.P1.knob.1")); cutoff != nullptr && cutoff->parameter() != nullptr)
        {
            auto& routings = synth.getModRoutings();
            int added = 0;
            for (const auto s : { sv3::ModSource::lfo1, sv3::ModSource::lfo2, sv3::ModSource::env3, sv3::ModSource::macro1, sv3::ModSource::wheel,
                                  sv3::ModSource::aftertouch, sv3::ModSource::velocity, sv3::ModSource::env2 })
                if (added < 3 && routings.reach(0, static_cast<int>(s), cutoff->parameter()->getParameterID()) == coolsynth::ui::ModRoutings::Reach::yes
                    && routings.add(0, static_cast<int>(s), cutoff->parameter()->getParameterID(), 0.3f) >= 0)
                    ++added;
            panel.frameNow();
            shoot("count-cutoff");
        }
        if (auto* card = map.find("card.A.P1"))
            board.rack().showTypeList(board.rack().viewOf(1, 0), *card); // as a click on the card's type name
        shoot("type-list");
        (void) panel.clickForMcp("escape");
        expect(panel.clickForMcp("card.A.P1.lamp").startsWith("Clicked"), "clicked: card.A.P1.lamp");
        shoot("off-screen");
        expect(panel.clickForMcp("card.A.P1.lamp").startsWith("Clicked"), "clicked: card.A.P1.lamp");
        const auto chosenWas = view.selectedModulator;
        const bool foldedWas = view.modulatorRowFolded;
        view.modulatorRowFolded = false;
        // Velocity shown by its chip or "+ Add modulator" and chosen (0.11.0 repair: a source not in use has no chip until
        // it is added)
        panel.frameNow();
        {
            auto* chip = map.find("source.velocity");
            const auto chose = chip != nullptr && chip->isVisible() ? panel.clickForMcp("source.velocity")
                                                                    : panel.clickForMcp("source.add", std::nullopt, "Velocity");
            expect(chose.startsWith("Clicked"), "Velocity chosen: " + chose);
        }
        board.viewChanged();
        shoot("velocity-words");
        view.selectedModulator = chosenWas;
        view.modulatorRowFolded = foldedWas;
        board.viewChanged();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Fizz Melody")
            {
                synth.setCurrentProgram(i);
                expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
                shoot("effects-leftover");
            }
        expect(pairClick(panel).startsWith("Clicked"));
        panel.frameNow();
    }

    /** WP29 bundle 5, the knob's states and the tab row, as the drawing's states chosen, idle, rings, learn, box, drag
        and macros: the card in hand with its badges, an idle knob, a knob with two rings and "+1", learn waiting, the
        knob's box beside its knob and flipped left at the right edge, a chip dragged onto a knob (the lit rings), the
        Macros strip open, Solo on a tab with the other layer's box. The lid left closed. */
    void knobStates(SynthAudioProcessor& synth, PanelEditor& panel, const std::function<void(const juce::String&)>& shoot)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        auto& model = synth.getInterfaceModel();
        auto& routings = synth.getModRoutings();
        if (! synth.getViewState().lidOpen)
            expect(pairClick(panel).startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        panel.frameNow();
        // chosen: a controller set up, P1 in hand (its ink frame, the badges 1 to 8) and its chip chosen in the chain
        model.setHardwareConnected(true);
        expect(panel.clickForMcp("card.A.P1").startsWith("Clicked"), "P1 in hand");
        (void) panel.clickForMcp("chain.A.P1");
        shoot("states-chosen");
        model.setHardwareConnected(false);
        // idle: a knob drawn at 40 %, its words in the dim ink (D483); Unison at 1 makes Detune idle where the sound has none
        {
            const auto anyIdle = [&]
            {
                for (const char* card : { "card.A.G1", "card.A.G2", "card.A.P1" })
                    for (int k = 1; k <= 8; ++k)
                        if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(map.find(juce::String(card) + ".knob." + juce::String(k))); knob != nullptr && knob->idle())
                            return juce::String(card) + ".knob." + juce::String(k) + " " + knob->name;
                return juce::String();
            };
            if (anyIdle().isEmpty())
                for (int k = 1; k <= 8; ++k)
                    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(map.find("card.A.G1.knob." + juce::String(k))); knob != nullptr && knob->name == "Unison")
                        knob->setFromOutside(0.0f);
            panel.frameNow();
            logMessage("states-idle: " + anyIdle());
            shoot("states-idle");
        }
        // rings: P1's first and fourth knobs moved by Env 3 and LFO 1, LFO 2 a third ("+1", shown by the fourth's short
        // name; the first's neighbour leaves no room, and its box lists them, Env 2 and Velocity fixed there)
        coolsynth::controls::Knob* first = nullptr;
        // 0.11.0 (WP34 bundle 2): Env is P1's second knob, the card's other knobs one number on
        for (const char* name : { "card.A.P1.knob.1", "card.A.P1.knob.5" })
        {
            auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(name));
            expect(k != nullptr && k->parameter() != nullptr, juce::String(name));
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            first = k;
            for (const auto s : { sv3::ModSource::env3, sv3::ModSource::lfo1, sv3::ModSource::lfo2 })
                if (routings.reach(0, static_cast<int>(s), k->parameter()->getParameterID()) == coolsynth::ui::ModRoutings::Reach::yes)
                    (void) routings.add(0, static_cast<int>(s), k->parameter()->getParameterID(), s == sv3::ModSource::lfo1 ? -0.2f : 0.35f);
        }
        panel.frameNow();
        logMessage("states-rings: " + (first != nullptr ? first->name + ": " + juce::String(static_cast<int>(first->rings.size())) + " rings, count " + juce::String(first->count) : juce::String()));
        shoot("states-rings");
        // learn: P1's Resonance waiting for a control (0.11.0, WP34 bundle 2: its third knob, after Env)
        expect(panel.clickForMcp("card.A.P1.knob.3.menu").startsWith("Clicked"), "clicked: card.A.P1.knob.3.menu");
        expect(panel.clickForMcp("card.A.P1.knob.3.menu.MIDI learn").startsWith("Clicked"), "clicked: card.A.P1.knob.3.menu.MIDI learn");
        shoot("states-learn");
        (void) panel.clickForMcp("escape");
        // the box beside P1's first knob, and flipped left beside the Amp card's
        expect(panel.clickForMcp("card.A.P1.knob.1.name").startsWith("Clicked"), "clicked: card.A.P1.knob.1.name");
        shoot("states-box");
        rack.box().close();
        expect(panel.clickForMcp("card.A.AMP.knob.2.name").startsWith("Clicked"), "the Amp card's second knob");
        shoot("states-box-left");
        rack.box().close();
        panel.frameNow();
        // drag: LFO 1's chip held over P1's Resonance, its rings lit (0.11.0, WP34 bundle 2: its third knob, after Env)
        if (auto* chip = map.find("source.lfo1"); chip != nullptr)
            if (auto* target = dynamic_cast<coolsynth::controls::Knob*>(map.find("card.A.P1.knob.3")))
            {
                rack.startDrag(static_cast<int>(sv3::ModSource::lfo1), *chip);
                rack.moveDrag(board.getLocalPoint(target, target->centre()));
                board.hintDrag();
                panel.frameNow();
                logMessage("states-drag: " + rack.dragSays());
                shoot("states-drag");
                rack.cancelDrag();
                board.hintDrag();
            }
        // the Macros strip open (0.25.0, D604: Controls, shown at first now; "macros" its old name)
        const bool controlsWereShown = synth.getViewState().macrosShown();
        if (! controlsWereShown)
            expect(panel.clickForMcp("macros").startsWith("Clicked"), "clicked: macros");
        expect(synth.getViewState().macrosShown(), "Controls shown");
        shoot("states-macros");
        if (! controlsWereShown)
            expect(panel.clickForMcp("macros").startsWith("Clicked"), "clicked: macros");
        // Solo on layer A: its tab tagged, Muted on B's; the other layer's box with "Edit"
        model.doLayerAction(6, 0);
        shoot("states-tabs");
        model.doLayerAction(6, 0);
        expect(pairClick(panel).startsWith("Clicked"));
        panel.frameNow();
    }
};

static PanelSnapshotTests panelSnapshotTests;

/* 0.10.4: the README's three pictures, 1280 wide at 100 %, from a board of their own while Supersaw plays C E G through its
   arp. 0.11.0: in Ice, the default look: panel-readme-closed.png (the lid closed: a step lit, the chain's bars, the
   scope's trace) and panel-readme-lid.png (the lid open on layer A with the Pinned strip and P1's first knob pinned on
   knob 1); panel-readme-fresh.png the same lid open in Fresh. The hint line at rest, no notice, the name not "(edited)". */
class PanelReadmeSnapshotTests final : public juce::UnitTest
{
public:
    PanelReadmeSnapshotTests() : juce::UnitTest("PanelSnapshot (0.10.4): the README's pictures", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("In Ice the lid closed with the arp following C E G and the lid open with a pin, the lid open in Fresh; sounding, the hint at rest");
        namespace ids = coolsynth::parameters::ids;
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        synth->getInterfaceModel().openHomeFor(0);
        synth->getInterfaceModel().setLoadLayer(0);
        constexpr double rate = 48000.0;
        constexpr int block = 128;
        synth->setPlayConfigDetails(0, 2, rate, block);
        synth->prepareToPlay(rate, block);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& strip = board.playStrip();
        board.setSkin(1, true); // 0.11.0: Ice, the default look
        const auto soundName = synth->getPatchName();
        // the sound's arp on; the name kept as it loads (the picture shows a sound, not an edit)
        if (auto* p = synth->getValueTreeState().getParameter(juce::String(ids::arpEnabled)))
            p->setValueNotifyingHost(1.0f);
        synth->setPatchIdentity(soundName, false);
        board.setShowingForTesting(true);
        double now = 4000.0;
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        // the audio and the board's frames as the app runs them: a frame every 1/30 s
        const auto play = [&](double seconds)
        {
            const int blocks = juce::roundToInt(seconds * rate / block);
            double nextFrame = now;
            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
                now += block / rate;
                if (now >= nextFrame)
                {
                    nextFrame = now + 1.0 / 30.0;
                    board.frame(now);
                }
            }
        };
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shoot = [&](const juce::String& state)
        {
            board.pointAtForTesting(nullptr);
            board.setNotice({}, 0); // a controller on the machine running the tests, a pin's notice: not the README's
            panel->frameNow();
            const auto hint = board.hintLine().says();
            const auto scope = strip.scopeShown();
            logMessage(state + ": the hint line \"" + hint + "\"; " + strip.says() + "; the scope " + (scope.resting ? "resting" : "moving")
                       + "; the arp: " + board.arpBox().says());
            expectEquals(hint, juce::String("Point at a control to see what it does."), state + ": the hint line at rest");
            expect(! synth->isPatchDirty(), state + ": the name not edited");
            expect(! scope.resting, state + ": the scope's trace");
            auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-readme-" + state + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expectEquals(image.getWidth(), PanelEditor::designWidth, state + ": 1280 wide at 100 %");
        };
        // 0.25.0 (D604): the closed lid is the Editor hidden with the Play view's lanes shown
        if (synth->getViewState().lidOpen)
            (void) pairClick(*panel);
        if (! synth->getViewState().playOpen)
            expect(panel->clickForMcp("view.play").startsWith("Clicked"), "clicked: view.play");
        board.frame(now); // the tap wanted
        play(0.1);
        for (const int note : { 60, 64, 67 })
            midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
        play(1.4);
        expect(board.arpBox().arpOnShown(), "the arp on: " + board.arpBox().says()); // 0.29.0: no pattern screen
        shoot("closed");

        // the lid open on layer A, the Pinned strip, P1's first knob pinned on knob 1 (0.25.0: Play hidden again, the
        // Editor shown)
        expect(panel->clickForMcp("view.play").startsWith("Clicked"), "clicked: view.play");
        expect(pairClick(*panel).startsWith("Clicked"));
        expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"), "clicked: tab.layerA");
        if (! synth->getViewState().macrosOpen)
            (void) panel->clickForMcp("pinned");
        panel->frameNow();
        if (auto* cutoff = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("card.A.P1.knob.1")); cutoff != nullptr && cutoff->parameter() != nullptr)
            synth->pinToKnob(cutoff->parameter()->getParameterID(), 0);
        else
            expect(false, "P1's first knob shows");
        synth->setPatchIdentity(soundName, false);
        play(0.5);
        expect(! board.pinBadgesShown().isEmpty(), "the pin's square on the card's knob");
        shoot("lid");
        board.setSkin(0, true);
        play(0.3);
        shoot("fresh"); // 0.11.0: the lid open in Fresh

        board.setSkin(0, true);
        for (const int note : { 60, 64, 67 })
            midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        play(0.5);
        board.setShowingForTesting(false);
        editor.reset();
    }
};

static PanelReadmeSnapshotTests panelReadmeSnapshotTests;

// ---- Engine pills in the sound browser (D169) ---------------------------------------------------------------

class EnginePillTests final : public juce::UnitTest
{
public:
    EnginePillTests() : juce::UnitTest("Engine pills name what makes each sound", "Interface") {}

    void runTest() override
    {
        const auto named = [](const juce::String& wanted)
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                    return coolsynth::ui::enginePills(i).joinIntoString(" ");
            return juce::String("(no such preset)");
        };

        beginTest("The examples of the specification, and one of each engine");
        expectEquals(named("Frozen Pluck"), juce::String("Physical Grain"));
        expectEquals(named("Steinway Grand"), juce::String("Sample"));
        expectEquals(named("Basic Saw"), juce::String("VA"));
        expectEquals(named("Basic FM"), juce::String("FM"));
        expectEquals(named("Basic Wavetable"), juce::String("WT"));
        expectEquals(named("Future Chord"), juce::String("WT"));
        // Siren's ladder rings on its own; since 0.9.4 a saw at level 0 in G3 shakes its cutoff for Snarl (TODO 58). A
        // generator at level 0 that no modulation reaches is not counted (0.9.6, TODO 62): Filter again.
        expectEquals(named("Siren"), juce::String("Filter"));
        {
            const auto rule = [](const juce::String& level, const juce::String& dst)
            {
                return coolsynth::ui::enginePillsOf([&](const juce::String& id, const juce::String& otherwise)
                {
                    if (id == "pA.g1.level")
                        return level;
                    if (id == "pA.mod1.dst")
                        return dst;
                    return otherwise;
                }).joinIntoString(" ");
            };
            const auto g1Level = coolsynth::parameters::v3::modDestinationNames()[coolsynth::synth::v3::modDestination::generator(0, coolsynth::synth::v3::modDestination::generatorField::level)];
            expectEquals(rule("0", ""), juce::String("Filter"), "G1 silent, nothing reaches it: the ladder alone");
            expectEquals(rule("0 %", ""), juce::String("Filter"), "the same from a sound's own parameters");
            expectEquals(rule("0", g1Level), juce::String("VA"), "a modulation opens its level: counted");
            expectEquals(rule("80 %", ""), juce::String("VA"), "heard: counted");
        }

        beginTest("0.9.6 (TODO 62): the rooms grouped by room, not by change: a later sound of a room is listed inside it");
        {
            const auto order = coolsynth::presets::roomsTogether({ "Workshop", "Bass", "Atelier", "Keys", "Bass", "Atelier" });
            juce::StringArray got;
            for (const int i : order)
                got.add(juce::String(i));
            expectEquals(got.joinIntoString(","), juce::String("2,5,0,1,4,3"), "the Atelier first, then each room where it first comes, its sounds in the bank's order");
            juce::StringArray seen;
            juce::String last;
            for (const int i : coolsynth::presets::factoryShownOrder())
            {
                const auto& room = coolsynth::presets::getFactoryPreset(i).category;
                if (room != last)
                {
                    expect(! seen.contains(room), room + " shown twice");
                    seen.add(room);
                    last = room;
                }
            }
        }

        beginTest("Every preset has one to three, no repeats, and Noise only alone");
        std::map<juce::String, int> counts;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            const auto pills = coolsynth::ui::enginePills(i);
            const auto& preset = coolsynth::presets::getFactoryPreset(i).name;
            expect(pills.size() >= 1 && pills.size() <= 3, preset + ": " + pills.joinIntoString(" "));
            juce::StringArray unique(pills);
            unique.removeDuplicates(false);
            expectEquals(unique.size(), pills.size(), preset);
            expect(! pills.contains("Noise") || pills.size() == 1, preset + ": Noise only when it is the sound");
            expect(! pills.contains("Filter") || pills.size() == 1, preset + ": Filter only when no generator plays");
            for (const auto& pill : pills)
                ++counts[pill];
        }
        juce::String summary;
        for (const auto& [pill, count] : counts)
            summary << pill << " " << count << ", ";
        logMessage("presets per pill: " + summary.dropLastCharacters(2));
        expectGreaterThan(counts["Sample"], 39, "the Conservatory and more");

        beginTest("The sound list carries them, row for row; the categories have none");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        toHome(model); // Home: the playing sound's category
        auto view = model.list();
        expectEquals(static_cast<int>(view.pills.size()), view.rows.size());
        expect(view.pills.front().isEmpty(), "the Back row has none");
        for (std::size_t r = 1; r < view.pills.size(); ++r)
            expect(! view.pills[r].isEmpty(), view.rows[static_cast<int>(r)]);
        model.turnMain(-100); // up to "Back to categories"
        model.pressMain();
        view = model.list();
        expectEquals(view.title, juce::String("CATEGORIES"));
        for (const auto& row : view.pills)
            expect(row.isEmpty(), "a category row");
    }
};

static EnginePillTests enginePillTests;

// ---- A bulk edit reaches the audio whole (D157) -------------------------------------------------------------

class BulkEditTests final : public juce::UnitTest
{
public:
    BulkEditTests() : juce::UnitTest("Bulk edits reach the audio whole", "Interface") {}

    void runTest() override
    {
        beginTest("While a bulk edit runs the audio keeps the settings it had; after it, the new ones");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setPlayConfigDetails(0, 2, 48000.0, 256);
            synth->prepareToPlay(48000.0, 256);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            auto play = [&](int blocks)
            {
                float level = 0.0f;
                for (int i = 0; i < blocks; ++i)
                {
                    buffer.clear();
                    synth->processBlock(buffer, midi);
                    midi.clear();
                    level = std::max(level, buffer.getMagnitude(0, 0, 256));
                }
                return level;
            };
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
            play(40);
            const float before = play(10);
            expectGreaterThan(before, 0.01f);

            auto* master = synth->getValueTreeState().getParameter(coolsynth::parameters::ids::masterGainDb);
            {
                const SynthAudioProcessor::BulkEdit whole(*synth);
                master->setValueNotifyingHost(master->convertTo0to1(-50.0f));
                const float during = play(10);
                expectGreaterThan(during, before * 0.7f, "the master gain is held while the edit is under way");
            }
            play(10); // the gain glides down over 20 ms
            const float after = play(10);
            expectLessThan(after, before * 0.05f, "and taken once it is whole");
        }
    }
};

static BulkEditTests bulkEditTests;

// ---- Options (D174) -----------------------------------------------------------------------------------------

class OptionsTests final : public juce::UnitTest
{
public:
    OptionsTests() : juce::UnitTest("Options: Multi-core and the CPU line", "Interface") {}

    void runTest() override
    {
        beginTest("Multi-core chosen in Options is applied and handed to where the app keeps it");
        auto synth = std::make_unique<SynthAudioProcessor>();
        juce::Array<bool> remembered;
        synth->rememberMultiCore = [&](bool on) { remembered.add(on); };
        synth->chooseMultiCore(false);
        expect(! synth->multiCore());
        synth->chooseMultiCore(true);
        expect(synth->multiCore());
        expectEquals(remembered.size(), 2);
        expect(! remembered[0] && remembered[1]);

        beginTest("The CPU reading measures the audio thread's share after a second of sound");
        synth->setPlayConfigDetails(0, 2, 48000.0, 256);
        synth->prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
        for (int b = 0; b < 200; ++b)
        {
            buffer.clear();
            synth->processBlock(buffer, midi);
            midi.clear();
        }
        expectGreaterThan(synth->cpuLoad().percent[0], 0.0f);

        beginTest("The velocity curve: Soft lifts light touches, Hard holds them back, both keep the ends (D175)");
        {
            using P = SynthAudioProcessor;
            const float light = 32.0f / 127.0f;
            expectWithinAbsoluteError(P::shapeVelocity(light, P::normalCurve), light, 1.0e-6f);
            expectGreaterThan(P::shapeVelocity(light, P::softCurve), light);
            expectLessThan(P::shapeVelocity(light, P::hardCurve), light);
            for (const int curve : { 0, 1, 2 })
            {
                expectWithinAbsoluteError(P::shapeVelocity(1.0f, curve), 1.0f, 1.0e-6f);
                expectGreaterOrEqual(P::shapeVelocity(1.0f / 127.0f, curve), 1.0f / 127.0f, "never 0: that would end the note");
                float previous = 0.0f;
                for (int v = 1; v <= 127; ++v)
                {
                    const float shaped = P::shapeVelocity(static_cast<float>(v) / 127.0f, curve);
                    expect(shaped >= previous, "rises with the touch");
                    previous = shaped;
                }
            }
            auto keyboard = std::make_unique<SynthAudioProcessor>();
            juce::Array<int> curves;
            keyboard->rememberVelocityCurve = [&](int curve) { curves.add(curve); };
            keyboard->chooseVelocityCurve(P::hardCurve);
            expectEquals(keyboard->velocityCurve(), static_cast<int>(P::hardCurve));
            expectEquals(curves.size(), 1);
            logMessage("velocity 32 plays as " + juce::String(juce::roundToInt(127.0f * P::shapeVelocity(light, P::softCurve))) + " (Soft), "
                       + juce::String(juce::roundToInt(127.0f * P::shapeVelocity(light, P::hardCurve))) + " (Hard)");
        }
    }
};

static OptionsTests optionsTests;

// ---- Knobs 7 and 8: Brightness and Space (D176) ----------------------------------------------------------

class BrightnessSpaceTests final : public juce::UnitTest
{
public:
    BrightnessSpaceTests() : juce::UnitTest("Brightness and Space", "Interface") {}

    void runTest() override
    {
        // Renders a held note (then its release), with knob 7 or 8 at a value, and returns the left channel.
        const auto render = [](const char* knob, float value, bool withReverb)
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setPlayConfigDetails(0, 2, 48000.0, 256);
            synth->prepareToPlay(48000.0, 256);
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == "Basic Saw")
                    synth->setCurrentProgram(i);
            auto& state = synth->getValueTreeState();
            const auto set = [&](const char* id, float plain)
            {
                auto* p = state.getParameter(id);
                p->setValueNotifyingHost(p->convertTo0to1(plain));
            };
            state.getParameter("pA.p1.p1")->setValueNotifyingHost(0.566f); // the ladder at 1 kHz, so Brightness can go either way
            if (withReverb)
            {
                set("f1.type", static_cast<float>(coolsynth::synth::v3::insertType::reverb));
                state.getParameter("f1.p1")->setValueNotifyingHost(0.6f); // size
                state.getParameter("f1.p3")->setValueNotifyingHost(0.3f); // mix
            }
            set(knob, value);
            std::vector<float> out;
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 0);
            for (int b = 0; b < 375; ++b) // 2 s; the key let go after 0.5 s
            {
                if (b == 94)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0);
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
                out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + 256);
            }
            return out;
        };
        const auto rms = [](const std::vector<float>& x, std::size_t from, std::size_t to)
        {
            double sum = 0.0;
            for (auto i = from; i < to; ++i)
                sum += static_cast<double>(x[i]) * x[i];
            return std::sqrt(sum / static_cast<double>(to - from));
        };
        // How bright: the first difference's level against the signal's, while the note is held.
        const auto bright = [&](const std::vector<float>& x)
        {
            std::vector<float> d(x.size());
            for (std::size_t i = 1; i < x.size(); ++i)
                d[i] = x[i] - x[i - 1];
            return rms(d, 4800, 24000) / std::max(1.0e-9, rms(x, 4800, 24000));
        };

        beginTest("Brightness opens and closes the filter; in the middle the sound is as designed");
        {
            const double dark = bright(render(coolsynth::parameters::ids::brightness, -1.0f, false));
            const double asDesigned = bright(render(coolsynth::parameters::ids::brightness, 0.0f, false));
            const double open = bright(render(coolsynth::parameters::ids::brightness, 1.0f, false));
            logMessage("brightness -1, 0, +1: " + juce::String(dark, 4) + ", " + juce::String(asDesigned, 4) + ", " + juce::String(open, 4));
            expectLessThan(dark, asDesigned);
            expectGreaterThan(open, asDesigned);
        }

        beginTest("Space makes the reverb's tail louder or softer");
        {
            const auto tail = [&](float value)
            {
                const auto x = render(coolsynth::parameters::ids::space, value, true);
                return rms(x, 24000 + 14400, 24000 + 38400); // 0.3 to 0.8 s after the key was let go
            };
            const double dry = tail(-1.0f), asDesigned = tail(0.0f), wet = tail(1.0f);
            logMessage("tail at space -1, 0, +1: " + juce::String(juce::Decibels::gainToDecibels(dry), 1) + ", "
                       + juce::String(juce::Decibels::gainToDecibels(asDesigned), 1) + ", " + juce::String(juce::Decibels::gainToDecibels(wet), 1) + " dB");
            expectLessThan(dry, asDesigned);
            expectGreaterThan(wet, asDesigned);
        }

        beginTest("Knobs 7 and 8 turn Brightness and Space, on every page");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto& model = synth->getInterfaceModel();
            auto& state = synth->getValueTreeState();
            for (const int knob : { 7, 8 })
            {
                const char* id = knob == 7 ? coolsynth::parameters::ids::brightness : coolsynth::parameters::ids::space;
                const float before = state.getRawParameterValue(id)->load();
                expectWithinAbsoluteError(before, 0.0f, 1.0e-6f, "the middle: the sound as designed");
                expect(model.knob(knob).active);
                expectEquals(model.knob(knob).value, juce::String("0 %"));
                model.turnKnob(knob, 5, false);
                expectGreaterThan(state.getRawParameterValue(id)->load(), before);
                toSection(model, 1); // another page: the same knob
                expectEquals(model.knob(knob).name, juce::String(knob == 7 ? "Brightness" : "Space"));
            }
        }
    }
};

static BrightnessSpaceTests brightnessSpaceTests;

// ---- My Sounds (D180) -------------------------------------------------------------------------------------

class MySoundsTests final : public juce::UnitTest
{
public:
    MySoundsTests() : juce::UnitTest("My Sounds: save, browse, load", "Interface") {}

    void runTest() override
    {
        using coolsynth::presets::MySounds;
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth My Sounds test");
        folder.deleteRecursively();
        MySounds::setFolderForTesting(folder);
        const auto named = [](const juce::String& wanted)
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                    return i;
            return 0;
        };

        beginTest("A name a file may have");
        expectEquals(MySounds::cleanName("  Brass: big/bright?  "), juce::String("Brass bigbright"));
        expect(MySounds::cleanName("///").isEmpty());

        beginTest("Saving the sound as it is, refusing to overwrite unless asked, and loading it back");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(named("Neon Brass"));
        auto* macro = synth->getValueTreeState().getParameter("macro1");
        macro->setValueNotifyingHost(0.5f);
        expect(synth->saveMySound("My Brass", false) == SynthAudioProcessor::SaveResult::saved);
        const auto file = MySounds::fileFor("My Brass");
        expect(file.existsAsFile(), file.getFullPathName());
        expect(synth->saveMySound("My Brass", false) == SynthAudioProcessor::SaveResult::exists);
        expect(synth->saveMySound("My Brass", true) == SynthAudioProcessor::SaveResult::saved);
        expect(synth->playingMySound() == file);
        expectEquals(synth->getPatchName(), juce::String("My Brass"));
        const auto factoryNames = coolsynth::presets::getFactoryPreset(named("Neon Brass")).macroNames;

        synth->setCurrentProgram(named("Basic Saw"));
        expect(synth->playingMySound() == juce::File(), "a factory sound again");
        expectWithinAbsoluteError(macro->getValue(), 0.0f, 1.0e-6f);
        expect(synth->loadMySound(file));
        expectWithinAbsoluteError(macro->getValue(), 0.5f, 1.0e-3f, "the macro as it was saved");
        expect(synth->playingMySound() == file);
        expectEquals(synth->getPatchName(), juce::String("My Brass"));
        expect(synth->macroNames() == factoryNames, "the macro names travel with the sound");
        expect(! SynthAudioProcessor::mySoundPills(file).isEmpty(), "and its pills");

        beginTest("My Sounds is the first room in Home, its sounds load from there");
        auto& model = synth->getInterfaceModel();
        synth->setCurrentProgram(named("Basic Saw"));
        toSection(model, 0);
        toHome(model); // Home from a section: refreshes the rooms
        expectEquals(model.categories().front().name, juce::String("My Sounds"));
        model.turnMain(-100);
        model.pressMain(); // back to the rooms
        model.turnMain(-100); // the top: "Empty layer A" (D194)
        model.turnMain(2);    // past the switch to kinds (D373): the first room, My Sounds
        model.pressMain();
        auto view = model.list();
        expectEquals(view.title, juce::String("MY SOUNDS"));
        expectEquals(view.rows[1], juce::String("My Brass"));
        expect(! view.pills[1].isEmpty());
        model.turnMain(1);
        model.pressMain(); // loads it
        expect(synth->playingMySound() == file);
        expectEquals(model.list().used, 1, "marked as playing");

        MySounds::setFolderForTesting({});
        folder.deleteRecursively();
    }
};

static MySoundsTests mySoundsTests;

// ---- Browsing with a mouse and a computer keyboard, without a MiniLab (D181) -------------------------

class MouseBrowsingTests final : public juce::UnitTest
{
public:
    MouseBrowsingTests() : juce::UnitTest("Browsing with the mouse and keys", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();

        beginTest("Back goes up one level from a sound list, a type list and a section");
        toHome(model); // Home, in the playing sound's room
        expect(model.list().title != "CATEGORIES");
        model.back();
        expectEquals(model.list().title, juce::String("CATEGORIES"));
        model.back(); // already at the top: stays
        expectEquals(model.list().title, juce::String("CATEGORIES"));
        toSection(model, 1); // Shape
        model.pressMain();        // its type list
        expect(model.typeListOpen());
        model.back();
        expect(! model.typeListOpen(), "the type list closed");
        expect(model.view() == coolsynth::ui::InterfaceModel::View::section);
        model.back();
        expect(model.view() == coolsynth::ui::InterfaceModel::View::home, "a section goes Home");

        beginTest("The trail's items go where they name");
        toHome(model);
        const auto room = model.list().title;
        model.clickTrail(0); // Categories
        expectEquals(model.list().title, juce::String("CATEGORIES"));
        model.pressMain(); // into the room the cursor is on
        model.clickTrail(0);
        expectEquals(model.list().title, juce::String("CATEGORIES"));
        const int page = model.livePage();
        model.clickTrail(static_cast<int>(model.trail().size()) - 1); // the page item: the next page
        expectEquals(model.livePage(), (page + 1) % 5);
        toSection(model, 2); // Motion
        model.clickTrail(0); // the sound's name: Home
        expect(model.view() == coolsynth::ui::InterfaceModel::View::home);
        juce::ignoreUnused(room);

        beginTest("A slot clicked again opens its type list");
        toSection(model, 1); // Shape
        model.clickSlot(1);
        expect(! model.typeListOpen(), "the first click chooses the slot");
        model.clickSlot(1);
        expect(model.typeListOpen(), "the second opens its types");
        model.back();

        beginTest("A block of the layer screen's chain opens that layer's slot, and its types when clicked again (D226)");
        toHome(model); // from Home, on layer A
        const int layerBefore = model.part();
        model.openSlot(1 - layerBefore, 3, 2); // the other layer's I3
        expectEquals(model.part(), 1 - layerBefore, "the other layer");
        expect(model.view() == coolsynth::ui::InterfaceModel::View::section && model.section() == 3, "the Effects section");
        expectEquals(model.slotIndex(3), 2, "on I3");
        expectEquals(model.openSlotOf(1 - layerBefore, 3), 2);
        expectEquals(model.openSlotOf(layerBefore, 3), -1, "not the layer left");
        expect(! model.typeListOpen(), "the first click opens the slot");
        model.openSlot(1 - layerBefore, 3, 2);
        expect(model.typeListOpen(), "the second its types");
        model.back();
        model.openSlot(layerBefore, 0, 1); // back to the first layer's G2, in another section
        expect(model.part() == layerBefore && model.section() == 0 && model.slotIndex(0) == 1 && ! model.typeListOpen());
        expectEquals(static_cast<int>(model.slotsOf(3, 1 - layerBefore).size()), 12, "either layer's slots: six of its own, six at the end");
        model.openHomeFor(1 - layerBefore); // the other layer's sound name clicked: Home, on that layer
        expect(model.view() == coolsynth::ui::InterfaceModel::View::home && model.part() == 1 - layerBefore && model.inCategory(),
               "Home's list of sounds, for that layer");
        model.openHomeFor(layerBefore);

        beginTest("The wheel scrolls the panel's list, and a right click goes back, on the panel itself");
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        toHome(model);
        model.back(); // the rooms: a list of thirteen
        // 0.25.0 (D604): the list is the popup under the sound's name, opened as its click opens it
        if (panel != nullptr && ! panel->board().soundListOpen())
            panel->board().openBrowser();
        expect(panel != nullptr && panel->board().soundListOpen(), "the sound list's popup open");
        if (panel == nullptr)
            return;
        panel->frameNow();
        // found through the map of names, never by position among children (WP04)
        juce::Component* row = panel->board().map().find("row.1");
        expect(row != nullptr && row->isVisible() && panel->board().soundList().isVisible(), "the list's first row");
        if (row == nullptr)
            return;
        const auto centre = row->getLocalBounds().getCentre().toFloat();
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto event = [&](juce::ModifierKeys mods)
        {
            return juce::MouseEvent(source, centre, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, row, row, juce::Time::getCurrentTime(),
                                    centre, juce::Time::getCurrentTime(), 1, false);
        };
        const int before = model.list().cursor;
        juce::MouseWheelDetails down {};
        down.deltaY = -0.35f; // three notches toward the user
        row->mouseWheelMove(event({}), down);
        const int after = model.list().cursor;
        logMessage("wheel: cursor " + juce::String(before) + " -> " + juce::String(after));
        expectEquals(after, before, "the wheel scrolls and moves no cursor (WP27 pick 1 A, 0.9.8)");
        juce::MouseWheelDetails up {};
        up.deltaY = 0.35f;
        row->mouseWheelMove(event({}), up);
        expectEquals(model.list().cursor, before, "and back up");
        model.pressMain(); // into a room
        expect(model.list().title != "CATEGORIES");
        panel->frameNow();
        row = panel->board().map().find("row.1");
        expect(row != nullptr);
        if (row != nullptr)
            row->mouseDown(event(juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier)));
        expectEquals(model.list().title, juce::String("CATEGORIES"), "a right click went back");

        beginTest("Keys: up and down move through a list, Backspace goes back, Escape closes the popup");
        // the list clicked first: since 0.9.5 (U5) the list takes the arrows only then, in the app as in a host; 0.25.0
        // (D604) only while its popup is open; the Editor hidden, so Backspace cannot clear a card in hand (WP39)
        if (synth->getViewState().lidOpen)
            panel->board().toggleLid();
        if (! panel->board().soundListOpen())
            panel->board().openBrowser();
        panel->board().noteListClick(&panel->board().soundList());
        const int top = model.list().cursor;
        expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::downKey)));
        expectEquals(model.list().cursor, top + 1);
        model.pressMain();
        // 0.25.0 (D604): Escape closes the popup first, so Backspace is the key that goes back a level in it
        expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::backspaceKey)));
        expectEquals(model.list().title, juce::String("CATEGORIES"));
        expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
        expect(! panel->board().soundListOpen(), "Escape closed the popup");
        const int closedCursor = model.list().cursor;
        (void) editor->keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        expectEquals(model.list().cursor, closedCursor, "with the popup closed the arrows are no one's");
    }
};

static MouseBrowsingTests mouseBrowsingTests;

/*
    D212: a layer panel's right-click menu, the Stop pad and the version in Preferences. Its own class: the test
    runner's stack frame is small in Debug.
*/
class StopAndLayerMenuTests final : public juce::UnitTest
{
public:
    StopAndLayerMenuTests() : juce::UnitTest("Stop and the layer menu", "Interface") {}

    void runTest() override
    {
        using coolsynth::ui::InterfaceModel;
        auto indexOf = [](const juce::String& nameText)
        {
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                    return i;
            return -1;
        };

        beginTest("A layer's right-click menu: the Layers page's actions for that layer, whichever is edited");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto model = std::make_unique<InterfaceModel>(*synth);
            auto value = [&](const juce::String& id) { return synth->getValueTreeState().getRawParameterValue(id)->load(); };
            const int keys = indexOf("Cassette Keys"), bass = indexOf("Moog Bass");
            expect(keys >= 0 && bass >= 0);
            synth->loadSoundIntoLayer(keys, 0);
            synth->loadSoundIntoLayer(bass, 1);
            expectEquals(model->part(), 0, "A is edited");
            const auto names = model->layerActionNames(1);
            expectEquals(names[0], juce::String("Copy B to A"));
            expectEquals(names[1], juce::String("Copy A to B"));
            expectEquals(names[7], juce::String("Empty layer A"));
            expectEquals(model->layerActionNames()[0], juce::String("Copy A to B"), "the Layers page stays worded for A");
            const float bassLevel = value("pB.mix.level"), bassType = value("pB.g1.type");
            model->doLayerAction(0, 1); // from B's menu: Copy B to A
            expectEquals(value("pA.g1.type"), bassType, "A plays B's sound");
            expectEquals(value("pA.mix.level"), bassLevel);
            expectEquals(model->part(), 0, "and A is still the one edited");
        }

        beginTest("Stop: every sound ends at once, its tails too, after a fade that does not click");
        {
            constexpr int block = 256;
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->prepareToPlay(48000.0, block);
            const int supersaw = indexOf("Supersaw"); // a delay and a plate: tails to clear
            expect(supersaw >= 0);
            synth->loadSoundIntoLayer(supersaw, 0);
            auto model = std::make_unique<InterfaceModel>(*synth);
            juce::AudioBuffer<float> buffer(2, block);
            auto render = [&](const juce::MidiBuffer& midi)
            {
                juce::MidiBuffer copy(midi);
                buffer.clear();
                synth->processBlock(buffer, copy);
                return buffer.getMagnitude(0, block);
            };
            juce::MidiBuffer key;
            key.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(110)), 0);
            key.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0); // the pedal down as well
            render(key);
            float playing = 0.0f;
            for (int i = 0; i < 40; ++i)
                playing = render({});
            expect(playing > 1.0e-3f, "the key sounds: " + juce::String(playing));

            const float before = buffer.getSample(0, block - 1);
            synth->requestPanic(); // Stop: the top bar's Panic since D404
            render({});
            // The engine's kill fade, 10 ms (the click fixes' "Kill fades": the app's own was 3 ms, a cut at a block of 1).
            const int fade = juce::roundToInt(48000.0 * coolsynth::synth::v3::EngineV3::killFadeSeconds);
            expect(std::abs(buffer.getSample(0, 0) - before) < 0.25f, "the sound goes on into the fade, no jump");
            expect(buffer.getMagnitude(0, block) > 0.0f, "the fade sounds");
            render({});
            expectEquals(buffer.getMagnitude(fade - block, 2 * block - fade), 0.0f, "silent from 10 ms on");
            float after = 0.0f;
            for (int i = 0; i < 40; ++i)
                after = std::max(after, render({}));
            expectEquals(after, 0.0f, "no tail, though the key and the pedal are still down");
        }

        beginTest("Stop with a legato sound on both layers and the key still held: silence, pressure or not");
        {
            // The user's test (2026-11-19): Acid copied to B, a MiniLab key held down through Stop. The MiniLab sends
            // pressure (aftertouch) all the while a key is down.
            constexpr int block = 256;
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setMultiCore(true);
            synth->prepareToPlay(48000.0, block);
            const int acid = indexOf("Acid");
            expect(acid >= 0);
            synth->loadSoundIntoLayer(acid, 0);
            auto model = std::make_unique<InterfaceModel>(*synth);
            model->doLayerAction(0, 0); // Copy A to B
            juce::AudioBuffer<float> buffer(2, block);
            auto render = [&](const juce::MidiBuffer& midi)
            {
                juce::MidiBuffer copy(midi);
                buffer.clear();
                synth->processBlock(buffer, copy);
                return buffer.getMagnitude(0, block);
            };
            juce::MidiBuffer key;
            key.addEvent(juce::MidiMessage::noteOn(1, 45, static_cast<juce::uint8>(100)), 0);
            render(key);
            float playing = 0.0f;
            for (int i = 0; i < 20; ++i)
            {
                juce::MidiBuffer pressure;
                pressure.addEvent(juce::MidiMessage::channelPressureChange(1, 40 + i), 0);
                playing = render(pressure);
            }
            expect(playing > 1.0e-3f, "both layers sound: " + juce::String(playing));
            synth->requestPanic(); // Stop: the top bar's Panic since D404
            render({});
            float after = 0.0f;
            // The engine's kill fade, 10 ms, runs on into the first block after Stop's (the click fixes' "Kill fades").
            const int fade = juce::roundToInt(48000.0 * coolsynth::synth::v3::EngineV3::killFadeSeconds);
            for (int i = 0; i < 60; ++i)
            {
                juce::MidiBuffer stillHeld;
                stillHeld.addEvent(juce::MidiMessage::channelPressureChange(1, 60 + (i % 20)), 0);
                stillHeld.addEvent(juce::MidiMessage::pitchWheel(1, 8192 + i), 10);
                render(stillHeld);
                const int from = i == 0 ? std::max(0, fade - block) : 0;
                const float level = buffer.getMagnitude(0, from, block - from);
                if (level > after)
                    logMessage("block " + juce::String(i) + " after Stop: " + juce::String(level));
                after = std::max(after, level);
            }
            expectEquals(after, 0.0f, "no tone comes back while the key stays down");
        }

        beginTest("Preferences shows the build's own version");
        {
            expectEquals(coolsynth::build::getVersion(), juce::String(COOLSYNTH_BUILD_VERSION), "CMakeLists.txt's version");
            expect(coolsynth::build::getVersion().matchesWildcard("*.*.*", true));
        }
    }
};

static StopAndLayerMenuTests stopAndLayerMenuTests;

/*
    The second run of the click fixes, bundle 3, through the processor ("App and host" and "Layer mix" in
    docs/design/interface-packages/ENGINE-CLICK-FIXES.md): what the player and the host do while a sound rings.
    The measure is the engine tests' own: the loudest millisecond above 3 kHz against the steady sound's.
*/
class AppAndHostClickTests final : public juce::UnitTest
{
public:
    AppAndHostClickTests() : juce::UnitTest("App and host never click", "Interface") {}

    void runTest() override
    {
        undoAndRedoWhileRinging();
        layerActionsWhileRinging();
        bothQueuesKeepEveryMessage();
        hostBypassFades();
    }

private:
    static constexpr double rate = 48000.0;
    static constexpr int block = 256;
    static constexpr double margin = 3.0;  // dB a move may be over the steady sound above 3 kHz
    static constexpr double floorDb = -90.0;

    static int presetIndex(const juce::String& nameText)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                return i;
        return -1;
    }

    /** A processor's left output, block by block, kept whole. */
    struct Take
    {
        SynthAudioProcessor& synth;
        std::vector<float> left;
        juce::AudioBuffer<float> buffer { 2, block };

        void run(double seconds, juce::MidiBuffer midi = {})
        {
            for (int b = 0, blocks = juce::roundToInt(seconds * rate / block); b < blocks; ++b)
            {
                buffer.clear();
                synth.processBlock(buffer, midi);
                midi.clear();
                left.insert(left.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
            }
        }
        [[nodiscard]] std::size_t now() const noexcept { return left.size(); }
    };

    static juce::MidiBuffer chord(bool down)
    {
        juce::MidiBuffer midi;
        for (const int note : { 48, 55, 60, 64 })
            midi.addEvent(down ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, note), 0);
        return midi;
    }

    /** The band above 3 kHz: a fourth-order Butterworth high-pass (two RBJ biquads), as the engine's tests. */
    static std::vector<double> highBand(const std::vector<float>& x)
    {
        struct Biquad
        {
            double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            double run(double v)
            {
                const double y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = v; y2 = y1; y1 = y;
                return y;
            }
        };
        const auto highPass = [](double q)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * 3000.0 / rate, alpha = std::sin(w) / (2.0 * q), a0 = 1.0 + alpha;
            return Biquad { (1.0 + std::cos(w)) / 2.0 / a0, -(1.0 + std::cos(w)) / a0, (1.0 + std::cos(w)) / 2.0 / a0,
                            -2.0 * std::cos(w) / a0, (1.0 - alpha) / a0 };
        };
        Biquad one = highPass(0.5412), two = highPass(1.3066);
        std::vector<double> band(x.size());
        for (std::size_t i = 0; i < x.size(); ++i)
            band[i] = two.run(one.run(x[i]));
        return band;
    }

    /** The loudest millisecond of a band in [from, to), dBFS. */
    static double loudestMs(const std::vector<double>& band, std::size_t from, std::size_t to)
    {
        constexpr std::size_t ms = 48;
        double loudest = 1.0e-30;
        for (std::size_t s = from; s + ms <= std::min(to, band.size()); s += ms / 4)
        {
            double sum = 0.0;
            for (std::size_t i = s; i < s + ms; ++i)
                sum += band[i] * band[i];
            loudest = std::max(loudest, sum / static_cast<double>(ms));
        }
        return 10.0 * std::log10(loudest);
    }

    static std::size_t samples(double seconds) { return static_cast<std::size_t>(std::lround(seconds * rate)); }

    /** A move at `at`: the 150 ms from just before it against the steady half second before it and the one after its
        settling, over by at most `margin` dB, or under the floor. */
    void moveAgainstSteady(const juce::String& what, const std::vector<float>& x, std::size_t at)
    {
        const auto band = highBand(x);
        const double moving = loudestMs(band, at - 48, at + samples(0.15));
        const double steady = std::max(loudestMs(band, at - samples(0.5), at - 48), loudestMs(band, at + samples(0.3), at + samples(0.8)));
        logMessage(what + ": above 3 kHz " + juce::String(moving, 1) + " dBFS, steady " + juce::String(steady, 1));
        expectLessThan(moving < floorDb ? 0.0 : moving - std::max(steady, -140.0), margin, what);
    }

    /** L11: an undo or redo puts the sound back in place, on the notes ringing. A Load of Nebula Pad over Blanket Pad
        on layer A, a chord held on Nebula Pad; Undo while it rings, then Redo. Both fill one layer: a sound of two
        (Juno Pad, Supersaw) loads whole, as a new start with no undo step. */
    void undoAndRedoWhileRinging()
    {
        beginTest("Undo and Redo of a Load while the sound rings move without a step");
        const int blanket = presetIndex("Blanket Pad"), nebula = presetIndex("Nebula Pad");
        expect(blanket >= 0 && nebula >= 0 && ! SynthAudioProcessor::isCombination(blanket) && ! SynthAudioProcessor::isCombination(nebula));
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->ignoreLoadForTesting(true);
        synth->prepareToPlay(rate, block);
        synth->loadSoundIntoLayer(blanket, 0);
        synth->loadSoundIntoLayer(nebula, 0);
        Take take { *synth };
        take.run(1.5, chord(true));
        const auto undoAt = take.now();
        expect(synth->undo(), "the Load is undone");
        take.run(1.5);
        const auto redoAt = take.now();
        expect(synth->redo(), "and done again");
        take.run(1.0);
        moveAgainstSteady("Undo", take.left, undoAt);
        moveAgainstSteady("Redo", take.left, redoAt);
    }

    /** L11 and C5 through the app: each of the Layers page's actions on layer A while both layers ring (Blanket Pad on
        A, Nebula Pad on B), Solo among them; Solo once more to hear both again. */
    void layerActionsWhileRinging()
    {
        beginTest("Each layer action, Solo and its release while both layers ring move without a step");
        const int blanket = presetIndex("Blanket Pad"), nebula = presetIndex("Nebula Pad");
        expect(blanket >= 0 && nebula >= 0);
        for (int action = 0; action < 8; ++action)
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->ignoreLoadForTesting(true);
            synth->prepareToPlay(rate, block);
            synth->loadSoundIntoLayer(blanket, 0);
            synth->loadSoundIntoLayer(nebula, 1);
            auto model = std::make_unique<coolsynth::ui::InterfaceModel>(*synth);
            const auto nameText = model->layerActionNames(0)[action];
            Take take { *synth };
            take.run(1.5, chord(true));
            const auto at = take.now();
            model->doLayerAction(action, 0);
            take.run(1.5);
            moveAgainstSteady(nameText, take.left, at);
            if (action == 6)
            {
                const auto again = take.now();
                model->doLayerAction(action, 0); // Solo A off: both again
                take.run(1.0);
                moveAgainstSteady(nameText + " released", take.left, again);
            }
        }
    }

    /** L13: the MiniLab's MIDI thread and the panel's keys on the message thread both wrote the one live queue, which
        takes one writer: two at once could lose a message or play one twice. Each now has its own. Two threads push
        10,000 messages each, their order in note and velocity, while the audio side reads. */
    void bothQueuesKeepEveryMessage()
    {
        beginTest("The MiniLab's and the panel's keys, pushed at once, arrive each once and in order");
        auto synth = std::make_unique<SynthAudioProcessor>();
        constexpr int count = 10000;
        const auto message = [](int channel, int n)
        {
            return juce::MidiMessage::noteOn(channel, n / 100, static_cast<juce::uint8>(n % 100 + 1));
        };
        std::atomic<int> writersDone { 0 };
        const auto writer = [&](int channel, bool panel)
        {
            for (int n = 0; n < count; ++n)
                while (! (panel ? synth->pushPanelMidi(message(channel, n)) : synth->pushLiveMidi(message(channel, n))))
                    std::this_thread::yield(); // full: the reader empties it
            ++writersDone;
        };
        std::thread midiThread(writer, 1, false), messageThread(writer, 2, true);
        std::array<int, 2> next { 0, 0 };
        int wrong = 0;
        const auto read = [&](const juce::MidiMessage& m)
        {
            const int c = m.getChannel() - 1;
            if (c < 0 || c > 1 || m.getNoteNumber() * 100 + m.getVelocity() - 1 != next[static_cast<std::size_t>(c)])
                ++wrong;
            ++next[static_cast<std::size_t>(juce::jlimit(0, 1, c))];
        };
        while (writersDone.load() < 2)
            synth->drainLiveMidiForTesting(read);
        midiThread.join();
        messageThread.join();
        synth->drainLiveMidiForTesting(read);
        expectEquals(next[0], count, "every MiniLab message once");
        expectEquals(next[1], count, "every panel key once");
        expectEquals(wrong, 0, "each in its thread's order");
    }

    /** C20: JUCE's own bypass cleared the output at once and dropped the keys, and the voices went on mid-wave when
        it ended. A host bypasses a ringing Supersaw: the first bypassed block fades it over 10 ms, silent after, the keys
        still heard; back from it, silence until a new key, which starts clean. */
    void hostBypassFades()
    {
        beginTest("A host's bypass fades the sound out over 10 ms and comes back from silence");
        const int supersaw = presetIndex("Supersaw");
        expect(supersaw >= 0);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->ignoreLoadForTesting(true);
        synth->prepareToPlay(rate, block);
        synth->loadSoundIntoLayer(supersaw, 0);
        Take take { *synth };
        take.run(1.0, chord(true));
        const auto bypassAt = take.now();
        const int fade = juce::roundToInt(rate * coolsynth::synth::v3::EngineV3::killFadeSeconds);
        for (int b = 0; b < 20; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 5)
                midi = chord(false); // the keys let go while bypassed: heard by the engine, not by the host
            if (b == 6)
                midi.addEvent(juce::MidiMessage::noteOn(1, 72, static_cast<juce::uint8>(100)), 0);
            take.buffer.clear();
            synth->processBlockBypassed(take.buffer, midi);
            take.left.insert(take.left.end(), take.buffer.getReadPointer(0), take.buffer.getReadPointer(0) + block);
        }
        const auto band = highBand(take.left);
        const double moving = loudestMs(band, bypassAt - 48, bypassAt + static_cast<std::size_t>(fade) + 48);
        const double steady = loudestMs(band, bypassAt - samples(0.5), bypassAt - 48);
        logMessage("the bypass's fade: above 3 kHz " + juce::String(moving, 1) + " dBFS, steady " + juce::String(steady, 1));
        expectLessThan(moving - steady, margin, "the fade no brighter than the sound");
        expect(std::abs(take.left[bypassAt]) > 1.0e-3f, "the first bypassed block goes on from the sound");
        float after = 0.0f;
        for (auto i = bypassAt + static_cast<std::size_t>(fade); i < take.now(); ++i)
            after = std::max(after, std::abs(take.left[i]));
        expectEquals(after, 0.0f, "silent from 10 ms on while bypassed, a key played in it too");
        const auto backAt = take.now();
        take.run(0.2);
        float back = 0.0f;
        for (auto i = backAt; i < take.now(); ++i)
            back = std::max(back, std::abs(take.left[i]));
        expectEquals(back, 0.0f, "back from the bypass: nothing resumes mid-wave");
        const auto keyAt = take.now();
        juce::MidiBuffer key;
        key.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
        take.run(0.5, key);
        float sounding = 0.0f;
        for (auto i = keyAt; i < take.now(); ++i)
            sounding = std::max(sounding, std::abs(take.left[i]));
        expect(sounding > 1.0e-3f, "a new key sounds again");
    }
};

static AppAndHostClickTests appAndHostClickTests;
