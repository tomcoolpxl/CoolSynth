#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <cmath>
#include <memory>
#include <unordered_map>
#include <vector>

#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/OwnFiles.h"
#include "plugin/PanelEditor.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/UserFileLevel.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/KeysRow.h"
#include "presets/Ratings.h"
#include "synth/v3/UserLibrary.h"

#if JUCE_MSVC
 #define OWN_TEST_APART __declspec(noinline)
#else
 #define OWN_TEST_APART
#endif

/*
    0.26.0: your own recordings (D615, D616). A drop on a Sample or Grain card and Add files copy into your files (a test's
    own folders here, never Documents), a name in use gets "Name (2)", the older User folder is still read after My
    Samples, Tune and Files sit at the very end of the host's list, a new load turns Tune to Auto and finds the note, and
    a sound saved before them loads with Tune Off and Files Kit and plays as it did. No test opens Add files' window.
*/
namespace
{
    namespace pv3 = coolsynth::parameters::v3;
    namespace own = coolsynth::samples::own;
    using coolsynth::samples::Card;

    constexpr double kRate = 48000.0;

    void writeWav(const juce::File& file, const std::vector<double>& hz, double seconds = 1.0)
    {
        file.deleteFile();
        (void) file.getParentDirectory().createDirectory();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(kRate).withNumChannels(1).withBitsPerSample(24));
        const int n = static_cast<int>(seconds * kRate);
        juce::AudioBuffer<float> buffer(1, n);
        for (int i = 0; i < n; ++i)
        {
            double v = 0.0;
            for (const double f : hz)
                v += std::sin(2.0 * juce::MathConstants<double>::pi * f * i / kRate);
            buffer.setSample(0, i, static_cast<float>(0.3 * v / static_cast<double>(hz.size())));
        }
        writer->writeFromAudioSampleBuffer(buffer, 0, n);
    }

    pv3::SlotPath g(int layer, int slot) { return { layer == 0 ? pv3::Part::a : pv3::Part::b, pv3::SlotKind::generator, slot }; }

    void makeSample(SynthAudioProcessor& synth, int layer, int slot)
    {
        auto& state = synth.getValueTreeState();
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(pv3::typeParameterId(g(layer, slot)))))
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
        // the Sample's own defaults, as the panel's type list sets them
        const auto prefix = juce::String(layer == 0 ? "pA" : "pB") + ".g" + juce::String(slot) + ".p";
        for (int i = 1; i <= pv3::genericParameterCount; ++i)
            if (auto* generic = dynamic_cast<pv3::GenericSlotParameter*>(state.getParameter(prefix + juce::String(i))))
                generic->setValueNotifyingHost(generic->currentTypeDefault());
    }

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getCurrentValueAsText() : juce::String("(none)");
    }

    void stripNewSettings(juce::XmlElement& e)
    {
        for (auto* child = e.getFirstChildElement(); child != nullptr;)
        {
            auto* next = child->getNextElement();
            const auto id = child->getStringAttribute("id");
            if (id.endsWith(".tune") || id.endsWith(".files") || id.endsWith(".end")) // .end: 0.28.0's, not there either
                e.removeChildElement(child, true);
            else
                stripNewSettings(*child);
            child = next;
        }
        for (int i = e.getNumAttributes(); --i >= 0;)
            if (e.getAttributeName(i).endsWith("_note") || e.getAttributeName(i).endsWith("_noteBy"))
                e.removeAttribute(e.getAttributeName(i));
    }

    std::vector<float> render(SynthAudioProcessor& synth)
    {
        synth.setPlayConfigDetails(0, 2, kRate, 256);
        synth.prepareToPlay(kRate, 256);
        (void) synth.loadUserSoundsNow(5000);
        juce::AudioBuffer<float> out(std::max(2, synth.getTotalNumOutputChannels()), 256);
        std::vector<float> all;
        for (int b = 0; b < 60; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 1)
                midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.8f), 0);
            if (b == 40)
                midi.addEvent(juce::MidiMessage::noteOff(1, 57), 0);
            out.clear();
            synth.processBlock(out, midi);
            all.insert(all.end(), out.getReadPointer(0), out.getReadPointer(0) + 256);
        }
        return all;
    }
}

