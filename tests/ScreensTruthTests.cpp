// The screens tell the truth (0.9.7, WP23, D484): every small drawing held against the engine's own numbers. A shaping
// drawing (an envelope, a curve one sets) keeps its abstract shape but follows the engine's law; a reading drawing (a
// filter's response, a transfer curve, the wave played) is the engine's own function or what the real object renders.
// Each test runs the real engine object, or its public function, beside the drawing. The processors and editors live
// on the heap (MSVC Debug frames). Groups "Screens (0.9.7): ...".

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Envelope.h"
#include "synth/v3/LadderProcessor.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/SvfProcessor.h"

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    namespace screens = coolsynth::panel::screens;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** The y of a drawn line at x: the first piece of the flattened line that spans x (none where it does not reach). */
    std::optional<float> yAt(const juce::Path& p, float x)
    {
        for (juce::PathFlatteningIterator i(p, {}, 0.005f); i.next();)
        {
            const float a = i.x1, b = i.x2;
            if (std::abs(b - a) > 1.0e-6f && x >= std::min(a, b) && x <= std::max(a, b))
                return i.y1 + (i.y2 - i.y1) * (x - a) / (b - a);
        }
        return std::nullopt;
    }

    /** One run of the real envelope at 48 kHz: its value at every sample of its attack, decay and release (each from
        the value it starts at to the one it ends at), the sustain held 100 samples between. */
    struct EnvelopeRun
    {
        std::vector<float> attack, decay, release;
        std::vector<float> decayProgress; // progress() at each sample of the decay, as the live record carries it
    };

    EnvelopeRun runEnvelope(const screens::Envelope& s)
    {
        sv3::Envelope e;
        e.setSampleRate(48000.0);
        sv3::Envelope::Parameters p;
        p.delay = s.delay;
        p.attack = s.attack;
        p.hold = s.hold;
        p.decay = s.decay;
        p.sustain = s.sustain;
        p.release = s.release;
        p.attackCurve = s.attackCurve;
        p.decayCurve = s.decayCurve;
        p.releaseCurve = s.releaseCurve;
        e.setParameters(p);
        e.noteOn(1.0f);
        using Stage = sv3::Envelope::Stage;
        EnvelopeRun run;
        run.attack.push_back(e.getValue());
        while (e.getStage() == Stage::attack)
            run.attack.push_back(e.getNextSample());
        run.decay.push_back(e.getValue());
        run.decayProgress.push_back(0.0f);
        while (e.getStage() == Stage::decay)
        {
            run.decay.push_back(e.getNextSample());
            run.decayProgress.push_back(e.getStage() == Stage::decay ? e.progress() : 1.0f);
        }
        for (int i = 0; i < 100; ++i)
            (void) e.getNextSample();
        e.noteOff();
        run.release.push_back(e.getValue());
        while (e.getStage() == Stage::release)
            run.release.push_back(e.getNextSample());
        return run;
    }

    /** The panel in both looks, panel-<name>.png and panel-<name>-silver.png beside the test program. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-silver")) + ".png");
            (void) file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }

    float at(const std::vector<float>& v, float t)
    {
        return v.empty() ? 0.0f : v[static_cast<std::size_t>(std::lround(t * static_cast<float>(v.size() - 1)))];
    }
}

/*
    The envelopes (WP23's first fault): the Amp card's screen, the chips and the modulator row draw one picture
    (screens::envelope); each of attack, decay and release must bend as the engine's segment does, for every curve, and
    the live dot ride that line. The chip's box: 4 to 108 across, its peak at 6 and its foot at 36.
*/
class ScreensEnvelopeTests final : public juce::UnitTest
{
public:
    ScreensEnvelopeTests() : juce::UnitTest("Screens (0.9.7): the envelopes bend as the engine's", "Interface") {}

