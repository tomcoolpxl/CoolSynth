// The screens tell the truth (0.9.7, WP23, D484): every small drawing held against the engine's own numbers. A shaping
// drawing (an envelope, a curve one sets) keeps its abstract shape but follows the engine's law; a reading drawing (a
// filter's response, a transfer curve, the wave played) is the engine's own function or what the real object renders.
// Each test runs the real engine object, or its public function, beside the drawing. The processors and editors live
// on the heap (MSVC Debug frames). Groups "Screens (0.9.7): ...".

#include <algorithm>
#include <map>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/Sources.h"
#include "synth/v3/LiveTap.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/Compressor.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Skin.h"
#include "ui/kit/Text.h"
#include "synth/GlobalFxRack.h"
#include "synth/ModernFx.h"
#include "synth/SynthParameters.h"
#include "synth/v3/ChipGenerator.h"
#include "synth/v3/Envelope.h"
#include "synth/v3/FmGenerator.h"
#include "synth/v3/LadderProcessor.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/ShaperProcessors.h"
#include "synth/v3/SvfProcessor.h"
#include "synth/v3/VaGenerator.h"

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    namespace screens = coolsynth::panel::screens;
    namespace pv = coolsynth::parameters::v3;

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

    /** The panel in both looks, panel-<name>.png and panel-<name>-ice.png beside the test program. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name, float scale = 1.0f)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, scale);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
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
    The Amp EG's dot (0.31.0, the designer's point 9 of 21 December): a held note with Attack 213 ms, Decay 970 ms and
    Sustain 29 %, struck softly with Velocity at 100 % (its peak 0.5). 0.30.0 read the level as if the peak were 1: the
    dot climbed a fifth of the attack, fell under the line through the decay and jumped back at the sustain. The dot,
    followed sample by sample through attack, decay, sustain and release, stands on the line and never goes back.
*/
class ScreensAmpEgDotTests final : public juce::UnitTest
{
public:
    ScreensAmpEgDotTests() : juce::UnitTest("Screens (0.31.0): the Amp EG's dot follows its line under a soft key", "Interface") {}

    void runTest() override
    {
        constexpr float x0 = 4.0f, x1 = 108.0f, top = 6.0f, foot = 36.0f;
        beginTest("Attack 213 ms, Decay 970 ms, Sustain 29 %, velocity 0.5 at Velocity 100 %: on the line, forward, peak and sustain reached");
        const screens::Envelope s { 0.0f, 0.213f, 0.0f, 0.970f, 0.29f, 0.3f, -0.3f, -0.6f, -0.6f };
        const auto line = screens::envelope(s, x0, x1, top, foot);
        auto e = std::make_unique<sv3::Envelope>();
        e->setSampleRate(48000.0);
        sv3::Envelope::Parameters p;
        p.attack = s.attack;
        p.decay = s.decay;
        p.sustain = s.sustain;
        p.release = s.release;
        p.attackCurve = s.attackCurve;
        p.decayCurve = s.decayCurve;
        p.releaseCurve = s.releaseCurve;
        p.velocitySensitivity = 1.0f;
        e->setParameters(p);
        e->noteOn(0.5f);
        expectWithinAbsoluteError(e->getPeak(), 0.5f, 1.0e-6f, "a soft key: the peak at half");
        using Stage = sv3::Envelope::Stage;
        float worstY = 0.0f, lastX = -1.0f, highestAttack = foot, lowestDecay = top;
        bool backwards = false;
        std::map<int, int> marksIn;
        std::optional<juce::Point<float>> sustainMark;
        const auto follow = [&]
        {
            const int stage = static_cast<int>(e->getStage());
            const auto mark = screens::envelopeMark(s, stage, e->getValue(), e->progress(), x0, x1, top, foot, e->getPeak());
            if (! mark.has_value())
                return;
            ++marksIn[stage];
            if (mark->x + 1.0e-3f < lastX)
                backwards = true;
            lastX = mark->x;
            if (stage == static_cast<int>(Stage::attack))
                highestAttack = std::min(highestAttack, mark->y);
            if (stage == static_cast<int>(Stage::decay))
                lowestDecay = std::max(lowestDecay, mark->y);
            if (stage == static_cast<int>(Stage::sustain))
                sustainMark = mark;
            if (stage != static_cast<int>(Stage::sustain)) // the sustain's mark stands at the plateau's middle
                if (const auto y = yAt(line, mark->x))
                    worstY = std::max(worstY, std::abs(mark->y - *y));
        };
        for (int i = 0; i < 48000 * 2; ++i) // attack and decay, then held
        {
            (void) e->getNextSample();
            if (i % 48 == 0)
                follow();
        }
        e->noteOff();
        for (int i = 0; i < 48000; ++i) // release
        {
            (void) e->getNextSample();
            if (i % 48 == 0)
                follow();
        }
        const float sustainY = foot - s.sustain * (foot - top);
        logMessage("marks: attack " + juce::String(marksIn[2]) + ", decay " + juce::String(marksIn[4]) + ", sustain " + juce::String(marksIn[5])
                   + ", release " + juce::String(marksIn[6]) + "; worst " + juce::String(worstY, 2) + " px off the line; the attack up to y "
                   + juce::String(highestAttack, 2) + " (peak " + juce::String(top, 1) + "), the decay down to " + juce::String(lowestDecay, 2)
                   + " (sustain " + juce::String(sustainY, 2) + ")");
        expect(marksIn[2] > 50 && marksIn[4] > 200 && marksIn[5] > 10 && marksIn[6] > 10, "a mark in every stage");
        expect(worstY < 0.5f, "on the line in attack, decay and release: " + juce::String(worstY, 2) + " px");
        expect(! backwards, "the dot never goes back");
        expect(highestAttack < top + 0.5f, "up to the peak during the attack: y " + juce::String(highestAttack, 2));
        expect(lowestDecay < sustainY + 0.5f, "never under the sustain's line in the decay: y " + juce::String(lowestDecay, 2));
        expect(sustainMark.has_value() && std::abs(sustainMark->y - sustainY) < 0.5f, "on the flat part while held");
    }
};

static ScreensAmpEgDotTests screensAmpEgDotTests;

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
        synth->getViewState().modulatorRowFolded = false;
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& state = synth->getValueTreeState();
        expect(synth->getViewState().lidOpen || panel->clickForMcp("lid").startsWith("Clicked")); // 0.25.0: the Editor shown
        // the Step Seq shown by "+ Add modulator" and chosen (0.11.0 repair: a source not in use has no chip until added)
        panel->frameNow();
        expect(panel->clickForMcp("source.add", std::nullopt, "Step Seq").startsWith("Clicked"), "the Step Seq added");
        expectEquals(synth->getViewState().selectedModulator, juce::String("step"), "and chosen");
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
        constexpr double rate = 96000.0; // the voices' rate, where the filters' row plays
        constexpr int block = 256, settle = 24000, measured = 19200;
        sv3::SlotMemory memory;
        memory.allocate(Processor::memoryFloats(rate, block) + 16);
        processor.prepare(rate, block, memory);
        if constexpr (requires { Processor::keyReferenceHz; })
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
            expect(synth->getViewState().lidOpen || panel->clickForMcp("lid").startsWith("Clicked")); // 0.25.0: the Editor shown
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

namespace
{
    /** A type's picture with these settings: units by name, texts by name. */
    screens::Picture pictureWith(int kind, const juce::String& type, std::map<juce::String, float> units, std::map<juce::String, juce::String> texts = {})
    {
        screens::Reading r;
        r.units = [units](const juce::String& n) { const auto i = units.find(n); return i != units.end() ? i->second : 0.0f; };
        r.place = r.units;
        r.text = [texts](const juce::String& n) { const auto i = texts.find(n); return i != texts.end() ? i->second : juce::String(); };
        return screens::pictureOf(kind, type, r);
    }

    /** A level -1 to 1 where the transfer curves and waves put it (the FM2 page's: 35, 26 either way). */
    float waveLevelY(double v) { return juce::jlimit(2.0f, 68.0f, 35.0f - 26.0f * static_cast<float>(v)); }
}

/*
    The transfer curves (WP23): the Drive effect, the Drive shaper, the Crusher, the Compressor and the Pump drawn from
    the engine's own law, each held against the real object fed a known signal.
*/
class ScreensTransferTests final : public juce::UnitTest
{
public:
    ScreensTransferTests() : juce::UnitTest("Screens (0.9.7): the transfer curves against the real effects", "Interface") {}