class OwnRecordingsTests final : public juce::UnitTest
{
public:
    OwnRecordingsTests() : juce::UnitTest("Own recordings (0.26.0): the drop, the copy, Tune and Files", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth own recordings test");
        (void) root.deleteRecursively();
        mine = root.getChildFile("My Samples");
        older = root.getChildFile("User");
        outside = root.getChildFile("Outside");
        (void) older.createDirectory();
        (void) outside.createDirectory();
        coolsynth::presets::Ratings::setFileForTesting(root.getChildFile("ratings.json"));
        coolsynth::synth::v3::UserLibrary::instance().setFolder(mine, older);
        coolsynth::samples::Leveller::forgetKeptForTesting();

        hostList();
        copying();
        olderFolder();
        tune();
        oldState();
        panel();

        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        coolsynth::presets::Ratings::setFileForTesting(juce::File());
        coolsynth::samples::Leveller::forgetKeptForTesting();
        (void) root.deleteRecursively();
    }

private:
    juce::File root, mine, older, outside;

    OWN_TEST_APART void hostList()
    {
        beginTest("Tune and Files: twelve settings at the end of 0.26.0's host list, Off and Kit");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto& params = synth->getParameters();
        const int n = params.size() - 8 - 6; // 0.27.0's eight envelope followers and 0.28.0's six End come after them
        expect(n > 13);
        int k = n - 12;
        for (const juce::String layer : { "A", "B" })
            for (int slot = 1; slot <= 3; ++slot)
                for (const juce::String what : { "Tune", "Files" })
                {
                    auto* p = dynamic_cast<juce::AudioParameterChoice*>(params[k++]);
                    expect(p != nullptr);
                    if (p == nullptr)
                        continue;
                    expectEquals(p->getName(64), layer + " Source " + juce::String(slot) + " " + what);
                    expectEquals(p->paramID, "p" + layer + ".g" + juce::String(slot) + "." + what.toLowerCase());
                    expectEquals(p->getCurrentValueAsText(), juce::String(what == "Tune" ? "Off" : "Kit"), "the sound it had");
                    if (what == "Files")
                        expect(p->choices == juce::StringArray { "Kit", "Keymap", "Round Robin", "Random" });
                }
        auto* before = dynamic_cast<juce::AudioProcessorParameterWithID*>(params[n - 13]);
        expect(before != nullptr && before->paramID == "soundOwnTempo", "Own Tempo, the last before them, keeps its place");
    }

