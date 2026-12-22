// 0.9.5's third bundle: what a macro moves (U8), Save in the top bar and Ctrl+S (K12), the Pitch and Mod strips
// following a hardware wheel (TODO 41). Each test was run before its piece was built and seen failing. Group
// "Interface"; one UnitTest class each, the processors and editors on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Part.h"
#include "ui/controls/Knob.h"

namespace
{
    int soundNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A map name's words as read_screen gives them after its name; empty for none. */
    juce::String wordsOf(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    /** The first macro (0 to 7) with a routing on layer A that moves something now; -1 none. */
    int movingMacro(SynthAudioProcessor& synth)
    {
        for (int m = 0; m < 8; ++m)
            for (const auto& row : synth.getModRoutings().rows())
                if (row.source == static_cast<int>(coolsynth::synth::v3::macroSource(m)) && row.layer == 0 && ! row.stale
                    && ! row.bypassed && std::abs(row.amount) > 1.0e-6f && row.targetId.isNotEmpty())
                    return m;
        return -1;
    }
}

class MacroMovesTests final : public juce::UnitTest
{
public:
    MacroMovesTests() : juce::UnitTest("Macros (0.9.5): a macro's hint lists what it moves, its targets lit (U8)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The hint names the targets from the routings, \"moves A · Ladder Cutoff +40 %\"");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadSound(soundNamed("Quill Tines"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        panel->frameNow();
        const int m = movingMacro(*synth);
        expect(m >= 0, "Quill Tines has a macro that moves something");
        if (m < 0)
            return;
        auto* knob = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("macro." + juce::String(m + 1)));
        expect(knob != nullptr);
        if (knob == nullptr)
            return;
        const auto hint = knob->hint();
        logMessage("macro " + juce::String(m + 1) + ": " + hint);
        expect(hint.contains(" moves A " + juce::String(juce::CharPointer_UTF8("\xc2\xb7"))), hint);
        expect(hint.contains("%"), "with each amount: " + hint);
        expect(hint.indexOf("moves") < hint.indexOf("drag"), "the targets before the mouse's words: " + hint);

        beginTest("Cut as the mod: list is: the first targets, then how many more, the mouse's words kept");
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // 0.11.0 (WP34 bundle 3): the targets by their names ("A · Ladder Cutoff"), not their codes
        const juce::String text = "Warmth: 42 %" + dot + "moves A" + dot + "Ladder Cutoff +40 %, B" + dot + "Amp Level -10 %, A" + dot
                                  + "VA Detune +5 %, A" + dot + "Chorus Mix +20 %" + dot + "drag" + dot + "Shift: fine";
        const auto font = coolsynth::panel::type::hint();
        const float room = coolsynth::panel::widthOf(font, "Warmth: 42 %" + dot + "moves A" + dot + "Ladder Cutoff +40 % and 3 more" + dot + "drag" + dot + "Shift: fine") + 2.0f;
        const auto cut = coolsynth::panel::HintLine::fitted(text, font, room);
        logMessage("cut: " + cut);
        expectEquals(cut, "Warmth: 42 %" + dot + "moves A" + dot + "Ladder Cutoff +40 % and 3 more" + dot + "drag" + dot + "Shift: fine");

        beginTest("With the lid open, pointing at a macro lights what it moves, as its name does (WP15 E14)");
        if (! synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        panel->frameNow();
        board.pointAtForTesting(knob);
        panel->frameNow();
        expectEquals(board.rack().outlinedSource(), static_cast<int>(coolsynth::synth::v3::macroSource(m)), "its targets outlined");
        logMessage("lit: " + board.rack().outlinedNames().joinIntoString(" "));
        expect(! board.rack().outlinedNames().isEmpty(), "at least one knob lit");
        board.pointAtForTesting(nullptr);
        panel->frameNow();
        expectEquals(board.rack().outlinedSource(), 0, "the pointer off: none");
    }
};

static MacroMovesTests macroMovesTests;

class SaveCapTests final : public juce::UnitTest
{
public:
    SaveCapTests() : juce::UnitTest("Save (0.9.5): a Save cap in the top bar and Ctrl+S open Save sound (K12)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        // 0.25.0 (D604): Save and Revert joined in the bar's middle plate, 8 after the name group's ›, 1 apart; both always
        // shown, grey and doing nothing while the sound is not edited
        beginTest("Save 8 after the sound's ›, Revert 1 after it, both always shown; grey and idle until an edit, then a click opens the box");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->loadSound(soundNamed("Quill Tines"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        panel->frameNow();
        auto* save = board.map().find("play.save");
        auto* next = board.map().find("sound.next");
        auto* revert = board.map().find("play.revert");
        expect(save != nullptr && save->isVisible() && next != nullptr, "Save shown");
        expect(revert != nullptr && revert->isVisible(), "Revert shown while not edited too (0.25.0)");
        if (save == nullptr || next == nullptr || revert == nullptr)
            return;
        logMessage("Save at " + save->getBounds().toString() + ", Revert at " + revert->getBounds().toString());
        // 0.33.0 (D653): ‹ › Init Save Revert spread evenly on the sound block's second line
        if (auto* init = board.map().find("sound.init"))
        {
            const int gap = init->getX() - next->getRight();
            expect(gap >= 4 && std::abs(save->getX() - init->getRight() - gap) <= 1, "Save after Init as Init after the ›: " + juce::String(gap));
            expect(std::abs(revert->getX() - save->getRight() - gap) <= 1, "Revert as far after Save: " + juce::String(revert->getX() - save->getRight()));
        }
        else
            expect(false, "sound.init in the map");
        expectEquals(save->getHelpText(), juce::String("Nothing to save: no edits yet"), "Save's hint while not edited");
        expect(wordsOf(board.map(), "play.save").contains("a click does nothing"), wordsOf(board.map(), "play.save"));
        expect(wordsOf(board.map(), "play.revert").contains("a click does nothing"), wordsOf(board.map(), "play.revert"));
        (void) panel->clickForMcp("play.save");
        expect(! board.saveSound().showing(), "not edited: a click on the grey Save does nothing");
        // edited: Save and Revert in the ink, Save's click opens the box
        for (auto* any : synth->getParameters()) // a layer A setting moved: the sound reads (edited)
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(any); p != nullptr && p->getParameterID().startsWith("pA.g1."))
            {
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.2f : 0.8f);
                break;
            }
        panel->frameNow();
        expect(! wordsOf(board.map(), "play.save").contains("a click does nothing"), wordsOf(board.map(), "play.save"));
        expect(save->getHelpText().contains("Ctrl+S"), "edited, in the app: " + save->getHelpText());
        expect(panel->clickForMcp("play.save").startsWith("Clicked") && board.saveSound().showing(), "edited: a click opens Save sound");
        board.saveSound().hide();
        panel->frameNow();
        expect(revert->isVisible(), "Revert shown after an edit");
        if (auto* init = board.map().find("sound.init")) // 0.33.0: the even gap of the sound block's second line
            expect(std::abs(revert->getX() - save->getRight() - (init->getX() - next->getRight())) <= 1, "Revert still as far after Save");
        // the top bar with SAVE and Revert, both looks, as panel-save.png and panel-save-ice.png beside the program
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel->frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory()
                                  .getChildFile(juce::String("panel-save") + (t == 0 ? "" : "-ice") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel->frameNow();

        // 0.25.0 (D604): the room line left the top bar (sound.room went); the sound list's popup letters it in its head
        beginTest("The room line fits its room in the sound list's popup or ends in a cut");
        {
            float widest = 0.0f;
            juce::String widestWords;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(i);
                const auto words = (preset.category + " · " + preset.kind + " · Velocity split 64");
                if (const float w = coolsynth::panel::widthOf(coolsynth::panel::type::silk(), words); w > widest)
                {
                    widest = w;
                    widestWords = words;
                }
            }
            expect(board.map().find("sound.room") == nullptr, "no room line on the bar (0.25.0)");
            board.openBrowser();
            panel->frameNow();
            expect(board.soundListOpen(), "the name's click opens the sound list's popup");
            const float room = board.soundList().plateArea().getWidth() - 2.0f * coolsynth::panel::SoundList::platePad;
            expect(board.roomLine().isNotEmpty(), "the popup's head names the room");
            expect(board.soundList().says().contains("room line \"" + board.roomLine() + "\""), board.soundList().says());
            logMessage("room line " + juce::String(room, 1) + " px in the popup's head; the widest factory line "
                       + juce::String(widest, 1) + " px: " + widestWords);
            // the popup letters the line whole (SoundList::paintStill): the widest factory line fits its 437
            expect(widest <= room, "the widest factory room line fits the popup's head: " + widestWords); // 0.25.0: check on the first run
            (void) board.closeSoundList();
            panel->frameNow();
            const auto shown = coolsynth::panel::PlayStrip::roomFitted(widestWords, 120.0f);
            expect(shown.endsWith(juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6"))) && coolsynth::panel::widthOf(coolsynth::panel::type::silk(), shown) <= 120.0f,
                   "cut to its room: " + shown);
            expectEquals(coolsynth::panel::PlayStrip::roomFitted("Workshop · Lead", 400.0f), juce::String("Workshop · Lead"), "whole when it fits");
        }

        beginTest("Ctrl+S in the app opens the same box; in a host the host keeps Ctrl+S (its project's save)");
        expect(editor->keyPressed(juce::KeyPress('s', juce::ModifierKeys::commandModifier, 0)), "Ctrl+S taken");
        expect(board.saveSound().showing(), "the box open");
        board.saveSound().hide();
        panel->inHostForTesting = true;
        expect(! editor->keyPressed(juce::KeyPress('s', juce::ModifierKeys::commandModifier, 0)), "a host's Ctrl+S left to it");
        expect(! board.saveSound().showing());
        expect(save->isVisible(), "SAVE shown in a host too");
        panel->inHostForTesting = false;
    }
};

static SaveCapTests saveCapTests;

class WheelStripsTests final : public juce::UnitTest
{
public:
    WheelStripsTests() : juce::UnitTest("Wheels (0.9.5): the Pitch and Mod strips follow a hardware wheel", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A keyboard's bend and mod wheel move the strips; the strips' own moves are not sent back to them");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& keys = panel->board().keysRow();
        juce::AudioBuffer<float> buffer(2, 128);
        const auto play = [&](const juce::MidiMessage& m)
        {
            juce::MidiBuffer midi;
            midi.addEvent(m, 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
            panel->frameNow();
        };
        play(juce::MidiMessage::pitchWheel(1, 16383));
        expectWithinAbsoluteError(keys.pitchStrip().value(), 1.0f, 0.001f, "bent up all the way");
        play(juce::MidiMessage::controllerEvent(1, 1, 64));
        expectWithinAbsoluteError(keys.modStrip().value(), 64.0f / 127.0f, 0.005f, "the mod wheel half way");
        play(juce::MidiMessage::pitchWheel(1, 8192));
        expectWithinAbsoluteError(keys.pitchStrip().value(), 0.0f, 0.001f, "back at rest");
        juce::String said;
        (void) keys.modStrip().setFromOutside(0.25f, said); // the panel's own move
        juce::AudioBuffer<float> empty(2, 128);
        juce::MidiBuffer none;
        synth->processBlock(empty, none); // the panel's message played: not heard back as a wheel
        panel->frameNow();
        expectWithinAbsoluteError(keys.modStrip().value(), 0.25f, 0.001f, "the strip's own move stays");
    }
};

static WheelStripsTests wheelStripsTests;
