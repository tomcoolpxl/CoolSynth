// Idle knobs (0.9.8, WP26 pick 6 and D489): every condition the model calls idle (src/interface/IdleRules.cpp) held by
// the engine. Each case sets a sound up with the condition holding, renders a short phrase offline through the whole
// processor with the knob at two far-apart values and finds the output the same; then lifts the condition and finds
// it different. The model must call the knob idle in the first state and not in the second, so the table and the
// engine cannot drift apart. A test of the model's table, not a sound test: 24 kHz, notes of a fraction of a second.
// The processor on the heap (MSVC Debug frames). Group "Idle knobs (0.9.8)".

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    namespace ids = coolsynth::parameters::ids;

    constexpr double renderRate = 24000.0;
    constexpr int block = 256;

    struct Event
    {
        enum class Kind { on, off, bend, wheel } kind;
        double at;
        int number;
        int value;
    };
    Event on(double at, int note, int velocity = 100) { return { Event::Kind::on, at, note, velocity }; }
    Event off(double at, int note) { return { Event::Kind::off, at, note, 0 }; }

    struct Phrase
    {
        std::vector<Event> events;
        double seconds = 0.5;
    };
    Phrase note(int n = 60, double length = 0.35, double seconds = 0.5) { return { { on(0.0, n), off(length, n) }, seconds }; }
    Phrase chord(double length = 0.35, double seconds = 0.5) { return { { on(0.0, 60), on(0.0, 64), on(0.0, 67), off(length, 60), off(length, 64), off(length, 67) }, seconds }; }
    Phrase held(double seconds) { return { { on(0.0, 60), on(0.0, 64), on(0.0, 67) }, seconds }; }

    /** The processor, its parameters set by text or value, and renders. */
    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth = []
        {
            auto s = std::make_unique<SynthAudioProcessor>();
            s->setNonRealtime(true);
            s->ignoreLoadForTesting(true);
            s->setPlayConfigDetails(0, 2, renderRate, block);
            s->prepareToPlay(renderRate, block);
            return s;
        }();

        juce::RangedAudioParameter& p(const juce::String& id) const
        {
            auto* found = synth->getValueTreeState().getParameter(id);
            jassert(found != nullptr);
            return *found;
        }
        void n(const juce::String& id, float normalised) const { p(id).setValueNotifyingHost(normalised); }
        /** By text; a slot's type as the panel changes it, each value at the new type's start. */
        void t(const juce::String& id, const juce::String& text) const
        {
            auto& q = p(id);
            q.setValueNotifyingHost(q.getValueForText(text));
            if (id.endsWith(".type"))
                for (int k = 1; k <= sv3::maxSlotParameters; ++k)
                    if (auto* v = synth->getValueTreeState().getParameter(id.dropLastCharacters(4) + "p" + juce::String(k)))
                        v->setValueNotifyingHost(v->getDefaultValue());
        }
        void plain(const juce::String& id, float units) const { auto& q = p(id); q.setValueNotifyingHost(q.convertTo0to1(units)); }
        /** Layer A's matrix row `slot`: `source` to `destination` at `amount`. */
        void route(int slot, sv3::ModSource source, int destination, float amount = 0.5f, pv::Part part = pv::Part::a) const
        {
            plain(pv::matrixParameterId(part, slot, "src"), static_cast<float>(source));
            plain(pv::matrixParameterId(part, slot, "dst"), static_cast<float>(destination));
            plain(pv::matrixParameterId(part, slot, "amount"), amount);
        }

        /** Every setting at its default: layer A's VA into its Ladder, layer B empty, no effects; no solo, no names. */
        void init() const
        {
            synth->setSoloLayer(-1);
            for (int m = 0; m < sv3::macroCount; ++m)
                synth->renameMacro(m, {});
            for (int pass = 0; pass < 2; ++pass) // the types first, then each value at its type's start
                for (auto* base : synth->getParameters())
                    if (auto* q = dynamic_cast<juce::RangedAudioParameter*>(base))
                        if (auto* knob = dynamic_cast<coolsynth::parameters::v3::MacroParameter*>(q); knob != nullptr && knob->target() != nullptr)
                            continue; // a knob 5 to 8 is its default's setting (WP31): its own 0 would turn Volume down
                        else if ((pass == 0) == q->getParameterID().endsWith(".type") && q->getValue() != q->getDefaultValue())
                            q->setValueNotifyingHost(q->getDefaultValue());
        }

        std::vector<float> render(const Phrase& phrase) const
        {
            synth->reset();
            std::vector<float> out;
            juce::AudioBuffer<float> buffer(2, block);
            juce::MidiBuffer midi;
            const int blocks = static_cast<int>(std::ceil(phrase.seconds * renderRate / block));
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                for (const auto& e : phrase.events)
                {
                    const auto sample = static_cast<juce::int64>(e.at * renderRate);
                    if (sample < static_cast<juce::int64>(b) * block || sample >= static_cast<juce::int64>(b + 1) * block)
                        continue;
                    const int offset = static_cast<int>(sample - static_cast<juce::int64>(b) * block);
                    switch (e.kind)
                    {
                        case Event::Kind::on: midi.addEvent(juce::MidiMessage::noteOn(1, e.number, static_cast<juce::uint8>(e.value)), offset); break;
                        case Event::Kind::off: midi.addEvent(juce::MidiMessage::noteOff(1, e.number), offset); break;
                        case Event::Kind::bend: midi.addEvent(juce::MidiMessage::pitchWheel(1, e.value), offset); break;
                        case Event::Kind::wheel: midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, e.value), offset); break;
                    }
                }
                buffer.clear();
                synth->processBlock(buffer, midi);
                for (int ch = 0; ch < 2; ++ch)
                    out.insert(out.end(), buffer.getReadPointer(ch), buffer.getReadPointer(ch) + block);
            }
            return out;
        }
    };

    float largestApart(const std::vector<float>& a, const std::vector<float>& b)
    {
        float most = 0.0f;
        for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
            most = std::max(most, std::abs(a[i] - b[i]));
        return most;
    }

    float peak(const std::vector<float>& a)
    {
        float most = 0.0f;
        for (const float v : a)
            most = std::max(most, std::abs(v));
        return most;
    }

    struct Case
    {
        juce::String name;
        std::function<void(const Rig&)> base;
        juce::String target;
        float a, b; // the knob's two values, normalised
        std::function<void(const Rig&)> lift;
        Phrase phrase = note();
    };

    const juce::String layerA = "pA.";

    std::vector<Case> cases()
    {
        namespace md = sv3::modDestination;
        using S = sv3::ModSource;
        std::vector<Case> all;
        const auto add = [&all](Case c) { all.push_back(std::move(c)); };
        const auto mode = [](const char* name) { return [name](const Rig& r) { r.t(layerA + "play.mode", name); }; };
        const auto both = [](std::function<void(const Rig&)> f, std::function<void(const Rig&)> g) { return [f, g](const Rig& r) { f(r); g(r); }; };
        const auto layerB = [](const Rig& r) { r.t("pB.g1.type", "VA"); };

        // E1: the play mode decides
        for (const char* target : { "play.voices", "play.voiceSpread" })
            add({ juce::String(target) + " under Legato", mode("Legato"), layerA + target, 0.0f, 1.0f, mode("Poly"), chord() });
        for (const char* target : { "play.unison", "play.unisonDetune", "play.unisonSpread" })
            add({ juce::String(target) + " under Poly", mode("Poly"), layerA + target, 0.0f, 1.0f, mode("Unison") });
        const Phrase overlap { { on(0.0, 60), on(0.1, 67), off(0.4, 60), off(0.4, 67) }, 0.5 };
        add({ "Key Priority under Poly", mode("Poly"), layerA + "play.priority", 0.5f, 1.0f, mode("Mono"), overlap });
        const Phrase upward { { on(0.0, 60), off(0.15, 60), on(0.15, 67), off(0.45, 67) }, 0.55 };
        const Phrase downward { { on(0.0, 67), off(0.15, 67), on(0.15, 60), off(0.45, 60) }, 0.55 };
        const auto glide = [](const Rig& r) { r.n(layerA + "voice.glide", 0.5f); };
        // Kit: one voice struck and let go at once, so a kick that rings (Part::kitNoteOn)
        const auto kit = [](const Rig& r) { r.t(layerA + "play.mode", "Kit"); r.t(layerA + "g1.type", "Kick"); };
        const Phrase kitOverlap { { on(0.0, 36), on(0.1, 43), off(0.4, 36), off(0.4, 43) }, 0.5 };
        const Phrase kitUp { { on(0.0, 36), off(0.15, 36), on(0.15, 43), off(0.45, 43) }, 0.55 };
        const Phrase kitDown { { on(0.0, 43), off(0.15, 43), on(0.15, 36), off(0.45, 36) }, 0.55 };
        add({ "Key Priority under Kit", kit, layerA + "play.priority", 0.5f, 1.0f, mode("Mono"), kitOverlap });
        add({ "Glide under Kit", kit, layerA + "voice.glide", 0.0f, 0.6f, mode("Poly"), kitUp });
        add({ "Glide Mode under Kit", both(kit, glide), layerA + "voice.glideMode", 0.0f, 1.0f, mode("Poly"), kitUp });
        add({ "Glide Down under Kit", both(kit, glide), layerA + "voice.glideDown", 0.0f, 1.0f, mode("Poly"), kitDown });
        add({ "Glide Legato Only under Kit", both(kit, glide), layerA + "play.glideLegato", 0.0f, 1.0f, mode("Poly"), kitUp });
        const auto mono = mode("Mono");
        add({ "Glide Mode at Glide 0", mono, layerA + "voice.glideMode", 0.0f, 1.0f, glide, upward });
        add({ "Glide Down at Glide 0", mono, layerA + "voice.glideDown", 0.0f, 1.0f, glide, downward });
        add({ "Glide Legato Only at Glide 0", mono, layerA + "play.glideLegato", 0.0f, 1.0f, glide, upward });

        // E2: Key Track off on every source, and the Ladder's own Key Track at 0
        const auto keyOff = [](const Rig& r) { r.t(layerA + "g1.key", "Off"); r.n(layerA + "p1.p4", 0.0f); };
        const auto keyOn = [](const Rig& r) { r.t(layerA + "g1.key", "On"); };
        add({ "Bend Range with Key Track off", keyOff, layerA + "play.bendRange", 0.0f, 1.0f, keyOn,
              { { on(0.0, 60), { Event::Kind::bend, 0.0, 0, 16383 }, off(0.35, 60) }, 0.5 } });
        add({ "Layer Fine with Key Track off", keyOff, layerA + "mix.fine", 0.0f, 1.0f, keyOn });
        add({ "Drift with Key Track off", keyOff, layerA + "voice.drift", 0.0f, 1.0f, keyOn });

        // E3: VA
        add({ "VA Pulse Width at Shape Saw", [](const Rig& r) { r.t(layerA + "g1.p1", "Saw"); }, layerA + "g1.p2", 0.0f, 1.0f,
              [](const Rig& r) { r.t(layerA + "g1.p1", "Pulse"); } });
        for (const int k : { 4, 5, 6 })
            add({ "VA P" + juce::String(k) + " at Unison 1", [](const Rig& r) { r.t(layerA + "g1.p3", "1"); }, layerA + "g1.p" + juce::String(k), 0.0f, 1.0f,
                  [](const Rig& r) { r.t(layerA + "g1.p3", "4"); } });
        add({ "VA Mix at Unison 2", [](const Rig& r) { r.t(layerA + "g1.p3", "2"); }, layerA + "g1.p6", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g1.p3", "4"); } });

        // E4: Wavetable
        for (const int k : { 4, 5 })
            add({ "Wavetable P" + juce::String(k) + " at Unison 1", [](const Rig& r) { r.t(layerA + "g1.type", "Wavetable"); r.t(layerA + "g1.p3", "1"); },
                  layerA + "g1.p" + juce::String(k), 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g1.p3", "3"); } });

        // E5: Noise
        const auto noise = [](const char* type) { return [type](const Rig& r) { r.t(layerA + "g1.type", "Noise"); r.t(layerA + "g1.p1", type); }; };
        const auto noiseTo = [](const char* type) { return [type](const Rig& r) { r.t(layerA + "g1.p1", type); }; };
        add({ "Noise Resonance at White", noise("White"), layerA + "g1.p3", 0.0f, 1.0f, noiseTo("Band") });
        add({ "Noise Chip Mode at White", noise("White"), layerA + "g1.p4", 0.0f, 1.0f, noiseTo("Chip") });
        add({ "Noise Clock at Pink", noise("Pink"), layerA + "g1.p5", 0.0f, 1.0f, noiseTo("Chip") });
        add({ "Noise Width at Chip", noise("Chip"), layerA + "g1.p6", 0.0f, 1.0f, noiseTo("White") });
        for (const char* field : { "oct", "semi", "fine", "key" })
            add({ "Noise " + juce::String(field) + " at Brown", noise("Brown"), layerA + "g1." + field, 0.0f, 1.0f, noiseTo("Band"), note(72) });

        // E6: FM2 at Mix 100 %
        for (const int k : { 3, 5 })
            add({ "FM2 P" + juce::String(k) + " at Mix 100 %", [](const Rig& r) { r.t(layerA + "g1.type", "FM2"); r.n(layerA + "g1.p6", 1.0f); },
                  layerA + "g1.p" + juce::String(k), 0.0f, 1.0f, [](const Rig& r) { r.n(layerA + "g1.p6", 0.5f); } });

        // E7: a generated sample with Loop Off
        for (const int k : { 4, 5, 6 })
            add({ "Sample P" + juce::String(k) + " with Loop Off", [k](const Rig& r) { r.t(layerA + "g1.type", "Sample"); r.n(layerA + "g1.p1", 0.0f); r.t(layerA + "g1.p3", "Off"); if (k != 5) r.n(layerA + "g1.p5", 0.3f); },
                  layerA + "g1.p" + juce::String(k), k == 4 ? 0.0f : 0.1f, k == 4 ? 0.2f : 0.6f, [](const Rig& r) { r.t(layerA + "g1.p3", "On"); }, note(60, 2.4, 2.5) });

        // E8 and E13: Combine and its Amount
        const auto second = [](const char* type, const char* combine)
        {
            return [type, combine](const Rig& r) { r.t(layerA + "g2.type", type); r.t(layerA + "g2.combine", combine); };
        };
        const auto combineTo = [](const char* combine) { return [combine](const Rig& r) { r.t(layerA + "g2.combine", combine); }; };
        add({ "Grain Sample at Combine Live", second("Grain", "Live"), layerA + "g2.p1", 0.0f, 1.0f, combineTo("Off") });
        add({ "Grain Key Track at Combine Live", second("Grain", "Live"), layerA + "g2.key", 0.0f, 1.0f, combineTo("Off"), note(72) });
        add({ "Grain Amount at Combine Live", second("Grain", "Live"), layerA + "g2.amount", 0.0f, 1.0f, combineTo("Ring") });
        add({ "VA Amount at Combine Off", second("VA", "Off"), layerA + "g2.amount", 0.0f, 1.0f, combineTo("Ring") });
        add({ "VA Amount at Combine Sync", second("VA", "Sync"), layerA + "g2.amount", 0.0f, 1.0f, combineTo("Ring") });
        add({ "VA Amount at Combine Live", second("VA", "Live"), layerA + "g2.amount", 0.0f, 1.0f, combineTo("Ring") });
        add({ "Noise Amount at Combine FM", second("Noise", "FM"), layerA + "g2.amount", 0.0f, 1.0f, combineTo("Ring") });
        const auto nothingBefore = [](const Rig& r) { r.t(layerA + "g1.type", "Off"); r.t(layerA + "g2.type", "FM2"); r.t(layerA + "g2.combine", "Ring"); };
        const auto firstBack = [](const Rig& r) { r.t(layerA + "g1.type", "VA"); };
        add({ "Amount with G1 empty", nothingBefore, layerA + "g2.amount", 0.0f, 1.0f, firstBack });
        add({ "Combine with G1 empty", nothingBefore, layerA + "g2.combine", 0.4f, 0.8f, firstBack });
        add({ "Amount with G1 off", [](const Rig& r) { r.t(layerA + "g1.on", "Off"); r.t(layerA + "g2.type", "FM2"); r.t(layerA + "g2.combine", "Ring"); },
              layerA + "g2.amount", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g1.on", "On"); } });

        // E9: Chip
        const auto chip = [](const char* chipName, const char* wave)
        {
            return [chipName, wave](const Rig& r) { r.t(layerA + "g1.type", "Chip"); r.t(layerA + "g1.p1", chipName); r.t(layerA + "g1.p2", wave); };
        };
        add({ "Chip Duty at Wave Saw", chip("NES", "Saw"), layerA + "g1.p3", 0.1f, 0.9f, [](const Rig& r) { r.t(layerA + "g1.p2", "Pulse"); } });
        add({ "Chip Duty on AY", chip("AY", "Pulse"), layerA + "g1.p3", 0.1f, 0.9f, [](const Rig& r) { r.t(layerA + "g1.p1", "NES"); } });
        add({ "Chip Table at Wave Pulse", chip("NES", "Pulse"), layerA + "g1.p4", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g1.p2", "Table"); } });
        for (const int k : { 6, 7 })
            add({ "Chip P" + juce::String(k) + " at Sequence Off", chip("NES", "Pulse"), layerA + "g1.p" + juce::String(k), 0.0f, 1.0f,
                  [](const Rig& r) { r.t(layerA + "g1.p5", "Duty Sweep"); } });
        add({ "Chip Output on SCC", chip("SCC", "Pulse"), layerA + "g1.p11", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g1.p1", "NES"); } });

        // E10: Kick, Modern
        const auto modern = [](const Rig& r) { r.t(layerA + "g1.type", "Kick"); r.n(layerA + "g1.p1", 1.0f); };
        add({ "Kick Shape at Modern", modern, layerA + "g1.p8", 0.0f, 1.0f, [](const Rig& r) { r.n(layerA + "g1.p1", 0.0f); }, note(36) });
        add({ "Kick Punch Time at Modern, Punch 0", both(modern, [](const Rig& r) { r.n(layerA + "g1.p3", 0.0f); }), layerA + "g1.p4", 0.0f, 1.0f,
              [](const Rig& r) { r.n(layerA + "g1.p3", 0.5f); }, note(36) });

        // E12: the 808s ignore pitch
        for (const char* type : { "808 Drums", "808 Metal", "808 Snare & Clap" })
            add({ juce::String(type) + " Semitone", [type](const Rig& r) { r.t(layerA + "g1.type", type); }, layerA + "g1.semi", 0.0f, 1.0f,
                  [](const Rig& r) { r.t(layerA + "g1.type", "VA"); }, note(juce::String(type) == "808 Drums" ? 36 : juce::String(type) == "808 Metal" ? 56 : 38) });

        // E14: filters
        add({ "Ladder Bass at BP", [](const Rig& r) { r.t(layerA + "p1.p5", "BP"); }, layerA + "p1.p6", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "p1.p5", "LP24"); } });
        add({ "Ladder Bass at HP12", [](const Rig& r) { r.t(layerA + "p1.p5", "HP12"); }, layerA + "p1.p6", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "p1.p5", "LP24"); } });
        add({ "Ladder G3 To Cutoff with G3 empty", [](const Rig&) {}, layerA + "p1.p7", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g3.type", "VA"); } });
        const auto svf = [](const Rig& r) { r.t(layerA + "p1.type", "SVF"); r.t(layerA + "p1.p5", "LP"); };
        add({ "SVF Morph at Mode LP", svf, layerA + "p1.p6", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "p1.p5", "LP>HP"); } });
        add({ "SVF Curve at Character Clean", both(svf, [](const Rig& r) { r.t(layerA + "p1.p7", "Clean"); }), layerA + "p1.p8", 0.0f, 1.0f,
              [](const Rig& r) { r.t(layerA + "p1.p7", "SID 6581"); } });
        for (const char* target : { "voice.env2ToP1", "voice.velToP1" })
            add({ juce::String(target) + " with P1 empty", [](const Rig& r) { r.t(layerA + "p1.type", "Off"); }, layerA + target, 0.0f, 1.0f,
                  [](const Rig& r) { r.t(layerA + "p1.type", "Ladder"); } });

        // E15: Brightness and Space
        add({ "Brightness with no filter", [](const Rig& r) { r.t(layerA + "p1.type", "Off"); }, ids::brightness, 0.0f, 1.0f,
              [](const Rig& r) { r.t(layerA + "p1.type", "Ladder"); } });
        add({ "Space with no delay or reverb", [](const Rig&) {}, ids::space, 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "i1.type", "Reverb"); }, note(60, 0.2, 0.8) });

        // E16: effects
        const auto effect = [](juce::String slot, const char* type, const char* sync)
        {
            return [slot, type, sync](const Rig& r) { r.t(slot + ".type", type); r.t(slot + ".p" + (juce::String(type) == "Delay" ? "4" : "6"), sync); };
        };
        const auto syncTo = [](juce::String slot, const char* type, const char* sync)
        {
            return [slot, type, sync](const Rig& r) { r.t(slot + ".p" + (juce::String(type) == "Delay" ? "4" : "6"), sync); };
        };
        const auto echo = note(60, 0.1, 0.9);
        add({ "Delay Time with Sync on", effect(layerA + "i1", "Delay", "On"), layerA + "i1.p1", 0.1f, 0.6f, syncTo(layerA + "i1", "Delay", "Off"), echo });
        add({ "Delay Division with Sync off", effect(layerA + "i1", "Delay", "Off"), layerA + "i1.p5", 0.0f, 0.5f, syncTo(layerA + "i1", "Delay", "On"), echo });
        add({ "Master Delay Time with Sync on", effect("f1", "Delay", "On"), "f1.p1", 0.1f, 0.6f, syncTo("f1", "Delay", "Off"), echo });
        add({ "Pitch Delay with Sync on", both(effect(layerA + "i1", "Pitch", "On"), [](const Rig& r) { r.n(layerA + "i1.p4", 1.0f); }), layerA + "i1.p5", 0.0f, 0.6f,
              syncTo(layerA + "i1", "Pitch", "Off"), echo });
        add({ "Pitch Division with Sync off", both(effect(layerA + "i1", "Pitch", "Off"), [](const Rig& r) { r.n(layerA + "i1.p4", 1.0f); }), layerA + "i1.p7", 0.0f, 0.6f,
              syncTo(layerA + "i1", "Pitch", "On"), echo });
        for (const int k : { 1, 2, 3, 6 })
            add({ "Stutter P" + juce::String(k) + " with Hold on", [](const Rig& r) { r.t(layerA + "i1.type", "Stutter"); r.t(layerA + "i1.p4", "On"); },
                  layerA + "i1.p" + juce::String(k), 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "i1.p4", "Off"); }, held(2.2) });

        // E18: the Layer page
        add({ "Layer Mode with B empty", [](const Rig&) {}, pv::partModeParameterId, 0.0f, 1.0f, layerB });
        for (const char* target : { pv::velocitySplitParameterId, pv::velocityFadeParameterId })
            add({ juce::String(target) + " at Stack", layerB, target, 0.0f, 1.0f, [](const Rig& r) { r.t(pv::partModeParameterId, "Velocity"); },
                  { { on(0.0, 60, 64), off(0.35, 60) }, 0.5 } });
        for (const char* target : { "mix.keyLow", "mix.keyHigh" })
            add({ juce::String(target) + " at Stack", layerB, layerA + target, 0.0f, 1.0f, [](const Rig& r) { r.t(pv::partModeParameterId, "Split"); }, note(40) });
        for (const char* target : { "mix.velLow", "mix.velHigh" })
            add({ juce::String(target) + " with B empty", [](const Rig&) {}, layerA + target, 0.0f, 1.0f, layerB });

        // E19 and E20: arps and chords
        const auto arpOn = [](const Rig& r) { r.t("arpEnabled", "On"); };
        const auto arpPhrase = held(1.2);
        add({ "A's own arp Rate with Own arp off", [](const Rig& r) { r.t(ids::arpEnabled, "On"); }, ids::arpRateDivision, 0.0f, 1.0f,
              [](const Rig& r) { r.t(ids::ownArpA, "On"); }, arpPhrase });
        add({ "The sound's arp Rate with A on its own arp", [](const Rig& r) { r.t("arpEnabled", "On"); r.t(ids::ownArpA, "On"); }, "arpRateDivision", 0.0f, 1.0f,
              [](const Rig& r) { r.t(ids::ownArpA, "Off"); }, arpPhrase });
        add({ "Ratchet Chance with Ratchet Off", both(arpOn, [](const Rig& r) { r.n("arpRatchetCount", 0.0f); }), "arpRatchetChance", 0.0f, 1.0f,
              [](const Rig& r) { r.n("arpRatchetCount", 1.0f); }, arpPhrase });
        add({ "Accent Amount with Accent Every Off", both(arpOn, [](const Rig& r) { r.n("arpAccentEvery", 0.0f); }), "arpAccentAmount", 0.0f, 1.0f,
              [](const Rig& r) { r.n("arpAccentEvery", 1.0f / 3.0f); }, arpPhrase });
        const auto fullRhythm = [](const Rig& r) { r.t("arpRhythm", "Euclidean"); r.plain("arpEuclideanPulses", 8.0f); r.plain("arpEuclideanSteps", 8.0f); };
        const auto fewerPulses = [](const Rig& r) { r.t("arpRhythm", "Euclidean"); r.plain("arpEuclideanPulses", 3.0f); };
        add({ "Rotation with Pulses filling the Steps", both(arpOn, fullRhythm), "arpEuclideanRotation", 0.0f, 1.0f, fewerPulses, arpPhrase });
        add({ "Rhythm with Pulses filling the Steps", both(arpOn, fullRhythm), "arpRhythm", 0.0f, 1.0f,
              [](const Rig& r) { r.plain("arpEuclideanPulses", 3.0f); }, arpPhrase });
        add({ "Arp Gate under Kit", both(arpOn, kit), "arpGate", 0.1f, 1.0f, both(mode("Poly"), [](const Rig& r) { r.t(layerA + "g1.type", "VA"); }),
              { { on(0.0, 36), on(0.0, 43) }, 1.2 } });
        add({ "Learned Note with Chord Major", [](const Rig& r) { r.t("chord.type", "Major"); }, "chord.n1", 0.0f, 1.0f,
              [](const Rig& r) { r.t("chord.type", "Learned"); } });
        add({ "Strum with Chord Off", [](const Rig&) {}, "chord.strum", 0.0f, 1.0f, [](const Rig& r) { r.t("chord.type", "Major"); } });

        // E21: envelopes at Sustain 100 % (velocity not shaping it)
        const auto flat = [](const Rig& r) { r.n(layerA + "env1.velocity", 0.0f); r.n(layerA + "env1.sustain", 1.0f); };
        const auto lower = [](const Rig& r) { r.n(layerA + "env1.sustain", 0.5f); };
        for (const char* field : { "hold", "decay", "decayCurve", "loop" })
            add({ juce::String("Env 1 ") + field + " at Sustain 100 %", flat, layerA + "env1." + field, 0.0f, juce::String(field) == "decayCurve" ? 1.0f : 0.6f, lower,
                  note(60, 1.2, 1.3) });
        add({ "Env 1 Loop with One Shot", [](const Rig& r) { r.n(layerA + "env1.sustain", 0.3f); r.t(layerA + "env1.oneShot", "On"); r.n(layerA + "env1.decay", 0.3f); },
              layerA + "env1.loop", 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "env1.oneShot", "Off"); }, note(60, 1.2, 1.3) });

        // E22: an LFO routed to the pitch, its own switches deciding
        const auto lfoToPitch = [](const char* lfo, S source) { return [lfo, source](const Rig& r) { r.route(1, source, md::pitch, 0.3f); juce::ignoreUnused(lfo); }; };
        const auto late = Phrase { { on(0.13, 60), off(0.9, 60) }, 1.0 };
        for (const auto& [lfo, source] : { std::pair<const char*, S> { "lfo1", S::lfo1 }, std::pair<const char*, S> { "glfo1", S::glfo1 } })
        {
            const juce::String l = layerA + lfo + ".";
            const auto routed = lfoToPitch(lfo, source);
            add({ juce::String(lfo) + " Rate with Sync on", both(routed, [l](const Rig& r) { r.t(l + "sync", "On"); }), l + "rate", 0.2f, 0.8f,
                  [l](const Rig& r) { r.t(l + "sync", "Off"); }, late });
            add({ juce::String(lfo) + " Division with Sync off", both(routed, [l](const Rig& r) { r.t(l + "sync", "Off"); }), l + "division", 0.2f, 0.8f,
                  [l](const Rig& r) { r.t(l + "sync", "On"); }, late });
            add({ juce::String(lfo) + " Phase with Retrigger off", both(routed, [l](const Rig& r) { r.t(l + "sync", "Off"); r.t(l + "retrigger", "Off"); r.t(l + "oneShot", "Off"); }),
                  l + "phase", 0.0f, 0.5f, [l](const Rig& r) { r.t(l + "retrigger", "On"); }, late });
            add({ juce::String(lfo) + " Retrigger with One Shot", both(both(routed, mono), [l](const Rig& r) { r.t(l + "sync", "Off"); r.t(l + "oneShot", "On"); }),
                  l + "retrigger", 0.0f, 1.0f, [l](const Rig& r) { r.t(l + "oneShot", "Off"); },
                  { { on(0.13, 60), off(0.4, 60), on(0.57, 60), off(0.9, 60) }, 1.0 } });
        }

        // E23: the step modulator routed to the pitch
        const auto stepped = [](const Rig& r) { r.route(1, S::step, md::pitch, 0.3f); r.plain(layerA + "step.length", 8.0f); };
        add({ "Step 9 past Length 8", stepped, layerA + "step.s9", 0.0f, 1.0f, [](const Rig& r) { r.plain(layerA + "step.length", 16.0f); }, note(60, 2.3, 2.4) });
        add({ "Slide 9 past Length 8", both(stepped, [](const Rig& r) { r.n(layerA + "step.s9", 1.0f); r.n(layerA + "step.s10", 0.0f); }), layerA + "step.slide9", 0.0f, 1.0f,
              [](const Rig& r) { r.plain(layerA + "step.length", 16.0f); }, note(60, 2.3, 2.4) });
        add({ "Step Glide with no Slide on", both(stepped, [](const Rig& r) { r.n(layerA + "step.s1", 1.0f); r.n(layerA + "step.s2", 0.0f); }), layerA + "step.glide", 0.0f, 1.0f,
              [](const Rig& r) { r.t(layerA + "step.slide1", "On"); }, note(60, 0.9, 1.0) });

        // E24: modulators nothing reads; Env 2's fixed connection to P1 at 0 first
        const auto noEnv2ToP1 = [](const Rig& r) { r.plain(layerA + "voice.env2ToP1", 0.0f); };
        const struct { const char* name; juce::String target; S source; } unread[] {
            { "Env 2", layerA + "env2.attack", S::env2 }, { "Env 3", layerA + "env3.attack", S::env3 }, { "LFO 1", layerA + "lfo1.rate", S::lfo1 },
            { "LFO 2", layerA + "lfo2.rate", S::lfo2 }, { "Global LFO 1", layerA + "glfo1.division", S::glfo1 }, { "Global LFO 2", layerA + "glfo2.division", S::glfo2 },
            { "Global Env", layerA + "genv.attack", S::genv }, { "Step", layerA + "step.s1", S::step }, { "Chaos", layerA + "chaos.rate", S::chaos } };
        for (const auto& u : unread)
            add({ juce::String(u.name) + " not routed", noEnv2ToP1, u.target, 0.1f, 0.9f,
                  [source = u.source](const Rig& r) { r.route(1, source, md::pitch, 0.5f); }, note(60, 0.6, 0.7) });
        add({ "Wheel to LFO 1 with LFO 1 not routed", [](const Rig&) {}, layerA + "voice.wheelToLfo1", 0.0f, 1.0f,
              [](const Rig& r) { r.route(1, S::lfo1, md::pitch, 0.5f); },
              note(60, 0.6, 0.7) });

        // E25: a named macro nothing reads, and a free one
        add({ "A named macro not routed", [](const Rig& r) { r.synth->renameMacro(0, "Bite"); }, "macro1", 0.0f, 1.0f,
              [](const Rig& r) { r.route(1, S::macro1, md::pitch, 0.5f); } });
        add({ "A free macro", [](const Rig&) {}, "macro2", 0.0f, 1.0f, [](const Rig& r) { r.route(1, S::macro2, md::pitch, 0.5f); } });

        // The faders (WP26 N7)
        add({ "Layer A fader with A empty", [](const Rig& r) { r.t(layerA + "g1.type", "Off"); r.t(layerA + "p1.type", "Off"); r.t("pB.g1.type", "VA"); },
              ids::volumeA, 0.0f, 1.0f, [](const Rig& r) { r.t(layerA + "g1.type", "VA"); } });
        add({ "Layer A fader with B soloed", [](const Rig& r) { r.t("pB.g1.type", "VA"); r.synth->setSoloLayer(1); }, ids::volumeA, 0.0f, 1.0f,
              [](const Rig& r) { r.synth->setSoloLayer(-1); } });
        add({ "FX fader with no master effect", [](const Rig& r) { r.n(layerA + "mix.fx", 1.0f); }, ids::volumeFx, 0.0f, 1.0f,
              [](const Rig& r) { r.t("f1.type", "Reverb"); } });

        // Two of before (D404), held the same way
        add({ "Arp Rate with the arp off", [](const Rig&) {}, "arpRateDivision", 0.0f, 1.0f, arpOn, arpPhrase });
        add({ "Pulses with Rhythm Straight", arpOn, "arpEuclideanPulses", 0.0f, 0.4f, [](const Rig& r) { r.t("arpRhythm", "Euclidean"); }, arpPhrase });
        return all;
    }
}