    OWN_TEST_APART void copying()
    {
        beginTest("A drop copies into your files; the same file again is the one there, other contents get (2)");
        writeWav(outside.getChildFile("Voice.wav"), { 220.0 });
        auto t = own::take({ outside.getChildFile("Voice.wav").getFullPathName() }, Card::sample);
        expect(t.ok && ! t.folder);
        expectEquals(t.name, juce::String("Voice.wav"));
        expectEquals(t.said, juce::String());
        expect(mine.getChildFile("Voice.wav").hasIdenticalContentTo(outside.getChildFile("Voice.wav")));
        t = own::take({ outside.getChildFile("Voice.wav").getFullPathName() }, Card::sample);
        expectEquals(t.name, juce::String("Voice.wav"));
        expectEquals(t.said, juce::String("Already in your files"));
        writeWav(outside.getChildFile("Other").getChildFile("Voice.wav"), { 330.0 });
        t = own::take({ outside.getChildFile("Other").getChildFile("Voice.wav").getFullPathName() }, Card::sample);
        expectEquals(t.name, juce::String("Voice (2).wav"));
        expectEquals(t.said, juce::String("Saved as Voice (2).wav"));
        t = own::take({ mine.getChildFile("Voice.wav").getFullPathName() }, Card::sample);
        expectEquals(t.name, juce::String("Voice.wav"), "a file already in your files is not copied");
        expectEquals(mine.getNumberOfChildFiles(juce::File::findFiles), 2);

        beginTest("A folder, loose files made a folder, a Grain card's first file, wrong kinds");
        const auto choir = outside.getChildFile("Choir");
        writeWav(choir.getChildFile("Choir C3.wav"), { 130.81 });
        writeWav(choir.getChildFile("Choir E3.wav"), { 164.81 });
        (void) choir.getChildFile("notes.txt").replaceWithText("not a sound");
        t = own::take({ choir.getFullPathName() }, Card::sample);
        expect(t.ok && t.folder);
        expectEquals(t.name, juce::String("Choir"));
        expectEquals(mine.getChildFile("Choir").getNumberOfChildFiles(juce::File::findFiles), 2, "its sound files only");
        writeWav(outside.getChildFile("Kick.wav"), { 60.0 }, 0.3);
        writeWav(outside.getChildFile("Snare.wav"), { 200.0 }, 0.3);
        t = own::take({ outside.getChildFile("Kick.wav").getFullPathName(), outside.getChildFile("Snare.wav").getFullPathName() }, Card::sample);
        expect(t.ok && t.folder);
        expectEquals(t.name, juce::String("Kick"), "several loose files: a new folder named after the first");
        expectEquals(mine.getChildFile("Kick").getNumberOfChildFiles(juce::File::findFiles), 2);
        t = own::take({ choir.getFullPathName() }, Card::grain);
        expect(t.ok && ! t.folder);
        expectEquals(t.name, juce::String("Choir C3.wav"), "a Grain card takes the first file");
        t = own::take({ choir.getChildFile("notes.txt").getFullPathName() }, Card::sample);
        expect(! t.ok);
        expectEquals(t.said, juce::String("Not a sound file CoolSynth reads: WAV, AIFF or FLAC"));
        (void) outside.getChildFile("Bad.wav").replaceWithText("not audio at all");
        t = own::take({ outside.getChildFile("Bad.wav").getFullPathName() }, Card::sample);
        expect(! t.ok);
        expectEquals(t.said, juce::String("Cannot read Bad.wav"));
        expect(! mine.getChildFile("Bad.wav").exists(), "nothing copied");

        beginTest("The hint line's words while files hover");
        expectEquals(own::hoverWords({ outside.getChildFile("Voice.wav").getFullPathName() }, Card::sample, "A · Sample"),
                     juce::String("Drop to load Voice.wav into A · Sample"));
        expectEquals(own::hoverWords({ choir.getFullPathName() }, Card::sample, "A · Sample"),
                     juce::String("Drop to load the folder Choir, 2 files, into A · Sample"));
        expectEquals(own::hoverWords({ outside.getChildFile("Voice.wav").getFullPathName() }, std::nullopt, {}),
                     juce::String("A Sample or Grain card takes a file"));
        expectEquals(own::hoverWords({ choir.getChildFile("notes.txt").getFullPathName() }, Card::sample, "A · Sample"),
                     juce::String("Not a sound file CoolSynth reads: WAV, AIFF or FLAC"));

        beginTest("Add files copies by the same rules and loads nothing");
        writeWav(outside.getChildFile("New.wav"), { 440.0 });
        juce::String said;
        const auto added = own::add({ outside.getChildFile("New.wav").getFullPathName(), outside.getChildFile("Voice.wav").getFullPathName() }, said);
        expect(added == juce::StringArray { "New.wav", "Voice.wav" });
        expect(said.contains("Already in your files"), said);
        expect(mine.getChildFile("New.wav").existsAsFile());
    }

    OWN_TEST_APART void olderFolder()
    {
        beginTest("The older User folder is still read, after My Samples");
        writeWav(older.getChildFile("Old.wav"), { 110.0 });
        writeWav(older.getChildFile("Voice.wav"), { 550.0 });
        auto& library = coolsynth::synth::v3::UserLibrary::instance();
        expectEquals(library.fileFor("Old.wav").getFullPathName(), older.getChildFile("Old.wav").getFullPathName());
        expectEquals(library.fileFor("Voice.wav").getFullPathName(), mine.getChildFile("Voice.wav").getFullPathName(), "a name in both: My Samples'");
        int old = 0, voice = 0;
        for (const auto& c : coolsynth::samples::userFiles(Card::sample))
        {
            old += c.file == "Old.wav" ? 1 : 0;
            voice += c.file == "Voice.wav" ? 1 : 0;
        }
        expectEquals(old, 1, "listed");
        expectEquals(voice, 1, "listed once");
        expect(! older.getChildFile("Voice.wav").hasIdenticalContentTo(mine.getChildFile("Voice.wav")), "nothing moved or written there");
    }

