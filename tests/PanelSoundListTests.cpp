// The sound list's row menu and its small boxes, the top bar's "(edited)" and Revert (WP10 chunk 6; D389, D390, D402,
// D417, D425, D427, D430, D442): what marks a sound edited and what clears it; Revert giving back both layers as loaded,
// the list's Undo row taking it back; My Sounds' Rename, its "Name already in use" and Replace, Delete to the Bin and a
// Bin that fails; the list's cursor loading where it lands; layer B's own macros held when layer A reads 5 to 8, saved
// and read back, an older file without them as before; the menu's rows and which are dim; Escape, Enter and a click
// beside each box; the boxes' and Revert's lines. Group "Interface". The processor and the editor live on the heap (MSVC
// Debug frames); the saved sounds and the Bin are folders of the test's own.

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/SoundList.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/PatchState.h"
#include "synth/v3/Part.h"
#include "synth/v3/SampleLibrary.h"

#if JUCE_MSVC
 #define LIST_TEST_APART __declspec(noinline)
#else
 #define LIST_TEST_APART
#endif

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

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, 1, false);
    }

    const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
}

class PanelSoundListTests final : public juce::UnitTest
{
public:
    PanelSoundListTests() : juce::UnitTest("Panel: the sound list's menu and boxes, (edited) and Revert", "Interface") {}

    using MySounds = coolsynth::presets::MySounds;
    using Mode = coolsynth::panel::SmallBox::Mode;
    using FileResult = coolsynth::ui::InterfaceModel::FileResult;

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
        folder = temp.getChildFile("CoolSynth sound list test");
        bin = temp.getChildFile("CoolSynth sound list Bin");
        (void) folder.deleteRecursively();
        (void) bin.deleteRecursively();
        (void) bin.createDirectory();
        MySounds::setFolderForTesting(folder);
        MySounds::setBinForTesting([this](const juce::File& f) { return binWorks && f.moveFileTo(bin.getChildFile(f.getFileName())); });

        editedMarks();
        revert();
        files();
        cursor();
        keptMacros();
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel != nullptr)
            {
                // 0.25.0 (D604): the sound list is a popup under the sound's name (no lane beside a closed lid): opened
                if (! panel->board().soundListOpen())
                    panel->board().openBrowser();
                panel->frameNow();
                expect(panel->board().soundListOpen(), "the sound list's popup open");
                menuRows(*panel, *synth);
                boxKeys(*panel, *synth);
                aligned(*panel, *synth);
                revertShown(*panel, *synth);
            }
        }

        MySounds::setBinForTesting({});
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
        (void) bin.deleteRecursively();
    }

