// Keeping (0.9.3, TODO 60 and the keeping paper's host preset field): a saved sound whose library instrument is not
// installed is greyed in My sounds, as a factory one is; a project's saved sound whose file is gone keeps the file's
// path, so the project finds it again when it comes back; after a saved sound loads, the host's preset field names it,
// not the last factory sound. Each test was run before its repair and seen failing. One UnitTest class each, the
// processors and editors on the heap.

#include <memory>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Announcer.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "interface/InterfaceModel.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/UserLibrary.h"
#include "ui/kit/Skin.h"

namespace
{
    int factoryNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    std::unique_ptr<juce::XmlElement> xmlOf(const juce::MemoryBlock& block)
    {
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    /** The board in both looks, as panel-<name>.png and panel-<name>-ice.png beside the test program. */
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
            (void) file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }

    /** A folder of the test's own for My Sounds, gone again at the end. */
    struct OwnMySounds
    {
        juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth keeping 093 test");
        OwnMySounds()
        {
            (void) folder.deleteRecursively();
            coolsynth::presets::MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        }
        ~OwnMySounds()
        {
            coolsynth::presets::MySounds::setFolderForTesting({});
            (void) folder.deleteRecursively();
        }
    };
}

class SavedSoundNotInstalledTests final : public juce::UnitTest
{
public:
    SavedSoundNotInstalledTests() : juce::UnitTest("Keeping (0.9.3): a saved sound whose instrument is not installed is greyed (TODO 60)", "CoolSynth") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        const OwnMySounds own;
        beginTest("A saved Steinway Grand with no library: greyed in My sounds, and why");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(factoryNamed("Steinway Grand"));
        expect(synth->saveMySound("My Steinway", false) == SynthAudioProcessor::SaveResult::saved, "saved");
        synth->setCurrentProgram(factoryNamed("Reese"));
        expect(synth->saveMySound("My Reese", false) == SynthAudioProcessor::SaveResult::saved, "saved");
        auto& library = sv3::SampleLibrary::instance();
        const auto root = library.root();
        const auto nowhere = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no library 093");
        (void) nowhere.createDirectory();
        library.setRoot(nowhere);
        const auto steinwayFile = coolsynth::presets::MySounds::fileFor("My Steinway");
        if (const auto xml = juce::parseXML(steinwayFile))
            expectEquals(SynthAudioProcessor::missingInstrumentIn(*xml), juce::String("Steinway Grand"), "the instrument named from the file");
        if (const auto xml = juce::parseXML(coolsynth::presets::MySounds::fileFor("My Reese")))
            expectEquals(SynthAudioProcessor::missingInstrumentIn(*xml), juce::String(), "a saved sound with no instrument");

        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel != nullptr)
        {
            auto& board = panel->board();
            auto& browser = board.browser();
            board.openFullBrowser(); // 0.25.0 (D604): openBrowser() is the sound list's popup
            browser.chooseTab(coolsynth::panel::Browser::Tab::mine);
            panel->frameNow();
            const auto names = browser.namesShown();
            logMessage(names.joinIntoString(" | "));
            const auto valueOfRow = [&](const juce::String& nameText)
            {
                const int at = names.indexOf(nameText);
                const auto row = "browser.row." + juce::String(at + 1);
                for (const auto& e : board.map().all())
                    if (e.name == row)
                        return e.valueText ? e.valueText() : juce::String();
                return juce::String("(not in the map)");
            };
            expect(valueOfRow("My Steinway").contains("(greyed: Steinway Grand is not installed)"), valueOfRow("My Steinway"));
            expect(! valueOfRow("My Reese").contains("greyed"), valueOfRow("My Reese"));
            shootBothLooks(*panel, "mine-greyed");
            browser.hide();

            // the sound list greys the row too (0.9.6, TODO 62), and says why; 0.25.0 (D604): the name's popup
            auto& model = synth->getInterfaceModel();
            if (! board.soundListOpen())
                board.openBrowser();
            model.setSearch("Steinway");
            panel->frameNow();
            const auto lidSays = board.soundList().says();
            logMessage(lidSays);
            expect(lidSays.contains("Steinway Grand") && lidSays.contains("(greyed: Steinway Grand is not installed)"), lidSays);
            juce::String lidRow;
            for (const auto& e : board.map().all())
                if (e.name.startsWith("list.row.") && ! e.name.endsWith(".menu") && e.valueText && e.valueText().contains("Steinway"))
                    lidRow = e.valueText();
            expect(lidRow.contains("(greyed: Steinway Grand is not installed)"), "read_screen's row: " + lidRow);
            shootBothLooks(*panel, "lid-greyed");
            model.setSearch({});
            board.openFullBrowser();
            browser.chooseTab(coolsynth::panel::Browser::Tab::mine);
            panel->frameNow();
            library.setRoot(root);
            panel->frameNow();
            browser.chooseTab(coolsynth::panel::Browser::Tab::sounds);
            browser.chooseTab(coolsynth::panel::Browser::Tab::mine);
            panel->frameNow();
            if (library.installed(sv3::InstrumentCatalogue::instance().find("steinway-grand"), 0))
                expect(! valueOfRow("My Steinway").contains("greyed"), "installed again: not greyed, " + valueOfRow("My Steinway"));
            browser.hide();
        }
        library.setRoot(root);
        (void) nowhere.deleteRecursively();
        editor.reset();
    }
};

