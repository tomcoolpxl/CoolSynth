// 0.10.3 "pins" (WP31, D502, docs/design/interface-packages/WP31-redesign-release-4-pins.md): any setting with a knob
// pinned to one of the eight knobs. Its storage on the four places (the host state, a My Sound file, the undo step,
// Revert's record), the load rules, the mirror between a knob and its setting both ways without a loop, the defaults of
// a free 5 to 8, the host's names, and what type changes, swaps, layer loads and copies do to a pin. A pinned state read
// as 0.9.7 reads it (the pin attributes passed over). Group "Pins". One UnitTest class each, the processors on the heap
// (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "synth/v3/Modulation.h"
#include "interface/SlotClipboard.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/PatchState.h"

namespace
{
    namespace pv3 = coolsynth::parameters::v3;
    namespace ids = coolsynth::parameters::ids;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return 0;
    }

    juce::RangedAudioParameter* param(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    pv3::MacroParameter* knob(SynthAudioProcessor& synth, int k) { return dynamic_cast<pv3::MacroParameter*>(param(synth, pv3::macroParameterId(k))); }

    /** A slot set to a type by name, as the type menu does (one undo step). */
    void setType(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& typeName)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(param(synth, prefix + ".type"));
        if (type != nullptr && type->choices.contains(typeName))
            synth.getInterfaceModel().changeType(prefix + ".type", type->choices.indexOf(typeName), "Type");
    }

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(param(synth, prefix + ".type"));
        return type != nullptr ? type->getCurrentChoiceName() : juce::String();
    }

    /** Supersaw with layer A's P1 a Ladder, the WP's own example: `pin1="pA.p1.p1=Ladder"`. */
    std::unique_ptr<SynthAudioProcessor> makeLadderSound()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        setType(*synth, "pA.p1", "Ladder");
        return synth;
    }

    std::unique_ptr<juce::XmlElement> stateXml(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    void giveState(SynthAudioProcessor& synth, const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        synth.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    }

    struct Counter final : juce::AudioProcessorParameter::Listener
    {
        int changes = 0;
        float last = -1.0f;
        void parameterValueChanged(int, float v) override
        {
            ++changes;
            last = v;
        }
        void parameterGestureChanged(int, bool) override {}
    };
}

class PinsStorageTests final : public juce::UnitTest
{
public:
    PinsStorageTests() : juce::UnitTest("Pins: storage, undo and Revert", "Pins") {}