    void runTest() override
    {
        constexpr float x0 = 4.0f, x1 = 108.0f, top = 6.0f, foot = 36.0f;
        beginTest("Attack, decay and release against the real envelope, every curve from -1 to 1");
        {
            float worst[3] {};
            float worstCurve[3] {};
            for (const float curve : { -1.0f, -0.6f, -0.3f, 0.0f, 0.3f, 0.6f, 1.0f })
            {
                const screens::Envelope s { 0.0f, 0.2f, 0.0f, 0.3f, 0.4f, 0.25f, curve, curve, curve };
                const auto run = runEnvelope(s);
                const auto line = screens::envelope(s, x0, x1, top, foot);
                const float k = (x1 - x0 - 0.2f * (x1 - x0)) / (s.attack + s.decay + s.release);
                const float starts[3] { x0, x0 + s.attack * k, x0 + (s.attack + s.decay) * k + 0.2f * (x1 - x0) };
                const float widths[3] { s.attack * k, s.decay * k, s.release * k };
                const std::vector<float>* runs[3] { &run.attack, &run.decay, &run.release };
                for (int stage = 0; stage < 3; ++stage)
                    for (int i = 1; i < 20; ++i)
                    {
                        const float t = static_cast<float>(i) / 20.0f;
                        const auto y = yAt(line, starts[stage] + t * widths[stage]);
                        const float drawn = y.has_value() ? (foot - *y) / (foot - top) : -1.0f;
                        const float off = std::abs(drawn - at(*runs[stage], t));
                        if (off > worst[stage])
                        {
                            worst[stage] = off;
                            worstCurve[stage] = curve;
                        }
                    }
            }
            const char* names[3] { "attack", "decay", "release" };
            for (int stage = 0; stage < 3; ++stage)
            {
                logMessage(juce::String(names[stage]) + ": worst " + juce::String(100.0f * worst[stage], 1) + " % of the height from the engine (curve "
                           + juce::String(worstCurve[stage], 1) + ")");
                expect(worst[stage] < 0.015f, juce::String(names[stage]) + " within 1.5 % of the height of the engine's, every curve: "
                                                  + juce::String(100.0f * worst[stage], 1) + " %");
            }
        }

        beginTest("The live dot through a default decay (-0.6) stands on the line where the engine's progress is");
        {
            const screens::Envelope s { 0.0f, 0.05f, 0.0f, 0.5f, 0.3f, 0.4f, -0.3f, -0.6f, -0.6f };
            const auto run = runEnvelope(s);
            const auto line = screens::envelope(s, x0, x1, top, foot);
            const float k = (x1 - x0 - 0.2f * (x1 - x0)) / (s.attack + s.decay + s.release);
            const float start = x0 + s.attack * k, width = s.decay * k;
            float worstX = 0.0f, worstY = 0.0f;
            for (std::size_t i = 1; i + 1 < run.decay.size(); i += 240)
            {
                const auto mark = screens::envelopeMark(s, 4, run.decay[i], run.decayProgress[i], x0, x1, top, foot);
                expect(mark.has_value(), "a mark in the decay");
                if (! mark.has_value())
                    continue;
                worstX = std::max(worstX, std::abs(mark->x - (start + run.decayProgress[i] * width)));
                if (const auto y = yAt(line, mark->x))
                    worstY = std::max(worstY, std::abs(mark->y - *y));
            }
            logMessage("the decay's dot: worst " + juce::String(worstX, 2) + " px across from the engine's progress, " + juce::String(worstY, 2)
                       + " px off the line (a chip 104 by 30)");
            expect(worstX < 0.5f, "the dot where the engine is through its decay: " + juce::String(worstX, 2) + " px");
            expect(worstY < 0.5f, "on the line: " + juce::String(worstY, 2) + " px");
        }
    }
};

static ScreensEnvelopeTests screensEnvelopeTests;

/*
    The modulation rings (WP23's third fault): a ring reaches as far as the engine really moves the setting. Every kind
    of destination a knob can show a ring on, each moved by the Mod Wheel held at its top, a note playing, against the
    value the live record says the engine uses (Rack::liveValueOf, the knob's live arc).
*/
class ScreensRingTests final : public juce::UnitTest
{
public:
    ScreensRingTests() : juce::UnitTest("Screens (0.9.7): the modulation rings reach as far as the engine moves", "Interface") {}

