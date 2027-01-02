// Pitch by a drop on the pitch knobs: the Output card's Transpose and Fine, a source's Semitone and Fine. What a route
// starts with, one route for two knobs, the knob that wears its ring, its amount's words in semitones and cents, the
// Step Seq's notes, and what the synth plays: a Quantized octave on whole semitones, 20 cents of vibrato. The renders go to
// the folder COOLSYNTH_PITCH_OUT names, for the click scan. Group "Interface". The processors live on the heap and each test
// is a function of its own (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>


#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/Notices.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "screen/LinkBridge.h"
#include "synth/v3/Modulation.h"

#if JUCE_MSVC
 #define PITCH_TEST_APART __declspec(noinline)
#else
 #define PITCH_TEST_APART
#endif

namespace
{
namespace pitchroute
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::ui::ModRoutings;
    using coolsynth::ui::RoutingRow;
    using Reach = ModRoutings::Reach;

    constexpr int quantized = static_cast<int>(sv3::ModCurve::quantized);
    int src(sv3::ModSource s) { return static_cast<int>(s); }
    juce::String utf(const char* words) { return juce::String(juce::CharPointer_UTF8(words)); }

    std::unique_ptr<SynthAudioProcessor> init()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadInit();
        return synth;
    }

    void set(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            p->endChangeGesture();
        }
        else
            jassertfalse;
    }

    /** The route a drop makes: with what startOf gives it, as LinkBridge's. */
    int drop(SynthAudioProcessor& synth, sv3::ModSource source, const juce::String& id)
    {
        auto& routings = synth.getModRoutings();
        const auto start = routings.startOf(id.startsWith("pB.") ? 1 : 0, src(source), id, synth.getValueTreeState().getParameter(id)->getValue());
        return routings.add(id.startsWith("pB.") ? 1 : 0, src(source), id, start.amount, start.curve);
    }

    std::optional<RoutingRow> rowAt(SynthAudioProcessor& synth, int index, int layer = 0)
    {
        for (const auto& r : synth.getModRoutings().rows())
            if (r.kind == RoutingRow::Kind::matrix && r.layer == layer && r.index == index)
                return r;
        return std::nullopt;
    }

    juce::String amountId(int index) { return pv::matrixParameterId(pv::Part::a, index + 1, "amount"); }

    juce::var args(std::initializer_list<std::pair<const char*, juce::var>> properties)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [key, value] : properties)
            o->setProperty(key, value);
        return juce::var(o);
    }

    constexpr double rate = 48000.0;
    constexpr int block = 128;

    /** A note held that long on the sound as it stands; the left channel. */
    std::vector<float> render(SynthAudioProcessor& synth, int note, double seconds, const char* name)
    {
        synth.setNonRealtime(true);
        synth.prepareToPlay(rate, block);
        juce::AudioBuffer<float> buffer(2, block);
        std::vector<float> left;
        const int blocks = static_cast<int>(seconds * rate / block);
        for (int b = -40; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
            buffer.clear();
            synth.processBlock(buffer, midi);
            if (b >= 0)
                left.insert(left.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
        }
        synth.releaseResources();
        if (const auto folder = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_PITCH_OUT", {}); folder.isNotEmpty())
        {
            const juce::File file(juce::File(folder).getChildFile(juce::String(name) + ".wav"));
            file.deleteFile();
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
            juce::WavAudioFormat wav;
            if (auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(rate).withNumChannels(1).withBitsPerSample(24)))
            {
                const float* channels[] { left.data() };
                writer->writeFromFloatArrays(channels, 1, static_cast<int>(left.size()));
            }
        }
        return left;
    }

    /** The cents over `hz` of the sound in a stretch, from its rising zero crossings. */
    double centsOver(const std::vector<float>& x, double hz, double from, double to)
    {
        double first = -1.0, last = -1.0;
        int cycles = -1;
        const auto end = std::min(x.size(), static_cast<std::size_t>(to * rate));
        for (auto i = static_cast<std::size_t>(from * rate) + 1; i < end; ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            {
                last = static_cast<double>(i - 1) + static_cast<double>(-x[i - 1]) / static_cast<double>(x[i] - x[i - 1]);
                if (first < 0.0)
                    first = last;
                ++cycles;
            }
        return cycles > 0 ? 1200.0 * std::log2(rate * cycles / (last - first) / hz) : -99999.0;
    }
}
}