    void runTest() override
    {
        const juce::String cutoff = "pA.p1.p1";
        auto synth = makeLadderSound();
        auto& s = *synth;

        beginTest("Pin to knob: one undo step, the pin and the host's name");
        expectEquals(typeOf(s, "pA.p1"), juce::String("Ladder"));
        expect(s.canPin(cutoff), "Cutoff can be pinned");
        expect(! s.canPin("macro3") && ! s.canPin("pA.mod1.amount") && ! s.canPin("pA.mod1.via") && ! s.canPin("pA.p1.type"),
               "not the eight, the Matrix's amounts, Scaled by, a type");
        s.pinToKnob(cutoff, 0);
        expectEquals(s.pinOf(0).parameterId, cutoff);
        expectEquals(s.pinOf(0).slotType, juce::String("Ladder"));
        expect(s.knobTarget(0) == param(s, cutoff), "knob 1 moves Cutoff");
        expect(knob(s, 1)->target() == param(s, cutoff), "the host's knob 1 is Cutoff");
        expectEquals(knob(s, 1)->getName(64), juce::String("1 Cutoff"), "the host's lane");
        expectEquals(knob(s, 1)->getCurrentValueAsText(), param(s, cutoff)->getCurrentValueAsText(), "its value in the setting's words");
        expectEquals(s.pinnedKnobOf(cutoff), 0);
        expect(s.isPatchDirty(), "the sound reads edited");

        beginTest("One setting, one knob: pinning again moves the pin");
        s.pinToKnob(cutoff, 2);
        expect(s.pinOf(0).empty() && s.pinOf(2).parameterId == cutoff, "on knob 3 now, knob 1 free");
        expect(s.undo(), "undo the move");
        expect(s.pinOf(0).parameterId == cutoff && s.pinOf(2).empty(), "back on knob 1");

        beginTest("Undo and redo bring the pin and take it");
        expect(s.undo(), "undo the pin");
        expect(s.pinOf(0).empty(), "no pin");
        expect(knob(s, 1)->target() == nullptr, "knob 1 a macro again");
        expect(s.redo(), "redo");
        expectEquals(s.pinOf(0).parameterId, cutoff);
        expect(knob(s, 1)->target() == param(s, cutoff));

        beginTest("Unpin: one step; the notice's Undo brings it back");
        s.unpinKnob(0);
        expect(s.pinOf(0).empty());
        expect(s.undo());
        expectEquals(s.pinOf(0).parameterId, cutoff);

        beginTest("The host state keeps the pin and gives it back");
        const auto xml = stateXml(s);
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        expectEquals(xml->getStringAttribute("pin1"), juce::String("pA.p1.p1=Ladder"));
        for (int k = 2; k <= 8; ++k)
            expect(! xml->hasAttribute("pin" + juce::String(k)), "no attribute for a knob without a pin");
        {
            auto other = std::make_unique<SynthAudioProcessor>();
            giveState(*other, *xml);
            expectEquals(other->pinOf(0).parameterId, cutoff, "the reopened project's pin");
            expect(other->knobTarget(0) == param(*other, cutoff));
            expectEquals(knob(*other, 1)->getName(64), juce::String("1 Cutoff"));
            expect(other->takeStateNotice().isEmpty(), "no notice");
        }

        beginTest("The undo step's SOUND and Revert's record carry the pins");
        {
            // a fresh load: nothing pinned; pinned, Revert takes the pin with the edit
            auto r = makeLadderSound();
            r->setCurrentProgram(presetNamed("Supersaw"));
            setType(*r, "pA.p1", "Ladder");
            r->pinToKnob(cutoff, 1);
            expect(r->revertToLoaded(), "Revert");
            expect(r->pinOf(1).empty(), "Revert goes back to the sound as loaded: no pin");
            expect(r->undo(), "Undo the Revert");
            expectEquals(r->pinOf(1).parameterId, cutoff, "the pin back");
        }

        beginTest("A My Sound file keeps the pin; loaded whole it brings it, and Revert goes back to it");
        {
            using coolsynth::presets::MySounds;
            const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth pins My Sounds");
            (void) folder.deleteRecursively();
            MySounds::setFolderForTesting(folder);
            expect(s.saveMySound("Pinned Cutoff", false) == SynthAudioProcessor::SaveResult::saved);
            const auto file = MySounds::fileFor("Pinned Cutoff");
            const auto root = juce::parseXML(file);
            expect(root != nullptr && root->getStringAttribute("pin1") == "pA.p1.p1=Ladder", "the file's pin1");
            auto other = std::make_unique<SynthAudioProcessor>();
            expect(other->loadMySound(file), "loaded");
            expectEquals(other->pinOf(0).parameterId, cutoff, "its pin");
            expect(other->knobTarget(0) == param(*other, cutoff));
            // unpinned and saved as a project: Revert's record keeps the loaded pin, and Revert brings it back
            other->unpinKnob(0);
            expect(other->pinOf(0).empty());
            const auto edited = stateXml(*other);
            const auto* revert = edited != nullptr ? edited->getChildByName("REVERT") : nullptr;
            expect(revert != nullptr && revert->getStringAttribute("pin1") == "pA.p1.p1=Ladder",
                   "REVERT's pin1: " + (revert != nullptr ? revert->getStringAttribute("pin1") : juce::String("none")));
            {
                auto reopened = std::make_unique<SynthAudioProcessor>();
                giveState(*reopened, *edited);
                expect(reopened->pinOf(0).empty(), "the project as saved: unpinned");
                expect(reopened->revertToLoaded(), "Revert in the reopened project");
                expectEquals(reopened->pinOf(0).parameterId, cutoff, "Revert brings the loaded pin back");
            }
            expect(other->revertToLoaded(), "Revert");
            expectEquals(other->pinOf(0).parameterId, cutoff, "Revert brings the loaded pin back");
            other->setCurrentProgram(presetNamed("Supersaw"));
            expect(other->pinOf(0).empty(), "a factory sound brings none");
            MySounds::setFolderForTesting({});
            (void) folder.deleteRecursively();
        }
    }
};

class PinsOldVersionTests final : public juce::UnitTest
{
public:
    PinsOldVersionTests() : juce::UnitTest("Pins: a pinned sound in 0.9.7", "Pins") {}

    void runTest() override
    {
        // 0.9.7 reads a state of version 23 and a patch of version 22 (git show v0.9.7: processorStateFormatVersion 23,
        // patchFormatVersion 22) and reads its attributes by name: the pin attributes are passed over. Here the pinned
        // state's versions, its elements beside an unpinned one's, and the state as 0.9.7 sees it (the pin attributes
        // gone) loaded: no refusal, no notice, the sound as saved, the knob a free one.
        beginTest("The versions 28 and 27 since 0.27.0 (D626; 23 and 22 when pins came); no new element, only the pin attributes");
        auto synth = makeLadderSound();
        auto& s = *synth;
        const auto before = stateXml(s);
        s.pinToKnob("pA.p1.p1", 0);
        param(s, "pA.p1.p1")->setValueNotifyingHost(0.37f);
        const auto pinned = stateXml(s);
        expect(before != nullptr && pinned != nullptr);
        if (before == nullptr || pinned == nullptr)
            return;

        expectEquals(pinned->getIntAttribute("formatVersion"), 34, "the state's version (0.35.0)");
        expectEquals(SynthAudioProcessor::stateFormatVersion(), 34);
        expectEquals(coolsynth::presets::patchFormatVersion, 33);
        juce::StringArray tagsBefore, tagsPinned;
        for (auto* child : before->getChildIterator())
            tagsBefore.add(child->getTagName());
        for (auto* child : pinned->getChildIterator())
            tagsPinned.add(child->getTagName());
        tagsBefore.removeString("REVERT");
        tagsPinned.removeString("REVERT"); // an edited sound keeps Revert's record, as 0.10.2's did
        expectEquals(tagsPinned.joinIntoString(","), tagsBefore.joinIntoString(","), "the same child elements");
        juce::StringArray added;
        for (int i = 0; i < pinned->getNumAttributes(); ++i)
            if (! before->hasAttribute(pinned->getAttributeName(i)))
                added.add(pinned->getAttributeName(i));
        added.removeString("editedParts");
        added.removeString("loaded");
        expectEquals(added.joinIntoString(","), juce::String("pin1"), "the root's new attributes");

        beginTest("Read as 0.9.7 reads it: the sound loads without its pin and without an error");
        auto old = std::make_unique<juce::XmlElement>(*pinned);
        for (int k = 1; k <= 8; ++k)
            old->removeAttribute("pin" + juce::String(k));
        if (auto* revert = old->getChildByName("REVERT"))
            for (int k = 1; k <= 8; ++k)
                revert->removeAttribute("pin" + juce::String(k));
        auto other = std::make_unique<SynthAudioProcessor>();
        giveState(*other, *old);
        expect(other->takeStateNotice().isEmpty(), "no refusal");
        expect(other->pinOf(0).empty(), "no pin");
        expectWithinAbsoluteError(param(*other, "pA.p1.p1")->getValue(), param(s, "pA.p1.p1")->getValue(), 1.0e-6f, "Cutoff as saved");
        expect(! other->layerReadsMacro(0, 0) && ! other->layerReadsMacro(1, 0), "knob 1 moves nothing: the sound plays as saved");
        expectEquals(other->getPatchName(), s.getPatchName());
    }
};