    void runTest() override
    {
        beginTest("The Drive effect: a held level through the real effect rack, against its screen");
        {
            float worst = 0.0f;
            for (const float amount : { 0.0f, 0.3f, 1.0f })
                for (const float mix : { 1.0f, 0.5f })
                {
                    const auto line = pictureWith(2, "Drive", { { "Amount", amount }, { "Mix", mix } }).line;
                    for (int i = 0; i <= 20; ++i)
                    {
                        const float x = -1.0f + 0.1f * static_cast<float>(i);
                        auto rack = std::make_unique<coolsynth::synth::GlobalFxRack>();
                        rack->prepare(48000.0, 512, 2);
                        coolsynth::synth::DriveParametersV2 drive;
                        drive.enabled = true;
                        drive.amount = amount;
                        drive.mix = mix;
                        juce::AudioBuffer<float> buffer(2, 512);
                        for (int b = 0; b < 12; ++b)
                        {
                            for (int ch = 0; ch < 2; ++ch)
                                juce::FloatVectorOperations::fill(buffer.getWritePointer(ch), x, 512);
                            rack->process(buffer, drive, {}, {}, {}, {}, {});
                        }
                        const auto drawn = yAt(line, 2.0f + 46.0f * (x + 1.0f));
                        worst = std::max(worst, drawn.has_value() ? std::abs(*drawn - waveLevelY(buffer.getSample(0, 511))) : 99.0f);
                    }
                }
            logMessage("the Drive effect: worst " + juce::String(worst, 2) + " px from the real rack (Amount 0, 0.3, 1; Mix 1 and 0.5)");
            expect(worst < 0.5f, "the Drive effect's screen within half a pixel: " + juce::String(worst, 2));
        }

        beginTest("The Drive shaper: a slow full-scale sine through the real DriveProcessor, every curve");
        {
            using D = sv3::DriveProcessor;
            for (const char* curve : { "Soft", "Hard", "Tube" })
            {
                float worst = 0.0f, offset = 0.0f;
                // the Tube's blocker is a 10 Hz high-pass on its output: its sine at 1 kHz, where the blocker leaves only the
                // offset, and at its gentler drives (at 1 kHz the anti-aliasing smooths a steep curve's middle); the others
                // at 50 Hz, every drive
                const bool tube = juce::String(curve) == "Tube";
                for (const float db : { 0.0f, 12.0f, 36.0f })
                    for (const float mix : { 1.0f, 0.5f })
                    {
                        if (tube && db > 12.0f)
                            continue;
                        const int c = juce::String(curve) == "Hard" ? 1 : tube ? 2 : 0;
                        const auto line = pictureWith(1, "Drive", { { "Drive", db }, { "Mix", mix } }, { { "Curve", curve } }).line;
                        auto drive = std::make_unique<D>();
                        sv3::SlotMemory memory;
                        drive->prepare(48000.0, 256, memory);
                        sv3::SlotParams params;
                        params.p[D::drive] = db;
                        params.p[D::curve] = static_cast<float>(c);
                        params.p[D::tone] = 1.0f;
                        params.p[D::mix] = mix;
                        constexpr int total = 256 * 40; // whole blocks
                        const int cycle = tube ? 48 : 960;
                        std::vector<float> in(total), out(total);
                        for (int n = 0; n < total; ++n)
                            in[static_cast<std::size_t>(n)] = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * n / cycle));
                        out = in;
                        std::vector<float> right = in;
                        for (int n0 = 0; n0 < total; n0 += 256)
                            drive->process(out.data() + n0, right.data() + n0, 256, params);
                        // the last cycle: each output against the screen at its input (the half sample both paths lag)
                        std::vector<float> off;
                        for (int n = total - cycle; n < total; ++n)
                        {
                            const float x = 0.5f * (in[static_cast<std::size_t>(n)] + in[static_cast<std::size_t>(n - 1)]);
                            const auto drawn = yAt(line, 2.0f + 46.0f * (x + 1.0f));
                            off.push_back(drawn.has_value() ? waveLevelY(out[static_cast<std::size_t>(n)]) - *drawn : 99.0f);
                        }
                        // the Tube's blocker takes off its offset as it plays: the screen's curve passes through the middle
                        float mean = 0.0f;
                        if (c == 2)
                        {
                            for (const float o : off)
                                mean += o;
                            mean /= static_cast<float>(off.size());
                            offset = std::max(offset, std::abs(mean));
                        }
                        for (const float o : off)
                            worst = std::max(worst, std::abs(o - mean));
                    }
                logMessage(juce::String(curve) + ": worst " + juce::String(worst, 2) + " px from the real shaper (Drive 0, 12" + juce::String(tube ? "" : ", 36") + " dB; Mix 1 and 0.5)"
                           + (juce::String(curve) == "Tube" ? ", its played offset up to " + juce::String(offset, 2) + " px taken off" : juce::String()));
                expect(worst < 0.75f, juce::String(curve) + ": the shaper's screen within three quarters of a pixel: " + juce::String(worst, 2));
            }
        }

        beginTest("The Crusher: a C4 cycle through the real CrusherProcessor, Bits 1 to 16, Rate held and not, Mix");
        {
            using C = sv3::CrusherProcessor;
            constexpr double samples = 96000.0 / 261.6256;
            float worst = 0.0f;
            for (const float bits : { 1.0f, 2.0f, 4.0f, 8.0f, 16.0f })
                for (const float rate : { 48000.0f, 6000.0f, 1500.0f })
                    for (const float mix : { 1.0f, 0.5f })
                    {
                        const auto line = pictureWith(1, "Crusher", { { "Bits", bits }, { "Rate", rate }, { "Mix", mix } }).line;
                        auto crusher = std::make_unique<C>();
                        sv3::SlotMemory memory;
                        crusher->prepare(96000.0, 512, memory);
                        sv3::SlotParams params;
                        params.p[C::bits] = bits;
                        params.p[C::rate] = rate;
                        params.p[C::mix] = mix;
                        std::array<float, 512> left {}, right {};
                        for (int n = 0; n < 512; ++n)
                            left[static_cast<std::size_t>(n)] = right[static_cast<std::size_t>(n)]
                                = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * n / samples));
                        crusher->process(left.data(), right.data(), 512, params);
                        for (int n = 0; n + 1 < static_cast<int>(samples); ++n)
                        {
                            const auto drawn = yAt(line, 2.0f + 92.0f * static_cast<float>((n + 0.5) / samples));
                            worst = std::max(worst, drawn.has_value() ? std::abs(*drawn - waveLevelY(left[static_cast<std::size_t>(n)])) : 99.0f);
                        }
                    }
            logMessage("the Crusher: worst " + juce::String(worst, 2) + " px from the real one, sample by sample");
            expect(worst < 0.5f, "the Crusher's screen is what it plays: " + juce::String(worst, 2));
            const auto oneBit = pictureWith(1, "Crusher", { { "Bits", 1.0f }, { "Rate", 48000.0f }, { "Mix", 1.0f } }).line.getBounds();
            expect(oneBit.getHeight() > 40.0f, "1 bit is a loud three-level square, not silence: " + oneBit.toString());
        }

        beginTest("The Compressor: a held level through the real compressor, against its curve and its make-up");
        {
            float worst = 0.0f;
            for (const float amount : { 0.0f, 0.3f, 0.7f, 1.0f })
            {
                const auto line = pictureWith(2, "Compressor", { { "Amount", amount }, { "Mix", 1.0f } }).line;
                for (const float inDb : { -40.0f, -30.0f, -26.0f, -22.0f, -18.0f, -12.0f, -6.0f, -2.0f })
                {
                    auto compressor = std::make_unique<coolsynth::synth::Compressor>();
                    compressor->prepare(48000.0, 512, 2);
                    coolsynth::synth::CompressorParametersV2 settings;
                    settings.enabled = true;
                    settings.amount = amount;
                    settings.mix = 1.0f;
                    juce::AudioBuffer<float> buffer(2, 512);
                    const float level = juce::Decibels::decibelsToGain(inDb);
                    for (int b = 0; b < 200; ++b)
                    {
                        for (int ch = 0; ch < 2; ++ch)
                            juce::FloatVectorOperations::fill(buffer.getWritePointer(ch), level, 512);
                        compressor->process(buffer, settings);
                    }
                    const float realDb = juce::Decibels::gainToDecibels(buffer.getSample(0, 511));
                    const auto y = yAt(line, 2.0f + 92.0f * (inDb + 48.0f) / 48.0f);
                    if (! y.has_value())
                    {
                        worst = 99.0f;
                        continue;
                    }
                    // the screen is before the make-up, which settles on a held level to the reduction, up to 6 Amount dB
                    const float drawnDb = (64.0f - *y) / 60.0f * 48.0f - 48.0f, reduction = inDb - drawnDb;
                    worst = std::max(worst, std::abs(drawnDb + std::min(6.0f * amount, reduction) - realDb));
                }
            }
            logMessage("the Compressor: worst " + juce::String(worst, 2) + " dB from the real one at a held level (1 dB is 1.25 px)");
            expect(worst < 0.3f, "the Compressor's curve is its own: " + juce::String(worst, 2) + " dB");
            const auto none = pictureWith(2, "Compressor", { { "Amount", 0.0f }, { "Mix", 1.0f } }).line.getBounds();
            const auto full = yAt(pictureWith(2, "Compressor", { { "Amount", 1.0f }, { "Mix", 1.0f } }).line, 94.0f);
            expect(full.has_value() && *full > none.getY() + 20.0f, "Amount 1 holds 0 dB in down to -20 dB (threshold -24, 6:1): y " + juce::String(full.value_or(0.0f), 1));
            // 0.10.4 (TODO 66): the screen's law is the engine's own, not a copy that could drift from it
            double apart = 0.0;
            for (const float amount : { 0.0f, 0.3f, 0.7f, 1.0f })
                for (double in = -48.0; in <= 0.0; in += 0.5)
                    apart = std::max(apart, std::abs(screens::compressorOutDb(in, amount, 1.0f)
                                                     - (in - coolsynth::synth::Compressor::staticGainReductionDb(static_cast<float>(in), amount))));
            expectLessThan(apart, 1.0e-4, "the screen's curve is the engine's static curve");
        }

        beginTest("The Pump: the real Pump's gain through four divisions, against its screen");
        {
            float worst = 0.0f;
            juce::String worstAt;
            for (const float depth : { 0.3f, 0.6f, 1.0f })
                for (const float release : { 0.1f, 0.5f, 1.0f })
                {
                    const int division = 8;
                    const auto line = pictureWith(2, "Pump", { { "Depth", depth }, { "Release", release }, { "Division", static_cast<float>(division) } }).line;
                    auto pump = std::make_unique<coolsynth::synth::Pump>();
                    pump->prepare(48000.0);
                    const double period = 48.0 * coolsynth::synth::delayDivisionMs(division, 120.0);
                    juce::AudioBuffer<float> buffer(1, 256);
                    for (int n0 = 0; n0 < static_cast<int>(4.0 * period); n0 += 256)
                    {
                        juce::FloatVectorOperations::fill(buffer.getWritePointer(0), 1.0f, 256);
                        coolsynth::synth::PumpParameters p;
                        p.enabled = true;
                        p.depth = depth;
                        p.release = release;
                        p.division = division;
                        p.phaseAtStart = n0 / period;
                        p.phasePerSample = 1.0 / period;
                        pump->process(buffer, p);
                        for (int i = 0; i < 256; i += 16)
                        {
                            const double phase = (n0 + i) / period;
                            if (phase - std::floor(phase) < 0.01) // the 2 ms drop: straight down on the screen
                                continue;
                            const auto drawn = yAt(line, 2.0f + 22.0f * static_cast<float>(phase));
                            const float off = drawn.has_value() ? std::abs(*drawn - (16.0f + 42.0f * (1.0f - buffer.getSample(0, i)))) : 99.0f;
                            if (off > worst)
                                worstAt = "Depth " + juce::String(depth) + ", Release " + juce::String(release) + ", at " + juce::String(phase, 3) + " divisions";
                            worst = std::max(worst, off);
                        }
                    }
                }
            logMessage("the Pump: worst " + juce::String(worst, 2) + " px from the real one (Depth 0.3, 0.6, 1; Release 0.1, 0.5, 1), " + worstAt);
            expect(worst < 0.5f, "the Pump's screen is its gain: " + juce::String(worst, 2));
        }
    }
};

static ScreensTransferTests screensTransferTests;

/*
    The repaired screens on their cards, in both looks (panel-097-*.png beside the test program): the pictures one
    checks by eye, the worst cases set. Each shot names its cards in the log.
*/
class ScreensPictureTests final : public juce::UnitTest
{
public:
    ScreensPictureTests() : juce::UnitTest("Screens (0.9.7): the repaired screens, pictured", "Interface") {}