    void runTest() override
    {
        beginTest("Pan, the Amp's Level and Pan, LFO Rate, a source's Level and a filter's Cutoff, the wheel at its top");
        auto synth = std::make_unique<SynthAudioProcessor>();
        constexpr int block = 512;
        synth->prepareToPlay(48000.0, block);
        synth->setCurrentProgram(presetNamed("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& rack = panel->board().rack();
        auto& routings = synth->getModRoutings();
        auto& state = synth->getValueTreeState();
        const int wheel = static_cast<int>(sv3::ModSource::wheel);
        if (auto* sync = state.getParameter("pA.lfo1.sync"))
            sync->setValueNotifyingHost(0.0f); // the knob's rate in use
        struct Case
        {
            juce::String id;
            float amount;
        };
        // a source's Pan, the Amp's Pan and Level, LFO 1's Rate (engine units of their own); a source's Level and the
        // filter's Cutoff (their knob's travel, right before)
        const std::vector<Case> cases { { "pA.g1.pan", 0.5f }, { "pA.mix.pan", -0.4f }, { "pA.mix.level", -0.5f }, { "pA.lfo1.rate", 0.5f },
                                        { "pA.g1.level", -0.3f }, { "pA.p1.p1", 0.2f } };
        for (const auto& c : cases)
            expect(routings.add(0, wheel, c.id, c.amount) >= 0, "the wheel routed to " + c.id);
        panel->frameNow();
        auto& live = synth->getLiveState();
        live.windowShown();
        auto frame = std::make_unique<sv3::LiveFrame>();
        juce::AudioBuffer<float> buffer(2, block);
        const auto play = [&](int blocks)
        {
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                {
                    midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, 127), 0);
                    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                }
                buffer.clear();
                synth->processBlock(buffer, midi);
            }
            expect(live.read(*frame), "a record");
        };
        const auto check = [&](const juce::String& id, int source, const juce::String& what)
        {
            auto* p = state.getParameter(id);
            expect(p != nullptr, id);
            if (p == nullptr)
                return;
            std::optional<coolsynth::ui::RoutingRow> row;
            for (const auto& r : routings.movers(id))
                if (r.source == source)
                    row = r;
            expect(row.has_value(), "its row: " + id);
            const auto engine = rack.liveValueOf(*p, *frame);
            expect(engine.has_value(), "the engine's value in use: " + id);
            if (! row.has_value() || ! engine.has_value())
                return;
            const auto ring = rack.ringOf(*row, p->getValue());
            logMessage(what + " (" + id + ", " + juce::String(row->amount, 2) + "): the ring to " + juce::String(ring.to, 3) + " of the travel, the engine at "
                       + juce::String(*engine, 3) + " (the knob at " + juce::String(p->getValue(), 3) + ")");
            expectWithinAbsoluteError(ring.to, *engine, 0.01f, what + ": the ring's end where the engine has it");
        };
        play(40);
        check("pA.g1.pan", wheel, "a source's Pan");
        check("pA.mix.pan", wheel, "the Amp's Pan");
        check("pA.mix.level", wheel, "the Amp's Level, down");
        check("pA.lfo1.rate", wheel, "LFO 1's Rate");
        check("pA.g1.level", wheel, "a source's Level");
        check("pA.p1.p1", wheel, "P1's Cutoff");
        // the Amp's Level never goes up: the voice's gain is held at 1
        for (const auto& r : routings.movers("pA.mix.level"))
            if (r.source == wheel)
                if (auto* amount = rack.amountParameterOf(r))
                    amount->setValueNotifyingHost(amount->convertTo0to1(0.5f));
        panel->frameNow();
        play(20);
        check("pA.mix.level", wheel, "the Amp's Level, up");
        shootBothLooks(*panel, "097-rings");
        live.windowHidden();
        editor.reset();
        synth->releaseResources();
    }
};

static ScreensRingTests screensRingTests;

/*
    The Step Seq past its Length (WP23's small ones): the steps it does not play are not drawn as if they did.
*/
class ScreensStepLengthTests final : public juce::UnitTest
{
public:
    ScreensStepLengthTests() : juce::UnitTest("Screens (0.9.7): the Step Seq's steps past Length", "Interface") {}