private:
    juce::File folder, bin;
    bool binWorks = true;

    juce::File inBin(const juce::String& sound) const { return bin.getChildFile(MySounds::fileFor(sound).getFileName()); }

    LIST_TEST_APART void editedMarks()
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("(edited): a layer's setting marks that layer, the rest the sound; the faders and the Boost nothing (D425)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        expect(! synth->isPatchDirty() && synth->editedParts() == 0u, "as loaded");
        for (const char* fader : { ids::volumeFx, ids::volumeMaster, ids::masterBoost })
        {
            gestured(*synth, fader, otherThan(valueOf(*synth, fader)));
            expect(! synth->isPatchDirty() && synth->editedParts() == 0u, juce::String(fader) + " marks nothing");
        }
        {
            // 0.34.0 (D664): a layer fader moves the layer's Layer Volume, the sound's own: it marks that layer
            const float before = valueOf(*synth, ids::layerVolumeB);
            gestured(*synth, ids::layerVolumeB, otherThan(before));
            expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedB), "fader B marks layer B");
            expect(synth->undo(), "an undo step");
            expect(! synth->isPatchDirty() && synth->editedParts() == 0u, "undone: as loaded");
        }
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA), "a knob of layer A");
        expect(synth->isPatchDirty());
        gestured(*synth, "pB.g1.p1", otherThan(valueOf(*synth, "pB.g1.p1")));
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA | SynthAudioProcessor::editedB), "and of layer B");
        const auto macro = coolsynth::parameters::v3::macroParameterId(1);
        gestured(*synth, macro, otherThan(valueOf(*synth, macro)));
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA | SynthAudioProcessor::editedB | SynthAudioProcessor::editedGlobal),
                     "a macro: the sound's own part");

        beginTest("(edited): an undo takes its mark back, to none at the sound as loaded");
        expect(synth->undo());
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA | SynthAudioProcessor::editedB), "the macro undone");
        expect(synth->undo());
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA), "layer B's knob undone");
        expect(synth->undo());
        expect(! synth->isPatchDirty() && synth->editedParts() == 0u, "layer A's knob undone: as loaded");

        beginTest("(edited): a file's choice marks its layer");
        synth->setUserFile(1, 1, "Loops/Test loop.wav");
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedB));
        synth->setUserFile(1, 1, {});

        beginTest("(edited): a load into one layer keeps the other's mark, Clear layer too; a whole load and a save clear it (D427)");
        synth->setCurrentProgram(presetIndex("Supersaw"));
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        gestured(*synth, "pB.g1.p1", otherThan(valueOf(*synth, "pB.g1.p1")));
        synth->loadSoundIntoLayer(presetIndex("Moog Bass"), 1);
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA), "layer B loaded: A's edit stays");
        expect(synth->isPatchDirty(), "still edited: " + synth->getPatchName());
        gestured(*synth, "pB.g1.p1", otherThan(valueOf(*synth, "pB.g1.p1")));
        synth->getInterfaceModel().clearLayer(1);
        expectEquals(static_cast<int>(synth->editedParts()), static_cast<int>(SynthAudioProcessor::editedA), "layer B cleared: A's edit stays");
        synth->setCurrentProgram(presetIndex("Supersaw"));
        expect(! synth->isPatchDirty() && synth->editedParts() == 0u, "a whole load");
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        expect(synth->saveMySound("Edited Save", false) == SynthAudioProcessor::SaveResult::saved);
        expect(! synth->isPatchDirty() && synth->editedParts() == 0u, "saved: as the file has it");
        (void) MySounds::fileFor("Edited Save").deleteFile();
    }

    LIST_TEST_APART void revert()
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("Revert (D430, D442): both layers back as loaded in one step, the faders as they are; the list's Undo row takes it back");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int keys = presetIndex("Cassette Keys"), bass = presetIndex("Moog Bass");
        expect(keys >= 0 && bass >= 0, "two sounds of one layer");
        synth->setCurrentProgram(keys);
        expect(! synth->revertToLoaded(), "as loaded: nothing to do");
        const float aLoaded = valueOf(*synth, "pA.g1.p1");
        gestured(*synth, "pA.g1.p1", otherThan(aLoaded));
        const float aEdited = valueOf(*synth, "pA.g1.p1");
        synth->loadSoundIntoLayer(bass, 1); // into B while A kept its edit
        const float bLoaded = valueOf(*synth, "pB.g1.p1");
        gestured(*synth, "pB.g1.p1", otherThan(bLoaded));
        const float bEdited = valueOf(*synth, "pB.g1.p1");
        gestured(*synth, ids::volumeFx, 0.3f);
        const float fader = valueOf(*synth, ids::volumeFx);
        const float layerVolumeLoaded = valueOf(*synth, ids::layerVolumeA);
        gestured(*synth, ids::layerVolumeA, otherThan(layerVolumeLoaded));
        expect(synth->isPatchDirty());
        expect(synth->revertToLoaded());
        expect(! synth->isPatchDirty() && synth->editedParts() == 0u, "as loaded");
        expectWithinAbsoluteError(valueOf(*synth, "pA.g1.p1"), aLoaded, 1.0e-4f, "layer A as Cassette Keys loaded");
        expectWithinAbsoluteError(valueOf(*synth, "pB.g1.p1"), bLoaded, 1.0e-4f, "layer B as Moog Bass loaded");
        expectWithinAbsoluteError(valueOf(*synth, ids::volumeFx), fader, 1.0e-4f, "the FX fader where the player has it");
        expectWithinAbsoluteError(valueOf(*synth, ids::layerVolumeA), layerVolumeLoaded, 1.0e-4f, "Layer Volume, the sound's own, as loaded (0.34.0)");
        expectEquals(synth->layerSound(0).name, juce::String("Cassette Keys"));
        expectEquals(synth->layerSound(1).name, juce::String("Moog Bass"));
        expect(synth->hasEditRecall(), "the edit kept for the list's Undo row");

        if (model.inCategory())
            model.browserBack();
        const auto rows = model.browserList().rows;
        expect(rows[0].startsWith("Undo: back to "), rows[0]);
        model.clickBrowserRow(0);
        expect(synth->isPatchDirty(), "the edit back");
        expectWithinAbsoluteError(valueOf(*synth, "pA.g1.p1"), aEdited, 1.0e-4f, "layer A's edit");
        expectWithinAbsoluteError(valueOf(*synth, "pB.g1.p1"), bEdited, 1.0e-4f, "layer B's edit");

        beginTest("Revert: one undo takes it back; a file it came from gone, it still goes back, from the snapshot taken at the load (WP14)");
        expect(synth->revertToLoaded());
        expect(synth->undo(), "Revert's one step");
        expectWithinAbsoluteError(valueOf(*synth, "pA.g1.p1"), aEdited, 1.0e-4f);
        expectWithinAbsoluteError(valueOf(*synth, "pB.g1.p1"), bEdited, 1.0e-4f);
        synth->setCurrentProgram(keys);
        expect(synth->saveMySound("Revert Gone", false) == SynthAudioProcessor::SaveResult::saved);
        const float saved = valueOf(*synth, "pA.g1.p1");
        gestured(*synth, "pA.g1.p1", otherThan(saved));
        expect(MySounds::fileFor("Revert Gone").deleteFile());
        expect(synth->revertToLoaded(), "its file is gone: Revert goes back all the same");
        expect(! synth->isPatchDirty());
        expectWithinAbsoluteError(valueOf(*synth, "pA.g1.p1"), saved, 1.0e-4f, "as saved");
        expectEquals(synth->getPatchName(), juce::String("Revert Gone"));
    }

    LIST_TEST_APART void files()
    {
        beginTest("My Sounds' Rename (D417, D427): the file and the name inside it; what plays follows; a name in use asks first");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        expect(synth->saveMySound("Lead One", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth->saveMySound("Lead Two", false) == SynthAudioProcessor::SaveResult::saved);
        const auto nameInside = [](const juce::File& f) { const auto x = juce::parseXML(f); return x != nullptr ? x->getStringAttribute("name") : juce::String(); };
        expect(synth->renameMySound(MySounds::fileFor("Lead One"), "Lead Three", false) == SynthAudioProcessor::SaveResult::saved);
        expect(MySounds::fileFor("Lead Three").existsAsFile() && ! MySounds::fileFor("Lead One").existsAsFile(), "the file renamed");
        expectEquals(nameInside(MySounds::fileFor("Lead Three")), juce::String("Lead Three"), "the name inside it");
        expect(synth->renameMySound(MySounds::fileFor("Lead Two"), "Lead Four", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth->playingMySound() == MySounds::fileFor("Lead Four"), "what plays follows its file");
        expectEquals(synth->getPatchName(), juce::String("Lead Four"));
        expect(synth->renameMySound(MySounds::fileFor("Lead Three"), "Lead Four", false) == SynthAudioProcessor::SaveResult::exists, "a name in use");
        expect(MySounds::fileFor("Lead Three").existsAsFile() && MySounds::fileFor("Lead Four").existsAsFile(), "both kept");

        model.setSearch("Lead T");
        auto soundOf = [&](const juce::String& what) { return model.browserRowSound(model.browserList().rows.indexOf(what)); };
        const int three = soundOf("Lead Three");
        expect(three >= 0, model.browserList().rows.joinIntoString(", "));
        expect(model.nameTakenFor(three, "Lead Four"), "Name already in use");
        expect(! model.nameTakenFor(three, "Lead Three") && ! model.nameTakenFor(three, "lead three"), "its own name, in any case, is not");
        expect(! model.nameTakenFor(three, "Lead Five"));
        expect(model.renameSound(three, "Lead Four", false) == FileResult::taken);

        beginTest("Replace: the old one to the Bin, never deleted (D425); a change of case alone renames");
        expect(synth->renameMySound(MySounds::fileFor("Lead Three"), "Lead Four", true) == SynthAudioProcessor::SaveResult::saved);
        expect(inBin("Lead Four").existsAsFile(), "the old Lead Four in the Bin");
        expectEquals(nameInside(MySounds::fileFor("Lead Four")), juce::String("Lead Four"), "the renamed one under its name");
        expect(! MySounds::fileFor("Lead Three").existsAsFile());
        expect(synth->renameMySound(MySounds::fileFor("Lead Four"), "lead four", false) == SynthAudioProcessor::SaveResult::saved, "a change of case");
        bool cased = false;
        for (const auto& f : MySounds::list())
            cased = cased || f.getFileNameWithoutExtension() == "lead four";
        expect(cased, "the file's name in its new case");

        beginTest("Delete (D425): to the Bin; a Bin that fails keeps the file, the hint line says so");
        expect(synth->saveMySound("Gone Soon", false) == SynthAudioProcessor::SaveResult::saved);
        model.setSearch("Gone");
        const int gone = soundOf("Gone Soon");
        expect(gone >= 0, model.browserList().rows.joinIntoString(", "));
        binWorks = false;
        expect(! model.deleteSound(gone), "the Bin failed");
        expect(MySounds::fileFor("Gone Soon").existsAsFile(), "the file stays");
       #if JUCE_MAC
        expectEquals(model.noticeText(), juce::String("Could not move \"Gone Soon\" to the Trash."));
       #else
        expectEquals(model.noticeText(), juce::String("Could not move \"Gone Soon\" to the Recycle Bin."));
       #endif
        binWorks = true;
        expect(model.deleteSound(gone));
        expect(! MySounds::fileFor("Gone Soon").existsAsFile() && inBin("Gone Soon").existsAsFile(), "in the Bin");
        expect(! model.browserList().rows.contains("Gone Soon"), "the list follows");
        model.setSearch({});
        for (const auto& f : MySounds::list())
            (void) f.deleteFile();
    }

    LIST_TEST_APART void cursor()
    {
        beginTest("The list's cursor loads the sound it lands on (D389); on \"Back\" and above the rooms it only moves");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int saw = presetIndex("Supersaw");
        synth->setCurrentProgram(saw);
        if (model.inCategory())
            model.browserBack();
        const int room = model.browserList().rows.indexOf(coolsynth::presets::getFactoryPreset(saw).category);
        expect(room >= 0, "Supersaw's room");
        model.clickBrowserRow(room);
        expect(model.inCategory(), "in the room");
        const auto under = [&] { const auto l = model.browserList(); return l.rows[l.cursor]; };
        const auto plays = [&] { return synth->layerSound(0).name; }; // the list loads the whole sound (WP14): layer A
        model.cursorBrowser(1);
        expectEquals(plays(), under(), "the row under the cursor plays");
        model.cursorBrowser(1);
        expectEquals(plays(), under(), "and the next");
        const auto playing = plays();
        model.cursorBrowser(-10000);
        expectEquals(model.browserList().cursor, 0, "on \"Back\"");
        expectEquals(plays(), playing, "nothing loaded");
        model.browserBack();
        model.cursorBrowser(1);
        expectEquals(plays(), playing, "above the rooms: nothing loaded");
    }

    LIST_TEST_APART void keptMacros()
    {
        namespace sv3 = coolsynth::synth::v3;
        namespace pv = coolsynth::parameters::v3;
        beginTest("D390: layer A reading macros 5 to 8, a sound into B keeps knobs 1 to 8 A's, B holds its own four; WP11's notice");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int keys = presetIndex("Cassette Keys"), bass = presetIndex("Moog Bass");
        synth->setCurrentProgram(keys);
        model.loadSoundInto(bass, 1);
        expect(! synth->lastLoadKeptMacros() && std::isnan(synth->heldMacro(1, 0)), "layer A reads 1 to 4: B's macros move to 5 to 8 as before");
        expect(! model.noticeText().contains("macros stay"), model.noticeText());

        synth->setCurrentProgram(keys);
        expect(synth->getModRoutings().add(0, static_cast<int>(sv3::macroSource(4)), "pA.g1.p1", 0.3f) >= 0, "layer A reads macro 5");
        gestured(*synth, pv::macroParameterId(5), 0.6f);
        gestured(*synth, pv::macroParameterId(1), 0.4f);
        const float five = valueOf(*synth, pv::macroParameterId(5)), one = valueOf(*synth, pv::macroParameterId(1));
        model.loadSoundInto(bass, 1);
        expect(synth->lastLoadKeptMacros(), "kept");
        expect(! std::isnan(synth->heldMacro(1, 0)), "B holds its macro 1");
        expectWithinAbsoluteError(valueOf(*synth, pv::macroParameterId(5)), five, 1.0e-4f, "knob 5 stays layer A's");
        expectWithinAbsoluteError(valueOf(*synth, pv::macroParameterId(1)), one, 1.0e-4f, "knob 1 stays layer A's");
        expectEquals(model.noticeText(), juce::String("Moog Bass's macros stay at default: Cassette Keys uses macros 5 to 8."));

        beginTest("D390: B's held macros saved with the sound as an optional attribute, read back; a file without it loads as before");
        expect(synth->saveMySound("Held B", false) == SynthAudioProcessor::SaveResult::saved);
        const auto file = MySounds::fileFor("Held B");
        auto xml = juce::parseXML(file);
        expect(xml != nullptr && xml->hasAttribute("heldMacrosB"), "the attribute in the file");
        synth->setCurrentProgram(keys);
        expect(std::isnan(synth->heldMacro(1, 0)), "a load clears it");
        expect(synth->loadMySound(file));
        expect(! std::isnan(synth->heldMacro(1, 0)), "read back");
        if (xml != nullptr)
        {
            xml->removeAttribute("heldMacrosB");
            expect(coolsynth::presets::writePatchFile(file, *xml).succeeded(), "an older file");
            expect(synth->loadMySound(file), "loads");
            expect(std::isnan(synth->heldMacro(1, 0)), "nothing held: as before");
        }
        (void) file.deleteFile();

        beginTest("D390: one undo takes the load back, B's held macros with it");
        synth->setCurrentProgram(keys);
        expect(synth->getModRoutings().add(0, static_cast<int>(sv3::macroSource(4)), "pA.g1.p1", 0.3f) >= 0);
        model.loadSoundInto(bass, 1);
        expect(! std::isnan(synth->heldMacro(1, 0)));
        expect(synth->undo());
        expect(std::isnan(synth->heldMacro(1, 0)), "nothing held");
    }

    /** Opens the room a factory sound is in, in the panel's list. */
    void openRoomOf(PanelEditor& panel, coolsynth::ui::InterfaceModel& model, int sound)
    {
        if (model.inCategory())
            model.browserBack();
        const int room = model.browserList().rows.indexOf(coolsynth::presets::getFactoryPreset(sound).category);
        expect(room >= 0, "the room of " + coolsynth::presets::getFactoryPreset(sound).name);
        model.clickBrowserRow(room);
        panel.frameNow();
    }

    LIST_TEST_APART void menuRows(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The row menu (D402, D415): a right-click on a sound's row opens it, 16 after the name, its top on the row's middle");
        auto& model = synth.getInterfaceModel();
        auto& board = panel.board();
        auto& menu = board.menu();
        const int saw = presetIndex("Supersaw");
        openRoomOf(panel, model, saw);
        const int at = model.browserList().rows.indexOf("Supersaw");
        expect(at > 0);
        auto* row = board.map().find("row." + juce::String(at + 1));
        expect(row != nullptr, "the row");
        if (row == nullptr)
            return;
        expectEquals(row->getHelpText(), "Supersaw" + dot + "click: load" + dot + "right-click: menu", "WP11's hint");
        row->mouseDown(mouseAt(*row, { 20.0f, 10.0f }, juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier)));
        expect(menu.showing(), "open");
        expectEquals(menu.spec().head, juce::String("Supersaw"), "the sound's name as its head");
        juce::StringArray texts;
        for (const auto& r : menu.rows())
            texts.add(r.text + (r.enabled ? "" : " (dim)"));
        const bool both = SynthAudioProcessor::isCombination(saw);
        const juce::String loads = both ? "Load into layer A (dim)|Load into layer B (dim)" : "Load into layer A|Load into layer B";
        expectEquals(texts.joinIntoString("|"), loads + "|Rename" + dots + " (dim)|Delete" + dots + " (dim)|Show in folder (dim)|Back",
                     "a factory sound: Rename, Delete and Show in folder dim");
        if (row->isVisible())
        {
            const auto rowAt = board.getLocalPoint(row, juce::Point<int>());
            const float nameEnd = 12.0f + 7.0f + 10.0f + coolsynth::panel::widthOf(coolsynth::panel::type::item(), "Supersaw");
            const auto plate = menu.plateArea();
            // its top on the row's middle, or its foot there where the board has no room 8 above its own foot
            // (questions-7.html?q=6's placeMenu); the list sits low, so this one opens upward
            const float middle = std::round(static_cast<float>(rowAt.y) + static_cast<float>(row->getHeight()) * 0.5f);
            const bool upward = middle + plate.getHeight() > static_cast<float>(board.getHeight()) - 8.0f;
            logMessage("the row menu: the row's middle " + juce::String(middle, 1) + ", the plate " + plate.toString() + (upward ? ", upward" : ", downward"));
            expectWithinAbsoluteError(upward ? plate.getBottom() : plate.getY(), middle, 1.0f, upward ? "its foot on the row's middle" : "its top on the row's middle");
            expectWithinAbsoluteError(plate.getX(), std::round(static_cast<float>(rowAt.x) + nameEnd + 16.0f), 1.0f, "16 after the name");
        }
        menu.close();

        beginTest("The row menu: a sound of both layers has its two loads dim; Back goes up one level");
        int whole = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && whole < 0; ++i)
            if (SynthAudioProcessor::isCombination(i))
                whole = i;
        if (whole >= 0)
        {
            openRoomOf(panel, model, whole);
            const auto what = coolsynth::presets::getFactoryPreset(whole).name;
            const int wholeAt = model.browserList().rows.indexOf(what);
            expect(panel.clickForMcp("list.row." + juce::String(wholeAt + 1) + ".menu").startsWith("Clicked"));
            expect(menu.showing());
            for (const auto& r : menu.rows())
                if (r.text.startsWith("Load into"))
                    expect(! r.enabled, r.text + " dim for " + what);
            expect(panel.clickForMcp("list.row." + juce::String(wholeAt + 1) + ".menu.Back").startsWith("Clicked"));
            expect(! menu.showing() && ! model.inCategory(), "Back: the rooms");
        }
        else
            logMessage("no sound of both layers among the factory's");
    }

    /** Saves two sounds of one layer and lists them by a search: their rows' menu names. */
    void twoSaved(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        synth.setCurrentProgram(presetIndex("Supersaw"));
        synth.getInterfaceModel().clearLayer(1);
        expect(synth.saveMySound("Box One", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth.saveMySound("Box Two", false) == SynthAudioProcessor::SaveResult::saved);
        panel.typeSearch({});
        panel.typeSearch("Box");
        panel.frameNow();
    }

    juce::String openerOf(SynthAudioProcessor& synth, const juce::String& sound)
    {
        const int at = synth.getInterfaceModel().browserList().rows.indexOf(sound);
        expect(at > 0, sound + " listed");
        return "list.row." + juce::String(at + 1) + ".menu";
    }

    /** The row menu opened on `sound` and `row` picked, through the map's names. */
    void pick(PanelEditor& panel, SynthAudioProcessor& synth, const juce::String& sound, const juce::String& row)
    {
        const auto opener = openerOf(synth, sound);
        expect(panel.clickForMcp(opener).startsWith("Clicked"), opener);
        expect(panel.clickForMcp(opener + "." + row).startsWith("Clicked"), opener + "." + row);
        panel.frameNow();
    }

    LIST_TEST_APART void boxKeys(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The small boxes (D425): Escape cancels, Enter takes the main action, a click beside cancels the Delete box alone");
        auto& model = synth.getInterfaceModel();
        auto& box = panel.board().smallBox();
        twoSaved(panel, synth);
        const auto key = [&](int code) { return static_cast<juce::Component&>(panel).keyPressed(juce::KeyPress(code)); };

        pick(panel, synth, "Box One", "Rename" + dots);
        expect(box.showing() && box.mode() == Mode::rename, "Rename open");
        expectEquals(box.field().getHighlightedRegion().getLength(), juce::String("Box One").length(), "the name selected");
        expect(key(juce::KeyPress::escapeKey) && ! box.showing(), "Escape closes it");
        pick(panel, synth, "Box One", "Rename" + dots);
        expect(box.field().keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! box.showing(), "the field's own Escape");
        pick(panel, synth, "Box One", "Rename" + dots);
        box.mouseDown(mouseAt(box, { 2.0f, 2.0f }, {}));
        expect(box.showing(), "a click beside the Rename box: it holds typed text, it stays");
        box.field().setText({}, false);
        box.takeMainAction();
        expect(box.showing(), "an empty name: nothing to rename to, it stays");
        box.cancel();
        expect(! box.showing());
        expect(MySounds::fileFor("Box One").existsAsFile(), "nothing renamed");

        pick(panel, synth, "Box One", "Rename" + dots);
        expect(panel.clickForMcp("rename.field", std::nullopt, "Box Three").startsWith("Clicked"));
        expect(key(juce::KeyPress::returnKey) && ! box.showing(), "Enter renames");
        expect(MySounds::fileFor("Box Three").existsAsFile() && ! MySounds::fileFor("Box One").existsAsFile(), "renamed");
        expect(model.renameSound(model.browserRowSound(model.browserList().rows.indexOf("Box Three")), "Box One", false) == FileResult::done, "back");
        panel.frameNow();

        pick(panel, synth, "Box One", "Rename" + dots);
        expect(panel.clickForMcp("rename.field", std::nullopt, "Box Two").startsWith("Clicked"));
        expectEquals(box.warning(), juce::String("Name already in use"));
        expect(box.field().keyPressed(juce::KeyPress(juce::KeyPress::returnKey)) && box.mode() == Mode::replace, "the field's Enter: the Replace step");
        box.mouseDown(mouseAt(box, { 2.0f, 2.0f }, {}));
        expect(box.showing(), "a click beside the Replace step: it stays");
        expect(key(juce::KeyPress::escapeKey) && ! box.showing(), "Escape: nothing replaced");
        expect(MySounds::fileFor("Box One").existsAsFile() && MySounds::fileFor("Box Two").existsAsFile() && ! inBin("Box Two").existsAsFile());

        pick(panel, synth, "Box One", "Delete" + dots);
        expect(box.showing() && box.mode() == Mode::remove, "Delete open");
        box.mouseDown(mouseAt(box, { 2.0f, 2.0f }, {}));
        expect(! box.showing() && MySounds::fileFor("Box One").existsAsFile(), "a click beside the Delete box cancels it");
        pick(panel, synth, "Box One", "Delete" + dots);
        expect(key(juce::KeyPress::escapeKey) && ! box.showing() && MySounds::fileFor("Box One").existsAsFile(), "Escape cancels it");
        pick(panel, synth, "Box One", "Delete" + dots);
        expect(key(juce::KeyPress::returnKey) && ! box.showing(), "Enter deletes");
        expect(inBin("Box One").existsAsFile() && ! MySounds::fileFor("Box One").existsAsFile(), "to the Bin");
        expect(inBin("Box One").moveFileTo(MySounds::fileFor("Box One")), "out of the Bin");
        panel.typeSearch({});
        panel.typeSearch("Box");
        panel.frameNow();
    }

    LIST_TEST_APART void aligned(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Lines (D427): the Rename box's well and caps on one middle, the plate's padding, the box centred on the list");
        auto& board = panel.board();
        auto& map = board.map();
        auto& box = board.smallBox();
        const auto list = board.soundList().listOnBoard();
        pick(panel, synth, "Box One", "Rename" + dots);
        auto plate = box.plateArea();
        auto* field = &box.field();
        auto* main = map.find("rename.Rename");
        auto* cancel = map.find("rename.Cancel");
        expect(main != nullptr && cancel != nullptr);
        if (main == nullptr || cancel == nullptr)
            return;
        const auto fieldOn = board.getLocalArea(field->getParentComponent(), field->getBounds());
        const auto mainOn = board.getLocalArea(main->getParentComponent(), main->getBounds());
        const auto cancelOn = board.getLocalArea(cancel->getParentComponent(), cancel->getBounds());
        logMessage("Rename box: plate " + plate.toString() + ", well " + fieldOn.expanded(1).toString() + ", Rename " + mainOn.toString() + ", Cancel " + cancelOn.toString()
                   + ", the list " + list.toString());
        expectEquals(mainOn.getHeight(), 28, "the caps 28 high (WP41: the designer's control)");
        expectEquals(cancelOn.getHeight(), 28);
        expectEquals(fieldOn.getHeight() + 2, 28, "the well 28 high");
        expectEquals(fieldOn.getCentreY(), mainOn.getCentreY(), "the well and Rename on one middle");
        expectEquals(mainOn.getY(), cancelOn.getY(), "the caps on one line");
        expectWithinAbsoluteError(static_cast<float>(mainOn.getY()), plate.getY() + 11.0f, 0.5f, "1 edge and 10 above");
        expectWithinAbsoluteError(plate.getHeight(), 50.0f, 0.01f, "10 under: 1 + 10 + 28 + 10 + 1");
        expectEquals(mainOn.getX() - (fieldOn.getRight() + 1), 8, "8 after the well");
        expectEquals(cancelOn.getX() - mainOn.getRight(), 8, "8 between the caps");
        expectWithinAbsoluteError(plate.getRight() - static_cast<float>(cancelOn.getRight()), 13.0f, 0.5f, "12 and the edge after Cancel");
        expectWithinAbsoluteError(plate.getCentreX(), list.getCentreX(), 1.0f, "centred on the list");
        expectWithinAbsoluteError(plate.getCentreY(), list.getCentreY(), 1.0f);

        beginTest("Lines: \"Name already in use\" on the well's left line, 7 under it; the plate grows by its row");
        expect(panel.clickForMcp("rename.field", std::nullopt, "Box Two").startsWith("Clicked"));
        plate = box.plateArea();
        if (auto* warn = map.find("rename.Name already in use"))
        {
            const auto warnOn = board.getLocalArea(warn->getParentComponent(), warn->getBounds());
            const auto wellOn = board.getLocalArea(field->getParentComponent(), field->getBounds()).expanded(1);
            logMessage("Name already in use at " + warnOn.toString() + ", the plate " + plate.toString());
            expectEquals(warnOn.getX(), wellOn.getX(), "on the well's left line");
            expectWithinAbsoluteError(static_cast<float>(warnOn.getY()), static_cast<float>(wellOn.getBottom()) + 7.0f, 1.0f, "7 under the well");
            expectWithinAbsoluteError(plate.getHeight(), std::ceil(1.0f + 10.0f + 28.0f + 7.0f + 9.5f + 10.0f + 1.0f), 0.01f, "the row and its gap more");
        }
        else
            expect(false, "the warning's name");
        box.cancel();

        beginTest("Lines: the Delete box's name 16 before its caps (the drawing's margin and gap)");
        pick(panel, synth, "Box One", "Delete" + dots);
        plate = box.plateArea();
        if (auto* del = map.find("delete.Delete"))
        {
            const auto delOn = board.getLocalArea(del->getParentComponent(), del->getBounds());
            // WP41: Inter 12 SemiBold (SmallBox's bigFont; 0.25.0's screen::title is the dialogs' 14, D604)
            const float nameEnd = plate.getX() + 13.0f + coolsynth::panel::widthOf(coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 12.0f), "Box One");
            logMessage("Delete box: plate " + plate.toString() + ", Delete " + delOn.toString() + ", the name ending at " + juce::String(nameEnd, 1));
            expectWithinAbsoluteError(static_cast<float>(delOn.getX()) - nameEnd, 16.0f, 1.0f, "16 after the name");
        }
        else
            expect(false, "the Delete button's name");
        box.cancel();

        beginTest("Lines: Save and Revert on the bar's caps' line, Save 8 after the next sound's cap, Revert joined 1 after it; the room line in the popup's head (0.25.0, D604)");
        synth.setCurrentProgram(presetIndex("Supersaw"));
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        panel.frameNow();
        auto* revert = map.find("play.revert");
        auto* next = map.find("sound.next");
        auto* save = map.find("play.save");
        expect(revert != nullptr && next != nullptr && save != nullptr);
        if (revert != nullptr && next != nullptr && save != nullptr)
        {
            logMessage("Revert at " + revert->getBounds().toString() + ", Save at " + save->getBounds().toString() + ", the next sound's cap at "
                       + next->getBounds().toString());
            expectEquals(revert->getY(), next->getY(), "the caps' top line");
            expectEquals(revert->getHeight(), next->getHeight(), "and height");
            expectEquals(save->getY(), next->getY(), "Save on the same line");
            // 0.33.0 (D653): the sound block's second line, ‹ › Init Save Revert spread evenly over the block's width
            if (auto* init = map.find("sound.init"))
            {
                const int gap = init->getX() - next->getRight();
                expect(gap >= 4, "Init after the next sound's cap: " + juce::String(gap));
            }
            else
                expect(false, "sound.init in the map");
        }
        // the room line left the bar (sound.room went): the popup's head letters it, as the board words it
        const auto roomLine = board.roomLine();
        expect(roomLine.isNotEmpty(), "a room to letter");
        expect(board.soundList().says().contains("room line \"" + roomLine + "\""), "the popup's head: " + board.soundList().says().upToFirstOccurrenceOf("\n", false, false));
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    LIST_TEST_APART void revertShown(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Revert in the top bar (D430; 0.25.0, D604): always shown, grey and idle while the sound is as loaded; edited, a click loads it as loaded, WP11's hint");
        auto& map = panel.board().map();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        auto* revert = map.find("play.revert");
        expect(revert != nullptr);
        if (revert == nullptr)
            return;
        const auto revertWords = [&map]
        {
            for (const auto& e : map.all())
                if (e.name == "play.revert")
                    return e.valueText ? e.valueText() : juce::String();
            return juce::String();
        };
        expect(revert->isVisible(), "a sound as loaded: shown");
        expect(revertWords().contains("words dim: nothing to revert"), "grey and idle: " + revertWords());
        expectEquals(revert->getHelpText(), juce::String("Nothing to revert: no edits yet"));
        const float loaded = valueOf(synth, "pA.g1.p1");
        expect(panel.clickForMcp("play.revert").startsWith("Clicked play.revert"));
        panel.frameNow();
        expect(! synth.isPatchDirty(), "idle: a click does nothing");
        expectWithinAbsoluteError(valueOf(synth, "pA.g1.p1"), loaded, 1.0e-4f, "nothing moved");
        gestured(synth, "pA.g1.p1", otherThan(loaded));
        panel.frameNow();
        expect(revert->isVisible(), "edited: shown");
        expect(revertWords().contains("words light"), "in the ink: " + revertWords());
        expectEquals(revert->getHelpText(), "Revert: back to Supersaw as loaded" + dot + "click");
        expect(panel.clickForMcp("play.revert").startsWith("Clicked play.revert"));
        panel.frameNow();
        expect(! synth.isPatchDirty() && revert->isVisible(), "as loaded, shown, grey again");
        expect(revertWords().contains("words dim"), revertWords());
        expectWithinAbsoluteError(valueOf(synth, "pA.g1.p1"), loaded, 1.0e-4f);
    }
};