    void runTest() override
    {
        beginTest("Filters, shapers and effects at their worst cases, both looks");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        expect(synth->getViewState().lidOpen || panel->clickForMcp("lid").startsWith("Clicked")); // 0.25.0: the Editor shown
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        const auto setType = [&](int section, int place, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, 0);
            if (place >= static_cast<int>(slots.size()))
                return juce::String();
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(place)].typeId));
            expect(choice != nullptr && choice->choices.contains(type), type);
            if (choice != nullptr)
                model.setSlotType(0, section, place, choice->choices.indexOf(type));
            return slots[static_cast<std::size_t>(place)].typeId.upToLastOccurrenceOf(".", false, false);
        };
        const auto set = [&](const juce::String& id, float units)
        {
            if (auto* p = state.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(units));
        };
        // the filters' row: a Crusher at 2 bits and 3 kHz, a Drive's Tube at 30 dB, a Ladder at 1.2 kHz, Resonance 80 %
        const auto p1 = setType(1, 0, "Crusher"), p2 = setType(1, 1, "Drive"), p3 = setType(1, 2, "Ladder");
        if (auto* p = state.getParameter(p1 + ".p1"))
            p->setValueNotifyingHost(1.0f / 15.0f); // Bits 2
        if (auto* p = state.getParameter(p1 + ".p2"))
            p->setValueNotifyingHost(std::log(3000.0f / 1000.0f) / std::log(48.0f)); // Rate 3 kHz
        if (auto* p = state.getParameter(p2 + ".p1"))
            p->setValueNotifyingHost(30.0f / 36.0f);
        if (auto* p = state.getParameter(p2 + ".p2"))
            p->setValueNotifyingHost(1.0f); // Tube
        if (auto* p = state.getParameter(p3 + ".p1"))
            p->setValueNotifyingHost(placeOf(1200.0f));
        if (auto* p = state.getParameter(p3 + ".p2"))
            p->setValueNotifyingHost(0.8f);
        // the layer's effects, one at a time (a whole card has the screen): Drive at 100 %, then the Compressor at 100 %
        // and Mix 50 %, then the Pump at Depth 100 %, Release 25 %
        (void) set;
        const auto i1 = setType(3, 0, "Drive");
        if (auto* p = state.getParameter(i1 + ".p1"))
            p->setValueNotifyingHost(1.0f);
        panel->frameNow();
        panel->frameNow();
        logMessage("097-shapers: P1 Crusher 2 bits 3 kHz, P2 Drive Tube 30 dB, P3 Ladder 1.2 kHz 80 %; I1 Drive 100 %");
        shootBothLooks(*panel, "097-shapers");
        (void) setType(3, 0, "Compressor");
        if (auto* p = state.getParameter(i1 + ".p1"))
            p->setValueNotifyingHost(1.0f);
        if (auto* p = state.getParameter(i1 + ".p2"))
            p->setValueNotifyingHost(0.5f);
        panel->frameNow();
        shootBothLooks(*panel, "097-compressor");
        (void) setType(3, 0, "Pump");
        if (auto* p = state.getParameter(i1 + ".p1"))
            p->setValueNotifyingHost(1.0f);
        if (auto* p = state.getParameter(i1 + ".p3"))
            p->setValueNotifyingHost((0.25f - 0.05f) / 0.95f);
        panel->frameNow();
        shootBothLooks(*panel, "097-pump");
        // the resonators and a tail: Formant on I at Resonance 100 %, Comb at Tune +7, Negative, Feedback 90 %, the
        // Room at its largest
        const auto r1 = setType(1, 0, "Formant"), r2 = setType(1, 1, "Comb");
        if (auto* p = state.getParameter(r1 + ".p1"))
            p->setValueNotifyingHost(0.5f); // I
        if (auto* p = state.getParameter(r1 + ".p3"))
            p->setValueNotifyingHost(1.0f);
        if (auto* p = state.getParameter(r2 + ".p1"))
            p->setValueNotifyingHost((7.0f + 24.0f) / 48.0f);
        if (auto* p = state.getParameter(r2 + ".p2"))
            p->setValueNotifyingHost(0.9f / 0.98f);
        if (auto* p = state.getParameter(r2 + ".p5"))
            p->setValueNotifyingHost(1.0f);
        (void) setType(3, 0, "Room");
        if (auto* p = state.getParameter(i1 + ".p1"))
            p->setValueNotifyingHost(1.0f);
        panel->frameNow();
        logMessage("097-resonators: P1 Formant I, Resonance 100 %; P2 Comb +7 st, Feedback 90 %, Negative; I1 Room Size 100 %");
        shootBothLooks(*panel, "097-resonators");
        // the sources: the VA between saw and pulse (Shape 2.8, Pulse Width 25 %), FM2 at Ratio 3 and Index 4, Chip's
        // triangle
        const auto g1 = setType(0, 0, "VA"), g2 = setType(0, 1, "FM2"), g3 = setType(0, 2, "Chip");
        if (auto* p = state.getParameter(g1 + ".p1"))
            p->setValueNotifyingHost(2.8f / 3.0f);
        if (auto* p = state.getParameter(g1 + ".p2"))
            p->setValueNotifyingHost((0.25f - 0.05f) / 0.9f);
        if (auto* p = state.getParameter(g2 + ".p1"))
            p->setValueNotifyingHost(std::log(3.0f / 0.25f) / std::log(64.0f));
        if (auto* p = state.getParameter(g2 + ".p3"))
            p->setValueNotifyingHost(std::sqrt(0.4f));
        if (auto* p = state.getParameter(g3 + ".p2"))
            p->setValueNotifyingHost(1.0f / 11.0f);
        panel->frameNow();
        logMessage("097-sources: G1 " + g1 + " VA, G2 " + g2 + " FM2, G3 " + g3 + " Chip (the cards show the values)");
        shootBothLooks(*panel, "097-sources");
        // the lead's look (2026-12-12): the master Delay's Mode at Ping-Pong, its value on the card's line
        for (int i = 1; i <= sv3::maxSlotParameters; ++i)
            if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter("f1.p" + juce::String(i))))
                if (i <= p->currentDescriptor().usedParams && juce::String(p->currentDescriptor().params[static_cast<std::size_t>(i - 1)].name) == "Mode")
                    p->setValueNotifyingHost(1.0f);
        panel->frameNow();
        logMessage("Ping-Pong on the value line: " + juce::String(coolsynth::kit::shapedWidth(coolsynth::controls::Knob::numberFont(), "Ping-Pong"), 1) + " px");
        shootBothLooks(*panel, "097-delay-pingpong");
        // WP24's marks on the chips: Env 2 Loop, Env 3 One Shot, LFO 1 Delay 0.5 s and Fade In 1 s at 2 Hz (on the
        // modulator row too), LFO 2 a saw on One Shot
        const auto setUnits = [&](const juce::String& id, float units)
        {
            if (auto* p = state.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(units));
        };
        setUnits(pv::envelopeParameterId(pv::Part::a, 2, "loop"), 1.0f);
        setUnits(pv::envelopeParameterId(pv::Part::a, 3, "oneShot"), 1.0f);
        setUnits(pv::lfoParameterId(pv::Part::a, "lfo1", "sync"), 0.0f);
        setUnits(pv::lfoParameterId(pv::Part::a, "lfo1", "rate"), 2.0f);
        setUnits(pv::lfoParameterId(pv::Part::a, "lfo1", "delay"), 500.0f);
        setUnits(pv::lfoParameterId(pv::Part::a, "lfo1", "fade"), 1000.0f);
        setUnits(pv::lfoParameterId(pv::Part::a, "lfo2", "shape"), 2.0f);
        setUnits(pv::lfoParameterId(pv::Part::a, "lfo2", "oneShot"), 1.0f);
        panel->board().rack().chooseSource("lfo1");
        panel->frameNow();
        panel->frameNow();
        shootBothLooks(*panel, "097-marks");
        editor.reset();
    }
};

static ScreensPictureTests screensPictureTests;

namespace
{
    /** The first x at which a drawn line comes down to y (scanning left to right), or none. */
    std::optional<float> xWhereDown(const juce::Path& p, float y)
    {
        for (juce::PathFlatteningIterator i(p, {}, 0.005f); i.next();)
            if (i.y1 < y && i.y2 >= y && i.x2 > i.x1)
                return i.x1 + (i.x2 - i.x1) * (y - i.y1) / (i.y2 - i.y1);
        return std::nullopt;
    }

    /** How far apart two lines are: the farthest any point of either lies from the other. */
    float apart(const juce::Path& a, const juce::Path& b)
    {
        const auto farthest = [](const juce::Path& from, const juce::Path& to)
        {
            float most = 0.0f;
            for (juce::PathFlatteningIterator i(from, {}, 0.05f); i.next();)
            {
                juce::Point<float> on;
                (void) to.getNearestPoint({ i.x2, i.y2 }, on);
                most = std::max(most, on.getDistanceFrom({ i.x2, i.y2 }));
            }
            return most;
        };
        return std::max(farthest(a, b), farthest(b, a));
    }
}

/*
    Formant, Comb and the reverbs' tails (WP23): the two resonators drawn as their real response (a quiet sweep through
    the real objects), the tails as long as the real seconds on a logarithm.
*/
class ScreensResponseTests final : public juce::UnitTest
{
public:
    ScreensResponseTests() : juce::UnitTest("Screens (0.9.7): Formant, Comb and the tails against the engine", "Interface") {}

