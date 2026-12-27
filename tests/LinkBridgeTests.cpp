// The web UI trial's link (docs/design/web-ui-trial.md, "The link"): what the Play view's picture needs from the bridge,
// in the trial's build only. The topic pinned after a pin and a macro, view.set's keys and controls, scope.show's lock
// served back with the stage lens's fields. Group "Link". One UnitTest class each, the processors on the heap (MSVC
// Debug frames).

#if COOLSYNTH_WEB_TRIAL

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "webtrial/LinkBridge.h"

namespace
{
    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return 0;
    }

    juce::var args(std::initializer_list<std::pair<const char*, juce::var>> properties)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [key, value] : properties)
            o->setProperty(key, value);
        return juce::var(o);
    }

    std::unique_ptr<coolsynth::webtrial::LinkBridge> bridgeOf(SynthAudioProcessor& synth)
    {
        return std::make_unique<coolsynth::webtrial::LinkBridge>(synth, [](const char*, const juce::var&) {});
    }

    juce::var topic(coolsynth::webtrial::LinkBridge& bridge, const char* name) { return bridge.subscribe(juce::var(name))[name]; }
}

class LinkPinnedTests final : public juce::UnitTest
{
public:
    LinkPinnedTests() : juce::UnitTest("Link: the pinned knobs", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);
        const juce::String cutoff = "pA.p1.p1";

        beginTest("A pin and a macro as the panel's knobs: kind, the setting moved, name and tag");
        synth->pinToKnob(cutoff, 0);
        synth->renameMacro(2, "Swell");
        const auto knobs = topic(*bridge, "pinned")["knobs"];
        expectEquals(knobs.size(), 8);
        expectEquals(knobs[0]["kind"].toString(), juce::String("pin"));
        expectEquals(knobs[0]["id"].toString(), cutoff, "a pin moves its setting");
        expectEquals(knobs[0]["name"].toString(), synth->getInterfaceModel().knobName(1));
        expect(knobs[0]["tag"].toString().isNotEmpty(), "a pin's tag says where");
        expectEquals(knobs[0]["text"].toString(), synth->getValueTreeState().getParameter(cutoff)->getCurrentValueAsText());
        expectEquals(knobs[2]["kind"].toString(), juce::String("macro"));
        expectEquals(knobs[2]["id"].toString(), juce::String("macro3"), "a macro moves its own");
        expectEquals(knobs[2]["name"].toString(), juce::String("Swell"));
        expect(knobs[2]["tag"].toString().startsWith("Macro"), knobs[2]["tag"].toString());
        for (int i = 0; i < knobs.size(); ++i)
        {
            expectEquals(static_cast<int>(knobs[i]["number"]), i + 1);
            expect((knobs[i]["kind"].toString() == "free") == knobs[i]["id"].toString().isEmpty(), "a free knob alone moves nothing");
        }

        beginTest("Unpinned, knob 1 is no pin any more");
        synth->unpinKnob(0);
        expect(topic(*bridge, "pinned")["knobs"][0]["kind"].toString() != "pin");
    }
};

class LinkViewTests final : public juce::UnitTest
{
public:
    LinkViewTests() : juce::UnitTest("Link: view.set keys and controls", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto bridge = bridgeOf(*synth);

        beginTest("No panel: an error, as for the view");
        expect(! static_cast<bool>(bridge->act("view.set", args({ { "keys", false } }))["ok"]));

        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        expect(dynamic_cast<PanelEditor*>(editor.get()) != nullptr, "the panel");
        auto& view = synth->getViewState();

        beginTest("keys hides and shows the keys, as the bar's Keys");
        expect(static_cast<bool>(bridge->act("view.set", args({ { "keys", false } }))["ok"]));
        expect(view.keysFolded, "hidden");
        expect(! static_cast<bool>(topic(*bridge, "view")["keys"]));
        expect(static_cast<bool>(bridge->act("view.set", args({ { "keys", true } }))["ok"]));
        expect(! view.keysFolded, "shown");

        beginTest("controls hides and shows the pinned row, as the bar's Controls");
        bridge->act("view.set", args({ { "controls", false } }));
        expect(! view.macrosOpen, "hidden");
        bridge->act("view.set", args({ { "controls", true } }));
        expect(view.macrosOpen, "shown");
        expect(static_cast<bool>(topic(*bridge, "view")["controls"]));
        bridge->act("view.set", args({ { "controls", true } }));
        expect(view.macrosOpen, "the same again changes nothing");
        editor.reset();
    }
};

class LinkScopeTests final : public juce::UnitTest
{
public:
    LinkScopeTests() : juce::UnitTest("Link: the scope's stage lens and its lock", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);

        beginTest("scope.show's locked comes back in the topic");
        bridge->act("scope.show", args({ { "code", -1 }, { "layer", "A" }, { "locked", true } }));
        expect(static_cast<bool>(topic(*bridge, "scope")["locked"]));
        bridge->act("scope.show", args({ { "code", -1 }, { "layer", "A" }, { "locked", false } }));
        const auto s = topic(*bridge, "scope");
        expect(! static_cast<bool>(s["locked"]));

        beginTest("The lens's fields at rest: the layer's stages to the output, the Amp chosen, no note");
        const auto stages = s["stages"];
        expect(stages.size() >= 3, "a source, the Amp and the output at least");
        expectEquals(stages[stages.size() - 1]["kind"].toString(), juce::String("out"));
        bool amp = false;
        for (int i = 0; i < stages.size(); ++i)
            amp = amp || (stages[i]["kind"].toString() == "amp" && stages[i]["card"] == s["chosen"]);
        expect(amp, "the default shows the Amp: " + s["chosen"].toString());
        expect(! static_cast<bool>(s["sounding"]));
        expectEquals(s["trace"]["high"].size(), s["low"].size(), "the trace at the engine's columns");
        expectEquals(s["env"]["stage"].toString(), juce::String("idle"));
        expect(static_cast<double>(s["env"]["release"]) > 0.0, "the Amp Env's release in seconds");
        expect(s["before"].isObject(), "the Amp's stage before");
    }
};

static LinkPinnedTests linkPinnedTests;
static LinkViewTests linkViewTests;
static LinkScopeTests linkScopeTests;

#endif