static SavedSoundNotInstalledTests savedSoundNotInstalledTests;

class MissingFileKeptTests final : public juce::UnitTest
{
public:
    MissingFileKeptTests() : juce::UnitTest("Keeping (0.9.3): a project keeps a missing saved sound's path (TODO 60)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const OwnMySounds own;
        beginTest("The file gone: named (file missing), its path saved again; the file back: found, named as saved");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(factoryNamed("Reese"));
        expect(synth->saveMySound("Kept Path", false) == SynthAudioProcessor::SaveResult::saved);
        const auto file = coolsynth::presets::MySounds::fileFor("Kept Path");
        expect(synth->loadMySound(file), "loaded whole");
        const auto first = stateOf(*synth);
        const auto away = file.getSiblingFile("Kept Path.away");
        expect(file.moveFileTo(away), "the file moved away");

        auto missing = std::make_unique<SynthAudioProcessor>();
        missing->setStateInformation(first.getData(), static_cast<int>(first.getSize()));
        expectEquals(missing->getPatchName(), juce::String("Kept Path (file missing)"));
        const auto second = stateOf(*missing);
        const auto xml = xmlOf(second);
        expect(xml != nullptr);
        if (xml != nullptr)
        {
            expectEquals(xml->getStringAttribute("mySound"), file.getFullPathName(), "the whole sound's path kept");
            expectEquals(xml->getStringAttribute("layerAFile"), file.getFullPathName(), "layer A's path kept");
        }

        expect(away.moveFileTo(file), "the file back");
        auto found = std::make_unique<SynthAudioProcessor>();
        found->setStateInformation(second.getData(), static_cast<int>(second.getSize()));
        expectEquals(found->getPatchName(), juce::String("Kept Path"), "named as saved again");
        expect(found->layerSound(0).mySound == file, "layer A plays the file again");
        expectEquals(found->layerSound(0).name, juce::String("Kept Path"));

        beginTest("A saved sound in layer B whose file is gone keeps its path too");
        synth->setCurrentProgram(factoryNamed("Moog Bass"));
        expect(synth->loadMySoundIntoLayer(file, 1));
        const auto two = stateOf(*synth);
        expect(file.moveFileTo(away));
        auto b = std::make_unique<SynthAudioProcessor>();
        b->setStateInformation(two.getData(), static_cast<int>(two.getSize()));
        expectEquals(b->layerSound(1).name, juce::String("Kept Path (file missing)"));
        if (const auto x = xmlOf(stateOf(*b)))
            expectEquals(x->getStringAttribute("layerBFile"), file.getFullPathName(), "layer B's path kept");
        (void) away.moveFileTo(file);
    }
};

static MissingFileKeptTests missingFileKeptTests;