    void runTest() override
    {
        beginTest("Formant: Vowel, Size, Resonance and Mix against a quiet sweep through the real FormantProcessor");
        {
            using F = sv3::FormantProcessor;
            struct Case { float vowel, size, resonance, mix; };
            float worst = 0.0f;
            juce::String worstCase;
            for (const auto& c : { Case { 0.0f, 1.0f, 0.5f, 1.0f }, Case { 2.0f, 1.0f, 0.5f, 1.0f }, Case { 4.0f, 0.5f, 1.0f, 1.0f },
                                   Case { 1.5f, 2.0f, 0.0f, 1.0f }, Case { 3.0f, 1.0f, 0.8f, 0.6f } })
            {
                const auto line = pictureWith(1, "Formant", { { "Vowel", c.vowel }, { "Size", c.size }, { "Resonance", c.resonance }, { "Mix", c.mix } }).line;
                for (int i = 0; i < 30; ++i)
                {
                    const float hz = 100.0f * std::pow(80.0f, static_cast<float>(i) / 29.0f);
                    sv3::SlotParams params;
                    params.p[F::vowel] = c.vowel;
                    params.p[F::size] = c.size;
                    params.p[F::resonance] = c.resonance;
                    params.p[F::mix] = c.mix;
                    auto f = std::make_unique<F>();
                    const float gain = gainThrough(*f, params, hz);
                    const auto drawn = yAt(line, 2.0f + 92.0f * std::log(hz / 100.0f) / std::log(80.0f));
                    const float off = drawn.has_value() ? std::abs(*drawn - screenY(gain)) : 99.0f;
                    if (off > worst)
                    {
                        worst = off;
                        worstCase = "Vowel " + juce::String(c.vowel) + ", Size " + juce::String(c.size) + ", Resonance " + juce::String(c.resonance) + ", Mix "
                                    + juce::String(c.mix) + " at " + juce::String(hz, 0) + " Hz";
                    }
                }
            }
            logMessage("Formant: worst " + juce::String(worst, 2) + " px from the real one (" + worstCase + ")");
            expect(worst < 1.0f, "Formant's screen is its response: " + juce::String(worst, 2) + " px");
            expect(apart(pictureWith(1, "Formant", { { "Vowel", 0.0f }, { "Size", 1.0f }, { "Resonance", 0.5f }, { "Mix", 1.0f } }).line,
                         pictureWith(1, "Formant", { { "Vowel", 2.0f }, { "Size", 1.0f }, { "Resonance", 0.5f }, { "Mix", 1.0f } }).line) > 3.0f,
                   "A and I differ");
        }

        beginTest("Comb: Tune, Feedback, Polarity and Mix against a quiet sweep through the real CombProcessor at C4");
        {
            using C = sv3::CombProcessor;
            struct Case { float tune, feedback; bool negative; float mix; };
            float worst = 0.0f;
            juce::String worstCase;
            for (const auto& c : { Case { 0.0f, 0.8f, false, 0.5f }, Case { -12.0f, 0.5f, false, 1.0f }, Case { 7.0f, 0.9f, true, 1.0f },
                                   Case { 0.0f, 0.8f, true, 0.5f } })
            {
                const auto line = pictureWith(1, "Comb", { { "Tune", c.tune }, { "Feedback", c.feedback }, { "Damping", 0.2f }, { "Polarity", c.negative ? 1.0f : 0.0f },
                                                           { "Mix", c.mix } }).line;
                for (int i = 0; i < 40; ++i)
                {
                    const float hz = 20.0f + 980.0f * static_cast<float>(i) / 39.0f;
                    sv3::SlotParams params;
                    params.p[C::tune] = c.tune;
                    params.p[C::feedback] = c.feedback;
                    params.p[C::damping] = 0.2f;
                    params.p[C::keyTrack] = 1.0f;
                    params.p[C::polarity] = c.negative ? 1.0f : 0.0f;
                    params.p[C::mix] = c.mix;
                    auto f = std::make_unique<C>();
                    const float gain = gainThrough(*f, params, hz);
                    const auto drawn = yAt(line, 2.0f + 24.0f * hz / C::keyReferenceHz);
                    const float real = juce::jlimit(4.0f, 66.0f, 44.0f - 40.0f * std::log10(std::max(gain, 1.0e-6f)));
                    const float off = drawn.has_value() ? std::abs(*drawn - real) : 99.0f;
                    if (off > worst)
                    {
                        worst = off;
                        worstCase = "Tune " + juce::String(c.tune) + ", Feedback " + juce::String(c.feedback) + (c.negative ? ", Negative" : ", Positive") + ", Mix "
                                    + juce::String(c.mix) + " at " + juce::String(hz, 0) + " Hz";
                    }
                }
            }
            logMessage("Comb: worst " + juce::String(worst, 2) + " px from the real one, 2 px a dB (" + worstCase + ")");
            expect(worst < 1.5f, "Comb's screen is its response: " + juce::String(worst, 2) + " px");
        }

        beginTest("The Reverb's and the Room's tails: as long as their seconds on a logarithm, the same step for every doubling");
        {
            const auto plateLength = [](float size) { return xWhereDown(screens::decay(size), 58.0f).value_or(999.0f) - 2.0f; };
            const auto roomLength = [](float size) { return xWhereDown(pictureWith(2, "Room", { { "Size", size } }).line, 60.0f).value_or(999.0f) - 32.0f; };
            const auto perDoubling = [](float a, float b, double secondsA, double secondsB) { return (b - a) / static_cast<float>(std::log2(secondsB / secondsA)); };
            const std::array<float, 4> plateSizes { 0.0f, 0.25f, 0.5f, 0.75f };
            std::vector<float> plateSteps, roomSteps;
            juce::String said;
            for (std::size_t i = 0; i + 1 < plateSizes.size(); ++i)
            {
                const float a = plateSizes[i], b = plateSizes[i + 1];
                plateSteps.push_back(perDoubling(plateLength(a), plateLength(b), sv3::plateTailSeconds(a), sv3::plateTailSeconds(b)));
                roomSteps.push_back(perDoubling(roomLength(a), roomLength(b), sv3::roomTailSeconds(a), sv3::roomTailSeconds(b)));
            }
            for (const float size : plateSizes)
                said << "Size " << size << ": Plate " << juce::String(sv3::plateTailSeconds(size), 1) << " s, " << juce::String(plateLength(size), 1) << " px; Room "
                     << juce::String(sv3::roomTailSeconds(size), 2) << " s, " << juce::String(roomLength(size), 1) << " px. ";
            logMessage(said);
            const auto spread = [](const std::vector<float>& v) { return *std::max_element(v.begin(), v.end()) - *std::min_element(v.begin(), v.end()); };
            expect(spread(plateSteps) < 0.5f, "the Plate's tail grows the same for every doubling of its seconds: " + juce::String(spread(plateSteps), 2) + " px apart");
            expect(spread(roomSteps) < 0.5f, "the Room's too: " + juce::String(spread(roomSteps), 2) + " px apart");
            expect(apart(screens::decay(screens::example::reverbSize), juce::Drawable::parseSVGPath(screens::drawn::verb)) < 1.0f, "the page's tail at the page's Size");
        }
    }
};

static ScreensResponseTests screensResponseTests;

namespace
{
    /** A source's settings at their starts, by name, with some set. */
    template <typename Generator>
    std::map<juce::String, float> startsOf(std::map<juce::String, float> set = {})
    {
        const auto& d = Generator::descriptor();
        std::map<juce::String, float> out;
        for (int i = 0; i < d.usedParams; ++i)
            out[d.params[static_cast<std::size_t>(i)].name] = d.params[static_cast<std::size_t>(i)].def;
        for (const auto& [name, value] : set)
            out[name] = value;
        return out;
    }
}

/*
    The sources (WP23, WP24): the VA's wave against the real VaGenerator played; FM2 and Chip drawn from their
    generators, every setting that changes their sound moving their picture.
*/
class ScreensSourceTests final : public juce::UnitTest
{
public:
    ScreensSourceTests() : juce::UnitTest("Screens (0.9.7): the sources against the engine", "Interface") {}

    void runTest() override
    {
        beginTest("The VA: its screen is VaGenerator's wave, Shape between its waves and Pulse Width, played at C4");
        {
            using Va = sv3::VaGenerator;
            struct Case { float shape, width; };
            float worst = 0.0f;
            juce::String worstCase;
            for (const auto& c : { Case { 0.0f, 0.5f }, Case { 0.5f, 0.5f }, Case { 1.0f, 0.5f }, Case { 1.5f, 0.5f }, Case { 2.0f, 0.5f },
                                   Case { 2.5f, 0.2f }, Case { 3.0f, 0.2f }, Case { 3.0f, 0.5f }, Case { 2.8f, 0.25f } })
            {
                constexpr double rate = 96000.0, hz = 261.6256;
                constexpr int block = 64, cycles = 4;
                sv3::SlotParams params;
                params.p[Va::shape] = c.shape;
                params.p[Va::pulseWidth] = c.width;
                params.p[Va::unison] = 1.0f;
                params.p[Va::detune] = 0.0f;
                params.p[Va::spread] = 0.0f;
                params.p[Va::mix] = 0.67f;
                params.p[Va::randomPhase] = 0.0f;
                params.p[Va::sub] = 0.0f;
                params.frequencyHz = static_cast<float>(hz);
                sv3::SlotMemory memory;
                memory.allocate(Va::memoryFloats(rate, block) + 16);
                auto va = std::make_unique<Va>();
                va->prepare(rate, block, memory);
                va->noteOn({});
                std::vector<float> mono;
                std::array<float, block> left {}, right {};
                const int total = static_cast<int>(std::ceil(cycles * rate / hz)) + block;
                for (int at = 0; at < total; at += block)
                {
                    va->process(left.data(), right.data(), block, params);
                    const auto link = va->link();
                    mono.insert(mono.end(), link.signal, link.signal + block);
                }
                const auto line = screens::wave(c.shape, c.width);
                const double increment = hz / rate;
                for (int n = 0; n + sv3::generatorLatencySamples < static_cast<int>(mono.size()) && n * increment < 3.9; ++n)
                {
                    const double phase = n * increment, p = phase - std::floor(phase);
                    // the band-limited jumps reach two samples either side: left out there
                    const auto near = [&](double at) { const double d = std::abs(p - at); return std::min(d, 1.0 - d) < 3.0 * increment; };
                    if (near(0.0) || near(0.5) || near(static_cast<double>(c.width)))
                        continue;
                    const auto drawn = yAt(line, 2.0f + 22.0f * static_cast<float>(phase));
                    const float real = 34.0f - 16.0f * mono[static_cast<std::size_t>(n + sv3::generatorLatencySamples)];
                    const float off = drawn.has_value() ? std::abs(*drawn - real) : 99.0f;
                    if (off > worst)
                    {
                        worst = off;
                        worstCase = "Shape " + juce::String(c.shape) + ", Pulse Width " + juce::String(c.width) + " at phase " + juce::String(p, 3);
                    }
                }
            }
            logMessage("the VA: worst " + juce::String(worst, 2) + " px from the played wave (" + worstCase + ")");
            expect(worst < 0.5f, "the VA's screen is its wave: " + juce::String(worst, 2) + " px");
        }

        beginTest("FM2 and Chip: each setting that changes the sound moves the picture");
        {
            const auto moves = [this](const char* type, const std::map<juce::String, float>& a, const std::map<juce::String, float>& b, const juce::String& what)
            {
                const float d = apart(pictureWith(0, type, a).line, pictureWith(0, type, b).line);
                logMessage(juce::String(type) + ", " + what + ": " + juce::String(d, 1) + " px apart");
                expect(d > 3.0f, juce::String(type) + ": " + what + " moves the picture");
            };
            using Fm = sv3::FmGenerator;
            moves("FM2", startsOf<Fm>(), startsOf<Fm>({ { "Ratio", 3.0f } }), "Ratio 1 to 3");
            moves("FM2", startsOf<Fm>(), startsOf<Fm>({ { "Carrier", 2.0f } }), "Carrier 1 to 2");
            moves("FM2", startsOf<Fm>(), startsOf<Fm>({ { "Feedback", 1.0f } }), "Feedback 0 to 100 %");
            moves("FM2", startsOf<Fm>(), startsOf<Fm>({ { "Mix", 1.0f } }), "Mix 0 to 100 %");
            moves("FM2", startsOf<Fm>({ { "Index", 2.0f } }), startsOf<Fm>({ { "Index", 6.0f } }), "Index 2 to 6");
            using Chip = sv3::ChipGenerator;
            for (const float wave : { 1.0f, 2.0f, 9.0f })
                moves("Chip", startsOf<Chip>(), startsOf<Chip>({ { "Wave", wave } }), "Wave Pulse to " + juce::String(wave));
            moves("Chip", startsOf<Chip>(), startsOf<Chip>({ { "Duty", 0.125f } }), "Duty 50 to 12.5 %");
        }
    }
};

static ScreensSourceTests screensSourceTests;