    void runTest() override
    {
        beginTest("Length 8: the row's step 12 says it is not played, step 3 does not");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        synth->getViewState().selectedModulator = "step";
        synth->getViewState().modulatorRowFolded = false;
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& state = synth->getValueTreeState();
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        auto* length = state.getParameter(coolsynth::parameters::v3::stepParameterId(coolsynth::parameters::v3::Part::a, "length"));
        expect(length != nullptr, "the Step Seq's Length");
        if (length != nullptr)
            length->setValueNotifyingHost(length->convertTo0to1(8.0f));
        for (int i = 1; i <= 16; ++i) // a rising row, so the pale bars show in the picture
            if (auto* s = state.getParameter(coolsynth::parameters::v3::stepParameterId(coolsynth::parameters::v3::Part::a, "s" + juce::String(i))))
                s->setValueNotifyingHost(s->convertTo0to1(-0.8f + 1.6f * static_cast<float>(i - 1) / 15.0f));
        panel->frameNow();
        auto& map = panel->board().map();
        auto* twelve = map.find("modrow.step.12");
        auto* three = map.find("modrow.step.3");
        expect(twelve != nullptr && three != nullptr, "the row's steps");
        if (twelve != nullptr && three != nullptr)
        {
            expect(twelve->getHelpText().contains("not played"), "step 12 past Length 8: " + twelve->getHelpText());
            expect(! three->getHelpText().contains("not played"), "step 3 within it: " + three->getHelpText());
            const auto said = map.describe().fromFirstOccurrenceOf("modrow.step.12:", false, false).upToFirstOccurrenceOf("\n", false, false);
            expect(said.contains("not played"), "read_screen says so: " + said);
        }
        shootBothLooks(*panel, "097-step-length");
        beginTest("The chip draws the steps it plays, the rest pale");
        {
            const auto* step = coolsynth::panel::sources::find("step");
            expect(step != nullptr, "the Step Seq chip");
            if (step != nullptr)
            {
                const auto settings = coolsynth::panel::sources::settingsOf(state, *step, 0);
                expectEquals(settings.stepLength, 8, "Length 8 read");
                expectEquals(coolsynth::panel::sources::shapeOf(*step, settings, 112.0f).stepsPlayed, 8, "eight played, eight pale");
            }
        }
        editor.reset();
    }
};

static ScreensStepLengthTests screensStepLengthTests;

/*
    The Matrix's curve marks (WP23's small ones): each curve drawn as the engine bends the source, its sign kept.
*/
class ScreensCurveMarkTests final : public juce::UnitTest
{
public:
    ScreensCurveMarkTests() : juce::UnitTest("Screens (0.9.7): the Matrix's curve marks keep the sign", "Interface") {}

    void runTest() override
    {
        beginTest("Linear, Unipolar, Exponential, Logarithmic and S-Curve against applyCurve, the source from -1 to 1");
        const char* names[] { "Linear", "Unipolar", "Exponential", "Logarithmic", "S-Curve" };
        for (int curve = 0; curve < 5; ++curve)
        {
            const auto mark = coolsynth::panel::curveMark(curve);
            float worst = 0.0f;
            for (int i = 0; i <= 40; ++i)
            {
                const float x = -1.0f + 2.0f * static_cast<float>(i) / 40.0f;
                const auto y = yAt(mark, 10.0f + 8.0f * x);
                const float want = 7.0f - 5.0f * sv3::applyCurve(static_cast<sv3::ModCurve>(curve), x);
                worst = std::max(worst, y.has_value() ? std::abs(*y - want) : 99.0f);
            }
            logMessage(juce::String(names[curve]) + ": worst " + juce::String(worst, 3) + " of the mark's 10 high");
            expect(worst < 0.2f, juce::String(names[curve]) + " as the engine bends it: " + juce::String(worst, 3));
        }
        const auto exponential = coolsynth::panel::curveMark(2);
        expectWithinAbsoluteError(yAt(exponential, 10.0f).value_or(0.0f), 7.0f, 0.05f, "Exponential passes zero at zero");
        expectWithinAbsoluteError(yAt(exponential, 11.0f).value_or(0.0f), 7.0f, 0.2f, "and is flat there");
    }
};

static ScreensCurveMarkTests screensCurveMarkTests;

namespace
{
    /** A filter object's gain at `hz`: a quiet sine (-46 dBFS) through it at 48 kHz, read at that frequency alone once
        the filter has settled (so its noise floor and any ringing at other frequencies drop out). */
    template <typename Processor>
    float gainThrough(Processor& processor, sv3::SlotParams params, float hz)
    {
        constexpr double rate = 48000.0;
        constexpr int block = 256, settle = 24000, measured = 19200;
        sv3::SlotMemory memory;
        memory.allocate(Processor::memoryFloats(rate, block) + 16);
        processor.prepare(rate, block, memory);
        params.frequencyHz = Processor::keyReferenceHz; // key tracking neutral
        std::array<float, block> left {}, right {};
        double re = 0.0, im = 0.0;
        const double w = juce::MathConstants<double>::twoPi * hz / rate;
        for (int n0 = 0; n0 < settle + measured; n0 += block)
        {
            for (int i = 0; i < block; ++i)
                left[static_cast<std::size_t>(i)] = right[static_cast<std::size_t>(i)] = 0.005f * static_cast<float>(std::sin(w * (n0 + i)));
            processor.process(left.data(), right.data(), block, params);
            for (int i = 0; i < block; ++i)
                if (const int n = n0 + i; n >= settle)
                {
                    re += left[static_cast<std::size_t>(i)] * std::cos(w * n);
                    im -= left[static_cast<std::size_t>(i)] * std::sin(w * n);
                }
        }
        return static_cast<float>(2.0 * std::sqrt(re * re + im * im) / measured / 0.005);
    }

