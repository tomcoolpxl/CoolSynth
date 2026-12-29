// The loading review (WP14, docs/design/interface-packages/WP14-loading-review.md): reproductions of what the review
// found in how a player loads, steps, previews, reverts and undoes sounds. Each check states what a player expects;
// its message names the paper's fault it holds (F1, F2, ...). Written to fail until the faults were fixed (they ran
// only with COOLSYNTH_LOADING_REVIEW=1 then); since WP14's bundles 1 to 3 they run in every run. Then the repairs'
// own tests: the rooms, Revert's snapshot and 0.9.0's files; the click rule on the list, whole loads and missing
// instruments; keeping a project. 2026-12-27: the panel's browser, sound list, keys and window went with it. Group
// "Interface". The processors live on the heap (MSVC Debug frames); the saved sounds go to a folder of the test's own.

#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <thread>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "interface/SlotClipboard.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/PatchState.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "synth/v3/SampleLibrary.h"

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
}

class LoadingReviewTests final : public juce::UnitTest
{
public:
    LoadingReviewTests() : juce::UnitTest("Loading review (WP14): the faults found, reproduced", "Interface") {}

    using MySounds = coolsynth::presets::MySounds;

    void runTest() override
    {
        // every fault fixed (WP14 bundles 1 to 3): the reproductions now hold the repairs, in every run
        const juce::ScopedJuceInitialiser_GUI gui;
        folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth loading review test");
        (void) folder.deleteRecursively();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        reference = std::make_unique<Reference>();

        twoRooms();
        otherLayersFile();
        undoSteps();
        revertAfterSwap();
        revertWalk();
        sameGesture();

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

        beginTest("0.43.0: a saved sound of layer B alone loads into a layer as one of A would, the other layer kept");
        {
            // the sound: layer A cleared, Glass Bell in B alone
            synth->setCurrentProgram(reese);
            model.loadSoundInto(pad, 1);
            synth->clearLayer(0);
            expect(model.layerEmpty(0) && ! model.layerEmpty(1), "A empty, B plays");
            const auto bType = valueOf(*synth, "pB.g1.type");
            const auto bCutoff = valueOf(*synth, "pB.p1.p1");
            expect(synth->saveMySound("WP14 layer B alone", true) == SynthAudioProcessor::SaveResult::saved, "saved");
            model.refreshMySounds();
            int alone = -1;
            for (int k = 0; k < 8; ++k)
                if (model.soundNameOf(Model::mySoundBase + k) == "WP14 layer B alone")
                    alone = Model::mySoundBase + k;
            expect(alone >= 0, "listed");
            for (const int into : { 0, 1 })
            {
                synth->setCurrentProgram(bass);
                model.loadSoundInto(pad, 1);
                const auto keptType = valueOf(*synth, into == 0 ? "pB.g1.type" : "pA.g1.type");
                const auto nameBefore = synth->getPatchName();
                model.loadSoundInto(alone, into);
                const juce::String mine = into == 0 ? "pA." : "pB.", other = into == 0 ? "pB." : "pA.";
                expect(! model.layerEmpty(0) && ! model.layerEmpty(1), "into " + mine + ": both layers play: " + synth->getPatchName());
                expectEquals(valueOf(*synth, mine + "g1.type"), bType, "into " + mine + ": its layer B's source");
                expectEquals(valueOf(*synth, mine + "p1.p1"), bCutoff, "into " + mine + ": its layer B's cutoff");
                expectEquals(valueOf(*synth, other + "g1.type"), keptType, "into " + mine + ": the other layer kept");
                expect(synth->getPatchName().contains("WP14 layer B alone"), synth->getPatchName());
                expect(synth->undo(), "one undo step");
                expectEquals(synth->getPatchName(), nameBefore, "undone whole");
            }
        }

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

    REVIEW_TEST_APART void sameGesture()
    {
        beginTest("One click on the loaded sound's row in the sound list does nothing: the edit stays (WP14)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        synth->setCurrentProgram(presetIndex("Reese"));
        model.setLoadLayer(0);
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        expect(synth->isPatchDirty());
        while (model.inCategory())
            model.browserBack();
        const auto list = model.browserList();
        model.clickBrowserRow(list.rows.indexOf("Main Stage"));
        const auto inRoom = model.browserList();
        model.clickBrowserRow(inRoom.rows.indexOf("Reese"));
        expect(synth->isPatchDirty(), "the click rule: the loaded row's click does nothing");
        while (model.inCategory())
            model.browserBack();
    }
};

static LoadingReviewTests loadingReviewTests;

/** WP14's repairs that always run: what a state keeps now (each layer's room, Revert's snapshot), and 0.9.0's own files
    (tests/data/loading-0.9.0, written by 0.9.0) loading as before. Processors on the heap (MSVC Debug frames). */
class LoadingStateTests final : public juce::UnitTest
{
public:
    LoadingStateTests() : juce::UnitTest("Loading (WP14): rooms, Revert's snapshot and 0.9.0's files", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        reference = std::make_unique<Reference>();
        oldProjects();
        oldSavedSound();
        newState();
        listsPlayWhatTheyShow();
        reference.reset();
    }

private:
    std::unique_ptr<Reference> reference;

    static juce::File fixture(const juce::String& nameText)
    {
        return juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0").getChildFile(nameText);
    }

    static std::unique_ptr<SynthAudioProcessor> opened(const juce::String& nameText)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        if (const auto xml = juce::parseXML(fixture(nameText)))
        {
            juce::MemoryBlock block;
            juce::AudioProcessor::copyXmlToBinary(*xml, block);
            synth->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        }
        return synth;
    }

    static std::unique_ptr<SynthAudioProcessor> reopened(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock state;
        synth.getStateInformation(state);
        auto again = std::make_unique<SynthAudioProcessor>();
        again->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        return again;
    }

    REVIEW_TEST_APART void oldProjects()
    {
        beginTest("0.9.0's projects load: a sound in two rooms is found by its slots (F1), Kalimba of Greenhouse and of Conservatory");
        for (const juce::String room : { "Greenhouse", "Conservatory" })
        {
            auto synth = opened("kalimba-" + room.toLowerCase() + ".xml");
            expectEquals(synth->getPatchName(), juce::String("Kalimba"), room);
            expect(! synth->isPatchDirty(), room + ": not edited");
            expectEquals(synth->layerSound(0).program, presetIn("Kalimba", room), room + ": layer A's sound");
            expectEquals(synth->getCurrentProgram(), presetIn("Kalimba", room), room + ": the host's program");
            expectEquals(reference->differs(*synth, 0, presetIn("Kalimba", room), false), juce::String(), room + ": plays it");
            gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
            expect(synth->revertToLoaded(), "Revert");
            expectEquals(reference->differs(*synth, 0, presetIn("Kalimba", room), false), juce::String(), room + ": Revert gives it back");
            auto again = reopened(*synth);
            expectEquals(again->layerSound(0).program, presetIn("Kalimba", room), room + ": saved again, its room kept");
        }

        beginTest("0.9.0's edited project of two layers: Revert goes back to Reese + Glass Bell as loaded (its record of loads played once)");
        auto synth = opened("reese-glass-bell-edited.xml");
        const int reese = presetIndex("Reese"), bell = presetIndex("Glass Bell");
        expectEquals(synth->getPatchName(), juce::String("Reese + Glass Bell"));
        expect(synth->isPatchDirty() && synth->editedParts() == static_cast<unsigned>(SynthAudioProcessor::editedA), "layer A edited");
        expect(! synth->canUndo(), "a project starts with no undo steps");
        expect(reference->differs(*synth, 0, reese, false).isNotEmpty(), "layer A's edit is there");
        expectEquals(reference->differs(*synth, 1, bell, false), juce::String(), "layer B plays Glass Bell");
        expectEquals(synth->loadedSound(0).name, juce::String("Reese"));
        expectEquals(synth->loadedSound(1).name, juce::String("Glass Bell"));
        auto again = reopened(*synth); // the snapshot made from 0.9.0's record, kept in this version's state
        for (auto* s : { synth.get(), again.get() })
        {
            expect(s->revertToLoaded(), "Revert");
            expect(! s->isPatchDirty());
            expectEquals(s->getPatchName(), juce::String("Reese + Glass Bell"));
            expectEquals(reference->differs(*s, 0, reese, false), juce::String(), "layer A as Reese loaded");
            expectEquals(reference->differs(*s, 1, bell, false), juce::String(), "layer B as Glass Bell loaded");
        }
    }

    REVIEW_TEST_APART void oldSavedSound()
    {
        beginTest("0.9.0's saved sound with a file of the player's loads whole, and into layer B with its file in B (F2)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto file = fixture("piano-with-a-file.cspatch");
        expect(synth->loadMySound(file), "loads");
        expectEquals(synth->getPatchName(), juce::String("Piano with a file"));
        expectEquals(synth->getUserFile(0, 1), juce::String("Loops/my-piano.wav"));
        synth->setCurrentProgram(presetIndex("Reese"));
        synth->setUserFile(0, 2, "Loops/mine-in-a.wav");
        expect(synth->loadMySoundIntoLayer(file, 1), "into B");
        expectEquals(synth->getUserFile(1, 1), juce::String("Loops/my-piano.wav"), "its file in layer B's slot");
        expectEquals(synth->getUserFile(0, 1), juce::String(), "none in layer A's");
        expectEquals(synth->getUserFile(0, 2), juce::String("Loops/mine-in-a.wav"), "layer A keeps its own");
        synth->swapLayers();
        expectEquals(synth->getUserFile(0, 1), juce::String("Loops/my-piano.wav"), "Swap: the files go with their layers");
        expectEquals(synth->getUserFile(1, 2), juce::String("Loops/mine-in-a.wav"));
        synth->copyLayer(0, 1);
        expectEquals(synth->getUserFile(1, 1), juce::String("Loops/my-piano.wav"), "Copy: and with the copy");
        expectEquals(synth->getUserFile(1, 2), juce::String(), "the copy has the source's files only");
        expect(synth->undo() && synth->getUserFile(1, 2) == "Loops/mine-in-a.wav", "undone with the copy");
    }

    REVIEW_TEST_APART void newState()
    {
        beginTest("This version's state: each layer's room and Revert's snapshot, optional, beside the one parameter child 0.9.0 reads");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Reese"));
        synth->loadSoundIntoLayer(presetIn("Kalimba", "Conservatory"), 1);
        gestured(*synth, "pB.g1.p2", otherThan(valueOf(*synth, "pB.g1.p2")));
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        expectEquals(xml->getIntAttribute("formatVersion"), 34, "this version's format (34, 0.35.0: the four-band EQ; 0.34.0: one volume per layer): 0.9.0's, a routing's bypass (WP16), a Sample by name (WP15 bundle 7), EG Target and Wheel (D582), Accent and Slide (D588), EG int's pitch curve (D596), one arp (0.29.0)");
        expectEquals(xml->getStringAttribute("layerBRoom"), juce::String("Conservatory"));
        int parameterChildren = 0;
        for (auto* child : xml->getChildIterator())
            parameterChildren += child->hasTagName(synth->getParameterStateTypeName()) ? 1 : 0;
        expectEquals(parameterChildren, 1, "one parameter child, as 0.9.0 wants it");
        const auto* revert = xml->getChildByName("REVERT");
        expect(revert != nullptr && revert->getNumChildElements() == 1, "the snapshot keeps the one setting edited");
        auto again = reopened(*synth);
        expectEquals(again->layerSound(1).program, presetIn("Kalimba", "Conservatory"), "reopened: B's room");
        expect(again->revertToLoaded());
        expectEquals(reference->differs(*again, 1, presetIn("Kalimba", "Conservatory"), false), juce::String(), "reopened: Revert gives B back");
        expectEquals(again->getPatchName(), juce::String("Reese + Kalimba"));
    }

    /** Every list setting of every slot (a VA's Shape, a Sample's instrument, a Wavetable's table...) in `layer`, as it
        shows, by its id without the layer. */
    static std::map<juce::String, juce::String> listsShown(SynthAudioProcessor& synth, int layer)
    {
        std::map<juce::String, juce::String> out;
        const juce::String prefix = layer == 1 ? "pB." : "pA.";
        for (auto* base : synth.getParameters())
            if (auto* g = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(base); g != nullptr && g->paramID.startsWith(prefix)
                && g->isUsedByCurrentType())
                if (const int k = g->paramID.fromLastOccurrenceOf(".p", false, false).getIntValue() - 1;
                    k >= 0 && g->currentDescriptor().params[static_cast<std::size_t>(k)].unit == coolsynth::synth::v3::Unit::choice)
                    out[g->paramID.substring(3)] = g->getCurrentValueAsText();
        return out;
    }

    /** Where a list setting shows one choice and the engine reads another (its raw value): "id shows X, plays Y". */
    static juce::StringArray disagreements(SynthAudioProcessor& synth)
    {
        juce::StringArray out;
        for (int layer = 0; layer < 2; ++layer)
            for (const auto& [id, shown] : listsShown(synth, layer))
            {
                const auto full = juce::String(layer == 1 ? "pB." : "pA.") + id;
                auto* p = synth.getValueTreeState().getParameter(full);
                const auto plays = p->getText(synth.getValueTreeState().getRawParameterValue(full)->load(), 64);
                if (plays != shown)
                    out.add(full + " shows " + shown + ", plays " + plays);
            }
        return out;
    }

    REVIEW_TEST_APART void listsPlayWhatTheyShow()
    {
        beginTest("Every list setting plays the choice it shows and keeps the source's, after each way a sound arrives (WP15 E2)");
        namespace clip = coolsynth::ui::clip;
        using Spot = clip::Spot;
        clip::keepInProgramForTesting();
        const int reese = presetIndex("Reese");
        for (const juce::String nameText : { "808 Boom", "Glockenspiel", "Basic Grain", "Basic Wavetable" }) // 808 Boom since Succession 808 left (0.26.0)
        {
            const int s = presetIndex(nameText);
            expect(s >= 0, nameText);
            if (s < 0)
                continue;
            auto source = std::make_unique<SynthAudioProcessor>();
            source->setCurrentProgram(s);
            const auto want = listsShown(*source, 0);
            auto synth = std::make_unique<SynthAudioProcessor>();
            const auto check = [&](const juce::String& after, int layer, const std::map<juce::String, juce::String>& expected)
            {
                const auto wrong = disagreements(*synth);
                expect(wrong.isEmpty(), nameText + ", " + after + ": " + wrong.joinIntoString("; "));
                const auto shown = listsShown(*synth, layer);
                juce::StringArray lost;
                for (const auto& [id, text] : expected)
                    if (const auto at = shown.find(id); at == shown.end() || at->second != text)
                        lost.add(id + " " + text + " now " + (at == shown.end() ? juce::String("(none)") : at->second));
                expect(lost.isEmpty(), nameText + ", " + after + ", as the source: " + lost.joinIntoString("; "));
            };
            expect(disagreements(*source).isEmpty(), nameText + " loaded whole into a new CoolSynth: " + disagreements(*source).joinIntoString("; "));

            synth->setCurrentProgram(reese);
            synth->loadSound(s);
            check("a whole load", 0, want);
            expect(synth->undo(), "undo");
            check("undo", 0, listsShown(*synth, 0));
            expect(synth->redo(), "redo");
            check("redo", 0, want);

            synth->setCurrentProgram(reese);
            synth->loadSoundIntoLayer(s, 1);
            check("a load into B", 1, want);
            synth->swapLayers();
            check("Swap", 0, want);
            synth->copyLayer(0, 1);
            check("Copy A to B", 1, want);
            gestured(*synth, "pA.mix.level", 0.3f);
            expect(synth->revertToLoaded(), "Revert");
            check("Revert", 0, want);
            synth->clearLayer(1);
            check("Clear", 0, want);

            synth->setCurrentProgram(reese);
            juce::String said;
            const auto copied = clip::copy(*source, Spot { Spot::Kind::source, 0, 1 }, false);
            expect(clip::paste(*synth, copied, Spot { Spot::Kind::source, 1, 1 }, said), "Paste: " + said);
            std::map<juce::String, juce::String> g1;
            for (const auto& [id, text] : want)
                if (id.startsWith("g1."))
                    g1[id] = text;
            check("Paste of G1 into B", 1, g1);
            clip::reset(*synth, Spot { Spot::Kind::source, 1, 1 });
            check("the slot's Reset", 1, {});

            juce::MemoryBlock state;
            source->getStateInformation(state);
            synth->setCurrentProgram(reese);
            synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            check("a host's state restore", 0, want);
            synth->resetSound();
            check("Reset sound", 0, listsShown(*synth, 0));
        }
    }
};

static LoadingStateTests loadingStateTests;

/** WP14 bundle 4's rules: the arrows, the list and a host's program change load the whole sound; a sound whose library
    instrument is missing is named so. On the heap (MSVC Debug). */
class LoadingTargetTests final : public juce::UnitTest
{
public:
    LoadingTargetTests() : juce::UnitTest("Loading (WP14): whole loads and missing instruments", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Reese"));
        synth->getInterfaceModel().setLoadLayer(0);
        wholeByDefault(*synth);
        missingInstrument();
    }

private:
    static void twoLayers(SynthAudioProcessor& synth)
    {
        synth.setCurrentProgram(presetIndex("Reese"));
        synth.loadSoundIntoLayer(presetIndex("Glass Bell"), 1);
    }

    REVIEW_TEST_APART void wholeByDefault(SynthAudioProcessor& synth)
    {
        auto& model = synth.getInterfaceModel();
        beginTest("The top bar's arrows, the list's arrows and the MiniLab's browse knob load the whole sound (WP14)");
        twoLayers(synth);
        model.stepSound(1);
        expect(synth.layerSound(0).name != "Reese", "the next sound: " + synth.layerSound(0).name);
        expect(synth.layerSound(1).name != "Glass Bell" && (synth.layerSound(1).name.isEmpty() || synth.layerSound(1).combinedWith(synth.layerSound(0))),
               "layer B is the new sound's: " + synth.layerSound(1).name);
        expect(synth.undo() && synth.layerSound(1).name == "Glass Bell", "one undo step");
        while (model.inCategory())
            model.browserBack();
        model.clickBrowserRow(model.browserList().rows.indexOf("Main Stage"));
        model.cursorBrowser(1);
        expect(synth.layerSound(1).name != "Glass Bell", "the list's cursor loads whole: B " + synth.layerSound(1).name);
        while (model.inCategory())
            model.browserBack();

        beginTest("A host's program change loads the whole sound, as it did (WP14 names it)");
        twoLayers(synth);
        synth.setCurrentProgram(presetIndex("Moog Bass"));
        expect(synth.layerSound(0).name == "Moog Bass" && synth.layerSound(1).name.isEmpty(), "whole");
    }

    REVIEW_TEST_APART void missingInstrument()
    {
        beginTest("A sound whose library instrument is not installed names it (WP14)");
        namespace sv3 = coolsynth::synth::v3;
        auto& library = sv3::SampleLibrary::instance();
        const auto root = library.root();
        const auto nowhere = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no library");
        (void) nowhere.createDirectory();
        library.setRoot(nowhere);
        const int steinway = presetIndex("Steinway Grand");
        expectEquals(SynthAudioProcessor::missingInstrumentOf(steinway), juce::String("Steinway Grand"), "the instrument named");
        expectEquals(SynthAudioProcessor::missingInstrumentOf(presetIndex("Reese")), juce::String(), "a sound with no instrument");
        library.setRoot(root);
        (void) nowhere.deleteRecursively();
        if (library.installed(sv3::InstrumentCatalogue::instance().find("steinway-grand"), 0))
            expectEquals(SynthAudioProcessor::missingInstrumentOf(steinway), juce::String(), "installed: nothing missing");
    }
};

static LoadingTargetTests loadingTargetTests;

/*
    The keeping review's loading findings (WP15 K, docs/design/interface-packages/WP15-ux-review-keeping-and-controllers.md)
    and the loading paper's last design that confuses: a host's program change is one undo step (WP14); a refused project
    is kept as it came and a later version opens 0.9.0's (K1); an audition is never saved (K2); a saved sound named
    "Init" stays (K4); a host's restore drops the Undo row's kept edit (K6); a saved sound whose file is gone is never
    taken for a factory one (K7); the host's program numbers keep 0.9.0's places (K17).
*/
class LoadingKeepingTests final : public juce::UnitTest
{
public:
    LoadingKeepingTests() : juce::UnitTest("Loading (WP15 K): keeping a project, a host's program change", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth keeping tests");
        (void) folder.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        programChangeUndo();
        refusedKept();
        laterVersion();
        auditionNotSaved();
        savedInit();
        restoreDropsRecall();
        fileMissing();
        programNumbers();
        coolsynth::presets::MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }

private:
    juce::File folder;

    static juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    static std::unique_ptr<juce::XmlElement> xmlOf(const juce::MemoryBlock& block)
    {
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    static juce::MemoryBlock blockOf(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    static void restore(SynthAudioProcessor& synth, const juce::MemoryBlock& block)
    {
        synth.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    }

    REVIEW_TEST_APART void programChangeUndo()
    {
        beginTest("A host's program change is one undo step, as every other load (WP14)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Reese"));
        synth->setCurrentProgram(presetIndex("Supersaw"));
        expectEquals(synth->getPatchName(), juce::String("Supersaw"));
        expect(synth->canUndo(), "a step");
        expectEquals(synth->getUndoLabel(), juce::String("Load Supersaw"));
        expect(synth->undo() && synth->getPatchName() == "Reese", "Ctrl+Z: Reese again, " + synth->getPatchName());
        expectEquals(synth->getCurrentProgram(), presetIndex("Reese"), "and the host's program with it");
    }

    REVIEW_TEST_APART void refusedKept()
    {
        beginTest("K1: a refused project is handed back as it came until a load or an edit, and says it is kept");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(presetIndex("Glass Bell"));
        for (const int version : { 20, 9, SynthAudioProcessor::stateFormatVersion() + 1 }) // the next version, newer than this one (was 29 written out)
        {
            auto xml = xmlOf(stateOf(*source));
            xml->setAttribute("formatVersion", version);
            xml->setAttribute("readableFrom", version); // the newer one not readable by this version (1.0)
            const auto old = blockOf(*xml);
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Reese"));
            restore(*synth, old);
            const auto said = synth->takeStateNotice();
            expect(said.contains(version < 21 ? "older" : "newer") && said.contains("not loaded, kept untouched"), said);
            expectEquals(synth->getPatchName(), juce::String("Reese"), "the sound it had plays on");
            expect(synth->keepsRefusedState(), "kept");
            expect(stateOf(*synth) == old, "version " + juce::String(version) + ": the host's next save writes the project back as it came");
            expect(stateOf(*synth) == old, "and the one after");
            if (version == 20)
            {
                gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
                expect(! synth->keepsRefusedState(), "an edit on purpose: the sound is the player's now");
                expect(xmlOf(stateOf(*synth))->getIntAttribute("formatVersion") == SynthAudioProcessor::stateFormatVersion(), "saved as this version");
            }
            else
            {
                synth->loadSound(presetIndex("Supersaw"));
                expect(! synth->keepsRefusedState() && xmlOf(stateOf(*synth))->getStringAttribute("patchName") == "Supersaw", "a load: saved as loaded");
            }
        }
        // a state of another kind's is refused with words too, and kept
        auto xml = xmlOf(stateOf(*source));
        xml->setAttribute("stateType", "Other");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto other = blockOf(*xml);
        restore(*synth, other);
        expect(synth->takeStateNotice().contains("could not be read"), "said");
        expect(stateOf(*synth) == other, "kept");
    }

    REVIEW_TEST_APART void laterVersion()
    {
        beginTest("K1: a later version that adds a setting opens 0.9.0's projects and saved sounds, the new setting at its default");
        // the cause: setStateInformation took only its own version, and the state had to name every known setting
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(presetIndex("Glass Bell"));
        gestured(*source, "pA.mix.level", 0.3f);
        gestured(*source, "pA.g1.p1", 0.7f);
        auto xml = xmlOf(stateOf(*source));
        expectEquals(xml->getIntAttribute("formatVersion"), 34, "this version (0.35.0)");
        // a setting 0.9.0 did not have: taken out of its state
        auto* parameters = xml->getChildByName(source->getParameterStateTypeName());
        for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
            if (child->getStringAttribute("id") == "pA.mix.level")
            {
                parameters->removeChildElement(child, true);
                break;
            }
        const auto old = blockOf(*xml);

        auto same = std::make_unique<SynthAudioProcessor>();
        restore(*same, old);
        expect(same->takeStateNotice().isNotEmpty() && same->keepsRefusedState(), "this version still names every setting: refused");

        SynthAudioProcessor::setStateFormatVersionForTesting(35); // a later version than 0.35.0, which writes 34
        auto later = std::make_unique<SynthAudioProcessor>();
        restore(*later, old);
        expect(later->takeStateNotice().isEmpty() && ! later->keepsRefusedState(), "a later version opens it");
        expectEquals(later->getPatchName(), juce::String("Glass Bell"));
        auto* level = later->getValueTreeState().getParameter("pA.mix.level");
        expectWithinAbsoluteError(level->getValue(), level->getDefaultValue(), 1.0e-5f, "the setting it did not name: its default");
        expectWithinAbsoluteError(valueOf(*later, "pA.g1.p1"), valueOf(*source, "pA.g1.p1"), 1.0e-4f, "the rest as saved");
        expectEquals(xmlOf(stateOf(*later))->getIntAttribute("formatVersion"), 35, "saved again as the later version");
        // 0.9.0's own files too
        for (const juce::String nameText : { "kalimba-conservatory.xml", "reese-glass-bell-edited.xml" })
            if (const auto file = juce::parseXML(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0").getChildFile(nameText)))
            {
                auto opened = std::make_unique<SynthAudioProcessor>();
                restore(*opened, blockOf(*file));
                expect(opened->takeStateNotice().isEmpty() && opened->getPatchName().isNotEmpty() && opened->getPatchName() != "Init",
                       nameText + " opens in a later version: " + opened->getPatchName());
            }
        // newer than the later version: refused
        xml->setAttribute("formatVersion", 36);
        xml->setAttribute("readableFrom", 36); // and not readable by it (1.0)
        auto newer = std::make_unique<SynthAudioProcessor>();
        restore(*newer, blockOf(*xml));
        expect(newer->takeStateNotice().contains("newer"), "newer still refused");
        SynthAudioProcessor::setStateFormatVersionForTesting(0);
        expectEquals(SynthAudioProcessor::stateFormatVersion(), 34); // 0.35.0

        // a saved sound of an older version from 0.9.0's on is read as such; one before it refused
        auto patch = coolsynth::presets::createWrappedPatchXml(*source->createParameterStateXml(), source->getParameterStateTypeName());
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        expect(parsed.succeeded() && ! parsed.olderVersion, "this version's sound");
        patch->setAttribute("formatVersion", coolsynth::presets::oldestLoadablePatchVersion - 1);
        expect(coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName()).error
               == coolsynth::presets::PatchStateError::unsupportedFormatVersion, "before 0.9.0's: refused");
        // the shared reader takes a missing setting at its default when told the sound is older
        auto stateXml = source->createParameterStateXml();
        for (auto* child : stateXml->getChildWithTagNameIterator("PARAM"))
            if (child->getStringAttribute("id") == "pA.mix.level")
            {
                stateXml->removeChildElement(child, true);
                break;
            }
        auto reader = std::make_unique<SynthAudioProcessor>();
        expect(! reader->applyParameterStateXml(*stateXml), "as this version: refused");
        expect(reader->applyParameterStateXml(*stateXml, true), "as an older one: read");
    }

    REVIEW_TEST_APART void auditionNotSaved()
    {
        beginTest("K2: an audition is never saved: the host's save ends it first");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Reese"));
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        const float edited = valueOf(*synth, "pA.g1.p1");
        synth->keepSoundForPreview();
        synth->setCurrentProgram(presetIndex("Glass Bell")); // the audition's load
        expect(synth->previewKeeps());
        const auto saved = xmlOf(stateOf(*synth));
        expectEquals(saved->getStringAttribute("patchName"), juce::String("Reese"), "the host's save writes the sound in work");
        expect(! synth->previewKeeps(), "the audition ended");
        expectWithinAbsoluteError(valueOf(*synth, "pA.g1.p1"), edited, 1.0e-4f, "the edit back");
    }

    REVIEW_TEST_APART void savedInit()
    {
        beginTest("K4: a saved sound the player named \"Init\" reopens as Init; only the untouched old default gives way to Reese");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Glass Bell"));
        expect(synth->saveMySound("Init", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth->loadMySound(coolsynth::presets::MySounds::fileFor("Init")));
        expectEquals(synth->getPatchName(), juce::String("Init"));
        const auto state = stateOf(*synth);
        expect(! SynthAudioProcessor::isOldDefaultState(*xmlOf(state)), "not the old default");
        auto again = std::make_unique<SynthAudioProcessor>();
        again->swapOldDefaultForTesting(true); // as in a host
        restore(*again, state);
        expectEquals(again->getPatchName(), juce::String("Init"), "reopened as saved");
        // the old default: "Init", untouched, no layer named, no file
        auto old = xmlOf(state);
        old->removeAttribute("layerA");
        old->removeAttribute("layerB");
        old->removeAttribute("mySound");
        old->removeAttribute("layerAFile");
        old->removeAttribute("layerBFile");
        expect(SynthAudioProcessor::isOldDefaultState(*old));
        auto fresh = std::make_unique<SynthAudioProcessor>();
        fresh->swapOldDefaultForTesting(true);
        restore(*fresh, blockOf(*old));
        expectEquals(fresh->getPatchName(), juce::String(SynthAudioProcessor::startSoundName), "the old default: the start sound");
    }

    REVIEW_TEST_APART void restoreDropsRecall()
    {
        beginTest("K6: a host's restore drops the Undo row's kept edit and an audition's kept sound");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Reese"));
        const auto other = stateOf(*synth);
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        synth->keepEditForRecall();
        synth->loadSound(presetIndex("Supersaw"));
        expect(synth->hasEditRecall(), "the row offers the edit");
        synth->keepSoundForPreview();
        synth->loadSound(presetIndex("Glass Bell"));
        restore(*synth, other); // the host's undo, or another preset of the host's
        expect(! synth->hasEditRecall(), "the row is gone");
        expect(! synth->previewKeeps(), "nothing kept for an audition");
        expectEquals(synth->getPatchName(), juce::String("Reese"));
        // the Undo row's own restore keeps working
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        synth->keepEditForRecall();
        synth->loadSound(presetIndex("Supersaw"));
        expect(synth->restoreEditRecall() && synth->getPatchName() == "Reese" && synth->isPatchDirty(), "the Undo row still brings the edit back");
    }

    REVIEW_TEST_APART void fileMissing()
    {
        beginTest("K7: a saved sound whose file is gone is named as saved with \"(file missing)\", never as the factory sound of its name");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        gestured(*synth, "pA.g1.p1", otherThan(valueOf(*synth, "pA.g1.p1")));
        expectEquals(coolsynth::presets::MySounds::proposedName("Supersaw"), juce::String("Supersaw 2"), "Save sound proposes another name");
        expectEquals(coolsynth::presets::MySounds::proposedName("My Pad"), juce::String("My Pad"), "an own name as it is");
        expect(synth->saveMySound("Supersaw", false) == SynthAudioProcessor::SaveResult::saved, "saved under the factory name anyway");
        const auto file = coolsynth::presets::MySounds::fileFor("Supersaw");
        expect(synth->loadMySound(file));
        const auto state = stateOf(*synth);
        expectEquals(coolsynth::presets::MySounds::proposedName("Supersaw"), juce::String("Supersaw 2"));
        expect(synth->saveMySound("Supersaw 2", false) == SynthAudioProcessor::SaveResult::saved);
        expectEquals(coolsynth::presets::MySounds::proposedName("Supersaw"), juce::String("Supersaw 3"), "a saved Supersaw 2: the next number");
        expect(file.deleteFile(), "the file gone");
        auto again = std::make_unique<SynthAudioProcessor>();
        restore(*again, state);
        expectEquals(again->getPatchName(), juce::String("Supersaw (file missing)"));
        expectEquals(again->layerSound(0).program, -1, "no factory sound");
        expectEquals(again->layerSound(0).name, juce::String("Supersaw (file missing)"));
        expectWithinAbsoluteError(valueOf(*again, "pA.g1.p1"), valueOf(*synth, "pA.g1.p1"), 1.0e-4f, "its settings are the project's");

        // in one layer: B a saved sound whose file is gone
        synth->setCurrentProgram(presetIndex("Reese"));
        expect(synth->saveMySound("Supersaw", false) == SynthAudioProcessor::SaveResult::saved);
        synth->setCurrentProgram(presetIndex("Moog Bass"));
        expect(synth->loadMySoundIntoLayer(coolsynth::presets::MySounds::fileFor("Supersaw"), 1));
        const auto two = stateOf(*synth);
        expect(coolsynth::presets::MySounds::fileFor("Supersaw").deleteFile());
        auto both = std::make_unique<SynthAudioProcessor>();
        restore(*both, two);
        expectEquals(both->layerSound(1).name, juce::String("Supersaw (file missing)"));
        expectEquals(both->layerSound(1).program, -1);
        expectEquals(both->getPatchName(), juce::String("Moog Bass + Supersaw (file missing)"));
    }

    REVIEW_TEST_APART void programNumbers()
    {
        beginTest("K17: the host's program numbers keep 0.9.0's places; a sound added goes after them");
        const auto order = coolsynth::presets::programOrder090();
        expectEquals(order.size(), 209, "0.9.0 had 209 sounds");
        expect(coolsynth::presets::getFactoryPresetCount() >= order.size());
        int same = 0;
        for (int i = 0; i < order.size(); ++i)
        {
            const auto& p = coolsynth::presets::getFactoryPreset(i);
            if (p.category + "/" + p.name == order[i])
                ++same;
            else
                expect(false, "program " + juce::String(i) + " is " + p.category + "/" + p.name + ", 0.9.0's was " + order[i]
                                  + " (keep every 0.9.0 sound in the bank)");
        }
        expectEquals(same, order.size());
        auto synth = std::make_unique<SynthAudioProcessor>();
        expect(synth->getProgramName(presetIn("Kalimba", "Conservatory")).contains("Kalimba"), "the host's list names it");
    }
};

static LoadingKeepingTests loadingKeepingTests;

/** The 0.9.1 bundle: a host's save on another thread while a load on the message thread lets a refused project's bytes
    go (TODO 60). (Its other half, Succession 808 playing the Kick's 808 model, left with the Kick in 0.21.0, D590.) */
class LoadingReleaseTests final : public juce::UnitTest
{
public:
    LoadingReleaseTests() : juce::UnitTest("Loading (0.9.1): a save during a load", "Interface") {}

    void runTest() override
    {
        saveDuringLoad();
    }

private:
    REVIEW_TEST_APART void saveDuringLoad()
    {
        beginTest("A host's save on another thread while a load lets a refused project's bytes go (TODO 60)");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(presetIndex("Glass Bell"));
        juce::MemoryBlock sourceState;
        source->getStateInformation(sourceState);
        auto xml = juce::AudioProcessor::getXmlFromBinary(sourceState.getData(), static_cast<int>(sourceState.getSize()));
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        xml->setAttribute("formatVersion", 9);
        // Large, so a copy takes long enough for a free on the other thread to land inside it.
        xml->setAttribute("padding", juce::String::repeatedString("x", 4 << 20));
        juce::MemoryBlock refused;
        juce::AudioProcessor::copyXmlToBinary(*xml, refused);

        auto synth = std::make_unique<SynthAudioProcessor>();
        std::atomic<bool> stop { false };
        std::atomic<int> saves { 0 }, empty { 0 }, torn { 0 };
        std::thread host([&]
        {
            while (! stop.load())
            {
                juce::MemoryBlock saved;
                synth->getStateInformation(saved);
                if (saved.getSize() == 0)
                    ++empty;
                else if (saved.getSize() == refused.getSize() && saved != refused)
                    ++torn; // read while the bytes were let go: freed memory, not the project
                ++saves;
            }
        });
        int kept = 0;
        for (int i = 0; i < 24; ++i)
        {
            synth->setStateInformation(refused.getData(), static_cast<int>(refused.getSize()));
            (void) synth->takeStateNotice();
            kept += synth->keepsRefusedState() ? 1 : 0;
            // the host's thread copying the kept bytes again and again: the load below lets them go in the middle of a copy
            const int seen = saves.load();
            const auto until = juce::Time::getMillisecondCounter() + 2000;
            while (saves.load() < seen + 3 && juce::Time::getMillisecondCounter() < until)
                std::this_thread::yield();
            synth->setCurrentProgram(presetIndex(i % 2 == 0 ? "Supersaw" : "Reese")); // a load lets the bytes go
        }
        stop.store(true);
        host.join();
        expectEquals(kept, 24, "each refused project kept until the load");
        expect(! synth->keepsRefusedState(), "and let go by it");
        expect(saves.load() > 0, "the host saved meanwhile");
        expectEquals(empty.load(), 0, "every save wrote a whole state");
        expectEquals(torn.load(), 0, "no save wrote the refused project's bytes half let go");
        logMessage("saves during the loads: " + juce::String(saves.load()));
    }
};

static LoadingReleaseTests loadingReleaseTests;

/** The 0.9.2 polish of the keeping paper: the window, the lid and the tab kept with the project; the host's preset
    field told of a load. Entered where a host's states enter: setStateInformation, the host's listener. */
class LoadingHostPolishTests final : public juce::UnitTest
{
public:
    LoadingHostPolishTests() : juce::UnitTest("Loading (0.9.2): the window kept, the host's preset field", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        windowKept();
        presetField();
    }

private:
    static juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    static void restore(SynthAudioProcessor& synth, const juce::MemoryBlock& block)
    {
        synth.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    }

    REVIEW_TEST_APART void windowKept()
    {
        beginTest("The lid, the tab, Into and the window's scale are kept with the project");
        auto synth = std::make_unique<SynthAudioProcessor>();
        juce::MemoryBlock saved;
        // 0.25.0 (D604): the lid is the Editor view, shown at first; the project keeps it as the player left it, here
        // turned from what it was
        const bool lidAtFirst = synth->getViewState().lidOpen;
        {
            // 0.32.0 (D647): Layer B on demand; a sound with an empty layer B falls back to layer A's tab, so B filled first
            if (synth->getInterfaceModel().layerEmpty(1))
                synth->loadSoundIntoLayer(presetIndex("Glass Bell"), 1);
            auto& view = synth->getViewState();
            view.showTab(1);
            view.lidOpen = ! lidAtFirst;
            view.playOpen = lidAtFirst; // the pair, exactly one on (D647)
            synth->keepEditorScale(0.75); // three quarters
            synth->getInterfaceModel().setLoadTarget(1); // the browser's Load into on B (0.9.6, TODO 62)
            saved = stateOf(*synth);
        }
        if (const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize())))
        {
            expect(xml->hasAttribute("panelLid") && xml->getBoolAttribute("panelLid", lidAtFirst) == ! lidAtFirst, "the lid as the player left it in the project");
            expectEquals(xml->getIntAttribute("panelTab", -1), 1, "on layer B");
            expectWithinAbsoluteError(xml->getDoubleAttribute("panelScale", 0.0), 0.75, 0.01, "at three quarters");
            expectEquals(xml->getIntAttribute("panelInto", -9), 1, "Into B in the project (0.9.6)");
            expectEquals(xml->getIntAttribute("formatVersion"), 34, "the project's format unchanged (34, 0.35.0)");
        }
        else
            expect(false, "the state reads");

        auto opened = std::make_unique<SynthAudioProcessor>();
        restore(*opened, saved);
        expect(opened->getViewState().lidOpen == ! lidAtFirst, "the project opens with the lid as it was left");
        expectEquals(opened->getViewState().tab, 1, "on layer B");
        expectEquals(opened->getInterfaceModel().loadTarget(), 1, "Into B as the project left it");
        expectWithinAbsoluteError(opened->keptEditorScale(), 0.75, 0.01, "the scale kept");

        beginTest("0.9.0's projects open as before");
        for (const juce::String nameText : { "kalimba-conservatory.xml", "reese-glass-bell-edited.xml" })
            if (const auto file = juce::parseXML(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0").getChildFile(nameText)))
            {
                auto old = std::make_unique<SynthAudioProcessor>();
                // 0.25.0 (D604): a 0.9.0 project holds no lid, so the Editor view stays as this computer had it (it
                // opened closed then, when the lid started closed)
                const bool lidBefore = old->getViewState().lidOpen;
                juce::MemoryBlock block;
                juce::AudioProcessor::copyXmlToBinary(*file, block);
                restore(*old, block);
                expect(old->takeStateNotice().isEmpty() && old->getPatchName().isNotEmpty(), nameText + " loads: " + old->getPatchName());
                expect(old->getViewState().lidOpen == lidBefore, nameText + ": the Editor view as it was, the project holding no lid");
                expectWithinAbsoluteError(old->keptEditorScale(), 1.0, 1.0e-9, nameText + ": scale 1");
                expectEquals(old->getInterfaceModel().loadTarget(), -1, nameText + ": no Into in it, Whole");
            }
    }

    REVIEW_TEST_APART void presetField()
    {
        beginTest("A load from the panel tells the host's preset field; nothing changed, nothing told");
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
        auto synth = std::make_unique<SynthAudioProcessor>();
        Host host;
        synth->addListener(&host);
        expect(! synth->tellHostOfProgram(), "nothing loaded: nothing told");
        synth->loadSound(presetIndex("Reese"));
        expect(synth->tellHostOfProgram(), "a load: told");
        expectEquals(host.programs, 1, "the host heard the program changed");
        expectEquals(synth->getCurrentProgram(), presetIndex("Reese"), "and reads Reese's");
        expect(! synth->tellHostOfProgram(), "once");
        synth->setCurrentProgram(presetIndex("Supersaw"));
        (void) synth->tellHostOfProgram(); // the host's own change, told back: the VST3 wrapper sends nothing when equal
        expectEquals(host.programs, 2);
        synth->removeListener(&host);
    }
};

static LoadingHostPolishTests loadingHostPolishTests;
