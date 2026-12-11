// Keeping (0.9.3, TODO 60 and the keeping paper's host preset field): a saved sound whose library instrument is not
// installed is greyed in My sounds, as a factory one is; a project's saved sound whose file is gone keeps the file's
// path, so the project finds it again when it comes back; after a saved sound loads, the host's preset field names it,
// not the last factory sound. Each test was run before its repair and seen failing. One UnitTest class each, the
// processors and editors on the heap.

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "synth/v3/SampleLibrary.h"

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

    /** The board in both looks, as panel-<name>.png and panel-<name>-silver.png beside the test program. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-silver")) + ".png");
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
            board.openBrowser();
            browser.chooseTab(coolsynth::panel::Browser::Tab::mine);
            panel->frameNow();
            const auto names = browser.namesShown();
            logMessage(names.joinIntoString(" | "));
            const auto valueOfRow = [&](const juce::String& name)
            {
                const int at = names.indexOf(name);
                const auto row = "browser.row." + juce::String(at + 1);
                for (const auto& e : board.map().all())
                    if (e.name == row)
                        return e.valueText ? e.valueText() : juce::String();
                return juce::String("(not in the map)");
            };
            expect(valueOfRow("My Steinway").contains("(greyed: Steinway Grand is not installed)"), valueOfRow("My Steinway"));
            expect(! valueOfRow("My Reese").contains("greyed"), valueOfRow("My Reese"));
            shootBothLooks(*panel, "mine-greyed");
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