    /** Where the screens put a level: the pass band at 30, 0.45 a dB, from 4 to the foot at 64. */
    float screenY(float gain) { return juce::jlimit(4.0f, 64.0f, 30.0f - 0.45f * 20.0f * std::log10(std::max(gain, 1.0e-6f))); }

    /** The x the screens give a frequency (Hz), for a filter whose cutoff knob is at `place`: cornerOf's line. */
    float screenX(float hz)
    {
        namespace ex = screens::example;
        const float place = std::log(hz / 20.0f) / std::log(1000.0f);
        return 34.0f + (place - ex::svfCutoff) * (67.0f - 34.0f) / (ex::ladderCutoff - ex::svfCutoff);
    }

    float placeOf(float hz) { return std::log(hz / 20.0f) / std::log(1000.0f); }
}

/*
    The filters (WP23's second fault): the Ladder's LP24, LP12 and HP12 and the SVF's clean high-pass were the drawing's
    hand curves. Each mode's screen now against a quiet sweep through the real object: its gain at 30 frequencies from
    30 Hz to 20 kHz, where the screen puts that gain. A SID 6581's too, and how far the screen is at full Drive.
*/
class ScreensFilterTests final : public juce::UnitTest
{
public:
    ScreensFilterTests() : juce::UnitTest("Screens (0.9.7): the filters' screens against a quiet sweep", "Interface") {}