static PanelSoundListTests panelSoundListTests;


/* The Sounds lane (0.10.1, WP30 bundle 2): the scroll mark at the display's right while more than five rows are listed,
   as long as the part in view, read by the MCP as list.scroll; a search with no hit reading "No sounds found" under
   Back; the search's × while searched, clearing it; read_screen's rows with their pills and "Not installed"; the
   rooms spelled as the bank spells them. */
class PanelSoundsLaneTests final : public juce::UnitTest
{
public:
    PanelSoundsLaneTests() : juce::UnitTest("Panel (0.10.1): the Sounds lane's scroll mark, No sounds found, the search's x, the pills read", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The panel opens on Supersaw, the sound list's popup open (0.25.0, D604)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        if (! panel->board().soundListOpen())
            panel->board().openBrowser();
        panel->frameNow();
        expect(panel->board().soundListOpen(), "the popup open");
        scrollMark(*panel, *synth);
        noHit(*panel, *synth);
        clearCross(*panel, *synth);
        pillsRead(*panel, *synth);
    }

private:
    static juce::String valueOfName(coolsynth::panel::Board& board, const juce::String& name)
    {
        for (const auto& e : board.map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String("(no words)");
        return "(not in the map)";
    }

    static juce::Component* childTitled(juce::Component& parent, const juce::String& title)
    {
        for (auto* c : parent.getChildren())
        {
            if (c->getTitle() == title)
                return c;
            if (auto* inner = childTitled(*c, title))
                return inner;
        }
        return nullptr;
    }

    LIST_TEST_APART void scrollMark(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The scroll mark: 3 wide at the display's right, 6 in, while more than five rows; as long as the part in view, where it is");
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        model.openHomeFor(0);
        panel.frameNow();
        const auto display = board.soundList().listOnBoard();
        auto* mark = board.map().find("list.scroll");
        expect(mark != nullptr, "list.scroll in the map");
        if (mark == nullptr)
            return;
        const auto words = valueOfName(board, "list.scroll");
        logMessage("list.scroll: " + words);
        const auto list = model.browserList();
        const int n = list.rows.size();
        expect(n > 5, "Supersaw's room has more than five rows: " + juce::String(n));
        expect(mark->isVisible(), "shown with " + juce::String(n) + " rows");
        const auto track = board.getLocalArea(mark, mark->getLocalBounds());
        expectEquals(track.toString(), juce::Rectangle<float>(display.getRight() - 6.0f, display.getY() + 6.0f, 3.0f, display.getHeight() - 12.0f).toNearestInt().toString(),
                     "the track at the display's right, 6 in, 3 wide");
        expect(words.contains("of " + juce::String(n)), "the count read: " + words);
        // the wheel scrolls: the first row in view moves, and the words with it
        board.soundList().mouseWheelMove(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                          &board.soundList(), &board.soundList(), juce::Time::getCurrentTime(), {}, juce::Time::getCurrentTime(), 1, false),
                                         juce::MouseWheelDetails { 0.0f, -10.0f, false, false, false });
        panel.frameNow();
        const auto scrolled = valueOfName(board, "list.scroll");
        logMessage("scrolled: " + scrolled);
        expect(scrolled != words, "the wheel moves the mark: " + scrolled);
        // five rows or fewer: no mark
        board.soundList().typeSearch("Supersaw");
        panel.frameNow();
        if (model.browserList().rows.size() <= 5)
        {
            expect(! mark->isVisible(), "no mark with five rows or fewer");
            expect(valueOfName(board, "list.scroll").contains("no scroll mark"), valueOfName(board, "list.scroll"));
        }
        board.soundList().typeSearch({});
        panel.frameNow();
    }