class IdleKnobsTests final : public juce::UnitTest
{
public:
    IdleKnobsTests() : juce::UnitTest("Idle knobs (0.9.8): every idle condition held by a render (WP26 pick 6)", "Interface") {}

    void runTest() override
    {
        beginTest("The knob at two values sounds the same while idle, and different once woken");
        auto rig = std::make_unique<Rig>();
        auto& model = rig->synth->getInterfaceModel();
        const auto all = cases();
        juce::StringArray refused;
        for (const auto& c : all)
        {
            rig->init();
            c.base(*rig);
            const auto idle = model.idleOf(c.target);
            rig->n(c.target, c.a);
            const auto firstA = rig->render(c.phrase);
            rig->n(c.target, c.b);
            const auto firstB = rig->render(c.phrase);
            c.lift(*rig);
            const auto woken = model.idleOf(c.target);
            rig->n(c.target, c.a);
            const auto liftedA = rig->render(c.phrase);
            rig->n(c.target, c.b);
            const auto liftedB = rig->render(c.phrase);
            const float idleApart = largestApart(firstA, firstB), liftedApart = largestApart(liftedA, liftedB);
            logMessage(c.name + ": idle \"" + idle.words() + "\", woken \"" + woken.words() + "\"; apart " + juce::String(idleApart, 7)
                       + " idle, " + juce::String(liftedApart, 5) + " woken; peak " + juce::String(peak(firstA), 3));
            expect(idle.idle(), c.name + ": the model calls it idle");
            expect(! woken.idle(), c.name + ": the model calls it awake once lifted (" + woken.words() + ")");
            expect(peak(firstA) > 1.0e-3f, c.name + ": the idle render plays");
            expect(idleApart <= 1.0e-5f, c.name + ": the same at both values while idle, apart " + juce::String(idleApart, 7));
            expect(liftedApart > 1.0e-4f, c.name + ": different at both values once lifted, apart " + juce::String(liftedApart, 7));
            if (! (idle.idle() && ! woken.idle() && idleApart <= 1.0e-5f && liftedApart > 1.0e-4f))
                refused.add(c.name);
        }
        logMessage(juce::String(static_cast<int>(all.size())) + " conditions rendered; refused: " + juce::String(refused.size()) + " "
                   + refused.joinIntoString(", "));

        beginTest("Every reason has a step; where one action does it, wake() does it as one undo step");
        int actions = 0;
        for (const auto& c : all)
        {
            rig->init();
            c.base(*rig);
            const auto idle = model.idleOf(c.target);
            expect(idle.step.isNotEmpty(), c.name + ": a step after \"" + idle.reason + "\"");
            if (idle.action.isEmpty())
                continue;
            if (idle.chooseSoundFor >= 0)
            {
                expect(! model.wake(idle), c.name + ": the sound list is the panel's to open");
                continue;
            }
            ++actions;
            expect(model.wake(idle), c.name + ": \"" + idle.action + "\" done");
            expect(model.idleOf(c.target).reason != idle.reason, c.name + ": \"" + idle.action + "\" lifts \"" + idle.reason + "\"");
            if (idle.unsolo >= 0)
                continue; // Solo is a way of listening, no undo step, as the lid's switch
            expect(rig->synth->undo(), c.name + ": one undo step");
            expect(model.idleOf(c.target).reason == idle.reason, c.name + ": undone, \"" + idle.reason + "\" again");
        }
        logMessage(juce::String(actions) + " actions done and undone");
    }
};