    void runTest() override
    {
        beginTest("Every mode's screen within a pixel of the real object's gain, 30 Hz to 20 kHz; at full Drive, how far");
        struct Case
        {
            const char* name;
            bool ladder;
            const char* mode;
            int modeIndex;
            float cutoffHz, resonance, bass;
            int character = 0;
            float driveDb = 0.0f;
        };
        const std::vector<Case> cases {
            { "Ladder LP24, 1 kHz, Resonance 0", true, "LP24", 0, 1000.0f, 0.0f, 0.5f },
            { "Ladder LP24, 1 kHz, Resonance 0.5, Bass 0", true, "LP24", 0, 1000.0f, 0.5f, 0.0f },
            { "Ladder LP24, 1 kHz, Resonance 0.5, Bass 1", true, "LP24", 0, 1000.0f, 0.5f, 1.0f },
            { "Ladder LP24, 12 kHz, Resonance 0.05 (the drawing's)", true, "LP24", 0, 12000.0f, 0.05f, 0.5f },
            { "Ladder LP24, 400 Hz, Resonance 0.85", true, "LP24", 0, 400.0f, 0.85f, 0.5f },
            { "Ladder LP12, 2 kHz, Resonance 0.3", true, "LP12", 1, 2000.0f, 0.3f, 0.5f },
            { "Ladder LP12, 300 Hz, Resonance 0.7, Bass 1", true, "LP12", 1, 300.0f, 0.7f, 1.0f },
            { "Ladder HP12, 500 Hz, Resonance 0", true, "HP12", 3, 500.0f, 0.0f, 0.5f },
            { "Ladder HP12, 2 kHz, Resonance 0.6", true, "HP12", 3, 2000.0f, 0.6f, 0.5f },
            { "Ladder BP, 1 kHz, Resonance 0.5", true, "BP", 2, 1000.0f, 0.5f, 0.5f },
            { "SVF HP, 120 Hz, Resonance 0.1 (the drawing's)", false, "HP", 1, 120.0f, 0.1f, 0.0f },
            { "SVF HP, 3 kHz, Resonance 0.6", false, "HP", 1, 3000.0f, 0.6f, 0.0f },
            { "SVF LP, 8 kHz, Resonance 0.4", false, "LP", 0, 8000.0f, 0.4f, 0.0f },
            { "SVF BP, 1 kHz, Resonance 0.5", false, "BP", 2, 1000.0f, 0.5f, 0.0f },
            { "SID 6581 LP, 1 kHz, Resonance 0.5", false, "LP", 0, 1000.0f, 0.5f, 0.0f, 1 },
            { "SID 6581 HP, 1 kHz, Resonance 0.8", false, "HP", 1, 1000.0f, 0.8f, 0.0f, 1 },
        };
        const auto sweep = [&](const Case& c, float driveDb)
        {
            sv3::SlotParams params;
            float worst = 0.0f, worstHz = 0.0f;
            const auto line = screens::filter(c.mode, placeOf(c.cutoffHz), c.resonance, 0.0f, c.ladder, c.character, 0.5f, c.bass);
            for (int i = 0; i < 30; ++i)
            {
                const float hz = 30.0f * std::pow(20000.0f / 30.0f, static_cast<float>(i) / 29.0f);
                float gain = 0.0f;
                if (c.ladder)
                {
                    using L = sv3::LadderProcessor;
                    params.p[L::cutoff] = c.cutoffHz;
                    params.p[L::resonance] = c.resonance;
                    params.p[L::drive] = driveDb;
                    params.p[L::keyTrack] = 0.0f;
                    params.p[L::mode] = static_cast<float>(c.modeIndex);
                    params.p[L::bass] = c.bass;
                    auto f = std::make_unique<L>();
                    gain = gainThrough(*f, params, hz);
                }
                else
                {
                    using S = sv3::SvfProcessor;
                    params.p[S::cutoff] = c.cutoffHz;
                    params.p[S::resonance] = c.resonance;
                    params.p[S::drive] = driveDb;
                    params.p[S::keyTrack] = 0.0f;
                    params.p[S::mode] = static_cast<float>(c.modeIndex);
                    params.p[S::character] = static_cast<float>(c.character);
                    params.p[S::curve] = 0.5f;
                    auto f = std::make_unique<S>();
                    gain = gainThrough(*f, params, hz);
                }
                const auto drawn = yAt(line, screenX(hz));
                const float off = drawn.has_value() ? std::abs(*drawn - screenY(gain)) : 99.0f;
                if (off > worst)
                    worst = off, worstHz = hz;
            }
            return std::pair { worst, worstHz };
        };
        for (const auto& c : cases)
        {
            const auto [worst, at] = sweep(c, 0.0f);
            logMessage(juce::String(c.name) + ": worst " + juce::String(worst, 2) + " px from the real object's (at " + juce::String(at, 0)
                       + " Hz; 1 px is 2.2 dB)");
            expect(worst < 1.0f, juce::String(c.name) + ": within a pixel of a quiet sweep through the real object: " + juce::String(worst, 2) + " px");
        }
        // full Drive (24 dB): the screens draw the filter's shape at its pass band; a quiet sound comes out louder
        for (const auto& c : { cases[1], cases[5], cases[7], cases[14] })
        {
            const auto [worst, at] = sweep(c, 24.0f);
            logMessage(juce::String(c.name) + " at Drive 24 dB: worst " + juce::String(worst, 2) + " px (at " + juce::String(at, 0) + " Hz)");
        }

        beginTest("The Ladder's card reads its Bass");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetNamed("Supersaw")); // P2 is a Ladder, LP24 at 12 kHz
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            auto& rack = panel->board().rack();
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
            auto* cutoff = synth->getValueTreeState().getParameter("pA.p2.p1");
            auto* bass = synth->getValueTreeState().getParameter("pA.p2.p6");
            expect(cutoff != nullptr && bass != nullptr, "P2's Cutoff and Bass");
            if (cutoff == nullptr || bass == nullptr)
                return;
            cutoff->setValueNotifyingHost(placeOf(800.0f)); // a slot setting is its knob's place
            if (auto* res = synth->getValueTreeState().getParameter("pA.p2.p2"))
                res->setValueNotifyingHost(0.6f);
            bass->setValueNotifyingHost(0.0f);
            panel->frameNow();
            const auto none = rack.screenOf(1, 1).line;
            bass->setValueNotifyingHost(1.0f);
            panel->frameNow();
            const auto full = rack.screenOf(1, 1).line;
            const float low = screenX(60.0f);
            const auto a = yAt(none, low), b = yAt(full, low);
            expect(a.has_value() && b.has_value(), "both drawn at 60 Hz");
            if (a.has_value() && b.has_value())
            {
                logMessage("60 Hz on P2's screen, Resonance 0.6: y " + juce::String(*a, 1) + " at Bass 0, " + juce::String(*b, 1) + " at Bass 1");
                expect(*a - *b > 4.0f, "Bass lifts the low end the resonance takes away");
            }
            shootBothLooks(*panel, "097-ladder-bass");
            editor.reset();
        }
    }
};

static ScreensFilterTests screensFilterTests;