class HostPresetFieldTests final : public juce::UnitTest
{
public:
    HostPresetFieldTests() : juce::UnitTest("Keeping (0.9.3): the host's preset field after a saved sound loads", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const OwnMySounds own;
        beginTest("A saved sound: the host's program is the list's last, named for it; the factory's numbers unmoved");
        struct Host final : juce::AudioProcessorListener
        {
            int programs = 0;
            void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
            void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override
            {
                if (details.programChanged)
                    ++programs;
            }
        };
        const int factory = coolsynth::presets::getFactoryPresetCount();
        auto synth = std::make_unique<SynthAudioProcessor>();
        Host host;
        synth->addListener(&host);
        synth->setCurrentProgram(factoryNamed("Reese"));
        (void) synth->tellHostOfProgram();
        expect(synth->saveMySound("Field Test", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth->loadMySound(coolsynth::presets::MySounds::fileFor("Field Test")));
        expect(synth->tellHostOfProgram(), "the host told of the saved sound");
        logMessage("programs " + juce::String(synth->getNumPrograms()) + ", current " + juce::String(synth->getCurrentProgram())
                   + " named " + synth->getProgramName(synth->getCurrentProgram()));
        expect(synth->getProgramName(synth->getCurrentProgram()).contains("Field Test"),
               "the field names the saved sound: " + synth->getProgramName(synth->getCurrentProgram()));
        expect(! synth->getProgramName(synth->getCurrentProgram()).contains("Reese"), "not the last factory sound");
        expect(synth->getProgramName(factoryNamed("Reese")).contains("Reese"), "the factory's numbers stay theirs (K17)");

        beginTest("The host choosing the saved sound's entry loads nothing and is told the program back");
        synth->setCurrentProgram(factoryNamed("Supersaw"));
        (void) synth->tellHostOfProgram();
        const int told = host.programs;
        synth->setCurrentProgram(factory); // the list's last, chosen in the host while a factory sound plays
        expectEquals(synth->getPatchName(), juce::String("Supersaw"), "nothing loaded");
        expect(synth->tellHostOfProgram() && host.programs == told + 1, "the host told its field is Supersaw still");
        expectEquals(synth->getCurrentProgram(), factoryNamed("Supersaw"));
        synth->removeListener(&host);
    }
};

static HostPresetFieldTests hostPresetFieldTests;

// K15 (0.9.6, WP21): a Sample slot whose own file is not there reads "Missing" on its card, in NO AUDIO's red where it
// sits, the path and "(file missing)" on the hint line; the glass's block the same; read_screen says both.
class MissingFileMarkTests final : public juce::UnitTest
{
public:
    MissingFileMarkTests() : juce::UnitTest("Keeping (0.9.6): a missing sample file reads Missing on its card and the glass (K15)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A file not there: \"Missing\" in the red, its path and \"(file missing)\" on the hint line; put back, its name again");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        namespace pv3 = coolsynth::parameters::v3;
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(
                pv3::typeParameterId({ pv3::Part::a, pv3::SlotKind::generator, 1 }))))
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
        const juce::String nameText = "CoolSynth K15 test/gone.wav";
        const auto path = coolsynth::synth::v3::UserLibrary::instance().folder().getChildFile(nameText);
        path.getParentDirectory().deleteRecursively();
        synth->setUserFile(0, 1, nameText);
        expectEquals(synth->missingUserFile(0, 1), path.getFullPathName(), "the processor names the path");
        synth->followMissingFiles(true); // the processor's once-a-second look, as its timer makes it
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view shown, not toggled
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();

        auto& map = panel->board().map();
        juce::Component* chooser = nullptr;
        juce::String said;
        for (const auto& e : map.all())
            if (e.name.startsWith("card.A.G1.knob.") && e.valueText && e.valueText().startsWith("a file's list, Sample"))
            {
                chooser = e.component;
                said = e.valueText();
            }
        expect(chooser != nullptr, "A G1's Sample place on its card");
        if (chooser == nullptr)
            return;
        expect(said.contains("Sample = Missing, " + path.getFullPathName() + " (file missing)"), "read_screen: " + said);
        expect(chooser->getHelpText().startsWith(path.getFullPathName() + " (file missing)"), "the hint line: " + chooser->getHelpText());
        const auto& c = panel->board().skin().colours;
        for (int look = 0; look < 2; ++look)
        {
            panel->board().setSkin(look, true);
            const auto& lookColours = panel->board().skin().colours;
            const float onPlate = coolsynth::kit::contrastRatio(lookColours.alarm, lookColours.plate);
            logMessage(juce::String(look == 0 ? "Graphite" : "Silver") + ": Missing's red on the card's plate " + juce::String(onPlate, 2) + " to 1");
            expect(onPlate >= 4.5f, juce::String(onPlate, 2));
        }
        panel->board().setSkin(0, true);

        // 0.10.0 (WP29): the chain's chip in place of the glass's block, its second line "! Missing" on its well
        auto* glass = map.find("chain.A.G1");
        expect(glass != nullptr && glass->getHelpText().contains(path.getFullPathName() + " (file missing)"), glass != nullptr ? glass->getHelpText() : juce::String("no chip"));
        const auto glassSaid = map.describe().fromFirstOccurrenceOf("chain.A.G1: ", false, false).upToFirstOccurrenceOf("\n", false, false);
        // 0.25.0 (D604): the designer's chip marks it with a red dot at its top right, no word on it
        expect(glassSaid.contains("a red dot at its top right, " + path.getFullPathName() + " (file missing)"), "chain.A.G1: " + glassSaid);
        const float onGlass = coolsynth::kit::contrastRatio(c.alarmOnDark, c.well);
        logMessage("Missing's red on the chip's well: " + juce::String(onGlass, 2) + " to 1; chain.A.G1 says " + glassSaid);
        expect(onGlass >= 4.5f, juce::String(onGlass, 2));
        expect(panel->describeForMcp().contains("(a red dot, " + path.getFullPathName() + " (file missing))"), "read_screen's chain line");
        shootBothLooks(*panel, "k15-missing");

        // put back: its name again
        path.getParentDirectory().createDirectory();
        juce::AudioBuffer<float> one(1, 4410);
        one.clear();
        if (auto out = path.createOutputStream())
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream(out.release());
            auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(16));
            if (writer != nullptr)
                (void) writer->writeFromAudioSampleBuffer(one, 0, one.getNumSamples());
        }
        expect(synth->missingUserFile(0, 1).isEmpty(), "found: nothing missing");
        synth->followMissingFiles(true); // the processor's once-a-second look, now
        panel->frameNow();
        expect(! panel->describeForMcp().contains("(file missing)"), "the glass follows");
        for (const auto& e : map.all())
            if (e.component == chooser && e.valueText)
                expect(! e.valueText().contains("Missing") && e.valueText().contains("Sample = gone"), e.valueText());
        path.getParentDirectory().deleteRecursively();
        synth->setUserFile(0, 1, {});
        editor.reset();
        synth.reset();
    }
};