static IdleKnobsTests idleKnobsTests;

/** The panel's side (WP26 picks 1 and 2, D483): the hint line's reason and step after the value, the screen reader's
    and read_screen's words, the knob menu's first row, the look in both skins (panel-098-idle*.png). */
class IdleKnobsPanelTests final : public juce::UnitTest
{
public:
    IdleKnobsPanelTests() : juce::UnitTest("Idle knobs (0.9.8): the hint's step, the menu's row, the look, the MCP", "Interface") {}

    void runTest() override
    {
        namespace ctl = coolsynth::controls;
        const juce::ScopedJuceInitialiser_GUI gui;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        beginTest("The hint line: the reason and the step right after the value, then the mouse words (WP26 pick 1 A)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& state = synth->getValueTreeState();
        if (synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        if (auto* arp = state.getParameter("arpEnabled"))
            arp->setValueNotifyingHost(0.0f);
        panel->frameNow();
        auto* rate = dynamic_cast<ctl::Knob*>(board.map().find("arp.rate"));
        expect(rate != nullptr, "arp.rate");
        if (rate == nullptr)
            return;
        const auto hint = rate->hint();
        expect(hint.startsWith("Arp" + dot + "Rate: ") && hint.contains(dot + "idle: arp off, turn on Arp" + dot + "drag" + dot + "Shift: fine"), hint);
        expect(rate->getDescription().contains("idle: arp off, turn on Arp"), "the screen reader: " + rate->getDescription());
        const auto screen = panel->describeForMcp(true);
        expect(screen.contains("idle: arp off, turn on Arp"), "read_screen says the step");

        beginTest("The faders: Layer B with B empty, Effects with no master effect (WP26 N7)");
        auto* layerB = dynamic_cast<ctl::Knob*>(board.map().find("volumeB"));
        auto* effects = dynamic_cast<ctl::Knob*>(board.map().find("volumeFx"));
        expect(layerB != nullptr && layerB->idleWords() == "layer empty, choose a sound for B", layerB != nullptr ? layerB->hint() : juce::String("volumeB"));
        // 0.11.0 (WP34 bundle 3): no slot code in the step, "add one"
        expect(effects != nullptr && effects->idleWords() == "no master effects, add one", effects != nullptr ? effects->hint() : juce::String("volumeFx"));
        expect(screen.contains("Layer B = ") && screen.contains("idle: layer empty, choose a sound for B"), "read_screen's fader words");

        beginTest("D483: the idle knob at 40 %, its name and value at full strength in the dim ink, both looks pictured");
        shootBothLooks(*panel, "098-idle");
        expect(rate->idle(), "pictured idle");

        beginTest("The menu starts with the step where one action does it (WP26 pick 2 A), through the MCP");
        auto said = panel->clickForMcp("arp.rate.menu");
        expect(board.menu().showing(), "the knob's menu: " + said);
        auto rows = board.menu().rows();
        expect(! rows.empty() && rows.front().text == "Turn on Arp", "first row: " + (rows.empty() ? juce::String() : rows.front().text));
        said = panel->clickForMcp("arp.rate.menu.Turn on Arp");
        panel->frameNow();
        expect(state.getParameter("arpEnabled")->getValue() >= 0.5f && ! rate->idle(),
               "the arp on, the knob awake: " + said + " | arp " + juce::String(state.getParameter("arpEnabled")->getValue()) + ", " + rate->hint());
        expect(rate->hint().contains("idle") == false, rate->hint());
        expect(synth->undo(), "one undo step");
        panel->frameNow();
        expect(rate->idle(), "undone: idle again");

        beginTest("No row where the step needs a choice; Choose a sound for B… opens the browser loading into B");
        if (auto* free = dynamic_cast<ctl::Knob*>(board.map().find("macro.8")); free != nullptr && free->idle())
        {
            (void) panel->clickForMcp("macro.8.menu");
            rows = board.menu().rows();
            expect(! rows.empty() && rows.front().text == "Reset", free->idleWords() + ": first row " + (rows.empty() ? juce::String() : rows.front().text));
            board.menu().close();
        }
        (void) panel->clickForMcp("volumeB.menu");
        rows = board.menu().rows();
        const juce::String choose = "Choose a sound for B" + juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        expect(! rows.empty() && rows.front().text == choose, "first row: " + (rows.empty() ? juce::String() : rows.front().text));
        (void) panel->clickForMcp("volumeB.menu." + choose);
        panel->frameNow();
        expect(board.browser().showing() && synth->getInterfaceModel().loadTarget() == 1, "the browser, Load into B");
        board.browser().hide();
        panel->frameNow();
    }

private:
    /** The panel in both looks, panel-<name>.png and panel-<name>-ice.png beside the test program. */
    static void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
            (void) file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }
};

static IdleKnobsPanelTests idleKnobsPanelTests;