class PinsLoadRulesTests final : public juce::UnitTest
{
public:
    PinsLoadRulesTests() : juce::UnitTest("Pins: load rules", "Pins") {}

    void runTest() override
    {
        beginTest("An unknown setting, a slot of another type: the pin goes");
        auto synth = makeLadderSound();
        auto& s = *synth;
        const auto base = stateXml(s);
        if (base == nullptr)
        {
            expect(false, "a state");
            return;
        }
        const auto loadWith = [&](const juce::StringPairArray& pins)
        {
            auto xml = std::make_unique<juce::XmlElement>(*base);
            for (const auto& key : pins.getAllKeys())
                xml->setAttribute(key, pins[key]);
            auto p = std::make_unique<SynthAudioProcessor>();
            giveState(*p, *xml);
            return p;
        };

        {
            juce::StringPairArray pins;
            pins.set("pin1", "pA.nothing=");
            pins.set("pin2", "pA.p1.p1=Comb");
            pins.set("pin5", "brightness="); // knobs 1 to 4 are Supersaw's macros: a free knob
            auto p = loadWith(pins);
            expect(p->pinOf(0).empty(), "unknown");
            expect(p->pinOf(1).empty(), "another type");
            expectEquals(p->pinOf(4).parameterId, juce::String(ids::brightness), "a sound's own setting");
            expect(p->takeStateNotice().isEmpty(), "no refusal for a dropped pin");
        }

        beginTest("The same setting on two knobs keeps the lower; a knob a routing reads keeps its macro");
        {
            juce::StringPairArray pins;
            pins.set("pin8", "space="); // two free knobs, 6 and 8
            pins.set("pin6", "space=");
            int read = -1;
            for (int k = 0; k < 8 && read < 0; ++k)
                if (s.layerReadsMacro(0, k) || s.layerReadsMacro(1, k))
                    read = k;
            if (read >= 0 && read != 5 && read != 7)
                pins.set("pin" + juce::String(read + 1), "pA.voice.glide=");
            auto p = loadWith(pins);
            expectEquals(p->pinOf(5).parameterId, juce::String(ids::space), "knob 6 keeps it");
            expect(p->pinOf(7).empty(), "knob 8's goes");
            expect(read >= 0, "Supersaw reads a macro");
            if (read >= 0 && read != 5 && read != 7)
                expect(p->pinOf(read).empty(), "the macro wins");
        }
    }
};

class PinsMirrorTests final : public juce::UnitTest
{
public:
    PinsMirrorTests() : juce::UnitTest("Pins: the knob and its setting mirror each other", "Pins") {}