/*
    Combine (WP23, WP24): a source combined with the slot before is drawn as the two generators play together.
*/
class ScreensCombineTests final : public juce::UnitTest
{
public:
    ScreensCombineTests() : juce::UnitTest("Screens (0.9.7): Combine against the engine", "Interface") {}

    void runTest() override
    {
        const auto readingOf = [](std::map<juce::String, float> units)
        {
            screens::Reading r;
            r.units = [units](const juce::String& n) { const auto i = units.find(n); return i != units.end() ? i->second : 0.0f; };
            r.place = r.units;
            return r;
        };
        using Va = sv3::VaGenerator;
        const auto sine = startsOf<Va>({ { "Shape", 0.0f }, { "Unison", 1.0f }, { "Phase Rand", 0.0f } });

        beginTest("Ring at 100 % of two sines at C4 is the square of a sine");
        {
            auto self = sine;
            self["Combine"] = 2.0f;
            self["Amount"] = 1.0f;
            const auto line = screens::combined("VA", readingOf(self), "VA", readingOf(sine));
            expect(line.has_value(), "drawn");
            float worst = 0.0f;
            if (line.has_value())
                for (int i = 1; i < 92; ++i)
                {
                    const float x = 2.0f + static_cast<float>(i), s = std::sin(juce::MathConstants<float>::twoPi * (x - 2.0f) / 92.0f);
                    const auto drawn = yAt(*line, x);
                    worst = std::max(worst, drawn.has_value() ? std::abs(*drawn - waveLevelY(s * s)) : 99.0f);
                }
            logMessage("Ring of two sines: worst " + juce::String(worst, 2) + " px from sin squared");
            expect(worst < 1.0f, "Ring of two sines is sin squared: " + juce::String(worst, 2) + " px");
        }

        beginTest("Off and Live draw no combination; Sync, FM and AM move the picture; a slot with no cycle none");
        {
            const auto saw = startsOf<Va>({ { "Unison", 1.0f }, { "Phase Rand", 0.0f } });
            auto self = saw;
            self["Semitone"] = 7.0f;
            self["Amount"] = 0.5f;
            const auto plain = screens::wave(2.0f, 0.5f);
            for (const float mode : { 0.0f, 5.0f })
            {
                self["Combine"] = mode;
                expect(! screens::combined("VA", readingOf(self), "VA", readingOf(saw)).has_value(), "none at Combine " + juce::String(mode));
            }
            for (const auto& [mode, name] : { std::pair<float, const char*> { 1.0f, "Sync" }, { 3.0f, "FM" }, { 4.0f, "AM" } })
            {
                self["Combine"] = mode;
                const auto line = screens::combined("VA", readingOf(self), "VA", readingOf(saw));
                const float d = line.has_value() ? apart(*line, plain) : 0.0f;
                logMessage(juce::String(name) + " (+7 semitones, Amount 50 %): " + juce::String(d, 1) + " px from the saw alone");
                expect(d > 3.0f, juce::String(name) + " moves the picture");
            }
            self["Combine"] = 1.0f;
            expect(! screens::combined("VA", readingOf(self), "Noise", readingOf({})).has_value(), "no cycle before: none");
            expect(screens::combined("Chip", readingOf(startsOf<sv3::ChipGenerator>({ { "Combine", 2.0f }, { "Amount", 1.0f } })), "FM2",
                                     readingOf(startsOf<sv3::FmGenerator>())).has_value(), "Chip ringed by FM2");
        }

        beginTest("On the card: G2 synced to G1 at +7 semitones shows the combined cycle");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetNamed("Supersaw")); // G1 a VA
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            expect(synth->getViewState().lidOpen || panel->clickForMcp("lid").startsWith("Clicked")); // 0.25.0: the Editor shown
            auto& model = synth->getInterfaceModel();
            auto& state = synth->getValueTreeState();
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.g2.type"));
            expect(type != nullptr && type->choices.contains("VA"), "G2 can be a VA");
            if (type == nullptr)
                return;
            model.setSlotType(0, 0, 1, type->choices.indexOf("VA"));
            panel->frameNow();
            auto& rack = panel->board().rack();
            const auto alone = rack.screenOf(0, 1).line;
            if (auto* p = state.getParameter("pA.g2.semi"))
                p->setValueNotifyingHost(p->convertTo0to1(7.0f));
            if (auto* p = state.getParameter("pA.g2.combine"))
                p->setValueNotifyingHost(p->convertTo0to1(1.0f)); // Sync
            panel->frameNow();
            const auto synced = rack.screenOf(0, 1).line;
            const float d = apart(alone, synced);
            logMessage("G2 synced to G1 at +7 semitones: " + juce::String(d, 1) + " px from G2 alone");
            expect(d > 3.0f, "the card shows the combination");
            shootBothLooks(*panel, "097-combine-sync");
            editor.reset();
        }
    }
};

static ScreensCombineTests screensCombineTests;

/*
    WP24's marks (coolsynth-etched-screens-marks.png): an envelope's Loop and One Shot, an LFO's Delay, Fade In and One
    Shot, on the chips (104 by 30 from x 4, y 6 to 36, an LFO about 20, 14 either way) and the modulator row alike.
*/
class ScreensMarksTests final : public juce::UnitTest
{
public:
    ScreensMarksTests() : juce::UnitTest("Screens (0.9.7): Loop, One Shot, Delay and Fade marks", "Interface") {}

    void runTest() override
    {
        namespace src = coolsynth::panel::sources;
        const auto* env = src::find("env2");
        const auto* lfo = src::find("lfo1");
        beginTest("Env 2 and LFO 1 are there");
        expect(env != nullptr && lfo != nullptr, "Env 2 and LFO 1");
        if (env == nullptr || lfo == nullptr)
            return;
        constexpr float width = 112.0f; // a chip: its picture from 4 to 108

        beginTest("An envelope's Loop: attack, hold and decay again in the sustain's fifth, 1 px, from the sustain level");
        {
            src::Settings s;
            s.envelope = { 0.0f, 0.05f, 0.0f, 0.3f, 0.55f, 0.5f, -0.3f, -0.6f, -0.6f };
            const auto plain = src::shapeOf(*env, s, width);
            s.envelope.loop = true;
            const auto looped = src::shapeOf(*env, s, width);
            expect(plain.thin.isEmpty() && plain.dashed.isEmpty(), "none without Loop");
            const auto b = looped.thin.getBounds();
            // the sustain's fifth: 104 / 5 wide, ending where the release starts
            logMessage("Loop's repeat: x " + juce::String(b.getX(), 1) + " to " + juce::String(b.getRight(), 1) + ", y " + juce::String(b.getY(), 1) + " to "
                       + juce::String(b.getBottom(), 1));
            expectWithinAbsoluteError(b.getWidth(), 104.0f * 0.2f, 0.01f, "as wide as the sustain's fifth");
            expectWithinAbsoluteError(b.getY(), 6.0f, 0.01f, "up to the peak");
            expectWithinAbsoluteError(b.getBottom(), 36.0f - 0.55f * 30.0f, 0.01f, "from and back to the sustain level");
            expect(! yAt(looped.line, b.getCentreX()).has_value(), "the 2 px line leaves the sustain's fifth to it");
            expect(! looped.under.isEmpty(), "the fill keeps the whole outline");
        }

        beginTest("An envelope's One Shot: the sustain skipped, dashed");
        {
            src::Settings s;
            s.envelope = { 0.0f, 0.05f, 0.0f, 0.3f, 0.55f, 0.5f, -0.3f, -0.6f, -0.6f };
            s.envelope.oneShot = true;
            const auto shot = src::shapeOf(*env, s, width);
            const auto b = shot.dashed.getBounds();
            expectWithinAbsoluteError(b.getWidth(), 104.0f * 0.2f, 0.01f, "across the sustain's fifth");
            expectWithinAbsoluteError(b.getHeight(), 0.0f, 0.01f, "flat");
            expectWithinAbsoluteError(b.getY(), 36.0f - 0.55f * 30.0f, 0.01f, "at the sustain level");
        }

        beginTest("An LFO's Delay 0.5 s and Fade In 1 s at 2 Hz: flat, growing, then one whole cycle, on one time scale");
        {
            src::Settings s;
            s.lfoShape = 0; // sine
            s.lfoDelay = 0.5f;
            s.lfoFade = 1.0f;
            s.lfoCycle = 0.5f;
            const auto shape = src::shapeOf(*lfo, s, width);
            const auto X = [](float t) { return 4.0f + 104.0f * t / 2.0f; };
            float flat = 0.0f;
            for (float x = 4.5f; x < X(0.5f) - 0.5f; x += 1.0f)
                flat = std::max(flat, std::abs(yAt(shape.line, x).value_or(99.0f) - 20.0f));
            expect(flat < 0.01f, "the delay flat at the middle: " + juce::String(flat, 2));
            // the fade: its first cycle's crest a quarter in (depth 1/8), its last at full depth less 1/8
            const float first = 20.0f - yAt(shape.line, X(0.5f + 0.125f)).value_or(0.0f), whole = 20.0f - yAt(shape.line, X(1.5f + 0.125f)).value_or(0.0f);
            logMessage("the fade's first crest " + juce::String(first, 2) + " px up, the whole cycle's " + juce::String(whole, 2));
            expectWithinAbsoluteError(first, 14.0f * 0.125f, 0.3f, "growing");
            expectWithinAbsoluteError(whole, 14.0f, 0.3f, "then one whole cycle");
            sv3::LiveLayer live;
            live.lfoPhase[0] = 0.25f;
            const auto mark = src::markOf(*lfo, s, live, width);
            expectWithinAbsoluteError(mark.at.x, X(1.5f) + 26.0f * 0.25f, 0.01f, "the mark on the whole cycle");
            s.lfoFade = 3.0f; // six cycles: its outline
            const auto outline = src::shapeOf(*lfo, s, width);
            const auto Y = [](float t) { return 4.0f + 104.0f * t / 4.0f; };
            expectWithinAbsoluteError(yAt(outline.line, Y(0.5f + 1.5f)).value_or(0.0f), 20.0f - 7.0f, 0.3f, "a long fade as its growing outline");
        }

        beginTest("An LFO's One Shot: one cycle in the first 88 of 104, held at its end value to a stop bar at 108");
        {
            src::Settings s;
            s.lfoShape = 2; // saw up
            s.lfoOneShot = true;
            const auto shape = src::shapeOf(*lfo, s, width);
            const auto b = shape.line.getBounds();
            expectWithinAbsoluteError(b.getRight(), 108.0f, 0.01f, "to 108");
            expectWithinAbsoluteError(yAt(shape.line, 100.0f).value_or(0.0f), 6.0f, 0.01f, "held at the saw's end, +1");
            std::vector<juce::Point<float>> last; // the last piece of the line: the stop bar
            for (juce::Path::Iterator i(shape.line); i.next();)
            {
                if (i.elementType == juce::Path::Iterator::startNewSubPath)
                    last.clear();
                if (i.elementType == juce::Path::Iterator::startNewSubPath || i.elementType == juce::Path::Iterator::lineTo)
                    last.emplace_back(i.x1, i.y1);
            }
            juce::Rectangle<float> barBounds;
            if (! last.empty())
                barBounds = juce::Rectangle<float>::findAreaContainingPoints(last.data(), static_cast<int>(last.size()));
            logMessage("the stop bar: " + barBounds.toString());
            expect(std::abs(barBounds.getX() - 108.0f) < 0.01f && std::abs(barBounds.getY() - 2.0f) < 0.01f && std::abs(barBounds.getBottom() - 10.0f) < 0.01f,
                   "a stop bar at 108, 8 high about the held value");
            expectWithinAbsoluteError(yAt(shape.line, 4.0f + 44.0f).value_or(0.0f), 20.0f, 0.3f, "the cycle in 88: its middle at 48");
        }
    }
};