    LIST_TEST_APART void noHit(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("A search with no hit: \"Back\" and the words \"No sounds found\", read as drawn");
        auto& board = panel.board();
        board.soundList().typeSearch("zzqxw");
        panel.frameNow();
        const auto list = synth.getInterfaceModel().browserList();
        expect(list.rows.size() == 1 && list.firstRowIsBack, "only Back: " + list.rows.joinIntoString(" | "));
        const auto says = board.soundList().says();
        logMessage(says);
        expect(says.contains("No sounds found"), "read_screen's list says it");
        board.soundList().typeSearch("pad");
        panel.frameNow();
        expect(! board.soundList().says().contains("No sounds found"), "not with hits");
        board.soundList().typeSearch({});
        panel.frameNow();
    }

    LIST_TEST_APART void clearCross(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The search's x: while searched, 14 wide at the well's right less 22; a click clears the search");
        auto& board = panel.board();
        auto& list = board.soundList();
        auto* cross = childTitled(list, "Clear the search");
        expect(cross != nullptr, "the x is there");
        if (cross == nullptr)
            return;
        expect(! cross->isVisible(), "hidden while nothing is searched");
        list.typeSearch("pad");
        panel.frameNow();
        expect(cross->isVisible(), "shown while searched");
        const auto field = board.getLocalArea(&list.searchField(), list.searchField().getLocalBounds());
        const auto at = board.getLocalArea(cross, cross->getLocalBounds());
        expect(std::abs(at.getRight() - (field.getRight() + 1 - 8)) <= 1 && at.getWidth() == 14 && at.getHeight() == 28, // WP41: the search 28 high
               "its place: " + at.toString() + " in the field " + field.toString());
        if (auto* c = dynamic_cast<coolsynth::panel::Clickable*>(cross))
            c->click();
        panel.frameNow();
        expect(synth.getInterfaceModel().searchText().isEmpty() && list.searchField().isEmpty(), "cleared");
        expect(! cross->isVisible(), "and gone");
    }

