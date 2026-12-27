// 0.33.0 (D651 to D658): card copy and paste, the arp's enhanced view kept with the sound and its steps' settings.
// 2026-12-22: the title bar's and the strip's measures, the heights and the pictures "PanelSnapshot (0.33.0)" went.
// 2026-12-27: the panel's menus, keys, step grid and modulator row went with it; the clipboard and the sound's state
// stay. Processors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/SlotClipboard.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define R330_TEST_APART __declspec(noinline)
#else
 #define R330_TEST_APART
#endif

namespace
{
namespace r330
{
    namespace ids = coolsynth::parameters::ids;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    std::unique_ptr<SynthAudioProcessor> open(const juce::String& sound = "Basic Saw")
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        return synth;
    }

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type"));
        return t != nullptr ? t->getCurrentChoiceName() : juce::String();
    }

    bool setType(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& name)
    {
        auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type"));
        if (t == nullptr || t->choices.indexOf(name) < 0)
            return false;
        t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf(name))));
        return true;
    }
}
}

class Release0330Tests final : public juce::UnitTest
{
public:
    Release0330Tests() : juce::UnitTest("0.33.0: card copy and paste, the arp's enhanced view", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        cardCopy();
        arpEnhanced();
        arpSteps();
    }

private:
    R330_TEST_APART void cardCopy()
    {
        namespace clip = coolsynth::ui::clip;
        using Kind = clip::Spot::Kind;
        beginTest("A card's copy pastes only where it fits, else idle with why; Duplicate into the next empty slot; Delete one undo step");
        clip::keepInProgramForTesting(); // never the computer's clipboard
        clip::setText({});
        auto o = r330::open();
        auto& synth = *o;
        expect(r330::setType(synth, "pA.i1", "Chorus"), "A's first effect a Chorus");
        for (int i = 2; i <= 6; ++i)
            (void) r330::setType(synth, "pA.i" + juce::String(i), "Off");
        const clip::Spot chorus { Kind::insert, 0, 1 };
        expectEquals(clip::pasteRefusal(synth, clip::text(), chorus), juce::String("nothing copied"));
        clip::setText(clip::copy(synth, chorus, false));
        expectEquals(clip::familyOf(clip::text()), juce::String("effect"));
        // an effect pastes into an effect slot of either lane and either layer, nowhere else
        expect(clip::fits(synth, clip::text(), { Kind::insert, 1, 3 }), "into B's third effect");
        expect(clip::fits(synth, clip::text(), { Kind::master, 0, 2 }), "into a master effect");
        expect(! clip::fits(synth, clip::text(), { Kind::source, 0, 1 }), "not into a source");
        expect(! clip::fits(synth, clip::text(), { Kind::filter, 0, 1 }), "not into a filter");
        expectEquals(clip::pasteRefusal(synth, clip::text(), { Kind::source, 0, 1 }), juce::String("an effect copied"), "Paste idle, with why");
        juce::String said;
        expect(clip::paste(synth, clip::text(), { Kind::master, 0, 2 }, said), said);
        expectEquals(r330::typeOf(synth, "f2"), juce::String("Chorus"), "pasted into the master's second effect");
        // Duplicate: the next empty effect slot of the layer, the clipboard as it was
        const auto held = clip::text();
        const auto twin = clip::duplicateSlot(synth, chorus);
        expect(twin.has_value() && *twin == clip::Spot { Kind::insert, 0, 2 }, "A's second effect");
        if (twin.has_value())
        {
            expect(clip::duplicate(synth, chorus, *twin, said), said);
            expect(said.startsWith("Duplicated "), said);
        }
        expectEquals(r330::typeOf(synth, "pA.i2"), juce::String("Chorus"), "duplicated into A's second effect");
        expect(clip::text() == held, "the clipboard untouched");
        // Delete
        (void) clip::clear(synth, { Kind::insert, 0, 2 });
        expectEquals(r330::typeOf(synth, "pA.i2"), juce::String("Off"), "deleted");
        expect(synth.undo() && r330::typeOf(synth, "pA.i2") == "Chorus", "Delete one undo step");
        // across sounds in a session: another sound loaded, the copy still pastes
        synth.setCurrentProgram(juce::jmax(0, r330::soundNamed("Supersaw")));
        expect(clip::paste(synth, clip::text(), { Kind::insert, 0, 4 }, said), said);
        expectEquals(r330::typeOf(synth, "pA.i4"), juce::String("Chorus"), "pasted into another sound");
    }

    R330_TEST_APART void arpEnhanced()
    {
        beginTest("The Arp card's state: enhanced or folded kept with the sound; a factory sound and Init normal");
        auto o = r330::open();
        auto& synth = *o;
        expectEquals(synth.arpCardView(), juce::String("normal"), "a sound without the state: normal");
        synth.setArpCardView("folded", "enhanced");
        expectEquals(synth.arpCardView(), juce::String("folded"));
        expectEquals(synth.arpCardBeforeFold(), juce::String("enhanced"), "Open goes back to enhanced");
        synth.setArpCardView("enhanced", "normal");
        // kept with the sound: its state saved and loaded
        juce::MemoryBlock state;
        synth.getStateInformation(state);
        synth.setArpCardView("normal", "normal");
        synth.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        expectEquals(synth.arpCardView(), juce::String("enhanced"), "the saved state brings the enhanced card back");
        // a factory sound has none: normal
        synth.setCurrentProgram(juce::jmax(0, r330::soundNamed("Basic Saw")));
        expectEquals(synth.arpCardView(), juce::String("normal"), "a factory sound: normal");
        // Init: normal
        synth.setArpCardView("enhanced", "normal");
        synth.loadInit();
        expectEquals(synth.arpCardView(), juce::String("normal"), "Init: normal");
    }

    R330_TEST_APART void arpSteps()
    {
        beginTest("The steps' settings: an old sound all on at full velocity and length, 16 steps");
        auto o = r330::open();
        auto& synth = *o;
        const auto value = [&synth](const char* id)
        {
            auto* p = synth.getValueTreeState().getParameter(id);
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
        };
        for (std::size_t i = 0; i < 16; ++i)
            expect(value(r330::ids::arpStepOnIds[i]) == 1.0f && value(r330::ids::arpStepVelocityIds[i]) == 1.0f && value(r330::ids::arpStepLengthIds[i]) == 1.0f,
                   "step " + juce::String(static_cast<int>(i) + 1) + " on, 100 %, 100 %");
        expectEquals(juce::roundToInt(value(r330::ids::arpSteps)), 16, "16 steps");
    }
};

static Release0330Tests release0330Tests;