    void runTest() override
    {
        const juce::String cutoff = "pA.p1.p1";
        auto synth = makeLadderSound();
        auto& s = *synth;
        s.pinToKnob(cutoff, 0);
        auto* proxy = knob(s, 1);
        auto* target = param(s, cutoff);
        s.mirrorPinsForTesting(); // settled
        Counter onKnob, onSetting;
        proxy->addListener(&onKnob);
        target->addListener(&onSetting);

        beginTest("Turning the knob moves the setting at the next block, once");
        const float written = target->getValue() < 0.5f ? 0.8f : 0.2f;
        logMessage("Cutoff before " + juce::String(target->getValue(), 4) + ", the knob written " + juce::String(written, 4));
        proxy->setValueNotifyingHost(written);
        expectEquals(onKnob.changes, 1, "the knob's own write");
        expectWithinAbsoluteError(proxy->getValue(), written, 1.0e-6f, "the knob shows its write while it waits");
        expect(std::abs(target->getValue() - written) > 1.0e-3f, "the setting waits for the block");
        s.mirrorPinsForTesting();
        expectWithinAbsoluteError(target->getValue(), written, 1.0e-3f, "the setting follows");
        expectEquals(onSetting.changes, 1, "the setting told once");
        expectEquals(onKnob.changes, 1, "and the knob not again: no echo");
        s.mirrorPinsForTesting();
        s.mirrorPinsForTesting();
        expectEquals(onSetting.changes + onKnob.changes, 2, "nothing more: no loop");

        beginTest("Turning the setting moves the knob's lane, once");
        target->setValueNotifyingHost(written < 0.5f ? 0.6f : 0.35f);
        expectEquals(onSetting.changes, 2);
        s.mirrorPinsForTesting();
        expectEquals(onKnob.changes, 2, "the knob's lane told");
        expectWithinAbsoluteError(onKnob.last, target->getValue(), 1.0e-6f, "with the setting's value");
        expectWithinAbsoluteError(proxy->getValue(), target->getValue(), 1.0e-6f);
        expectEquals(onSetting.changes, 2, "the setting not again");
        s.mirrorPinsForTesting();
        expectEquals(onSetting.changes + onKnob.changes, 4, "nothing more: no loop");

        beginTest("A write with no block to take it is set after 50 ms by the timer, told at the next block");
        proxy->setValueNotifyingHost(0.4f);
        juce::Thread::sleep(60);
        s.applyLatePinWritesForTesting();
        expectWithinAbsoluteError(target->getValue(), 0.4f, 1.0e-3f, "set quietly");
        const int told = onSetting.changes;
        s.mirrorPinsForTesting();
        expectEquals(onSetting.changes, told + 1, "its lane hears it at the next block");

        beginTest("A state, a sound or an undo sets the values itself: no write is handed on");
        {
            const float now = target->getValue();
            const auto xml = stateXml(s);
            proxy->setValueNotifyingHost(0.9f);
            giveState(s, *xml);
            s.mirrorPinsForTesting();
            expectWithinAbsoluteError(target->getValue(), now, 1.0e-4f, "the state's Cutoff, not the knob's write");
        }

        beginTest("Its text and typed value are the setting's");
        expectEquals(proxy->getText(0.5f, 64), target->getText(0.5f, 64));
        expectWithinAbsoluteError(proxy->getValueForText(target->getText(0.3f, 64)), target->getValueForText(target->getText(0.3f, 64)), 1.0e-6f);
        // 0.10.4: a host's reset on the lane puts the setting at its start; the knob's own start stays 0
        expectEquals(static_cast<juce::AudioProcessorParameter*>(proxy)->getDefaultValue(), target->getDefaultValue(), "the lane's default is the setting's");
        expectEquals(proxy->ownDefaultValue(), 0.0f, "the knob's own start stays");

        beginTest("The host's parameters: the same IDs, kinds and ranges");
        expect(dynamic_cast<juce::AudioParameterFloat*>(proxy) != nullptr, "still a float");
        expectEquals(proxy->getParameterIndex(), 0);
        proxy->removeListener(&onKnob);
        target->removeListener(&onSetting);
    }
};

class PinsDefaultsTests final : public juce::UnitTest
{
public:
    PinsDefaultsTests() : juce::UnitTest("Pins: the free knobs' defaults", "Pins") {}

    void runTest() override
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& s = *synth;
        s.setCurrentProgram(presetNamed("Supersaw"));
        s.followMacroNames();

        // 0.14.0 (WP40, D566): the four defaults (Glide, Brightness, Space, Volume) no longer fill knobs 5 to 8: a free
        // knob moves nothing, on the host's lanes too, and is named by its number (was: "5 Glide A" and so on)
        beginTest("A free 5 to 8 has no default (WP40): it moves nothing, on the host's lanes too");
        expect(s.knobIsFree(7), "knob 8 free on Supersaw");
        for (int k = 4; k < 8; ++k)
            if (s.knobIsFree(k))
            {
                expect(s.defaultPinOf(k).isEmpty(), "knob " + juce::String(k + 1) + ": no default");
                expect(knob(s, k + 1)->target() == nullptr, "knob " + juce::String(k + 1) + ": its lane moves nothing");
                expectEquals(knob(s, k + 1)->getName(64), "Macro " + juce::String(k + 1));
            }

        beginTest("Only layer B playing: a freed knob 5 stays empty (was Glide B); nothing saved for a free knob");
        {
            auto& model = s.getInterfaceModel();
            s.loadSoundIntoLayer(presetNamed("Supersaw"), 1);
            model.clearLayer(0);
            // knob 5 freed of layer B's macro: pinned (its routings go) and unpinned
            s.pinToKnob(ids::space, 4);
            s.unpinKnob(4);
            s.followMacroNames();
            expect(s.knobIsFree(4), "knob 5 free");
            expect(s.defaultPinOf(4).isEmpty(), "no default");
            expectEquals(knob(s, 5)->getName(64), juce::String("Macro 5"));
            const auto xml = stateXml(s);
            for (int k = 1; k <= 8; ++k)
                expect(xml != nullptr && ! xml->hasAttribute("pin" + juce::String(k)), "no pin attribute for a free knob");
        }