static MissingFileMarkTests missingFileMarkTests;

/** 0.9.6, TODO 57 and 45: a sound the list's cursor loads says its notice; the SVF's screen draws its own low-pass and
    its Character. */
class CursorNoticeAndSvfScreenTests final : public juce::UnitTest
{
public:
    CursorNoticeAndSvfScreenTests() : juce::UnitTest("Keeping (0.9.6): a cursor load's notice said, the SVF's own screen (TODO 57, 45)", "CoolSynth") {}

    void runTest() override
    {
        namespace focus = coolsynth::panel::focus;
        namespace screens = coolsynth::panel::screens;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Supersaw loaded from its focused row in the list: \"uses both layers\" said, not only shown");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();
        {
            // 0.25.0 (D604): the sound list is the name's popup, open for its rows
            if (! board.soundListOpen())
                board.openBrowser();
            model.setSearch("Supersaw");
            panel->frameNow();
            juce::Component* row = nullptr;
            for (const auto& r : board.regions())
                if (r.name == "Sound list")
                    for (auto* c : r.controls)
                        if (c != nullptr && c->getTitle() == "Supersaw")
                            row = c;
            expect(row != nullptr, "Supersaw's row");
            if (row != nullptr)
            {
                focus::moveTo(*row, focus::How::keys);
                panel->frameNow();
                model.loadSoundInto(factoryNamed("Supersaw"), 0);
                panel->frameNow();
                bool said = false;
                for (const auto& line : board.announcer().lines())
                    said = said || line.text.contains("uses both layers");
                expect(said, "said: " + (board.announcer().lines().empty() ? juce::String() : board.announcer().lines().back().text));
                expect(board.hintLine().says().contains("uses both layers"), "and shown: " + board.hintLine().says());
                focus::moveTo(*panel, focus::How::mouse);
            }
            model.setSearch({});
            (void) board.closeSoundList();
            panel->frameNow();
        }