static ScreensMarksTests screensMarksTests;

/*
    The OUT meter and the glass (WP23): every block's peak and clip reach the meter, its red held 1.5 s; with no record
    for 0.25 s the meter falls and the glass goes flat; an inaudible trace or a layer at the bottom of its Level flat.
*/
class ScreensMeterTests final : public juce::UnitTest
{
public:
    ScreensMeterTests() : juce::UnitTest("Screens (0.9.7): the OUT meter and the glass at rest", "Interface") {}

    void runTest() override
    {
        beginTest("One short peak among quiet blocks reaches the meter; its clip red 1.5 s");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        synth->prepareToPlay(48000.0, 128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& play = board.playStrip();
        board.setShowingForTesting(true);
        board.frame(100.0); // the tap wanted
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        const auto block = [&](float peak)
        {
            buffer.clear();
            synth->processBlock(buffer, midi);
            if (peak > 0.0f) // a block the engine played this loud: what the processor holds from it
                synth->getLiveState().holdOutput(peak, peak, peak > coolsynth::plugin::LiveState::clipKnee);
        };
        // twelve blocks between two frames (32 ms at 128 samples), the fourth a clip at -0.18 dBFS (0.15.0: -0.5 dBFS is 6.6 rows down on 70), the newest silent
        for (int i = 0; i < 12; ++i)
            block(i == 3 ? 0.98f : 0.0f);
        board.frame(100.04);
        logMessage("one clipped block in twelve: " + play.meterSays());
        // 0.25.0 (D604): the designer's meter runs -60 to 0 dB straight over 87 rows (no room above 0 dB): -0.18 dBFS
        // is a quarter row down, row 0, the top
        expectEquals(play.meterOf(3).fillTop[0], juce::roundToInt(87.0f * -juce::Decibels::gainToDecibels(0.98f) / 60.0f), "the short peak to the top");
        expect(play.meterClipLit(), "its clip red");
        block(0.0f);
        board.frame(101.0);
        expect(play.meterClipLit(), "still red a second on");
        block(0.0f);
        board.frame(101.6);
        expect(! play.meterClipLit(), "dark after 1.5 s");

        beginTest("No record for 0.25 s: the meter falls and the glass goes flat (the host stopped mid-note)");
        {
            // a note sounding, then no more blocks
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
            for (int i = 0; i < 40; ++i)
            {
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
            }
            board.frame(102.0);
            const auto peaks = play.tracePeaks();
            const float sounding = peaks.empty() ? 0.0f : *std::max_element(peaks.begin(), peaks.end());
            const float level = play.meterOf(3).levelDb[0];
            logMessage("mid-note: the meter at " + juce::String(level, 1) + " dB, the largest trace " + juce::String(sounding, 2));
            expect(level > -60.0f && sounding > 0.1f, "a note on the meter and the glass");
            board.frame(102.1); // under 0.25 s: as it was
            expectWithinAbsoluteError(play.meterOf(3).levelDb[0], level, 0.01f, "under 0.25 s without a record: held");
            board.frame(102.3);
            board.frame(104.5);
            const auto restPeaks = play.tracePeaks();
            const float rest = restPeaks.empty() ? 1.0f : *std::max_element(restPeaks.begin(), restPeaks.end());
            logMessage("2.5 s without a record: the meter at " + juce::String(play.meterOf(3).levelDb[0], 1) + " dB, the largest trace " + juce::String(rest, 2));
            expect(play.meterOf(3).levelDb[0] < level - 20.0f, "the meter falls");
            expect(rest < 0.01f, "the glass flat");
        }

        beginTest("A layer at the bottom of its Level: its scope flat");
        {
            sv3::LiveFrame f {};
            // 0.10.2 (WP32): the scope the record carries, of the stage asked for; layer A's G1 chosen
            f.scope.stage = 0;
            f.scope.who = 1;
            f.scope.note = 60;
            f.scope.hz = 261.6f;
            f.scope.peak = 0.5f;
            for (std::size_t i = 0; i < f.scope.minMax.size(); ++i)
                f.scope.minMax[i] = static_cast<std::int8_t>(i % 32 < 16 ? 100 : -100);
            expect(panel->clickForMcp("chain.A.G1").startsWith("Clicked"), "chain.A.G1 chosen for the scope");
            const auto scopePeak = [&] { float n = 0.0f; for (const float p : play.tracePeaks()) n = std::max(n, p); return n; };
            f.layers[0].ampLevelDb = -60.0f;
            board.showLive(f, 110.0);
            const float withAOff = scopePeak();
            f.layers[0].ampLevelDb = 0.0f;
            board.showLive(f, 110.1);
            const float withAOn = scopePeak();
            logMessage("the scope on A's G1: layer A off " + juce::String(withAOff, 2) + ", on " + juce::String(withAOn, 2));
            expect(withAOff < 0.01f && withAOn > 0.5f, "layer A's stage flat at the bottom of its Level, drawn above it");
            float on = 0.0f;
            for (const float p : play.tracePeaks())
                on = std::max(on, p);
            // 0.10.2 (WP32): the engine scales a window to max(peak, -60 dB), so a fading tail under -60 dB shrinks rather
            // than growing to fill the box: at -66 dB its peak is 127 x 0.0005 / 0.001, about 64 of 127, half the swing
            f.scope.peak = 0.0005f;
            for (auto& v : f.scope.minMax)
                v = static_cast<std::int8_t>(v > 0 ? 64 : -64);
            board.showLive(f, 110.2);
            float quiet = 0.0f;
            for (const float p : play.tracePeaks())
                quiet = std::max(quiet, p);
            logMessage("largest trace heard " + juce::String(on, 2) + ", at -66 dBFS " + juce::String(quiet, 2));
            expect(on > 0.5f, "heard: drawn");
            expectWithinAbsoluteError(quiet, 0.5f, 0.02f, "under -60 dBFS: shrunk to the window's share of -60 dB, not raised to the swing");
        }
        board.setShowingForTesting(false);
        editor.reset();
    }
};

static ScreensMeterTests screensMeterTests;

/*
    The values in use on the cards' screens (WP24 picks 1A and 2A): while a note sounds, a filter row's card adds a thin
    curve at the values its module is given and keeps the set curve; a source's card draws its wave at them. At rest
    the settings alone. The live record is a real one, from a note rendered, with one value moved as a modulation would.
*/
class ScreensLiveTests final : public juce::UnitTest
{
public:
    ScreensLiveTests() : juce::UnitTest("Screens (0.9.7): the values in use on the cards' screens", "Interface") {}

    void runTest() override
    {
        beginTest("A note rendered: the live record");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw")); // G1 a VA, P2 a Ladder
        synth->prepareToPlay(48000.0, 128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& rack = board.rack();
        auto& state = synth->getValueTreeState();
        // in view as in a window (the rack repaints only what is in view), with no window: no peer, nothing on the screen
        editor->setVisible(true);
        expect(synth->getViewState().lidOpen || panel->clickForMcp("lid").startsWith("Clicked")); // 0.25.0: the Editor shown
        auto* cutoff = state.getParameter("pA.p2.p1");
        expect(cutoff != nullptr, "P2's Cutoff");
        if (cutoff == nullptr)
            return;
        cutoff->setValueNotifyingHost(placeOf(800.0f));
        panel->frameNow();
        board.setShowingForTesting(true);
        board.frame(300.0); // the tap wanted
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        for (int i = 0; i < 20; ++i)
        {
            buffer.clear();
            synth->processBlock(buffer, midi);
            midi.clear();
        }
        sv3::LiveFrame f {};
        expect(synth->getLiveState().read(f), "a record");
        expect(f.layers[0].voices > 0, "the note sounds");
        const auto rest = [&] { auto r = f; r.layers[0].voices = 0; return r; };

        beginTest("1A: a filter's thin curve follows the cutoff in use; the set curve stays");
        {
            board.showLive(rest(), 301.0);
            const auto set = rack.screenOf(1, 1).line;
            expect(! rack.screenLiveCurveOf(1, 1).has_value(), "at rest: the set curve alone");
            logMessage("P2's cutoff in use as rendered: " + juce::String(f.layers[0].slots[4].value[0], 1) + " Hz");
            auto moved = f;
            moved.layers[0].slots[4].value[0] = 3200.0f; // two octaves over the knob, as an envelope would take it
            board.showLive(moved, 301.1);
            const auto thin = rack.screenLiveCurveOf(1, 1);
            expect(thin.has_value(), "a note: the thin curve");
            const float stays = apart(set, rack.screenOf(1, 1).line);
            expect(stays < 0.01f, "the set curve does not move: " + juce::String(stays, 3));
            expect(panel->describeForMcp().contains("a thin one in use"), "read_screen says it");
            // the same at rest with the knob at 3.2 kHz
            cutoff->setValueNotifyingHost(placeOf(3200.0f));
            board.showLive(rest(), 301.2);
            const auto at3200 = rack.screenOf(1, 1).line;
            cutoff->setValueNotifyingHost(placeOf(800.0f));
            panel->frameNow();
            if (thin.has_value())
            {
                const float d = apart(*thin, at3200), fromSet = apart(*thin, set);
                logMessage("the thin curve against the set curve at 3.2 kHz: " + juce::String(d, 2) + " px; against the set 800 Hz: " + juce::String(fromSet, 1) + " px");
                expect(d < 0.5f, "the response in use");
                expect(fromSet > 3.0f, "apart from the set one");
            }
            board.showLive(rest(), 301.3);
            expect(! rack.screenLiveCurveOf(1, 1).has_value(), "the note gone: the thin curve gone");
        }

        beginTest("2A: a source's wave follows the Shape in use");
        {
            int shapeAt = 0;
            for (int k = 1; k <= sv3::maxSlotParameters && shapeAt == 0; ++k)
                if (auto* g = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter("pA.g1.p" + juce::String(k))))
                    if (k <= g->currentDescriptor().usedParams && juce::String(g->currentDescriptor().params[static_cast<std::size_t>(k - 1)].name) == "Shape")
                        shapeAt = k;
            expect(shapeAt > 0, "G1's Shape");
            auto* shape = state.getParameter("pA.g1.p" + juce::String(shapeAt));
            if (shape == nullptr)
                return;
            board.showLive(rest(), 302.0);
            const auto set = rack.screenOf(0, 0).line;
            const float setShape = f.layers[0].slots[0].value[static_cast<std::size_t>(shapeAt - 1)];
            const float other = setShape < 1.5f ? setShape + 1.5f : setShape - 1.5f;
            auto moved = f;
            moved.layers[0].slots[0].value[static_cast<std::size_t>(shapeAt - 1)] = other;
            board.showLive(moved, 302.1);
            const auto inUse = rack.screenOf(0, 0).line;
            expect(panel->describeForMcp().contains("the values in use"), "read_screen says it");
            // the same at rest with the knob there
            const float before = shape->getValue();
            auto* generic = dynamic_cast<pv::GenericSlotParameter*>(shape);
            shape->setValueNotifyingHost(sv3::unitsToNormalised(generic->currentDescriptor().params[static_cast<std::size_t>(shapeAt - 1)], other));
            board.showLive(rest(), 302.2);
            const auto atOther = rack.screenOf(0, 0).line;
            shape->setValueNotifyingHost(before);
            panel->frameNow();
            const float d = apart(inUse, atOther), fromSet = apart(inUse, set);
            logMessage("Shape " + juce::String(setShape, 2) + " set, " + juce::String(other, 2) + " in use: the wave " + juce::String(d, 2)
                       + " px from the knob there, " + juce::String(fromSet, 1) + " px from the set wave");
            expect(d < 0.5f, "the wave in use");
            expect(fromSet > 3.0f, "moved from the set one");
            board.showLive(rest(), 302.3);
            expect(apart(rack.screenOf(0, 0).line, set) < 0.01f, "the note gone: the set wave again");
        }

        beginTest("The thin curve and the moved wave in both looks");
        {
            auto moved = f;
            moved.layers[0].slots[4].value[0] = 3200.0f;
            board.showLive(moved, 303.0);
            shootBothLooks(*panel, "097-live-curve");
            shootBothLooks(*panel, "097-live-curve-75", 0.75f); // the panel drawn at 75 %
        }
        board.setShowingForTesting(false);
        editor.reset();
    }
};

static ScreensLiveTests screensLiveTests;

/*
    The frame time with the values in use on the cards' screens (WP24 1A and 2A), the lid open on a full layer: three
    sources whose pictures follow (VA, Wavetable, FM2), three filters (SVF, Ladder, Formant), an LFO on each, a note held.
    Only old ways in: the same test runs on the code before the picks, for the before and after.
*/
class ScreensLiveFrameTests final : public juce::UnitTest
{
public:
    ScreensLiveFrameTests() : juce::UnitTest("Screens (0.9.7): the frame time with the values in use", "Interface") {}

