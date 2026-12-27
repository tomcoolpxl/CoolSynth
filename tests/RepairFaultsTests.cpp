// 0.11.0's repair build (D524, "Faults found there"): a fault seen in the running app through its MCP server.
//  - The Volume fader reads "+12.0 dB" while Pinned knob 8 (Volume, its default) reads "0.0 dB". The MiniLab's fader 4 at
//    its top runs the Master to 0 dB and the Boost to +12 dB (D228); the state keeps both (the 0.10.4 session of
//    2026-12-12 19:24 pushed it there). The fader reads its whole travel, knob 8 only the Master Volume.
// (2026-12-22: the third fault's group, the cards' colours after a look change, and the pictures went. 2026-12-27: the
// Modulation lane's group went with the panel.)
// The fault is driven through the app's own path: the MiniLab driver's own messages (no port). Groups "Repair (0.11.0):
// ...". The processors live on the heap (MSVC Debug frames).

#include <functional>
#include <memory>

#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
namespace repairFaults
{
    namespace ids = coolsynth::parameters::ids;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** A processor on a factory sound; `before` runs on it next, as the app's start restores its state. */
    std::unique_ptr<SynthAudioProcessor> openOn(const juce::String& sound, const std::function<void(SynthAudioProcessor&)>& before = nullptr)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        if (before)
            before(*synth);
        return synth;
    }

    // ---- The MiniLab and the MCP ----------------------------------------------------------------------------------

    /** The MiniLab's fader `fader` (0 to 3) sends `value` (0 to 127), as its port brings it: through a driver that opens no
        port (MiniLab3Driver::ForTesting), the message the real one hands its apply(). */
    void miniLabFader(SynthAudioProcessor& synth, int fader, int value)
    {
        namespace ml = coolsynth::midi::minilab3;
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(synth.getInterfaceModel(), synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        driver->feedForTesting(juce::MidiMessage::controllerEvent(1, ml::faderControllers[static_cast<std::size_t>(juce::jlimit(0, 3, fader))], value));
    }

    juce::var request(int id, const juce::String& method, const juce::var& params = {})
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        if (! params.isVoid())
            o->setProperty("params", params);
        return juce::var(o);
    }

    /** get_sound's value of knob `knob` (1 to 8), as the MCP server answers it. */
    juce::String knobValueByMcp(SynthAudioProcessor& synth, int knob)
    {
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(synth, nullptr, nullptr), nullptr);
        (void) server.handleMessage(request(1, "initialize", juce::JSON::parse(R"({"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"t","version":"1"}})")));
        const auto reply = server.handleMessage(request(2, "tools/call", juce::JSON::parse(R"({"name":"get_sound","arguments":{}})")));
        const auto sound = juce::JSON::parse(reply["result"]["content"][0]["text"].toString());
        const auto* macros = sound["macros"].getArray();
        if (macros == nullptr || macros->size() < knob)
            return {};
        return (*macros)[knob - 1]["value"].toString();
    }

    /** What the model and the MCP say of the Volume fader and knob 8. */
    struct VolumeReading
    {
        juce::String fader, knob8ByMcp, master, boost, marks;
        bool knob8IsVolume = false;
    };

    VolumeReading readVolume(SynthAudioProcessor& synth)
    {
        VolumeReading r;
        auto& model = synth.getInterfaceModel();
        r.fader = model.volumeText();
        r.knob8ByMcp = knobValueByMcp(synth, 8);
        auto* target = model.knobTarget(8);
        r.knob8IsVolume = target != nullptr && target->getParameterID() == juce::String(ids::volumeMaster);
        if (auto* p = synth.getValueTreeState().getParameter(ids::volumeMaster))
            r.master = p->getCurrentValueAsText();
        if (auto* p = synth.getValueTreeState().getParameter(ids::masterBoost))
            r.boost = p->getCurrentValueAsText();
        r.marks = model.controllerBadgesOf(juce::String(ids::volumeMaster)).joinIntoString(" ");
        return r;
    }
}
}

// ---- The fault: the Volume fader and knob 8 ----------------------------------------------------------------------------