        beginTest("The SVF's low-pass its own 12 dB slope, not the ladder's LP24; a SID Character moves its screen");
        {
            const auto yAt = [](const juce::Path& p, float x)
            {
                float best = 1.0e9f, y = 0.0f;
                for (juce::Path::Iterator i(p); i.next();)
                {
                    using It = juce::Path::Iterator;
                    const auto end = i.elementType == It::cubicTo ? juce::Point<float>(i.x3, i.y3)
                                   : i.elementType == It::quadraticTo ? juce::Point<float>(i.x2, i.y2) : juce::Point<float>(i.x1, i.y1);
                    if (i.elementType != It::closePath)
                        if (const float d = std::abs(end.x - x); d < best)
                        {
                            best = d;
                            y = end.y;
                        }
                }
                return y;
            };
            const float place = 0.6f, r = 0.1f;
            const auto svf = screens::filter("LP", place, r, 0.0f, false), ladder = screens::filter("LP", place, r, 0.0f, true);
            // past the corner: 12 dB an octave against 24, the SVF's line higher (less far down)
            // the corner where the screens put a cutoff (cornerOf); both are their real responses since 0.9.7 (WP23)
            const float corner = 34.0f + (place - screens::example::svfCutoff) * 33.0f / (screens::example::ladderCutoff - screens::example::svfCutoff);
            logMessage("10 units past the corner (two octaves): SVF y " + juce::String(yAt(svf, corner + 10.0f), 1) + ", ladder y " + juce::String(yAt(ladder, corner + 10.0f), 1));
            expect(yAt(svf, corner + 10.0f) < yAt(ladder, corner + 10.0f) - 5.0f, "the SVF falls slower");
            const auto clean = screens::filter("LP", 1.0f, r, 0.0f, false, 0, 0.5f);
            const auto sid8580 = screens::filter("LP", 1.0f, r, 0.0f, false, 2, 0.5f);
            const auto sid6581 = screens::filter("LP", 0.5f, 0.6f, 0.0f, false, 1, 0.5f);
            expect(! (clean == sid8580), "the 8580 holds its cutoff under 12.5 kHz: its picture differs at the top");
            expect(! (screens::filter("LP", 0.5f, 0.6f, 0.0f, false, 0, 0.5f) == sid6581), "the 6581's curve and steps");
            expect(yAt(sid8580, 69.0f) > yAt(clean, 69.0f), "the 8580 darker at the top"); // x 69: 16 kHz, under half the rate (both are 0 there, 0.9.7)

            // the card's screen reads them: P1 an SVF at SID 8580, its cutoff at the top
            auto& rack = board.rack();
            if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view shown, not toggled
                (void) panel->clickForMcp("lid");
            (void) panel->clickForMcp("tab.layerA");
            const auto p1 = model.slotsOf(1, 0)[0]; // a copy: slotsOf gives a new list
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(p1.typeId)))
                model.setSlotType(0, 1, 0, choice->choices.indexOf("SVF"));
            panel->frameNow();
            const auto prefix = p1.typeId.upToLastOccurrenceOf(".", false, false);
            auto* cutoff = synth->getValueTreeState().getParameter(prefix + ".p1");
            auto* character = synth->getValueTreeState().getParameter(prefix + ".p7");
            expect(cutoff != nullptr && character != nullptr, prefix);
            if (cutoff != nullptr && character != nullptr)
            {
                cutoff->setValueNotifyingHost(1.0f);
                character->setValueNotifyingHost(1.0f); // SID 8580
                if (auto* mode = synth->getValueTreeState().getParameter(prefix + ".p5"))
                    mode->setValueNotifyingHost(0.0f); // LP (the Ladder's mode carried over reads HP here)
                panel->frameNow();
                panel->frameNow();
                const auto shown = rack.screenOf(1, 0).line;
                logMessage("P1 " + rack.viewOf(1, 0).typeName + ", character " + character->getCurrentValueAsText() + ", cutoff "
                           + cutoff->getCurrentValueAsText() + "; y at 16 kHz: shown " + juce::String(yAt(shown, 69.0f), 1) + ", clean "
                           + juce::String(yAt(clean, 69.0f), 1) + ", 8580 " + juce::String(yAt(sid8580, 69.0f), 1));
                expect(! (shown == screens::filter("LP", 1.0f, 0.1f, 0.0f, false, 0, 0.5f)), "not the clean SVF's picture");
                expect(yAt(shown, 69.0f) > yAt(clean, 69.0f), "the card's screen darker at the top, as the 8580");
            }
        }
        editor.reset();
    }
};

