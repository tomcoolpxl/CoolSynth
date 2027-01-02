// The built VST3, hosted as a DAW hosts it (D228): found in its bundle, made, played, its state saved and given to a
// second one, which must sound the same bit for bit; bounced twice the same; its panel opened. The user's request
// after the DAW round of 2026-11-20: checks a program can make are not the player's to make.

#include <cmath>
#include <cstdlib>
#include <memory>
#include <thread>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/SampleLibrary.h"

namespace
{
    /** The process's environment, which the plugin's own copy of the code reads too. */
    void setEnvironment(const char* name, const juce::String& value)
    {
       #if JUCE_WINDOWS
        _putenv_s(name, value.toRawUTF8());
       #else
        setenv(name, value.toRawUTF8(), 1);
       #endif
    }

    /** A chord held 0.4 s and let go, 0.8 s in all, as a host's bounce plays it. */
    juce::AudioBuffer<float> render(juce::AudioPluginInstance& plugin)
    {
        constexpr int block = 256, blocks = 188;
        juce::AudioBuffer<float> out(2, block * blocks);
        juce::AudioBuffer<float> buffer(juce::jmax(2, plugin.getTotalNumOutputChannels()), block);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (int note : { 48, 55, 60, 64 })
                    midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
            if (b == 94)
                for (int note : { 48, 55, 60, 64 })
                    midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            buffer.clear();
            plugin.processBlock(buffer, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom(ch, b * block, buffer, ch, 0, block);
        }
        return out;
    }

    /** What the host hears from the plugin: each parameter's changes, by the thread they came on, and the gestures. */
    struct HostEars final : juce::AudioProcessorParameter::Listener, juce::AudioProcessorListener
    {
        std::thread::id main = std::this_thread::get_id();
        std::atomic<int> onMain { 0 }, offMain { 0 }, gestures { 0 };
        void parameterValueChanged(int, float) override { ++(std::this_thread::get_id() == main ? onMain : offMain); }
        void parameterGestureChanged(int, bool) override { ++gestures; }
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++gestures; }
        void reset()
        {
            onMain = 0;
            offMain = 0;
            gestures = 0;
        }
    };

    /** One block on a thread of its own, as a host's audio thread plays it: off the plugin's message thread. */
    void playOneBlockOffMain(juce::AudioPluginInstance& plugin)
    {
        std::thread audio([&plugin]
        {
            juce::AudioBuffer<float> buffer(juce::jmax(2, plugin.getTotalNumOutputChannels()), 256);
            juce::MidiBuffer midi;
            buffer.clear();
            plugin.processBlock(buffer, midi);
        });
        audio.join();
    }

    float largestDifference(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        float worst = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < a.getNumSamples(); ++i)
                worst = juce::jmax(worst, std::abs(a.getSample(ch, i) - b.getSample(ch, i)));
        return worst;
    }
}

class HostedPluginTests final : public juce::UnitTest
{
public:
    HostedPluginTests() : juce::UnitTest("Hosted VST3", "Plugin") {}