        beginTest("A setting pinned on knob 7 and let go: knob 8 stays free, nothing comes back on it");
        {
            auto p = std::make_unique<SynthAudioProcessor>();
            p->setCurrentProgram(presetNamed("Supersaw"));
            expect(p->knobIsFree(7) && p->defaultPinOf(7).isEmpty(), "knob 8 free and empty on Supersaw");
            p->pinToKnob(ids::volumeMaster, 6);
            expect(p->knobIsFree(7), "knob 8 still free");
            expect(p->knobTarget(7) == nullptr, "and moves nothing");
            expect(knob(*p, 8)->target() == nullptr);
            p->unpinKnob(6);
            expect(p->defaultPinOf(7).isEmpty() && p->knobTarget(7) == nullptr, "knob 8 still empty");
        }

        beginTest("A host's reset on a default or pinned lane puts the setting at its own start (0.10.4)");
        {
            auto p = std::make_unique<SynthAudioProcessor>();
            p->setCurrentProgram(presetNamed("Supersaw"));
            p->pinToKnob(ids::volumeMaster, 7); // WP40: pinned (no default)
            p->followMacroNames();
            auto* volume = param(*p, ids::volumeMaster);
            auto* lane = knob(*p, 8);
            expect(lane->target() == volume, "knob 8 shows Volume");
            volume->setValueNotifyingHost(volume->getDefaultValue() > 0.5f ? 0.1f : 0.9f);
            p->mirrorPinsForTesting();
            expectWithinAbsoluteError(lane->getDefaultValue(), volume->getDefaultValue(), 1.0e-6f, "the lane's default is Volume's");
            lane->setValueNotifyingHost(lane->getDefaultValue()); // as a host's reset writes it
            p->mirrorPinsForTesting();
            expectWithinAbsoluteError(volume->getValue(), volume->getDefaultValue(), 1.0e-4f, "Volume at its own default, not its lowest");

            // Cutoff pinned on knob 1 of a Ladder
            auto q = makeLadderSound();
            const juce::String cutoffId = "pA.p1.p1";
            q->pinToKnob(cutoffId, 0);
            q->followMacroNames();
            auto* cutoff = param(*q, cutoffId);
            auto* one = knob(*q, 1);
            expect(one->target() == cutoff, "knob 1 is Cutoff");
            cutoff->setValueNotifyingHost(cutoff->getDefaultValue() > 0.5f ? 0.1f : 0.9f);
            q->mirrorPinsForTesting();
            one->setValueNotifyingHost(one->getDefaultValue());
            q->mirrorPinsForTesting();
            expectWithinAbsoluteError(cutoff->getValue(), cutoff->getDefaultValue(), 1.0e-4f, "Cutoff at its own start");

            // a sound load gives the knob its own start, not its pin's
            logMessage("knob 8's own value after the reset's write: " + juce::String(lane->ownValue(), 4));
            p->setCurrentProgram(presetNamed("Supersaw"));
            expectEquals(lane->ownValue(), 0.0f, "a sound load: knob 8's own value at 0");
            expectEquals(lane->ownDefaultValue(), 0.0f, "its own start 0");
        }
    }
};

class PinsSoundChangesTests final : public juce::UnitTest
{
public:
    PinsSoundChangesTests() : juce::UnitTest("Pins: type changes, swaps, copies and loads", "Pins") {}

    void runTest() override
    {
        namespace clip = coolsynth::ui::clip;
        const juce::String cutoff = "pA.p1.p1";

        beginTest("A type change drops the slot's pin in its own step; Undo brings both back");
        {
            auto synth = makeLadderSound();
            auto& s = *synth;
            s.pinToKnob(cutoff, 0);
            setType(s, "pA.p1", "Comb");
            expect(s.pinOf(0).empty(), "the pin went with the type");
            expect(s.undo(), "one step");
            expectEquals(typeOf(s, "pA.p1"), juce::String("Ladder"), "the type back");
            expectEquals(s.pinOf(0).parameterId, cutoff, "and the pin");
        }

        beginTest("A swap of two slots: the pin follows its slot");
        {
            auto synth = makeLadderSound();
            auto& s = *synth;
            setType(s, "pA.p2", "Comb");
            s.pinToKnob(cutoff, 0);
            juce::String said;
            const auto a = clip::Spot::ofPrefix("pA.p1"), b = clip::Spot::ofPrefix("pA.p2");
            expect(a.has_value() && b.has_value());
            if (a.has_value() && b.has_value())
            {
                expect(clip::swap(s, *a, *b, said), said);
                expectEquals(s.pinOf(0).parameterId, juce::String("pA.p2.p1"), "on P2 now, the Ladder's place");
                expect(s.knobTarget(0) == param(s, "pA.p2.p1"));
                expect(s.undo());
                expectEquals(s.pinOf(0).parameterId, cutoff);
            }
        }

        beginTest("Swap layers: the pin goes with its layer");
        {
            auto synth = makeLadderSound();
            auto& s = *synth;
            s.pinToKnob(cutoff, 0);
            s.swapLayers();
            expectEquals(s.pinOf(0).parameterId, juce::String("pB.p1.p1"));
            expect(s.undo());
            expectEquals(s.pinOf(0).parameterId, cutoff);
        }

        beginTest("A layer load drops the pins into the layer it replaces, keeps the others, brings none");
        {
            auto synth = makeLadderSound();
            auto& s = *synth;
            s.pinToKnob(cutoff, 0);
            s.pinToKnob(ids::space, 1);
            expectEquals(s.pinOf(1).parameterId, juce::String(ids::space), "Space pinned on knob 2");
            int single = -1; // a one-layer sound that reads macro 2: a load into a layer (Supersaw itself loads whole)
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && single < 0; ++i)
                if (! SynthAudioProcessor::isCombination(i) && coolsynth::presets::getFactoryPreset(i).macroNames[1].isNotEmpty())
                    single = i;
            expect(single >= 0, "a one-layer sound");
            s.loadSoundIntoLayer(single, 0);
            expect(s.pinOf(0).empty(), "Cutoff A's pin went with layer A");
            expectEquals(s.pinOf(1).parameterId, juce::String(ids::space), "Space's stays");
            // the loaded sound's macro 2 is held for its layer at its value (D390's way): knob 2 stays Space
            expect(s.knobTarget(1) == s.getValueTreeState().getParameter(ids::space), "no macro on the pinned knob");
            if (s.layerReadsMacro(0, 1))
                expect(! std::isnan(s.heldMacro(0, 1)), "the loaded layer holds its macro 2");
            {
                auto reopened = std::make_unique<SynthAudioProcessor>();
                giveState(*reopened, *stateXml(s));
                expectEquals(reopened->pinOf(1).parameterId, juce::String(ids::space), "reopened: a held macro reads no knob, the pin stays");
            }
            expect(s.undo(), "one step");
            expectEquals(s.pinOf(0).parameterId, cutoff, "Undo brings it back");
        }