    OWN_TEST_APART void tune()
    {
        beginTest("A new file turns Tune to Auto and finds its note; a name gives it when the sound has none");
        auto synth = std::make_unique<SynthAudioProcessor>();
        makeSample(*synth, 0, 1);
        synth->setUserFile(0, 1, "Voice.wav");
        synth->levelUserFilesNow();
        expectEquals(textOf(*synth, pv3::tuneParameterId(g(0, 1))), juce::String("Auto"));
        expectWithinAbsoluteError(synth->getUserFileNote(0, 1), 57.0, 0.05, "a 220 Hz sine is A3");
        expect(! synth->userFileNoteByName(0, 1));

        writeWav(mine.getChildFile("Pad Am C3.wav"), { 220.0, 261.63, 329.63 }, 2.0);
        synth->setUserFile(0, 1, "Pad Am C3.wav");
        synth->levelUserFilesNow();
        expectWithinAbsoluteError(synth->getUserFileNote(0, 1), 48.0, 0.001, "a chord: the note its name names, C3 (middle C is C4)");
        expect(synth->userFileNoteByName(0, 1));

        beginTest("A folder: Files Keymap when every file names a note, else Kit");
        synth->setUserFile(0, 1, "Choir");
        expectEquals(textOf(*synth, pv3::filesParameterId(g(0, 1))), juce::String("Keymap"));
        synth->setUserFile(0, 1, "Kick");
        expectEquals(textOf(*synth, pv3::filesParameterId(g(0, 1))), juce::String("Kit"));
    }

    OWN_TEST_APART void oldState()
    {
        beginTest("A sound saved before 0.26.0 loads with Tune Off and Files Kit and plays as it did");
        std::unique_ptr<juce::XmlElement> xml;
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setPlayConfigDetails(0, 2, kRate, 256);
            synth->prepareToPlay(kRate, 256);
            synth->setCurrentProgram(0);
            makeSample(*synth, 0, 1);
            synth->setUserFile(0, 1, "Voice.wav");
            synth->levelUserFilesNow();
            juce::MemoryBlock block;
            synth->getStateInformation(block);
            xml = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        }
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        stripNewSettings(*xml);
        xml->setAttribute("formatVersion", 26);
        juce::MemoryBlock oldBlock;
        juce::AudioProcessor::copyXmlToBinary(*xml, oldBlock);

        auto first = std::make_unique<SynthAudioProcessor>();
        first->setStateInformation(oldBlock.getData(), static_cast<int>(oldBlock.getSize()));
        expectEquals(first->getUserFile(0, 1), juce::String("Voice.wav"));
        expectEquals(textOf(*first, pv3::tuneParameterId(g(0, 1))), juce::String("Off"));
        expectEquals(textOf(*first, pv3::filesParameterId(g(0, 1))), juce::String("Kit"));
        expect(first->getUserFileNote(0, 1) < -1.5, "its note never measured");