static CursorNoticeAndSvfScreenTests cursorNoticeAndSvfScreenTests;

/** 0.9.6, TODO 45 and D381's open part: a Wavetable card playing the user's own table draws its frame, and a Sample
    card the outline of the user's own recording, read on the screens' worker, not the factory's picture. */
class UserFileScreensTests final : public juce::UnitTest
{
public:
    UserFileScreensTests() : juce::UnitTest("Keeping (0.9.6): a user's own table and recording on the card's screen (TODO 45)", "CoolSynth") {}

    void runTest() override
    {
        namespace screens = coolsynth::panel::screens;
        namespace pv3 = coolsynth::parameters::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A Wavetable card with the user's own table draws its frame, not the factory's");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& rack = panel->board().rack();
        const auto folder = coolsynth::synth::v3::UserLibrary::instance().folder().getChildFile("CoolSynth screens test");
        (void) folder.deleteRecursively();
        (void) folder.createDirectory();
        const auto write = [](const juce::File& file, const juce::AudioBuffer<float>& audio)
        {
            if (auto out = file.createOutputStream())
            {
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::OutputStream> stream(out.release());
                auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(24));
                if (writer != nullptr)
                    (void) writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
            }
        };
        // a table of two square cycles of 2048, and a recording that decays
        juce::AudioBuffer<float> table(1, 4096), hit(1, 44100);
        for (int i = 0; i < 4096; ++i)
            table.setSample(0, i, (i % 2048) < 1024 ? 0.8f : -0.8f);
        for (int i = 0; i < 44100; ++i)
            hit.setSample(0, i, std::sin(0.05f * static_cast<float>(i)) * std::exp(-static_cast<float>(i) / 4000.0f));
        write(folder.getChildFile("square.wav"), table);
        write(folder.getChildFile("hit.wav"), hit);
        const auto setType = [&synth](const juce::String& typeName)
        {
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(
                    pv3::typeParameterId({ pv3::Part::a, pv3::SlotKind::generator, 1 }))))
                type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf(typeName))));
        };
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view shown, not toggled
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");

        {
            setType("Wavetable");
            panel->frameNow();
            const auto factory = rack.screenOf(0, 0).line;
            synth->setUserFile(0, 1, "CoolSynth screens test/square.wav");
            panel->frameNow();
            expect(screens::waitForReads(10000), "read within 10 s");
            panel->frameNow();
            const auto shown = rack.screenOf(0, 0);
            expect(shown.drawn && ! shown.still && ! shown.line.isEmpty(), "drawn");
            expect(! (shown.line == factory), "not the factory frame");
            // a square: its line stands at two levels only, apart from the edges
            const auto box = shown.line.getBounds();
            logMessage("the user's table on the screen: " + box.toString());
            expect(box.getHeight() > 20.0f, "a full swing");
        }

        beginTest("A Sample card with the user's own recording draws its outline");
        {
            synth->setUserFile(0, 1, {});
            setType("Sample");
            synth->setUserFile(0, 1, "CoolSynth screens test/hit.wav");
            panel->frameNow();
            expect(screens::waitForReads(10000), "read within 10 s");
            panel->frameNow();
            const auto shown = rack.screenOf(0, 0);
            expect(shown.drawn && ! shown.still && ! shown.line.isEmpty(), "its outline, not the page's picture");
            const auto read = screens::userFileRead("CoolSynth screens test/hit.wav");
            expect(read != nullptr && read->outline.size() == 24 && read->outline.front() > read->outline.back(), "the outline decays");
        }
        synth->setUserFile(0, 1, {});
        editor.reset();
        synth.reset();
        (void) folder.deleteRecursively();
    }
};

static UserFileScreensTests userFileScreensTests;
