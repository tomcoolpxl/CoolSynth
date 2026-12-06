// The loading review (WP14, docs/design/interface-packages/WP14-loading-review.md): reproductions of what the review
// found in how a player loads, steps, previews, reverts and undoes sounds. Each check states what a player expects;
// a check that fails is one of the paper's faults, and its message names it (F1, F2, ...). They change nothing in the
// app. They run only with COOLSYNTH_LOADING_REVIEW=1, as V3BankTests' CPU report runs only when asked, so the suite
// stays green until the faults are fixed; a fix then turns its checks on for good. Group "Interface". The processors
// and the editor live on the heap (MSVC Debug frames); the saved sounds go to a folder of the test's own.

#include <cmath>
#include <map>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"

#if JUCE_MSVC
 #define REVIEW_TEST_APART __declspec(noinline)
#else
 #define REVIEW_TEST_APART
#endif

namespace
{
    using Model = coolsynth::ui::InterfaceModel;

    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    int presetIn(const juce::String& name, const juce::String& room)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (const auto& p = coolsynth::presets::getFactoryPreset(i); p.name == name && p.category == room)
                return i;
        return -1;
    }

    juce::String roomOf(int program)
    {
        return program >= 0 && program < coolsynth::presets::getFactoryPresetCount() ? coolsynth::presets::getFactoryPreset(program).category
                                                                                    : juce::String("(none)");
    }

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

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getCurrentValueAsText() : juce::String("?");
    }

    float otherThan(float value) { return value > 0.5f ? 0.15f : 0.85f; }

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, int clicks)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, false);
    }

    /** A layer's sources and filters (p?.g1. to p?.p3.): what the layer is as an instrument. */
    bool isSlotSetting(const juce::String& id)
    {
        return id.length() > 6 && id[0] == 'p' && (id[1] == 'A' || id[1] == 'B') && id[2] == '.' && (id[3] == 'g' || id[3] == 'p')
               && juce::CharacterFunctions::isDigit(id[4]) && id[5] == '.';
    }

    /** The two layers' slot settings of every factory sound, read from a processor of its own. */
    class Reference
    {
    public:
        Reference() : synth(std::make_unique<SynthAudioProcessor>()) {}

        const std::map<juce::String, float>& of(int program)
        {
            if (auto found = cache.find(program); found != cache.end())
                return found->second;
            synth->setCurrentProgram(program);
            std::map<juce::String, float> values;
            for (auto* base : synth->getParameters())
                if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(base); p != nullptr && isSlotSetting(p->paramID))
                    values[p->paramID] = p->getValue();
            return cache[program] = std::move(values);
        }

        /** Where layer `layer` of `synth` differs from what its name says it plays: `program`'s own layer of the same
            letter for a sound of both layers, its layer A for one of one layer. Empty when it plays it. */
        juce::String differs(SynthAudioProcessor& now, int layer, int program, bool both)
        {
            const auto& want = of(program);
            const juce::String mine = layer == 1 ? "pB." : "pA.", from = both ? mine : juce::String("pA.");
            juce::StringArray out;
            for (const auto& [id, value] : want)
                if (id.startsWith(from))
                {
                    const auto here = mine + id.substring(3);
                    if (std::abs(valueOf(now, here) - value) > 1.0e-5f)
                        out.add(here + " " + textOf(now, here));
                }
            return out.size() > 6 ? out.joinIntoString(", ", 0, 6) + " and " + juce::String(out.size() - 6) + " more"
                                  : out.joinIntoString(", ");
        }

    private:
        std::unique_ptr<SynthAudioProcessor> synth;
        std::map<int, std::map<juce::String, float>> cache;
    };

    /** A sound of both layers whose two layers start with different sources, so a half in the wrong place shows. */
    int combinationWithTwoInstruments(Reference& reference)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (SynthAudioProcessor::isCombination(i))
            {
                const auto& v = reference.of(i);
                const auto a = v.find("pA.g1.type"), b = v.find("pB.g1.type");
                if (a != v.end() && b != v.end() && std::abs(a->second - b->second) > 1.0e-5f)
                    return i;
            }
        return -1;
    }

    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
}

class LoadingReviewTests final : public juce::UnitTest
{
public:
    LoadingReviewTests() : juce::UnitTest("Loading review (WP14): the faults found, reproduced", "Interface") {}

    using MySounds = coolsynth::presets::MySounds;