        // Tune Off plays the file from its own root whatever note is known: the same samples as a twin given a note
        auto second = std::make_unique<SynthAudioProcessor>();
        second->setStateInformation(oldBlock.getData(), static_cast<int>(oldBlock.getSize()));
        second->setUserFileNote(0, 1, 50.0, false);
        const auto a = render(*first);
        const auto b = render(*second);
        float peak = 0.0f, most = 0.0f;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            peak = std::max(peak, std::abs(a[i]));
            most = std::max(most, std::abs(a[i] - b[i]));
        }
        logMessage("the old sound's peak: " + juce::String(juce::Decibels::gainToDecibels(peak), 1) + " dB, file '" + first->getUserFile(0, 1)
                   + "', status '" + first->getUserFileStatus(0, 1) + "'");
        expect(peak > 1.0e-4f, "it sounds");
        expectEquals(most, 0.0f, "bit for bit");
    }

    OWN_TEST_APART void panel()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        beginTest("A drop on a Sample card: copied, loaded, Tune Auto, one undo step");
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        makeSample(*synth, 0, 1);
        synth->setUserFile(0, 1, "Voice.wav");
        auto& view = synth->getViewState();
        view.lidOpen = true;
        panel->board().viewChanged();
        panel->frameNow();
        writeWav(outside.getChildFile("Take.wav"), { 196.0 });
        const auto said = panel->board().dropFilesOn(0, 1, { outside.getChildFile("Take.wav").getFullPathName() });
        expectEquals(said, juce::String("Loaded Take.wav into A G1"));
        expectEquals(synth->getUserFile(0, 1), juce::String("Take.wav"));
        expect(mine.getChildFile("Take.wav").existsAsFile());
        expectEquals(textOf(*synth, pv3::tuneParameterId(g(0, 1))), juce::String("Auto"));
        expect(synth->undo());
        expectEquals(synth->getUserFile(0, 1), juce::String("Voice.wav"), "undo puts the card back");
        expect(mine.getChildFile("Take.wav").existsAsFile(), "the copy stays in your files");

        beginTest("Files over the card: its outline lit and the hint's words; elsewhere none lit");
        auto& board = panel->board();
        auto* card = board.map().find("card.A.G1");
        expect(card != nullptr);
        if (card != nullptr)
        {
            const auto centre = board.getLocalArea(card, card->getLocalBounds()).getCentre();
            board.fileDragMove({ outside.getChildFile("Take.wav").getFullPathName() }, centre.x, centre.y);
            expect(! board.dropOutlineShown().isEmpty(), "lit");
            expect(board.hintLine().noticeNow().startsWith("Drop to load Take.wav into "), board.hintLine().noticeNow());
            board.fileDragMove({ outside.getChildFile("Take.wav").getFullPathName() }, 2, 2);
            expect(board.dropOutlineShown().isEmpty(), "outside the cards nothing lights");
            expectEquals(board.hintLine().noticeNow(), juce::String("A Sample or Grain card takes a file"));
            board.fileDragExit({});
        }

        beginTest("Your files: Add files under the list; a click on a file tries it, one undo step");
        auto& browser = board.browser();
        browser.showForCard(0, 1);
        browser.chooseFilter(3, "Your files");
        panel->frameNow();
        auto* add = board.map().find("browser.addFiles");
        expect(add != nullptr && add->isVisible(), "Add files shown (not clicked: it opens the system's window)");
        const auto names = browser.namesShown();
        const int at = names.indexOf("New");
        expect(at >= 0, names.joinIntoString(", "));
        if (at >= 0)
        {
            (void) panel->clickForMcp("browser.row." + juce::String(at + 1));
            expectEquals(synth->getUserFile(0, 1), juce::String("New.wav"));
            expect(synth->undo());
            expectEquals(synth->getUserFile(0, 1), juce::String("Voice.wav"));
        }
        const auto words = board.addFiles({ outside.getChildFile("Kick.wav").getFullPathName() });
        expect(words.contains("Kick.wav"), words);
        browser.hide();

        beginTest("MCP: drop_files loads as a drop does and says the note found, Tune and Files");
        {
            juce::Component* shown = editor.get();
            coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
            writeWav(outside.getChildFile("Hum.wav"), { 220.0 });
            auto* args = new juce::DynamicObject();
            args->setProperty("layer", "A");
            args->setProperty("slot", 1);
            args->setProperty("files", juce::Array<juce::var> { outside.getChildFile("Hum.wav").getFullPathName() });
            auto* params = new juce::DynamicObject();
            params->setProperty("name", "drop_files");
            params->setProperty("arguments", juce::var(args));
            auto* message = new juce::DynamicObject();
            message->setProperty("jsonrpc", "2.0");
            message->setProperty("id", 1);
            message->setProperty("method", "tools/call");
            message->setProperty("params", juce::var(params));
            const auto reply = server.handleMessage(juce::var(message));
            const auto text = reply["result"]["content"][0]["text"].toString();
            expect(text.contains("plays 'Hum.wav'") && text.contains("found A3") && text.contains("Tune Auto") && text.contains("Files Kit"), text);
            expect(mine.getChildFile("Hum.wav").existsAsFile());
        }
    }
};

static OwnRecordingsTests ownRecordingsTests;