        beginTest("Clear a layer: its pins go; the others keep their knob and their rename");
        {
            auto synth = makeLadderSound();
            auto& s = *synth;
            s.pinToKnob(cutoff, 0);
            s.pinToKnob(ids::space, 4);
            s.renameMacro(4, "Room");
            s.getInterfaceModel().clearLayer(0);
            expect(s.pinOf(0).empty(), "A's pin");
            expectEquals(s.pinOf(4).parameterId, juce::String(ids::space));
            expectEquals(s.knobName(4), juce::String("Room"), "the rename stays");
        }

        beginTest("Pinning onto a macro takes its routings and name in the same step");
        {
            auto synth = makeLadderSound();
            auto& s = *synth;
            int read = -1;
            for (int k = 0; k < 8 && read < 0; ++k)
                if (s.layerReadsMacro(0, k))
                    read = k;
            expect(read >= 0, "Supersaw reads a macro");
            if (read >= 0)
            {
                const auto name = s.macroNames()[static_cast<std::size_t>(read)];
                s.pinToKnob(cutoff, read);
                expect(! s.layerReadsMacro(0, read) && ! s.layerReadsMacro(1, read), "its routings went");
                expect(s.macroNames()[static_cast<std::size_t>(read)].isEmpty(), "its name went");
                expect(s.undo(), "one step");
                expect(s.layerReadsMacro(0, read), "the routings back");
                expectEquals(s.macroNames()[static_cast<std::size_t>(read)], name, "the name back");
                expect(s.pinOf(read).empty());
            }
        }
    }
};

class PinsWordsTests final : public juce::UnitTest
{
public:
    PinsWordsTests() : juce::UnitTest("Pins: the tags, the menu's rows, the notices and the Matrix's refusal", "Pins") {}