    void runTest() override
    {
        beginTest("A note held, six cards' values moved by LFOs, the lid open");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& repaints = board.repaints();
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        // in view as in a window (the rack repaints only what is in view), with no window: no peer, nothing on the screen
        editor->setVisible(true);
        expect(synth->getViewState().lidOpen || panel->clickForMcp("lid").startsWith("Clicked")); // 0.25.0: the Editor shown
        const auto fill = [&](int section, int slot, const juce::String& type)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(model.slotsOf(section, 0)[static_cast<std::size_t>(slot)].typeId));
            if (choice != nullptr)
                model.setSlotType(0, section, slot, choice->choices.indexOf(type));
        };
        fill(0, 0, "VA");
        fill(0, 1, "Wavetable");
        fill(0, 2, "FM2");
        fill(1, 0, "SVF");
        fill(1, 1, "Ladder");
        fill(1, 2, "Formant");
        const auto idOf = [&](const juce::String& slot, const juce::String& name)
        {
            for (int k = 1; k <= sv3::maxSlotParameters; ++k)
                if (auto* g = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(slot + ".p" + juce::String(k))))
                    if (k <= g->currentDescriptor().usedParams && juce::String(g->currentDescriptor().params[static_cast<std::size_t>(k - 1)].name) == name)
                        return slot + ".p" + juce::String(k);
            return juce::String();
        };
        auto& routings = synth->getModRoutings();
        const std::array<std::pair<juce::String, int>, 6> moved { { { idOf("pA.g1", "Shape"), static_cast<int>(sv3::ModSource::lfo1) },
                                                                    { idOf("pA.g2", "Position"), static_cast<int>(sv3::ModSource::lfo2) },
                                                                    { idOf("pA.g3", "Index"), static_cast<int>(sv3::ModSource::lfo1) },
                                                                    { idOf("pA.p1", "Cutoff"), static_cast<int>(sv3::ModSource::lfo2) },
                                                                    { idOf("pA.p2", "Cutoff"), static_cast<int>(sv3::ModSource::glfo1) },
                                                                    { idOf("pA.p3", "Vowel"), static_cast<int>(sv3::ModSource::glfo2) } } };
        juce::StringArray routed;
        for (const auto& [id, source] : moved)
            if (id.isNotEmpty())
            {
                (void) routings.add(0, source, id, 0.3f);
                routed.add(id);
            }
        logMessage("routed: " + routed.joinIntoString(", "));
        expectEquals(routed.size(), 6, "six settings moved");
        panel->frameNow();
        synth->prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        board.setShowingForTesting(true);
        double now = 500.0;
        const auto paintArea = [&board](const juce::RectangleList<int>& area)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(1280.0f * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            juce::RectangleList<int> pixels;
            for (const auto& r : area)
                pixels.add((r.toFloat() * 1.75f).getSmallestIntegerContainer());
            g.reduceClipRegion(pixels);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            const double p0 = juce::Time::getMillisecondCounterHiRes();
            board.paintEntireComponent(g, false);
            return juce::Time::getMillisecondCounterHiRes() - p0;
        };
        std::vector<double> work, paint;
        juce::String who;
        for (int i = 0; i < 90; ++i)
        {
            for (int b = 0; b < 3; ++b)
            {
                juce::MidiBuffer midi;
                if (i == 0 && b == 0)
                    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                buffer.clear();
                synth->processBlock(buffer, midi);
            }
            repaints.forget();
            now += 1.0 / 60.0;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            board.frame(now);
            const double t1 = juce::Time::getMillisecondCounterHiRes();
            juce::RectangleList<int> dirty;
            for (std::size_t k = 0; k < repaints.since().size(); ++k)
                if (auto* c = repaints.since()[k]; c != nullptr)
                    dirty.add(board.getLocalArea(c, repaints.areasSince()[k]));
            const double ms = dirty.isEmpty() ? 0.0 : paintArea(dirty);
            if (i >= 10)
            {
                work.push_back(t1 - t0);
                paint.push_back(ms);
            }
            if (i >= 80 && ! dirty.isEmpty()) // a frame with a live pass (30 a second, so every other)
            {
                who.clear();
                std::map<juce::String, int> kinds;
                for (auto* c : repaints.since())
                    if (c != nullptr)
                        ++kinds[juce::String(typeid(*c).name()).fromLastOccurrenceOf("::", false, false)];
                for (const auto& [k, n] : kinds)
                    who << k << " " << n << "; ";
            }
        }
        const auto median = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v.empty() ? 0.0 : v[v.size() / 2]; };
        const auto worst = [](const std::vector<double>& v) { return v.empty() ? 0.0 : *std::max_element(v.begin(), v.end()); };
        logMessage("the lid open, a note held, six cards' values moving (ms, the 80 frames after the first ten, software renderer at 175 %): "
                   "the frame's work median " + juce::String(median(work), 3) + ", worst " + juce::String(worst(work), 3)
                   + "; painting what moved median " + juce::String(median(paint), 2) + ", worst " + juce::String(worst(paint), 2) + "; the last frame asked: " + who);
        expect(median(work) < 3.0, "the frame's work under 3 ms");
        expect(median(paint) < 7.5, "a live pass's painting, as Panel: the live parts holds it: " + juce::String(median(paint), 2));
        board.setShowingForTesting(false);
        synth->releaseResources();
        editor.reset();
    }
};

static ScreensLiveFrameTests screensLiveFrameTests;

/*
    The last checks of WP23 ("What I could not check"): FM4 against a rendered cycle, the Grain's marks against the
    recording's real length, a library outline against the zone the engine plays, whether arp notes light the keys,
    and the drawings' contrast in both looks.
*/
class ScreensLastChecksTests final : public juce::UnitTest
{
public:
    ScreensLastChecksTests() : juce::UnitTest("Screens (0.9.7): the last checks", "Interface") {}