    void runTest() override
    {
        if (juce::SystemStats::getEnvironmentVariable("COOLSYNTH_LOADING_REVIEW", {}) != "1")
        {
            beginTest("The loading review's reproductions");
            logMessage("skipped: set COOLSYNTH_LOADING_REVIEW=1 to run them (WP14)");
            return;
        }
        const juce::ScopedJuceInitialiser_GUI gui;
        folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth loading review test");
        (void) folder.deleteRecursively();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        reference = std::make_unique<Reference>();

        twoRooms();
        otherLayersFile();
        undoSteps();
        revertAfterSwap();
        kickSnapsTheOtherLayer();
        revertWalk();
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Reese"));
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            if (auto* panel = dynamic_cast<PanelEditor*>(editor.get()))
            {
                if (synth->getViewState().lidOpen)
                    (void) panel->clickForMcp("lid");
                synth->getInterfaceModel().setLoadLayer(0);
                panel->frameNow();
                doubleClicks(*panel, *synth);
                hiddenWords(*panel, *synth);
                sameGesture(*panel, *synth);
            }
        }

        reference.reset();
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }

private:
    juce::File folder;
    std::unique_ptr<Reference> reference;

    REVIEW_TEST_APART void twoRooms()
    {
        beginTest("F1: Kalimba and Marimba are each in two rooms; after a preview, the list's Undo row or a reopened project the sound playing is named by the other room's");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        for (const juce::String sound : { "Kalimba", "Marimba" })
        {
            const int green = presetIn(sound, "Greenhouse"), recorded = presetIn(sound, "Conservatory");
            expect(green >= 0 && recorded >= 0 && green != recorded, sound + " in Greenhouse and in Conservatory");
            if (green < 0 || recorded < 0)
                continue;
            synth->setCurrentProgram(recorded);
            const auto recordedPlays = textOf(*synth, "pA.g1.type");
            synth->setCurrentProgram(presetIndex("Reese"));
            model.setLoadLayer(0);
            model.loadSoundInto(green, 0);
            const auto plays = textOf(*synth, "pA.g1.type");
            logMessage(sound + ": Greenhouse's G1 is " + plays + ", Conservatory's " + recordedPlays);
            expectEquals(roomOf(synth->playingFactoryProgram()), juce::String("Greenhouse"), "right after the load");

            // the browser's play button on another row, then the pointer leaves that row (Browser::pointTo)
            synth->keepSoundForPreview();
            model.loadSoundInto(presetIndex("Reese"), 0);
            synth->endPreview();
            expectEquals(textOf(*synth, "pA.g1.type"), plays, sound + ": the same instrument plays after the preview");
            expectEquals(roomOf(synth->playingFactoryProgram()), juce::String("Greenhouse"),
                         "F1 " + sound + ": the top bar's room line and the browser's cursor after a preview");
            const int before = synth->layerSound(0).program;
            model.stepSound(1);
            logMessage(sound + ": after the preview the room line reads " + roomOf(before) + " while " + plays + " plays; the next-sound arrow loads "
                       + synth->layerSound(0).name + " of " + roomOf(synth->layerSound(0).program));
            expectEquals(roomOf(synth->layerSound(0).program), juce::String("Greenhouse"), "F1 " + sound + ": the next-sound arrow stays in Greenhouse");

            // a reopened project (a host's, or the app at its next start)
            model.loadSoundInto(green, 0);
            juce::MemoryBlock state;
            synth->getStateInformation(state);
            auto reopened = std::make_unique<SynthAudioProcessor>();
            reopened->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(roomOf(reopened->playingFactoryProgram()), juce::String("Greenhouse"), "F1 " + sound + ": a project reopened");
            gestured(*reopened, "pA.g1.p1", otherThan(valueOf(*reopened, "pA.g1.p1")));
            expect(reopened->revertToLoaded(), "Revert");
            expectEquals(textOf(*reopened, "pA.g1.type"), plays, sound + ": Revert in the reopened project plays the same instrument");
        }
    }

    REVIEW_TEST_APART void otherLayersFile()
    {
        beginTest("F2: a load into one layer drops the other layer's own file; a saved sound's file loaded into B lands in layer A's slot");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int sampled = presetIndex("Steinway Grand"), reese = presetIndex("Reese"), bass = presetIndex("Moog Bass");
        expect(sampled >= 0 && reese >= 0 && bass >= 0);
        synth->setCurrentProgram(reese);
        model.loadSoundInto(sampled, 1);
        synth->setUserFile(1, 1, "Loops/my-piano.wav"); // as the Samples tab's "Your files" puts one in B's G1
        model.loadSoundInto(bass, 0);
        logMessage("layer B's G1 after a load into A: \"" + synth->getUserFile(1, 1) + "\"");
        expectEquals(synth->getUserFile(1, 1), juce::String("Loops/my-piano.wav"), "F2: layer B kept, its file with it");

        synth->setCurrentProgram(sampled);
        synth->setUserFile(0, 1, "Loops/my-piano.wav");
        expect(synth->saveMySound("WP14 piano file", true) == SynthAudioProcessor::SaveResult::saved, "saved");
        model.refreshMySounds();
        synth->setCurrentProgram(reese);
        model.loadSoundInto(Model::mySoundBase, 1);
        logMessage("the saved sound into layer B: B's G1 names \"" + synth->getUserFile(1, 1) + "\", A's G1 \"" + synth->getUserFile(0, 1) + "\"");
        expectEquals(synth->getUserFile(1, 1), juce::String("Loops/my-piano.wav"), "F2: the saved sound's file in layer B's slot");
        expectEquals(synth->getUserFile(0, 1), juce::String(), "F2: layer A (Reese) names no file");
    }

    REVIEW_TEST_APART void undoSteps()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int reese = presetIndex("Reese"), bass = presetIndex("Moog Bass"), saw = presetIndex("Supersaw"), pad = presetIndex("Glass Bell");
        expect(SynthAudioProcessor::isCombination(saw) && ! SynthAudioProcessor::isCombination(bass), "Supersaw fills both layers");

        beginTest("F3: a sound of both layers loaded from the panel is no undo step: Ctrl+Z goes back two sounds");
        synth->setCurrentProgram(reese);
        model.loadSoundInto(bass, 0);
        model.loadSoundInto(saw, 0);
        expect(synth->undo(), "an undo");
        logMessage("Ctrl+Z after Supersaw: " + synth->getPatchName());
        expectEquals(synth->getPatchName(), juce::String("Moog Bass"), "F3: back to the sound before Supersaw");

        beginTest("F3: a saved sound of both layers loaded from the panel wipes the undo history");
        synth->setCurrentProgram(saw);
        expect(synth->saveMySound("WP14 both layers", true) == SynthAudioProcessor::SaveResult::saved, "saved");
        model.refreshMySounds();
        synth->setCurrentProgram(reese);
        model.loadSoundInto(bass, 0);
        int both = -1;
        for (int k = 0; k < 4; ++k)
            if (model.soundNameOf(Model::mySoundBase + k) == "WP14 both layers")
                both = Model::mySoundBase + k;
        model.loadSoundInto(both, 0);
        expectEquals(synth->getPatchName(), juce::String("WP14 both layers"));
        expect(synth->canUndo(), "F3: Ctrl+Z still has its steps after a saved sound of both layers");
        expect(synth->undo() && synth->getPatchName() == "Moog Bass", "F3: and takes the load back: " + synth->getPatchName());

        beginTest("F4: Clear layer (the list's first row, the browser's foot) is no undo step");
        synth->setCurrentProgram(reese);
        model.loadSoundInto(pad, 1);
        expectEquals(synth->getPatchName(), juce::String("Reese + Glass Bell"));
        model.clearLayer(1);
        expect(synth->undo(), "an undo");
        logMessage("Ctrl+Z after Clear layer B: " + synth->getPatchName());
        expectEquals(synth->getPatchName(), juce::String("Reese + Glass Bell"), "F4: the cleared layer back");

        beginTest("F5: the Undo row (\"Undo: back to ... (edited)\") wipes Ctrl+Z's history and cannot itself be taken back");
        synth->setCurrentProgram(reese);
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        model.loadSoundInto(bass, 0);
        model.loadSoundInto(pad, 0);
        expect(synth->hasEditRecall() && synth->canUndo(), "an edit kept, undo steps");
        expect(synth->restoreEditRecall(), "the Undo row");
        expectEquals(synth->getPatchName(), juce::String("Reese"));
        expect(synth->canUndo(), "F5: Ctrl+Z keeps its steps after the Undo row");
        expect(synth->undo() && synth->getPatchName() == "Glass Bell", "F5: Ctrl+Z takes the Undo row back to Glass Bell: " + synth->getPatchName());
    }

    REVIEW_TEST_APART void revertAfterSwap()
    {
        beginTest("F6: Revert after Swap A and B: a layer plays another instrument than the one it played as loaded");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int both = combinationWithTwoInstruments(*reference), single = presetIndex("Moog Bass");
        expect(both >= 0, "a sound of both layers whose layers differ");
        if (both < 0)
            return;
        const auto bothName = coolsynth::presets::getFactoryPreset(both).name;
        synth->setCurrentProgram(both);
        model.loadSoundInto(single, 0); // the list's or browser's click with Into on A: B keeps the other half (D373)
        const auto loadedName = synth->getPatchName();
        const auto bPlays = textOf(*synth, "pB.g1.type");
        logMessage("loaded: " + loadedName + "; A's G1 " + textOf(*synth, "pA.g1.type") + ", B's G1 " + bPlays);

        // swapped and swapped back: the same sound, each layer where it was
        synth->swapLayers();
        synth->swapLayers();
        expectEquals(synth->getPatchName(), loadedName, "swapped twice: the same loadedName");
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        expect(synth->revertToLoaded(), "Revert");
        logMessage("after Revert: " + synth->getPatchName() + "; A's G1 " + textOf(*synth, "pA.g1.type") + ", B's G1 " + textOf(*synth, "pB.g1.type"));
        expectEquals(synth->getPatchName(), loadedName, "F6: Revert keeps the sound it reverts");
        expectEquals(synth->layerSound(0).name, coolsynth::presets::getFactoryPreset(single).name, "F6: layer A as loaded");

        // swapped once and reverted: the name says the same, A plays the other half
        synth->setCurrentProgram(both);
        model.loadSoundInto(single, 0);
        synth->swapLayers();
        const auto aSwapped = textOf(*synth, "pA.g1.type");
        const auto swappedName = synth->getPatchName();
        gestured(*synth, "pB.g1.p1", otherThan(valueOf(*synth, "pB.g1.p1")));
        expect(synth->revertToLoaded(), "Revert");
        logMessage("swapped once (" + swappedName + ", A's G1 " + aSwapped + "), reverted: " + synth->getPatchName() + ", A's G1 " + textOf(*synth, "pA.g1.type"));
        expectEquals(textOf(*synth, "pA.g1.type"), aSwapped, "F6: after a swap, Revert keeps the instrument layer A has under the same name, " + bothName);
    }

    /** The Kick's first setting snaps to 0 or 1 while its slot is a Kick (SlotParameters.cpp). A load into one layer, and
        Copy, Swap, Double and Octave, write the kept or copied layer's values back in the order of their ids, so a slot's
        p1 is written before its type: under a Kick that is still there, the value snaps. */
    REVIEW_TEST_APART void kickSnapsTheOtherLayer()
    {
        beginTest("F9: a Kick in one layer moves the other layer's first G1 setting: Glockenspiel plays Timpani, also after Revert");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int glock = presetIndex("Glockenspiel"), kick = presetIndex("Succession 808"), piano = presetIndex("Steinway Grand");
        for (const int kept : { glock, piano })
        {
            synth->setCurrentProgram(presetIndex("Reese"));
            model.loadSoundInto(kept, 0);
            const auto plays = textOf(*synth, "pA.g1.p1");
            model.loadSoundInto(kick, 1);
            logMessage(coolsynth::presets::getFactoryPreset(kept).name + " in A, Succession 808 loaded into B: A's G1 " + plays + " -> " + textOf(*synth, "pA.g1.p1"));
            expectEquals(textOf(*synth, "pA.g1.p1"), plays, "F9: a load into B keeps layer A's instrument");
            gestured(*synth, "pB.g1.p2", otherThan(valueOf(*synth, "pB.g1.p2")));
            synth->revertToLoaded();
            expectEquals(textOf(*synth, "pA.g1.p1"), plays, "F9: Revert gives layer A the instrument it loaded");
        }

        // Swap: B's Glockenspiel is written into A while A is still the Kick
        synth->setCurrentProgram(kick);
        model.loadSoundInto(glock, 1);
        const auto bPlays = textOf(*synth, "pB.g1.p1");
        synth->swapLayers();
        logMessage("Succession 808 + Glockenspiel, Swap: B's " + bPlays + " is A's " + textOf(*synth, "pA.g1.p1") + " after it");
        expectEquals(textOf(*synth, "pA.g1.p1"), bPlays, "F9: Swap moves layer B's instrument to A unchanged");

        // Copy: B's Glockenspiel is written into A while A is still the Kick
        synth->setCurrentProgram(kick);
        model.loadSoundInto(glock, 1);
        synth->copyLayer(1, 0);
        logMessage("Succession 808 + Glockenspiel, Copy B to A: B's " + textOf(*synth, "pB.g1.p1") + ", A's " + textOf(*synth, "pA.g1.p1") + " after it");
        expectEquals(textOf(*synth, "pA.g1.p1"), textOf(*synth, "pB.g1.p1"), "F9: Copy B to A gives A layer B's instrument");
    }

    REVIEW_TEST_APART void revertWalk()
    {
        beginTest("Revert walk: 3 x 300 gestures a player makes in a first try; after each Revert both layers play what their names say");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        juce::Array<int> picks;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (const auto& n = coolsynth::presets::getFactoryPreset(i).name; n != "Kalimba" && n != "Marimba") // F1 has its own test
                picks.add(i);
        int reverts = 0, faults = 0;
        for (int seed = 1; seed <= 3; ++seed)
        {
            juce::Random random(seed);
            synth->setCurrentProgram(presetIndex("Reese"));
            model.setLoadLayer(0);
            juce::StringArray did;
            for (int step = 0; step < 300 && faults < 3; ++step)
            {
                const int what = random.nextInt(100);
                const int into = model.loadLayer();
                if (what < 35)
                {
                    const int p = picks[random.nextInt(picks.size())];
                    const juce::String kept = into == 1 ? "pA." : "pB.";
                    std::map<juce::String, std::pair<float, juce::String>> otherBefore;
                    for (auto* q : synth->getParameters())
                        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q); r != nullptr && r->paramID.startsWith(kept))
                            otherBefore[r->paramID] = { r->getValue(), r->getCurrentValueAsText() };
                    model.loadSoundInto(p, into);
                    juce::StringArray moved; // the kept layer's settings the load changed (D373 says none)
                    for (auto* q : synth->getParameters())
                        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q); r != nullptr && r->paramID.startsWith(kept))
                            if (const auto& [v, t] = otherBefore[r->paramID]; std::abs(r->getValue() - v) > 1.0e-6f)
                                moved.add(r->paramID + " " + t + " to " + r->getCurrentValueAsText());
                    did.add("load " + coolsynth::presets::getFactoryPreset(p).name + " into " + (into == 1 ? "B" : "A")
                            + (moved.isEmpty() ? juce::String() : " {the other layer moved: " + moved.joinIntoString(", ") + "}"));
                }
                else if (what < 45)
                {
                    model.setLoadLayer(1 - into);
                    did.add("Into " + juce::String(into == 1 ? "A" : "B"));
                }
                else if (what < 60)
                {
                    const int layer = random.nextInt(2);
                    if (synth->layerSound(layer).name.isNotEmpty())
                    {
                        const juce::String id = (layer == 1 ? "pB" : "pA") + juce::String(".g1.p") + juce::String(1 + random.nextInt(3));
                        gestured(*synth, id, random.nextFloat());
                        did.add("edit " + id);
                    }
                }
                else if (what < 68)
                {
                    synth->keepSoundForPreview();
                    model.loadSoundInto(picks[random.nextInt(picks.size())], into);
                    synth->endPreview();
                    did.add("preview, the pointer leaves");
                }
                else if (what < 74)
                {
                    model.stepSound(random.nextBool() ? 1 : -1);
                    did.add("arrow: " + synth->getPatchName());
                }
                else if (what < 78)
                {
                    model.clearLayer(into);
                    did.add("clear " + juce::String(into == 1 ? "B" : "A"));
                }
                else if (what < 84)
                {
                    did.add(synth->undo() ? "Ctrl+Z" : "Ctrl+Z (nothing)");
                }
                else if (what < 88)
                {
                    did.add(synth->restoreEditRecall() ? "the Undo row" : "the Undo row (none)");
                }
                else if (synth->revertToLoaded())
                {
                    ++reverts;
                    did.add("Revert -> " + synth->getPatchName() + " [A " + textOf(*synth, "pA.g1.type") + " " + textOf(*synth, "pA.g1.p1") + "]");
                    juce::StringArray wrong;
                    for (int layer = 0; layer < 2; ++layer)
                    {
                        const auto& s = synth->layerSound(layer);
                        if (s.program < 0)
                            continue;
                        const bool both = SynthAudioProcessor::isCombination(s.program);
                        if (const auto d = reference->differs(*synth, layer, s.program, both); d.isNotEmpty())
                            wrong.add(juce::String(layer == 1 ? "B" : "A") + " named " + s.name + ": " + d);
                    }
                    if (synth->isPatchDirty())
                        wrong.add("still (edited)");
                    if (! wrong.isEmpty())
                    {
                        ++faults;
                        logMessage("seed " + juce::String(seed) + ", step " + juce::String(step) + ": " + wrong.joinIntoString("; ") + "\n    the last gestures:\n      "
                                   + did.joinIntoString("\n      ", juce::jmax(0, did.size() - 40)));
                    }
                }
                if (did.size() > 0 && ! did[did.size() - 1].contains(" -> "))
                    did.set(did.size() - 1, did[did.size() - 1] + " -> " + synth->getPatchName() + (synth->isPatchDirty() ? " (edited)" : "") + " [A "
                                                + textOf(*synth, "pA.g1.type") + " " + textOf(*synth, "pA.g1.p1") + "; steps " + juce::String(synth->canUndo() ? "yes" : "no") + "]");
            }
        }
        logMessage(juce::String(reverts) + " Reverts, " + juce::String(faults) + " of them wrong");
        expectEquals(faults, 0, "after Revert each layer plays the sound its name says");
    }

    /** The named part of the map at `c` or above it. */
    static juce::String namedAt(coolsynth::panel::Board& board, juce::Component* c)
    {
        for (; c != nullptr; c = c->getParentComponent())
            if (const auto n = board.map().nameOf(*c); n.isNotEmpty())
                return n;
        return "(nothing named)";
    }

    REVIEW_TEST_APART void doubleClicks(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();

        beginTest("F7: a double-click on a room in the closed window's list opens it and its second click loads the sound that comes under the pointer");
        synth.setCurrentProgram(presetIndex("Reese"));
        while (model.inCategory())
            model.browserBack();
        panel.frameNow();
        juce::Component* roomRow = nullptr;
        for (const auto& e : board.map().all())
            if (e.name.startsWith("list.row.") && ! e.name.endsWith(".menu") && e.component->isVisible())
            {
                bool room = false;
                for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && ! room; ++i)
                    room = coolsynth::presets::getFactoryPreset(i).category == e.component->getTitle();
                if (room)
                    roomRow = e.component;
            }
        expect(roomRow != nullptr, "a room's row in view");
        if (roomRow != nullptr)
        {
            const auto roomName = roomRow->getTitle();
            const auto centre = roomRow->getLocalBounds().getCentre().toFloat();
            const auto onBoard = board.getLocalPoint(roomRow, centre).toInt();
            const auto before = synth.getPatchName();
            roomRow->mouseUp(mouseAt(*roomRow, centre, 1));
            panel.frameNow();
            auto* under = board.getComponentAt(onBoard);
            const auto second = namedAt(board, under);
            const auto secondTitle = under != nullptr ? under->getTitle() : juce::String();
            if (under != nullptr)
            {
                const auto at = under->getLocalPoint(&board, onBoard).toFloat();
                under->mouseDown(mouseAt(*under, at, 2));
                under->mouseUp(mouseAt(*under, at, 2));
                under->mouseDoubleClick(mouseAt(*under, at, 2));
            }
            panel.frameNow();
            logMessage("double-click on " + roomName + ": the second click lands on " + second + " \"" + secondTitle + "\"; the sound is now "
                       + synth.getPatchName() + (model.inCategory() ? ", the list in a room" : ", the list at the rooms"));
            expectEquals(synth.getPatchName(), before, "F7: a double-click on a room loads nothing");
            expect(model.inCategory(), "F7: and leaves the room open");
        }

        beginTest("A double-click on the sound's name: its second click lands on the browser it opened");
        while (model.inCategory())
            model.browserBack();
        auto* nameCap = board.map().find("sound.name");
        expect(nameCap != nullptr);
        if (nameCap != nullptr)
        {
            const auto onBoard = board.getLocalPoint(nameCap, nameCap->getLocalBounds().getCentre()).toInt();
            const auto before = synth.getPatchName();
            expect(panel.clickForMcp("sound.name").startsWith("Clicked"));
            panel.frameNow();
            auto* under = board.getComponentAt(onBoard);
            logMessage("the browser open, under the name's middle: " + namedAt(board, under) + " \"" + (under != nullptr ? under->getTitle() : juce::String()) + "\"");
            if (under != nullptr)
            {
                const auto at = under->getLocalPoint(&board, onBoard).toFloat();
                under->mouseDown(mouseAt(*under, at, 2));
                under->mouseUp(mouseAt(*under, at, 2));
                under->mouseDoubleClick(mouseAt(*under, at, 2));
            }
            panel.frameNow();
            logMessage("after the second click: the browser " + juce::String(board.browser().showing() ? "open" : "closed") + ", tab "
                       + juce::String(board.browser().tab() == coolsynth::panel::Browser::Tab::sounds ? "Sounds" : "other") + ", the sound " + synth.getPatchName());
            expectEquals(synth.getPatchName(), before, "the sound unchanged");
            board.browser().hide();
        }
    }

    REVIEW_TEST_APART void hiddenWords(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("F8: while the browser is open its notices are under it: \"... uses both layers: A and B replaced.\" is never seen there");
        auto& board = panel.board();
        auto& browser = board.browser();
        auto& model = synth.getInterfaceModel();
        synth.setCurrentProgram(presetIndex("Reese"));
        model.setLoadLayer(0);
        board.openBrowser();
        browser.chooseTab(coolsynth::panel::Browser::Tab::sounds);
        for (int c = 0; c < 3; ++c)
            browser.chooseFilter(c, {});
        browser.typeSearch("Supersaw");
        panel.frameNow();
        const int serial = model.noticeSerial();
        expect(panel.clickForMcp("browser.row.1").startsWith("Clicked"), "Supersaw's row");
        panel.frameNow();
        expect(model.noticeSerial() != serial, "the model's notice: " + model.noticeText());
        logMessage("notice: \"" + model.noticeText() + "\"; the browser's own line: \"" + browser.hintText() + "\"");
        expect(browser.hintText().contains("both layers"), "F8: the browser's line says both layers were replaced");
        browser.typeSearch({});

        beginTest("Into B over an empty layer B: the browser shows no loaded row and its foot \"nothing\" while layer A plays (design)");
        synth.setCurrentProgram(presetIndex("Reese"));
        model.setLoadLayer(1);
        browser.lookAgain();
        panel.frameNow();
        const auto says = browser.says();
        logMessage(says.fromFirstOccurrenceOf("loaded into", true, false).upToFirstOccurrenceOf("\n", false, false) + "; top bar: " + synth.getPatchName());
        expect(says.contains("loaded into layer B: nothing"), "as built");
        model.setLoadLayer(0);
        browser.hide();
    }

    REVIEW_TEST_APART void sameGesture(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("One click on the loaded sound's row: the browser loads it again and drops the edit, the closed window's list does nothing (design)");
        auto& board = panel.board();
        auto& browser = board.browser();
        auto& model = synth.getInterfaceModel();
        const int reese = presetIndex("Reese");
        synth.setCurrentProgram(reese);
        model.setLoadLayer(0);
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        expect(synth.isPatchDirty());
        board.openBrowser();
        browser.typeSearch("Reese");
        panel.frameNow();
        int slot = browser.namesShown().indexOf("Reese");
        expect(slot >= 0, "Reese's row");
        expect(panel.clickForMcp("browser.row." + juce::String(slot + 1)).startsWith("Clicked"));
        panel.frameNow();
        const bool browserKept = synth.isPatchDirty();
        browser.typeSearch({});
        browser.hide();

        synth.setCurrentProgram(reese);
        gestured(synth, "pA.g1.p1", otherThan(valueOf(synth, "pA.g1.p1")));
        while (model.inCategory())
            model.browserBack();
        const auto list = model.browserList();
        model.clickBrowserRow(list.rows.indexOf("Main Stage"));
        const auto inRoom = model.browserList();
        model.clickBrowserRow(inRoom.rows.indexOf("Reese"));
        const bool listKept = synth.isPatchDirty();
        logMessage("the edit after a click on the loaded row: browser " + juce::String(browserKept ? "kept" : "dropped (kept for Undo)") + ", list "
                   + juce::String(listKept ? "kept" : "dropped"));
        expect(! browserKept && listKept, "as built");
        while (model.inCategory())
            model.browserBack();
    }
};

static LoadingReviewTests loadingReviewTests;