    void runTest() override
    {
        using Kind = coolsynth::ui::InterfaceModel::KnobKind;
        const juce::String cutoff = "pA.p1.p1";
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        auto synth = makeLadderSound();
        auto& s = *synth;
        auto& model = s.getInterfaceModel();

        beginTest("The tags: a pin's where, a default's Default, a macro's count; the button's N");
        s.pinToKnob(cutoff, 0);
        expect(model.knobKind(1) == Kind::pin);
        // 0.11.0 (WP34 bundle 3): Supersaw's P2 is a Ladder too, so P1 is "Ladder 1" by the one naming rule
        expectEquals(model.knobTag(1), "A" + dot + "Ladder 1", "a pin's tag");
        expect(model.pinTagOf(cutoff).section == coolsynth::ui::InterfaceModel::Section::filters, "in the Filters' colour");
        expect(model.pinTagOf("pA.g1.p1").section == coolsynth::ui::InterfaceModel::Section::sources, "a source's");
        expectEquals(model.pinTagOf(ids::space).words, juce::String("Always"));
        expectEquals(model.pinTagOf(ids::layerVolumeA).words, juce::String("Faders"), "the layer fader's Layer Volume (0.34.0)");
        expectEquals(model.pinTagOf(ids::volumeFx).words, juce::String("Faders"));
        expectEquals(model.pinTagOf("pA.env2.attack").words, "A" + dot + "Filter Env", "the card's word (0.30.0; Filter Env since 0.34.0, D664)");
        if (model.knobKind(5) == Kind::defaultPin)
            expectEquals(model.knobTag(5), juce::String("Default"), "a default's tag");
        int count = 0;
        for (int k = 1; k <= 8; ++k)
        {
            if (model.knobKind(k) == Kind::macro)
            {
                const auto tag = model.knobTag(k);
                expect(tag.startsWith("Macro" + dot) && tag.endsWith(model.macroSettingCount(k) == 1 ? " setting" : " settings"), tag);
            }
            if (model.knobKind(k) == Kind::pin || model.knobKind(k) == Kind::macro)
                ++count;
        }
        expectEquals(model.pinnedCount(), count, "pins and macros, not defaults");

        beginTest("Pin to knob's rows");
        expectEquals(model.pinRowWords(1, cutoff), "1  Cutoff" + dot + "pinned here " + juce::String(juce::CharPointer_UTF8("\xe2\x9c\x93")));
        expectEquals(model.pinRowWords(1, "pA.p1.p2"), "1  Replace Cutoff" + dot + "A Ladder 1"); // "Ladder 1" (WP34 bundle 3)
        if (model.knobKind(5) == Kind::defaultPin)
            expectEquals(model.pinRowWords(5, cutoff), "5  " + model.knobName(5) + dot + "default");
        for (int k = 2; k <= 4; ++k)
            if (model.knobKind(k) == Kind::macro)
                expect(model.pinRowWords(k, cutoff).startsWith(juce::String(k) + "  Replace "), model.pinRowWords(k, cutoff));
            else if (model.knobKind(k) == Kind::free)
                expectEquals(model.pinRowWords(k, cutoff), juce::String(k) + "  Free");

        beginTest("Reset on a pinned knob: its setting's start, through the knob");
        {
            auto* knob = s.getValueTreeState().getParameter("macro1");
            auto* target = s.getValueTreeState().getParameter(cutoff);
            target->setValueNotifyingHost(0.123f);
            model.resetToDefault(*knob);
            s.mirrorPinsForTesting();
            expectWithinAbsoluteError(target->getValue(), target->getDefaultValue(), 1.0e-4f, "Cutoff at its start");
        }

        beginTest("The Matrix refuses a pinned knob as a source; Modulate with leaves it out");
        {
            auto& routings = s.getModRoutings();
            const auto macro1 = static_cast<int>(coolsynth::synth::v3::macroSource(0));
            expect(routings.reach(0, macro1, "pA.p1.p2") == coolsynth::ui::ModRoutings::Reach::cannot, "left out");
            const auto env2 = static_cast<int>(coolsynth::synth::v3::ModSource::env2);
            const int made = routings.add(0, env2, "pA.p1.p2", 0.3f);
            expect(made >= 0, "a routing from Env 2");
            const coolsynth::ui::RoutingRow* row = nullptr;
            for (const auto& r : routings.rows())
                if (r.layer == 0 && r.source == env2 && r.targetId == "pA.p1.p2")
                    row = &r;
            expect(row != nullptr);
            if (row != nullptr)
            {
                const auto copy = *row;
                routings.setSource(copy, macro1);
                expectEquals(model.noticeText(), juce::String("Knob 1 is a pin: unpin it first"));
                bool still = false;
                for (const auto& r : routings.rows())
                    still = still || (r.layer == 0 && r.source == env2 && r.targetId == "pA.p1.p2");
                expect(still, "the row keeps its source");
                routings.setVia(copy, macro1);
                expectEquals(model.noticeText(), juce::String("Knob 1 is a pin: unpin it first"), "Scaled by too");
            }
        }

        beginTest("A type change says the pin went with it");
        setType(s, "pA.p1", "Comb");
        expect(s.pinOf(0).empty());
        expect(model.typeChangeWords().contains("knob 1's pin went with it"), model.typeChangeWords());
    }
};

class PinsSoundAppliedTests final : public juce::UnitTest
{
public:
    PinsSoundAppliedTests() : juce::UnitTest("Pins: a sound applied outside the app's load keeps its values (D534)", "Pins") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        // applyFactoryPreset as the renderer, the levelling tool and the bank tests call it, with no load marked: its
        // reset of each knob to its own start was handed to the knob's pin or default at the next block (knob 8's Volume
        // to 0: every factory sound silent, 0.11.0's Sound runs). Knobs 5 to 8 free (Glide A, Brightness, Space,
        // Volume), pinned (the same four, crosswise), and holding a sound's macros.
        const juce::String four[] { pv3::voiceParameterId(pv3::Part::a, "glide"), ids::brightness, ids::space, ids::volumeMaster };
        int macroSound = -1; // a sound whose knobs 5 to 8 all hold its macros
        {
            auto probe = std::make_unique<SynthAudioProcessor>();
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && macroSound < 0; ++i)
            {
                probe->setCurrentProgram(i);
                probe->followMacroNames();
                bool all = true;
                for (int k = 4; k < 8; ++k)
                    all = all && ! probe->knobIsFree(k);
                if (all)
                    macroSound = i;
            }
        }
        expect(macroSound >= 0, "a sound with knobs 5 to 8 all macros");

        const auto check = [&](const juce::String& what, int sound, bool pinCrosswise)
        {
            beginTest(what);
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto& s = *synth;
            s.prepareToPlay(48000.0, 256);
            s.setCurrentProgram(sound);
            s.followMacroNames();
            if (pinCrosswise)
            {
                s.pinToKnob(four[2], 4); // 5 Space, 6 Volume, 7 Glide A, 8 Brightness
                s.pinToKnob(four[3], 5);
                s.pinToKnob(four[0], 6);
                s.pinToKnob(four[1], 7);
                s.followMacroNames();
                for (int k = 4; k < 8; ++k)
                    expect(knob(s, k + 1)->target() != nullptr, "knob " + juce::String(k + 1) + " pinned");
            }
            else if (sound != macroSound)
                for (int k = 4; k < 8; ++k)
                    expect(s.knobIsFree(k) && knob(s, k + 1)->target() == nullptr, "knob " + juce::String(k + 1) + " free, moving nothing (WP40: no default)");
            // the four away from where the sound puts them, so a write of the knobs' starts would show
            param(s, ids::volumeMaster)->setValueNotifyingHost(0.7f);
            s.mirrorPinsForTesting();
            const auto& preset = coolsynth::presets::getFactoryPreset(sound);
            coolsynth::presets::applyFactoryPreset(s.getValueTreeState(), preset);
            float before[4] {};
            for (int i = 0; i < 4; ++i)
                before[i] = param(s, four[i])->getValue();
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            buffer.clear();
            s.processBlock(buffer, midi);
            s.tellPinMovesForTesting();
            for (int i = 0; i < 4; ++i)
            {
                expectWithinAbsoluteError(param(s, four[i])->getValue(), before[i], 1.0e-6f, four[i] + " as the sound set it, after a block");
                expectWithinAbsoluteError(s.getValueTreeState().getRawParameterValue(four[i])->load(),
                                          param(s, four[i])->convertFrom0to1(before[i]), 1.0e-4f, four[i] + ": what the engine reads");
            }
            expect(param(s, ids::volumeMaster)->getValue() > 0.5f, "Volume kept across sounds (D184), not 0");
        };
        check("Knobs 5 to 8 free (WP40: empty): Glide A, Brightness, Space and Volume hold the sound's values", presetNamed("Supersaw"), false);
        check("Knobs 5 to 8 pinned to the same four: they hold the sound's values", presetNamed("Supersaw"), true);
        if (macroSound >= 0)
            check("Knobs 5 to 8 holding the sound's macros: the four hold the sound's values", macroSound, false);
    }
};