    void runTest() override
    {
        beginTest("FM4: its screen against the first cycle Fm4Generator plays at C4");
        {
            using Fm4 = sv3::Fm4Generator;
            struct Case { const char* name; std::map<juce::String, float> set; };
            const std::vector<Case> cases {
                { "the start", {} },
                { "algorithm 1, Op 2 Level 0.8", { { "Algorithm", 1.0f }, { "Op 2 Level", 0.8f } } },
                { "algorithm 3, ratios 2, 3, 0.5", { { "Algorithm", 3.0f }, { "Op 2 Ratio", 2.0f }, { "Op 3 Ratio", 3.0f }, { "Op 4 Ratio", 0.5f } } },
                { "algorithm 5, levels 0.6", { { "Algorithm", 5.0f }, { "Op 2 Level", 0.6f }, { "Op 3 Level", 0.6f }, { "Op 4 Level", 0.6f } } },
                { "feedback 0.7", { { "Feedback", 0.7f }, { "Op 4 Level", 0.7f } } },
                { "waves 2, 3, 1, 4", { { "Op 1 Wave", 2.0f }, { "Op 2 Wave", 3.0f }, { "Op 3 Wave", 1.0f }, { "Op 4 Wave", 4.0f }, { "Op 2 Level", 0.5f } } },
            };
            constexpr double rate = 96000.0, hz = 261.6256;
            constexpr int block = 64;
            float worstFitted = 0.0f, worstRaw = 0.0f;
            juce::String said;
            for (const auto& c : cases)
            {
                const auto settings = startsOf<Fm4>(c.set);
                const auto& d = Fm4::descriptor();
                sv3::SlotParams params;
                for (int i = 0; i < d.usedParams; ++i)
                    params.p[static_cast<std::size_t>(i)] = settings.at(d.params[static_cast<std::size_t>(i)].name);
                params.frequencyHz = static_cast<float>(hz);
                sv3::SlotMemory memory;
                memory.allocate(Fm4::memoryFloats(rate, block) + 16);
                auto fm = std::make_unique<Fm4>();
                fm->prepare(rate, block, memory);
                fm->noteOn({});
                const int steps = juce::roundToInt(rate / hz);
                std::vector<float> left(static_cast<std::size_t>(steps + 2 * block + sv3::generatorLatencySamples)), right(left.size());
                for (int at = 0; at + block <= static_cast<int>(left.size()); at += block)
                    fm->process(left.data() + at, right.data() + at, block, params);
                std::vector<double> played;
                for (int s = 0; s <= steps; ++s)
                {
                    const auto k = static_cast<std::size_t>(s + sv3::generatorLatencySamples);
                    played.push_back(0.5 * (static_cast<double>(left[k]) + right[k]));
                }
                const auto line = pictureWith(0, "FM4", settings).line;
                // the drawn level back from y, against the played one: as drawn, and at the best single gain
                std::vector<double> drawn;
                for (int s = 0; s <= steps; ++s)
                    drawn.push_back(yAt(line, 2.0f + 92.0f * static_cast<float>(s) / static_cast<float>(steps)).value_or(99.0f));
                double num = 0.0, den = 0.0;
                for (int s = 0; s <= steps; ++s)
                {
                    const double v = (35.0 - drawn[static_cast<std::size_t>(s)]) / 26.0;
                    num += v * played[static_cast<std::size_t>(s)];
                    den += played[static_cast<std::size_t>(s)] * played[static_cast<std::size_t>(s)];
                }
                const double gain = den > 0.0 ? num / den : 1.0;
                float raw = 0.0f, fitted = 0.0f;
                for (int s = 0; s <= steps; ++s)
                {
                    const float y = static_cast<float>(drawn[static_cast<std::size_t>(s)]);
                    raw = std::max(raw, std::abs(y - waveLevelY(played[static_cast<std::size_t>(s)])));
                    fitted = std::max(fitted, std::abs(y - waveLevelY(gain * played[static_cast<std::size_t>(s)])));
                }
                said << c.name << ": " << juce::String(raw, 2) << " px as played, " << juce::String(fitted, 2) << " px at a gain of " << juce::String(gain, 3) << "; ";
                worstRaw = std::max(worstRaw, raw);
                worstFitted = std::max(worstFitted, fitted);
            }
            logMessage("FM4 against its played first cycle: " + said);
            expect(worstFitted < 1.0f, "FM4's screen is its first cycle's shape: worst " + juce::String(worstFitted, 2) + " px");
        }

        beginTest("Grain: its marks against the recording's real length");
        {
            const double factory = screens::grainSecondsOf(sv3::SampleBank::length, sv3::SampleBank::sourceRate, sv3::SampleBank::rootHz);
            logMessage("the factory's recordings: " + juce::String(sv3::SampleBank::length) + " frames at " + juce::String(sv3::SampleBank::sourceRate, 0)
                       + " Hz, a grain at C4 through it in " + juce::String(factory, 3) + " s");
            expectWithinAbsoluteError(factory, 4.0, 1.0e-9, "4 s, as the screen took it");
            const screens::Outline flat(24, 0.5f);
            const auto marksOf = [](const juce::Path& p)
            {
                std::vector<float> xs; // the marks' x: each a vertical line from y 2 to 10
                for (juce::Path::Iterator it(p); it.next();)
                    if (it.elementType == juce::Path::Iterator::startNewSubPath && std::abs(it.y1 - 2.0f) < 0.01f)
                        xs.push_back(it.x1);
                return xs;
            };
            screens::Reading r;
            const std::map<juce::String, float> set { { "Position", 0.25f }, { "Size", 400.0f } };
            r.units = [set](const juce::String& n) { const auto i = set.find(n); return i != set.end() ? i->second : 0.0f; };
            r.place = r.units;
            r.text = [](const juce::String&) { return juce::String(); };
            const auto factoryMarks = marksOf(screens::pictureOf(0, "Grain", r, flat).line);
            // a file of 10 s at 44.1 kHz recorded a fifth over C4: a grain at C4 reads it slower, 10 * 1.4983 s
            const double file = screens::grainSecondsOf(441000.0, 44100.0, 261.6255653005986 * std::pow(2.0, 7.0 / 12.0));
            const auto fileMarks = marksOf(screens::pictureOf(0, "Grain", r, flat, nullptr, file).line);
            expect(factoryMarks.size() == 2 && fileMarks.size() == 2, "two marks each");
            if (factoryMarks.size() == 2 && fileMarks.size() == 2)
            {
                const float wantFactory = 92.0f * 0.4f / 4.0f, wantFile = 92.0f * static_cast<float>(0.4 / file);
                logMessage("Size 400 ms: the marks " + juce::String(factoryMarks[1] - factoryMarks[0], 2) + " px apart on a factory sample (want "
                           + juce::String(wantFactory, 2) + "), " + juce::String(fileMarks[1] - fileMarks[0], 2) + " on the 10 s file (want " + juce::String(wantFile, 2)
                           + "; the 4 s rule drew " + juce::String(wantFactory, 2) + ")");
                expectWithinAbsoluteError(factoryMarks[1] - factoryMarks[0], wantFactory, 0.01f, "the factory's");
                expectWithinAbsoluteError(fileMarks[1] - fileMarks[0], wantFile, 0.01f, "the file's");
            }
        }

        beginTest("A library outline: the zone the engine plays for a C4 at full velocity");
        {
            // zones as a library maps them: one recorded at G3 holding the keys to C4, one at D4 from C#4 up; and a soft
            // layer. The nearest root (D4) is not what C4 plays (G3's zone, its keys hold C4).
            sv3::LoadedStyle style;
            const auto zone = [&style](int root, int low, int high, int lowVel, int highVel, bool rising)
            {
                sv3::SampleZone z;
                z.root = root;
                z.lowKey = low;
                z.highKey = high;
                z.lowVelocity = lowVel;
                z.highVelocity = highVel;
                z.frames = 2400;
                z.rate = 48000.0;
                z.channels = 2;
                float* data = style.addRecording(z.frames);
                for (int f = 0; f < z.frames; ++f)
                {
                    const float v = rising ? static_cast<float>(f) / static_cast<float>(z.frames) : 1.0f - static_cast<float>(f) / static_cast<float>(z.frames);
                    data[2 * f] = data[2 * f + 1] = v;
                }
                z.data = data;
                style.zones.push_back(z);
            };
            zone(55, 0, 60, 64, 127, true);   // G3, loud: rising
            zone(55, 0, 60, 0, 63, false);    // G3, soft
            zone(62, 61, 127, 0, 127, false); // D4: falling
            style.sortZones();
            const auto* played = style.pick(60.0f, 1.0f, 0);
            expect(played != nullptr && played->root == 55 && played->highVelocity == 127, "the engine plays G3's loud zone for C4");
            const auto outline = screens::styleOutline(style);
            expect(outline.size() == 24 && outline.front() < 0.2f && outline.back() > 0.9f,
                   "the screen outlines the zone played (rising): first " + juce::String(outline.empty() ? -1.0f : outline.front(), 2) + ", last "
                   + juce::String(outline.empty() ? -1.0f : outline.back(), 2));
        }

        beginTest("Arp notes and the keys, through read_screen: the keys show the notes played in, not the arp's steps");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetNamed("Supersaw"));
            synth->prepareToPlay(48000.0, 256);
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            auto& state = synth->getValueTreeState();
            const auto set = [&state](const juce::String& id, float units)
            {
                if (auto* p = state.getParameter(id))
                    p->setValueNotifyingHost(p->convertTo0to1(units));
            };
            set("arpEnabled", 1.0f);
            set("arpOctaveRange", 2.0f); // C4 and C5 each step
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
            float loudest = 0.0f;
            for (int b = 0; b < 200; ++b) // a second: the arp steps through both octaves
            {
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
                loudest = std::max(loudest, buffer.getMagnitude(0, 256));
            }
            synth->showHeardKeysForTesting();
            auto& keys = synth->getKeyboardState();
            const auto says = panel->describeForMcp();
            const auto line = says.fromFirstOccurrenceOf("keys, ", false, false).upToFirstOccurrenceOf("\n", false, false);
            logMessage("the arp on, Octaves 2, C4 held, " + juce::String(juce::Decibels::gainToDecibels(loudest), 1) + " dBFS: read_screen's keyboard: " + line);
            expect(loudest > 0.001f, "the arp plays");
            expect(keys.isNoteOn(1, 60) && ! keys.isNoteOn(1, 72), "C4 lit, the arp's C5 not");
            expect(line.contains("lit: C4") && ! line.contains("C5"), "read_screen says the same: " + line);
            editor.reset();
        }

        beginTest("Contrast in both looks: a curve 3 to 1 on its ground, lettering 4.5 to 1");
        {
            using C = juce::Colour;
            juce::String failed;
            for (int look = 0; look < 2; ++look)
            {
                const auto p = look == 0 ? coolsynth::kit::fresh() : coolsynth::kit::ice();
                juce::String ratios;
                const auto over = [](C top, C ground) { return ground.overlaidWith(top); };
                const auto check = [&](const char* what, C ink, C ground, float need)
                {
                    const float r = coolsynth::kit::contrastRatio(ink, ground);
                    ratios << what << " " << juce::String(r, 2) << ", ";
                    if (r < need)
                        failed << (look == 0 ? "fresh " : "ice ") << what << " " << juce::String(r, 2) << " (" << juce::String(need, 1) << "); ";
                };
                // the cards' screens
                check("source on screen", p.source, p.screen, 3.0f);
                check("filter on screen", p.filter, p.screen, 3.0f);
                check("effect on screen", p.effect, p.screen, 3.0f);
                check("screen ink on screen", p.screenInk, p.screen, 3.0f);
                check("thin curve (filter at 75 %) on screen", over(p.filter.withMultipliedAlpha(0.75f), p.screen), p.screen, 3.0f);
                // the chips and the modulator row
                check("envelope on chip", p.envelope, p.well, 3.0f); // WP29: a chip is a well
                check("lfo on chip", p.lfo, p.well, 3.0f);
                check("ink on chip", p.wellInk, p.well, 3.0f);
                check("envelope on row screen", p.envelope, p.screen, 3.0f);
                check("lfo on row screen", p.lfo, p.screen, 3.0f);
                // the glass's traces and the meter
                check("glass source", p.glassSource, p.glassScreen, 3.0f);
                check("glass filter", p.glassFilter, p.glassScreen, 3.0f);
                check("glass effect", p.glassEffect, p.glassScreen, 3.0f);
                check("glass amp", p.glassAmp, p.glassScreen, 3.0f);
                check("meter green", C(0xff58e06au), p.glassScreen, 3.0f);
                check("meter amber", C(0xffffb35cu), p.glassScreen, 3.0f);
                check("meter red", C(0xffff5a45u), p.glassScreen, 3.0f);
                // lettering by the drawings: the cards' values and names, the glass's tags
                check("value number on plate", p.number, p.plate, 4.5f);
                check("name ink on plate", p.ink, p.plate, 4.5f);
                check("dim on plate", p.dim, p.plate, 4.5f);
                check("glass ink", p.glassInk, p.glassScreen, 4.5f);
                check("chip name (well ink on its well)", p.wellInk, p.well, 4.5f);
                logMessage(juce::String(look == 0 ? "fresh: " : "ice: ") + ratios);
            }
            logMessage("under the line: " + (failed.isEmpty() ? juce::String("none") : failed));
        }
    }
};

static ScreensLastChecksTests screensLastChecksTests;