    LIST_TEST_APART void pillsRead(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace sv3 = coolsynth::synth::v3;
        beginTest("read_screen: each row's pills as drawn, \"Not installed\" among them; the rooms as the bank spells them");
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        model.openHomeFor(0);
        panel.frameNow();
        const auto says = board.soundList().says();
        logMessage(says);
        juce::String supersaw;
        for (const auto& line : juce::StringArray::fromLines(says))
            if (line.contains("Supersaw"))
                supersaw = line;
        expect(supersaw.contains("[A+B, VA]"), "Supersaw's pills, left to right: " + supersaw);
        // a factory sound whose instrument is not here: its pill read, rightmost
        auto& library = sv3::SampleLibrary::instance();
        const auto root = library.root();
        const auto nowhere = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no library 0101");
        (void) nowhere.createDirectory();
        library.setRoot(nowhere);
        board.soundList().typeSearch("Steinway");
        panel.frameNow();
        juce::String steinway;
        for (const auto& line : juce::StringArray::fromLines(board.soundList().says()))
            if (line.contains("Steinway Grand"))
                steinway = line;
        expect(steinway.contains("Not installed]"), "the pill read last: " + steinway);
        expect(steinway.contains("[Conservatory, "), "a search's row: its room's pill first (WP30): " + steinway);
        juce::String row;
        for (const auto& e : board.map().all())
            if (e.name.startsWith("list.row.") && ! e.name.endsWith(".menu") && e.valueText && e.valueText().contains("Steinway Grand"))
                row = e.valueText();
        expect(row.contains("Not installed]"), "list.row.N reads it too: " + row);
        board.soundList().typeSearch({});
        library.setRoot(root);
        (void) nowhere.deleteRecursively();
        panel.frameNow();
        // the rooms as the bank spells them
        model.openHomeFor(0);
        model.back();
        panel.frameNow();
        const auto rooms = model.browserList().rows;
        expect(rooms.contains("Main Stage"), "\"Main Stage\" as the bank spells it: " + rooms.joinIntoString(" | "));
    }
};

static PanelSoundsLaneTests panelSoundsLaneTests;