class PinsHostTurnTests final : public juce::UnitTest
{
public:
    PinsHostTurnTests() : juce::UnitTest("Pins: a host's turn lands in the block, the host told from the timer (D534)", "Pins") {}

    void runTest() override
    {
        auto synth = makeLadderSound();
        auto& s = *synth;
        s.prepareToPlay(48000.0, 256);
        const juce::String cutoff = "pA.p1.p1";
        s.pinToKnob(cutoff, 0);
        s.followMacroNames();
        auto* proxy = knob(s, 1);
        auto* target = param(s, cutoff);
        s.mirrorPinsForTesting(); // settled
        Counter onKnob, onSetting;
        proxy->addListener(&onKnob);
        target->addListener(&onSetting);
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;

        beginTest("The host's write on the pinned knob's lane: the setting moves in the next block, no listener told there");
        const float written = target->getValue() < 0.5f ? 0.8f : 0.2f;
        proxy->setValueNotifyingHost(written); // as a host's automation arrives before the block
        buffer.clear();
        s.processBlock(buffer, midi);
        expectWithinAbsoluteError(target->getValue(), written, 1.0e-6f, "the setting in this block");
        expectWithinAbsoluteError(s.getValueTreeState().getRawParameterValue(cutoff)->load(), target->convertFrom0to1(written), 1.0e-3f,
                                  "the value the engine read in this block");
        expectEquals(onSetting.changes, 0, "no listener told inside the block");

        beginTest("The timer's next tick tells the host on the setting's lane, once, and not the knob again");
        s.tellPinMovesForTesting();
        expectEquals(onSetting.changes, 1, "the setting's lane told");
        expectWithinAbsoluteError(onSetting.last, written, 1.0e-6f, "with the value written");
        expectEquals(onKnob.changes, 1, "the knob only its own write: no echo");
        s.tellPinMovesForTesting();
        buffer.clear();
        s.processBlock(buffer, midi);
        s.tellPinMovesForTesting();
        expectEquals(onSetting.changes + onKnob.changes, 2, "nothing more: no loop");

        beginTest("The setting moved on the panel: the knob's lane told at the tick, nothing handed back");
        target->setValueNotifyingHost(written < 0.5f ? 0.6f : 0.35f);
        buffer.clear();
        s.processBlock(buffer, midi);
        expectEquals(onKnob.changes, 1, "not inside the block");
        s.tellPinMovesForTesting();
        expectEquals(onKnob.changes, 2, "the knob's lane at the tick");
        expectWithinAbsoluteError(onKnob.last, target->getValue(), 1.0e-6f);
        buffer.clear();
        s.processBlock(buffer, midi);
        s.tellPinMovesForTesting();
        expectEquals(onSetting.changes, 2, "the setting not again");
        proxy->removeListener(&onKnob);
        target->removeListener(&onSetting);
    }
};

static PinsSoundAppliedTests pinsSoundAppliedTests;
static PinsHostTurnTests pinsHostTurnTests;
static PinsStorageTests pinsStorageTests;
static PinsOldVersionTests pinsOldVersionTests;
static PinsLoadRulesTests pinsLoadRulesTests;
static PinsMirrorTests pinsMirrorTests;
static PinsDefaultsTests pinsDefaultsTests;
static PinsSoundChangesTests pinsSoundChangesTests;
static PinsWordsTests pinsWordsTests;