    void runTest() override
    {
        const auto path = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_VST3", COOLSYNTH_VST3_BUNDLE);
        beginTest("the built VST3 is found in its bundle");
        if (! juce::File(path).exists())
        {
            expect(false, "no VST3 at " + path + " (build CoolSynth_VST3)");
            return;
        }
        // The plugin's copy of the code: off the player's MiniLab and logs, on the tests' small sample library.
        setEnvironment("COOLSYNTH_TEST_HOST", "1");
        setEnvironment("COOLSYNTH_LIBRARY", coolsynth::synth::v3::SampleLibrary::instance().root().getFullPathName());

        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile(types, path);
        expectEquals(types.size(), 1, "one plugin in the bundle");
        if (types.isEmpty())
            return;
        const auto& type = *types[0];
        logMessage(type.name + " " + type.version + " by " + type.manufacturerName + ", " + type.pluginFormatName
                   + (type.isInstrument ? ", an instrument" : ", not an instrument") + ", category " + type.category);
        expect(type.isInstrument, "hosts list it as an instrument");
        expectEquals(type.name, juce::String("CoolSynth"));

        auto make = [&]
        {
            juce::String error;
            auto plugin = format.createInstanceFromDescription(type, 48000.0, 256, error);
            expect(plugin != nullptr, "made: " + error);
            if (plugin != nullptr)
            {
                plugin->enableAllBuses();
                plugin->setNonRealtime(true); // a bounce: it waits for its sounds, and no block is cut short
                plugin->prepareToPlay(48000.0, 256);
            }
            return plugin;
        };

        beginTest("made, played, a parameter moved by the host");
        auto first = make();
        if (first == nullptr)
            return;
        expectGreaterOrEqual(first->getTotalNumOutputChannels(), 2, "stereo out");
        const auto plain = render(*first);
        logMessage("The start sound's chord: loudest " + juce::String(juce::Decibels::gainToDecibels(plain.getMagnitude(0, plain.getNumSamples())), 1) + " dBFS");
        expectGreaterThan(plain.getMagnitude(0, plain.getNumSamples()), 0.001f, "it plays");
        // The first parameter is the sound's first macro (D216, D380), named after the start sound's macro (D248).
        juce::String reeseMacro;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Quill Tines") // the start sound (0.9.5, D474)
                reeseMacro = coolsynth::presets::getFactoryPreset(i).macroNames[0];
        expect(reeseMacro.isNotEmpty(), "the start sound names its macros");
        auto* macro = first->getParameters().isEmpty() ? nullptr : first->getParameters()[0];
        expect(macro != nullptr && macro->getName(64) == "1 " + reeseMacro,
               "the host sees '1 " + reeseMacro + "', not '" + (macro != nullptr ? macro->getName(64) : juce::String()) + "'");
        if (macro != nullptr)
            macro->setValueNotifyingHost(0.8f);

        beginTest("bounced twice the same, and its state given to a second one sounds the same");
        first->reset();
        const auto once = render(*first);
        first->reset();
        const auto twice = render(*first);
        expectEquals(largestDifference(once, twice), 0.0f, "two bounces null");
        expectGreaterThan(largestDifference(once, plain), 0.0f, "the moved macro changed the sound");
        juce::MemoryBlock state;
        first->getStateInformation(state);
        logMessage("its state: " + juce::String(static_cast<int>(state.getSize())) + " bytes");
        auto second = make();
        if (second == nullptr)
            return;
        second->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        second->reset();
        const auto reopened = render(*second);
        expectEquals(largestDifference(once, reopened), 0.0f, "the reopened one sounds the same, bit for bit");

        // 0.10.3 (WP31): a project with Cutoff pinned on knob 1 (`pin1="pA.p1.p1=Ladder"`): the host's lane 1 is Cutoff,
        // each side follows the other, told as a value off the message thread, never as an edit of the plugin's own (no
        // gesture, nothing on the message thread), and nothing goes round again. Since D534 the engine takes the write in
        // the next block and the plugin tells the host from its own thread (no lock in an audio block): the host hears
        // it at the block after that thread's tick.
        beginTest("a pinned knob and its setting follow each other; the plugin records no edit of its own (WP31)");
        {
            juce::MemoryBlock pinnedState;
            int cutoffIndex = -1;
            {
                auto local = std::make_unique<SynthAudioProcessor>();
                if (auto* slotChoice = dynamic_cast<juce::AudioParameterChoice*>(local->getValueTreeState().getParameter("pA.p1.type")))
                    local->getInterfaceModel().changeType("pA.p1.type", slotChoice->choices.indexOf("Ladder"), "Type");
                local->pinToKnob("pA.p1.p1", 0);
                expectEquals(local->pinOf(0).slotType, juce::String("Ladder"));
                cutoffIndex = local->getValueTreeState().getParameter("pA.p1.p1")->getParameterIndex();
                local->getStateInformation(pinnedState);
            }
            auto third = make();
            if (third == nullptr)
                return;
            {
                // the host keeps a VST3's state as its component's and controller's streams in one XML; the component's
                // is the plugin's own state, so the pinned one goes in its place
                juce::MemoryBlock hostState;
                third->getStateInformation(hostState);
                auto wrapped = juce::AudioProcessor::getXmlFromBinary(hostState.getData(), static_cast<int>(hostState.getSize()));
                auto* component = wrapped != nullptr ? wrapped->getChildByName("IComponent") : nullptr;
                expect(component != nullptr, "the host's state names the component's stream");
                if (component == nullptr)
                    return;
                component->deleteAllTextElements();
                component->addTextElement(pinnedState.toBase64Encoding());
                juce::MemoryBlock withPins;
                juce::AudioProcessor::copyXmlToBinary(*wrapped, withPins);
                third->setStateInformation(withPins.getData(), static_cast<int>(withPins.getSize()));
            }
            playOneBlockOffMain(*third);
            auto* lane = third->getParameters()[0];
            auto* cutoff = juce::isPositiveAndBelow(cutoffIndex, third->getParameters().size()) ? third->getParameters()[cutoffIndex] : nullptr;
            expect(lane != nullptr && cutoff != nullptr, "knob 1 and Cutoff");
            if (lane != nullptr && cutoff != nullptr)
            {
                logMessage("lane 1 is '" + lane->getName(64) + "' (the host reads new titles on its own message loop), Cutoff at "
                           + cutoff->getCurrentValueAsText());
                expectEquals(lane->getText(0.3f, 64), cutoff->getText(0.3f, 64), "lane 1 reads in Cutoff's words");
                HostEars ears;
                lane->addListener(&ears);
                cutoff->addListener(&ears);
                third->addListener(&ears);

                // a block, the plugin's own thread's tick (10 ms), and the block that carries what it told
                const auto blockAndTick = [&third]
                {
                    playOneBlockOffMain(*third);
                    juce::Thread::sleep(40);
                    playOneBlockOffMain(*third);
                };
                const float written = cutoff->getValue() < 0.5f ? 0.8f : 0.2f;
                lane->setValueNotifyingHost(written); // the host's automation on lane 1
                ears.reset();
                blockAndTick();
                expectWithinAbsoluteError(cutoff->getValue(), written, 1.0e-3f, "Cutoff followed lane 1");
                expectEquals(ears.onMain.load(), 0, "nothing on the message thread: no edit");
                expectEquals(ears.gestures.load(), 0, "no gesture: the plugin records nothing");
                expectEquals(ears.offMain.load(), 1, "Cutoff told once, as a value");
                ears.reset();
                blockAndTick();
                blockAndTick();
                expectEquals(ears.onMain.load() + ears.offMain.load() + ears.gestures.load(), 0, "nothing goes round again");

                const float moved = written < 0.5f ? 0.65f : 0.3f;
                cutoff->setValueNotifyingHost(moved); // Cutoff's own lane
                ears.reset();
                blockAndTick();
                expectWithinAbsoluteError(lane->getValue(), cutoff->getValue(), 1.0e-3f, "lane 1 followed Cutoff");
                expectWithinAbsoluteError(cutoff->getValue(), moved, 1.0e-3f, "Cutoff where its lane put it");
                expectEquals(ears.onMain.load(), 0, "nothing on the message thread: no edit");
                expectEquals(ears.gestures.load(), 0, "no gesture");
                expectEquals(ears.offMain.load(), 1, "lane 1 told once, as a value");
                ears.reset();
                blockAndTick();
                blockAndTick();
                expectEquals(ears.onMain.load() + ears.offMain.load() + ears.gestures.load(), 0, "nothing goes round again");
                lane->removeListener(&ears);
                cutoff->removeListener(&ears);
                third->removeListener(&ears);
            }
            third->releaseResources();
        }

        beginTest("a route's amount reads in st and ct in the host while the route moves a pitch, in percent else");
        {
            int target = -1, amount = -1;
            float pitch = 0.0f;
            {
                auto local = std::make_unique<SynthAudioProcessor>();
                auto* dst = local->getValueTreeState().getParameter("pA.mod24.dst");
                target = dst->getParameterIndex();
                pitch = dst->convertTo0to1(1.0f); // the layer's pitch
                amount = local->getValueTreeState().getParameter("pA.mod24.amount")->getParameterIndex();
            }
            auto fourth = make();
            if (fourth == nullptr)
                return;
            auto* lane = fourth->getParameters()[amount];
            expectEquals(lane->getText(0.625f, 64), juce::String("25 %"), "no target yet");
            fourth->getParameters()[target]->setValueNotifyingHost(pitch);
            playOneBlockOffMain(*fourth);
            expectEquals(lane->getText(0.625f, 64), juce::String("12 st"));
            expectEquals(lane->getText(0.5f + 0.1f / 48.0f, 64), juce::String("20 ct"));
            fourth->releaseResources();
        }

        beginTest("its panel opens in the host");
        if (std::unique_ptr<juce::AudioProcessorEditor> editor { first->createEditorAndMakeActive() }; editor != nullptr)
        {
            logMessage("panel " + juce::String(editor->getWidth()) + " x " + juce::String(editor->getHeight()));
            expect(editor->getWidth() > 400 && editor->getHeight() > 300, "a panel of a real size");
            const auto picture = editor->createComponentSnapshot(editor->getLocalBounds(), true, 0.5f);
            expect(picture.isValid());
        }
        else
            expect(false, "no panel");
        first->releaseResources();
        second->releaseResources();
    }
};

static HostedPluginTests hostedPluginTests;