class RepairVolumeReadsTests final : public juce::UnitTest
{
public:
    RepairVolumeReadsTests() : juce::UnitTest("Repair (0.11.0): the Volume fader, knob 8 and get_sound read one Volume", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        coolsynth::midi::ControllerSetup::instance().useForTesting({}); // no learned control takes the MiniLab's faders
        miniLabAtTheTop();
        belowTheTop();
        restoredState();
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
    }

private:
    void expectOneVolume(const repairFaults::VolumeReading& r, const juce::String& when)
    {
        logMessage(when + ": fader " + r.fader + ", get_sound knob 8 " + r.knob8ByMcp + ", Master Volume " + r.master + ", Boost " + r.boost
                   + "; marks " + r.marks);
        expect(r.knob8IsVolume, when + ": knob 8 is Volume (pinned there: WP40 has no defaults)");
        expect(r.fader.isNotEmpty(), when + ": the fader reads");
        expectEquals(r.knob8ByMcp, r.fader, when + ": get_sound's knob 8 reads as the fader");
    }

    void miniLabAtTheTop()
    {
        using namespace repairFaults;
        beginTest("Juno Pad, the MiniLab connected, its fader 4 at the top (127): the fader and get_sound say +12.0 dB");
        auto o = openOn("Juno Pad");
        auto& synth = *o;
        auto& model = synth.getInterfaceModel();
        model.setHardwareConnected(true); // the MiniLab on its driver: its marks F1 to F4 on the faders
        miniLabFader(synth, 3, 127);
        // the condition as seen: the Master at 0 dB and +12 dB of Boost over it (D228), what plays
        expectWithinAbsoluteError(model.masterBoostDb(), 12.0f, 0.01f, "the MiniLab's top: +12 dB of Boost");
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // 0.14.0 (WP40, D566): knob 8 has no default; pinned
        const auto r = readVolume(synth);
        expect(r.marks.contains("F4"), "the MiniLab's F4 on Volume: " + r.marks);
        expectEquals(r.master, juce::String("0.0 dB"), "the Master Volume at its top");
        expectEquals(r.fader, juce::String("+12.0 dB"), "the fader reads what plays, the Boost over 0 dB");
        expectOneVolume(r, "at the top");
        model.setHardwareConnected(false);
    }

    void belowTheTop()
    {
        using namespace repairFaults;
        beginTest("Supersaw, the MiniLab's fader 4 at half (64): no Boost; the fader and get_sound say the Master's value");
        auto o = openOn("Supersaw");
        auto& synth = *o;
        auto& model = synth.getInterfaceModel();
        model.setHardwareConnected(true);
        miniLabFader(synth, 3, 64);
        expectEquals(model.masterBoostDb(), 0.0f, "no Boost below the top");
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // WP40: pinned, no default
        const auto r = readVolume(synth);
        expectEquals(r.fader, r.master, "the fader reads the Master Volume");
        expectOneVolume(r, "at half");
        model.setHardwareConnected(false);
    }

    void restoredState()
    {
        using namespace repairFaults;
        beginTest("The app's restored state (the Boost kept from a session that left the MiniLab's fader 4 at the top), Juno Pad: one Volume");
        juce::MemoryBlock state;
        {
            auto before = std::make_unique<SynthAudioProcessor>();
            before->setCurrentProgram(juce::jmax(0, soundNamed("Juno Pad")));
            before->getInterfaceModel().setHardwareConnected(true);
            miniLabFader(*before, 3, 127);
            before->getStateInformation(state);
        }
        auto o = openOn("Supersaw", [&state](SynthAudioProcessor& s)
        {
            s.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            s.getInterfaceModel().setHardwareConnected(true); // connected at the start, nothing moved yet
        });
        auto& synth = *o;
        expectWithinAbsoluteError(synth.getInterfaceModel().masterBoostDb(), 12.0f, 0.01f, "the Boost restored with the state");
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // WP40: pinned, no default
        const auto r = readVolume(synth);
        expectEquals(r.fader, juce::String("+12.0 dB"), "the restored fader reads what plays");
        expectOneVolume(r, "restored");
        // and after a sound is loaded (the faders and the Boost stay, D184, D225)
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // WP40: a sound's pins are its own: pinned again
        expectOneVolume(readVolume(synth), "restored, then Supersaw loaded");
        synth.getInterfaceModel().setHardwareConnected(false);
    }
};

static RepairVolumeReadsTests repairVolumeReadsTests;