class PitchRouteTests final : public juce::UnitTest
{
public:
    PitchRouteTests() : juce::UnitTest("Pitch routes: a drop on Transpose, Semitone and Fine", "Interface") {}

    PITCH_TEST_APART void words()
    {
        using namespace pitchroute;
        beginTest("A pitch route's amount reads in semitones, and in cents under one");
        const std::pair<double, const char*> cases[] { { 12.0, "12 st" }, { -7.0, "-7 st" }, { 2.5, "2.5 st" }, { 48.0, "48 st" }, { 1.0, "1 st" },
                                                       { 0.2, "20 ct" }, { -0.29, "-29 ct" }, { 0.025, "2.5 ct" }, { 0.0, "0 st" }, { 0.9999, "1 st" } };
        for (const auto& [st, wanted] : cases)
            expectEquals(pv::pitchAmountText(static_cast<float>(st / 48.0)), juce::String(wanted));
        expectEquals(coolsynth::ui::amountWords(0.25f, true), juce::String("+12 st"));
        expectEquals(coolsynth::ui::amountWords(0.25f), juce::String("+25 %"));

        beginTest("The amount's own text follows its row's target, and takes st, ct, % and a bare number");
        auto synth = init();
        const int made = drop(*synth, sv3::ModSource::lfo1, "pA.mix.transpose");
        expect(made >= 0);
        if (made < 0)
            return;
        auto* amount = synth->getValueTreeState().getParameter(amountId(made));
        expectEquals(amount->getCurrentValueAsText(), juce::String("12 st"));
        expectEquals(amount->getText(amount->convertTo0to1(-7.0f / 48.0f), 64), juce::String("-7 st"));
        const auto typed = [&](const juce::String& text) { return amount->convertFrom0to1(amount->getValueForText(text)) * 48.0f; };
        expectWithinAbsoluteError(typed("7 st"), 7.0f, 1.0e-3f);
        expectWithinAbsoluteError(typed("7st"), 7.0f, 1.0e-3f);
        expectWithinAbsoluteError(typed("20 ct"), 0.2f, 1.0e-3f);
        expectWithinAbsoluteError(typed(utf("\xe2\x88\x92" "2.5 st")), -2.5f, 1.0e-3f);
        expectWithinAbsoluteError(typed("25 %"), 12.0f, 1.0e-3f);
        expectWithinAbsoluteError(typed("3"), 3.0f, 1.0e-3f, "a bare number in the unit shown: st");
        set(*synth, amountId(made), 0.2f / 48.0f);
        expectEquals(amount->getCurrentValueAsText(), juce::String("20 ct"));
        expectWithinAbsoluteError(typed("35"), 0.35f, 1.0e-3f, "a bare number in the unit shown: ct");
        for (const char* text : { "20 ct", "20ct", "20 c", "20 cent", "20 cents", "20 Cents" })
            expectWithinAbsoluteError(typed(text), 0.2f, 1.0e-3f, text);
        for (const char* text : { "2.5 st", "2,5 st", "2,5 semi", "+2.5 semitones", "250 cents" })
            expectWithinAbsoluteError(typed(text), 2.5f, 1.0e-3f, text);
        expectWithinAbsoluteError(typed("1 semitone"), 1.0f, 1.0e-3f);
        for (const char* text : { "1 oct", "1oct", "1 octave", "1,0 octaves", "12 st" })
            expectWithinAbsoluteError(typed(text), 12.0f, 1.0e-3f, text);
        expectWithinAbsoluteError(typed("-1 oct"), -12.0f, 1.0e-3f);
        expectWithinAbsoluteError(typed("9 octaves"), 48.0f, 1.0e-3f, "the most there is");
        expectWithinAbsoluteError(typed(",5 st"), 0.5f, 1.0e-3f);
        for (const char* text : { "20 Hz", "20 dB", "3 ms", "5 stx", "7 steps", "ct", "abc", "", "-", ".", "1.2.3 st", "1-2 st", "--2 st", "2 3 oc" })
            expectWithinAbsoluteError(typed(text), 0.2f, 1.0e-3f, juce::String(text) + ": no pitch, the amount stays");
        {
            auto bridge = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [](const char*, const juce::var&) {});
            expectEquals(bridge->setText(amountId(made), "20 Hz")["text"].toString(), juce::String("20 ct"), "the page's typed box: nothing set");
            expectEquals(bridge->setText(amountId(made), "1 oct")["text"].toString(), juce::String("12 st"));
        }
        // another target keeps its percent
        const int cutoff = drop(*synth, sv3::ModSource::lfo1, "pA.mix.pan");
        expect(cutoff >= 0);
        if (cutoff >= 0)
            expectEquals(synth->getValueTreeState().getParameter(amountId(cutoff))->getCurrentValueAsText(), juce::String("25 %"));
    }

    PITCH_TEST_APART void starts()
    {
        using namespace pitchroute;
        beginTest("A drop on Transpose or Semitone starts at an octave, Quantized from Step Seq; on Fine at 20 ct, Linear");
        const struct { sv3::ModSource source; const char* id; float st; int curve; const char* name; } cases[] {
            { sv3::ModSource::step, "pA.mix.transpose", 12.0f, quantized, "pA.mix.transpose" },
            { sv3::ModSource::lfo1, "pA.mix.transpose", 12.0f, 0, "pA.mix.transpose" },
            { sv3::ModSource::step, "pA.mix.fine", 0.2f, 0, "pA.mix.fine" },
            { sv3::ModSource::lfo1, "pA.mix.fine", 0.2f, 0, "pA.mix.fine" },
            { sv3::ModSource::step, "pA.g1.semi", 12.0f, quantized, "pA.g1.semi" },
            { sv3::ModSource::lfo2, "pA.g1.fine", 0.2f, 0, "pA.g1.fine" },
        };
        for (const auto& c : cases)
        {
            auto synth = init();
            const int made = drop(*synth, c.source, c.id);
            const auto row = rowAt(*synth, made);
            expect(row.has_value(), c.id);
            if (! row)
                continue;
            expectWithinAbsoluteError(row->amount * 48.0f, c.st, 1.0e-3f, c.id);
            expectEquals(row->curve, c.curve, c.id);
            expect(row->pitch && ! row->stale, c.id);
            expectEquals(row->targetId, juce::String(c.name), "its ring");
            expectEquals(row->targetSetting, juce::String("Pitch"));
            expect(synth->undo() && ! rowAt(*synth, made).has_value(), "one undo step");
        }

        beginTest("Octave, the macros and Mode still refuse; Octave says where to drop it");
        auto synth = init();
        auto& routings = synth->getModRoutings();
        for (const char* id : { "pA.g1.oct", "macro1", "pA.p1.p4", "pA.env1.attack" })
            if (synth->getValueTreeState().getParameter(id) != nullptr && juce::String(id) != "pA.p1.p4")
                expect(routings.reach(0, src(sv3::ModSource::step), id) == Reach::cannot, id);
        expectEquals(routings.refusal(0, src(sv3::ModSource::step), "pA.g1.oct"), juce::String("drop it on Semitone"));
        expect(routings.refusal(0, src(sv3::ModSource::step), "macro1").isEmpty());
    }

    PITCH_TEST_APART void oneRoute()
    {
        using namespace pitchroute;
        beginTest("Two knobs, one target: routed from one, the same modulator is routed already on the other");
        auto synth = init();
        auto& routings = synth->getModRoutings();
        const int made = drop(*synth, sv3::ModSource::step, "pA.mix.transpose");
        expect(made >= 0);
        for (const char* id : { "pA.mix.transpose", "pA.mix.fine" })
        {
            expect(routings.reach(0, src(sv3::ModSource::step), id) == Reach::already, id);
            const auto row = routings.routed(0, src(sv3::ModSource::step), id);
            expect(row.has_value() && row->index == made, id);
            expectEquals(drop(*synth, sv3::ModSource::step, id), -1, "no second row");
        }
        expect(routings.reach(0, src(sv3::ModSource::lfo1), "pA.mix.fine") == Reach::yes, "another modulator may");
        expect(routings.reach(0, src(sv3::ModSource::step), "pA.g1.semi") == Reach::yes, "a source's own pitch is another target");

        beginTest("The link: route.reach names the knobs routed already and the words of a refusal; route.add starts the route; the list");
        auto bridge = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [](const char*, const juce::var&) {});
        auto reach = bridge->act("route.reach", args({ { "layer", "A" }, { "source", src(sv3::ModSource::step) } }));
        const auto key = reach["already"]["pA.mix.fine"].toString();
        expect(key.isNotEmpty());
        expectEquals(reach["already"]["pA.mix.transpose"].toString(), key, "one route");
        expect(! reach["ids"].getArray()->contains(juce::var("pA.mix.fine")));
        expect(reach["ids"].getArray()->contains(juce::var("pA.g1.semi")) && reach["ids"].getArray()->contains(juce::var("pA.g1.fine")));
        expectEquals(reach["why"]["pA.g1.oct"].toString(), juce::String("drop it on Semitone"));
        const auto added = bridge->act("route.add", args({ { "layer", "A" }, { "source", src(sv3::ModSource::lfo1) }, { "id", "pA.g1.fine" } }));
        expect(static_cast<bool>(added["ok"]));
        int seen = 0;
        const auto topic = bridge->subscribe(juce::var("routes"))["routes"];
        for (const auto& r : *topic["routes"].getArray())
        {
            if (r["key"].toString() == added["key"].toString())
            {
                ++seen;
                expectEquals(r["targetId"].toString(), juce::String("pA.g1.fine"));
                expect(static_cast<bool>(r["pitch"]));
                expectWithinAbsoluteError(static_cast<double>(r["reach"]), 48.0, 1.0e-3, "4800 ct on a knob of 100");
            }
            if (r["key"].toString() == key)
            {
                ++seen;
                expectEquals(r["targetId"].toString(), juce::String("pA.mix.transpose"));
                expectWithinAbsoluteError(static_cast<double>(r["reach"]), 48.0 / 72.0, 1.0e-3, "48 st on a knob of 72");
            }
        }
        expectEquals(seen, 2, "both in the list");
    }

    PITCH_TEST_APART void rings()
    {
        using namespace pitchroute;
        beginTest("The ring sits on Fine while the swing fits it, else on Transpose or Semitone");
        auto synth = init();
        const int made = drop(*synth, sv3::ModSource::lfo1, "pA.mix.fine");
        const int slot = drop(*synth, sv3::ModSource::lfo1, "pA.g1.fine");
        expect(made >= 0 && slot >= 0);
        const auto ring = [&](int index, float st)
        {
            set(*synth, amountId(index), st / 48.0f);
            const auto row = rowAt(*synth, index);
            return row ? row->targetId : juce::String();
        };
        expectEquals(ring(made, 1.0f), juce::String("pA.mix.fine"), "100 ct fit");
        expectEquals(ring(made, -1.0f), juce::String("pA.mix.fine"));
        expectEquals(ring(made, 1.01f), juce::String("pA.mix.transpose"));
        expectEquals(ring(made, -12.0f), juce::String("pA.mix.transpose"));
        expectEquals(ring(slot, 0.5f), juce::String("pA.g1.fine"), "50 ct fit a source's");
        expectEquals(ring(slot, 0.51f), juce::String("pA.g1.semi"));

        beginTest("The synth's own fixed rows on a pitch wear no ring");
        for (const auto& r : synth->getModRoutings().rows())
            if (r.kind != RoutingRow::Kind::matrix)
                expect(! r.targetId.endsWith(".transpose") && ! r.targetId.endsWith(".semi") && ! r.targetId.endsWith(".fine"), r.targetName);
    }

    PITCH_TEST_APART void notes()
    {
        using namespace pitchroute;
        beginTest("A step reads with the note it plays: after the amount, Scaled by and the rounding");
        auto synth = init();
        auto& routings = synth->getModRoutings();
        set(*synth, "pA.step.s3", 0.58f);
        set(*synth, "pA.step.s4", -0.58f);
        expect(routings.stepNoteWords("pA.step.s3").isEmpty(), "no pitch route");
        const int made = drop(*synth, sv3::ModSource::step, "pA.mix.transpose");
        expect(made >= 0);
        expectEquals(routings.stepNoteWords("pA.step.s3"), utf("+58 % \xc2\xb7 +7 st"));
        expectEquals(routings.stepNoteWords("pA.step.s4"), utf("-58 % \xc2\xb7 -7 st"));
        expect(routings.stepNoteWords("pA.step.length").isEmpty() && routings.stepNoteWords("pB.step.s3").isEmpty());
        auto bridge = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [](const char*, const juce::var&) {});
        const auto says = [&bridge](const juce::String& id) { return bridge->watch(juce::Array<juce::var> { juce::var(id) })[juce::Identifier(id)]["says"].toString(); };
        expect(says("pA.step.s3").contains(utf("+58 % \xc2\xb7 +7 st")), says("pA.step.s3"));
        set(*synth, pv::matrixParameterId(pv::Part::a, made + 1, "via"), static_cast<float>(src(sv3::ModSource::macro1)));
        set(*synth, pv::macroParameterId(1), 0.5f);
        expectEquals(routings.stepNoteWords("pA.step.s3"), utf("+58 % \xc2\xb7 +3 st"), "half of 6.96 st, rounded");
        set(*synth, pv::matrixParameterId(pv::Part::a, made + 1, "via"), static_cast<float>(src(sv3::ModSource::wheel)));
        expectEquals(routings.stepNoteWords("pA.step.s3"), utf("+58 % \xc2\xb7 up to +7 st"));
        set(*synth, pv::matrixParameterId(pv::Part::a, made + 1, "via"), 0.0f);
        set(*synth, pv::matrixParameterId(pv::Part::a, made + 1, "curve"), 0.0f);
        expect(routings.stepNoteWords("pA.step.s3").isEmpty(), "Linear: no whole notes");

        beginTest("A Quantized pitch route under half a semitone says that it moves nothing");
        set(*synth, pv::matrixParameterId(pv::Part::a, made + 1, "curve"), static_cast<float>(quantized));
        expect(! routings.quantizedStill(amountId(made)));
        set(*synth, amountId(made), 0.4f / 48.0f);
        expect(routings.quantizedStill(amountId(made)));
        expect(says(amountId(made)).contains("moves nothing"), says(amountId(made)));
        set(*synth, amountId(made), 0.6f / 48.0f);
        expect(! routings.quantizedStill(amountId(made)));
    }

    PITCH_TEST_APART void liveDots()
    {
        using namespace pitchroute;
        beginTest("The live dots: an LFO's 20 ct on Fine and a step's octave on Transpose, each knob its own route's");
        auto synth = init();
        set(*synth, "pA.lfo1.rate", 5.0f);
        set(*synth, "pA.step.length", 1.0f);
        set(*synth, "pA.step.s1", 1.0f);
        expect(drop(*synth, sv3::ModSource::lfo1, "pA.mix.fine") >= 0 && drop(*synth, sv3::ModSource::step, "pA.mix.transpose") >= 0);
        synth->setNonRealtime(true);
        synth->prepareToPlay(rate, block);
        synth->getLiveState().windowShown();
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [](const char*, const juce::var&) {});
        link->pageReady();
        (void) link->watch(juce::Array<juce::var> { juce::var("pA.mix.fine"), juce::var("pA.mix.transpose") });
        juce::AudioBuffer<float> audio(2, block);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        double top = 0.5, bottom = 0.5, transpose = 0.5;
        for (int i = 0; i < 300; ++i)
        {
            audio.clear();
            synth->processBlock(audio, midi);
            midi.clear();
            link->tick();
            link->tickTaken();
            const auto dots = link->subscribe(juce::var("live"))["live"]["dots"];
            if (dots.hasProperty("pA.mix.fine"))
            {
                top = std::max(top, static_cast<double>(dots["pA.mix.fine"]));
                bottom = std::min(bottom, static_cast<double>(dots["pA.mix.fine"]));
            }
            if (dots.hasProperty("pA.mix.transpose"))
                transpose = static_cast<double>(dots["pA.mix.transpose"]);
        }
        expectWithinAbsoluteError(top, 0.6, 0.004, "20 of Fine's 200 ct up");
        expectWithinAbsoluteError(bottom, 0.4, 0.004, "and down");
        expectWithinAbsoluteError(transpose, 0.5 + 12.0 / 72.0, 0.002, "12 of Transpose's 72 st");
        synth->getLiveState().windowHidden();
        synth->releaseResources();
    }

    PITCH_TEST_APART void quantizedOctave()
    {
        using namespace pitchroute;
        beginTest("Step Seq dropped on Transpose plays whole semitones, within a cent");
        auto synth = init();
        set(*synth, "pA.step.length", 8.0f);
        const float steps[] { 0.0f, 0.58f, 1.0f, -0.42f, 0.3f, -1.0f, 0.21f, 0.77f };
        const int notes[] { 0, 7, 12, -5, 4, -12, 3, 9 };
        for (int i = 0; i < 8; ++i)
            set(*synth, "pA.step.s" + juce::String(i + 1), steps[i]);
        auto* division = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.step.division"));
        expect(division != nullptr);
        if (division != nullptr)
            set(*synth, "pA.step.division", static_cast<float>(division->choices.indexOf("1/4")));
        expect(drop(*synth, sv3::ModSource::step, "pA.mix.transpose") >= 0);
        const auto sound = render(*synth, 69, 4.0, "step-seq-12st-quantized");
        for (int i = 0; i < 8; ++i)
        {
            const double cents = centsOver(sound, 440.0, 0.5 * i + 0.15, 0.5 * i + 0.45);
            logMessage("step " + juce::String(i + 1) + ": " + juce::String(steps[i], 2) + " plays " + juce::String(cents, 2) + " ct");
            expectWithinAbsoluteError(cents, 100.0 * notes[i], 1.0, "step " + juce::String(i + 1));
        }
    }

    PITCH_TEST_APART void vibrato()
    {
        using namespace pitchroute;
        beginTest("An LFO dropped on Fine swings the pitch 20 ct either way");
        auto synth = init();
        set(*synth, "pA.lfo1.rate", 1.0f);
        expect(drop(*synth, sv3::ModSource::lfo1, "pA.mix.fine") >= 0);
        const auto sound = render(*synth, 69, 4.0, "lfo-20ct");
        double top = -99999.0, bottom = 99999.0;
        for (double at = 0.5; at < 3.9; at += 0.005)
        {
            const double cents = centsOver(sound, 440.0, at, at + 0.03);
            top = std::max(top, cents);
            bottom = std::min(bottom, cents);
        }
        logMessage("the LFO swings " + juce::String(bottom, 2) + " to " + juce::String(top, 2) + " ct");
        expectWithinAbsoluteError(top, 20.0, 1.0);
        expectWithinAbsoluteError(bottom, -20.0, 1.0);
    }

    void runTest() override
    {
        words();
        starts();
        oneRoute();
        rings();
        notes();
        liveDots();
        quantizedOctave();
        vibrato();
    }
};

static PitchRouteTests pitchRouteTests;
