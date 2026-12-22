// 0.33.0 (D661, D648; the drawing edit-on-picture-2026-12-22): editing on the picture. The envelopes' big screen (its
// points and bends against their settings), the filters' handle (its place against Cutoff and back), the drawn LFO (its
// points, the 8 px rule, the engine's output against its points, Smooth), one undo step a drag, old sounds unchanged;
// then the pictures "PanelSnapshot (0.33.0): editing on the picture" (panel-0330-edit-*.png beside the test program, Ice
// first, then -fresh). Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/PictureEdit.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Lfo.h"
#include "synth/v3/Part.h"

#if JUCE_MSVC
 #define R330E_TEST_APART __declspec(noinline)
#else
 #define R330E_TEST_APART
#endif

namespace sv3 = coolsynth::synth::v3;
namespace pv = coolsynth::parameters::v3;

namespace
{
namespace r330e
{
    namespace pe = coolsynth::panel::pictureEdit;
    using coolsynth::panel::Board;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
    {
        return dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameter(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameter(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Saw")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = false;
        view.lidOpen = true;
        view.keysFolded = false;
        view.showTab(0);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    juce::String click(PanelEditor& panel, const juce::String& name, std::optional<double> value = {}, const juce::String& choice = {})
    {
        const auto said = panel.clickForMcp(name, value, choice);
        panel.frameNow();
        return said;
    }

    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0330-edit-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::Image shot(PanelEditor& panel, juce::Rectangle<int> area = {}, float scale = 1.0f)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(area.isEmpty() ? board.getLocalBounds() : area.getIntersection(board.getLocalBounds()), true, scale);
    }

    juce::Rectangle<int> onBoard(Board& board, const juce::Component& c) { return board.getLocalArea(c.getParentComponent(), c.getBounds()); }

    /** A drawn shape of `n` points evenly across, alternating levels. */
    pe::Drawn evenShape(int n)
    {
        pe::Drawn d;
        for (int i = 0; i < n; ++i)
        {
            d.x.push_back(static_cast<float>(i) / static_cast<float>(n - 1));
            d.level.push_back(i % 2 == 0 ? 0.2f : 0.8f);
            if (i + 1 < n)
            {
                d.bend.push_back(0.0f);
                d.step.push_back(false);
            }
        }
        return d;
    }

    bool openFullView(PanelEditor& panel, const juce::String& card)
    {
        (void) panel.board().rack().openFullView(card);
        panel.frameNow();
        return panel.board().map().find(card + ".opened") != nullptr;
    }
}
}

class Release0330EditTests final : public juce::UnitTest
{
public:
    Release0330EditTests() : juce::UnitTest("0.33.0: editing on the picture", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        envelopePlaces();
        filterPlaces();
        lfoModel();
        eightPixels();
        engineDrawn();
        parametersDrawn();
        oldSounds();
        envelopeScreen();
        filterHandle();
        lfoScreen();
    }

private:
    R330E_TEST_APART void envelopePlaces()
    {
        beginTest("The envelope's points and bends from its values and back");
        namespace pe = r330e::pe;
        coolsynth::panel::screens::Envelope e;
        e.delay = 0.05f;
        e.attack = 0.12f;
        e.hold = 0.0f;
        e.decay = 0.3f;
        e.sustain = 0.55f;
        e.release = 0.9f;
        e.attackCurve = -0.4f;
        e.decayCurve = 0.6f;
        e.releaseCurve = -0.8f;
        const juce::Rectangle<float> box { 68.0f, 66.0f, 524.0f, 204.0f };
        const auto f = pe::fitEnvelope(e, box);
        expectWithinAbsoluteError(f.pixelsPerSecond, 0.8 * 524.0 / 1.37, 1.0e-3, "its stages in 80 % of the width");
        const auto l = pe::layOutEnvelope(e, f);
        expectWithinAbsoluteError(pe::attackAt(l.points[0].x, e, f), e.attack, 1.0e-4f, "Attack from the attack's top");
        expectWithinAbsoluteError(pe::decayAt(l.points[1].x, e, f), e.decay, 1.0e-4f, "Decay from the decay's end");
        expectWithinAbsoluteError(pe::sustainAt(l.points[1].y, f), e.sustain, 1.0e-4f, "Sustain from the decay's end");
        expectWithinAbsoluteError(pe::releaseAt(l.points[2].x, e, f), e.release, 1.0e-4f, "Release from the release's end");
        expectWithinAbsoluteError(pe::curveAt(0, l.bends[0].y, e, f), e.attackCurve, 1.0e-3f, "Atk Curve from its bend");
        expectWithinAbsoluteError(pe::curveAt(1, l.bends[1].y, e, f), e.decayCurve, 1.0e-3f, "Dec Curve from its bend");
        expectWithinAbsoluteError(pe::curveAt(2, l.bends[2].y, e, f), e.releaseCurve, 1.0e-3f, "Rel Curve from its bend");
        expectWithinAbsoluteError(l.noteOff - l.decayEnd, 0.2f * 524.0f, 1.0e-3f, "the sustain a fifth of the width");
        expectEquals(static_cast<int>(pe::envelopeHandles(l).size()), 6, "three points and three bends");
        // a stage under 16 px shows no bend handle
        auto shortAttack = e;
        shortAttack.attack = 0.001f;
        const auto f2 = pe::fitEnvelope(shortAttack, box);
        int bends = 0;
        for (const auto& h : pe::envelopeHandles(pe::layOutEnvelope(shortAttack, f2)))
            bends += h.kind == pe::Handle::Kind::bend ? 1 : 0;
        expectEquals(bends, 2, "no bend handle on a 1 ms attack");
        expectWithinAbsoluteError(pe::shareAtMiddle(pe::bendThrough(0.3f)), 0.3f, 1.0e-4f, "a bend through its middle and back");
        expectWithinAbsoluteError(pe::rulerStep(1.7), 0.5, 1.0e-9, "the time ruler's steps 1, 2 or 5");
    }

    R330E_TEST_APART void filterPlaces()
    {
        beginTest("The filter's handle across from Cutoff and back, on the card and on the rulers");
        namespace pe = r330e::pe;
        const auto card = pe::filterBoxOnCard({ 9.0f, 26.0f, 110.0f, 70.0f });
        const juce::Rectangle<float> rulers { 68.0f, 66.0f, 524.0f, 204.0f };
        const auto big = pe::filterBoxOnRulers(rulers);
        for (const float place : { 0.1f, 0.25938f, 0.5f, 0.75f, 0.92605f })
        {
            expectWithinAbsoluteError(pe::cutoffPlaceAt(pe::cutoffX(place, card), card), place, 1.0e-4f, "card " + juce::String(place));
            expectWithinAbsoluteError(pe::cutoffPlaceAt(pe::cutoffX(place, big), big), place, 1.0e-4f, "rulers " + juce::String(place));
            // the rulers' Hz scale and the knob's place agree: place = log(f / 20) / log(1000)
            const double hz = 20.0 * std::pow(1000.0, static_cast<double>(place));
            expectWithinAbsoluteError(pe::cutoffX(place, big), pe::hzX(hz, rulers), 0.01f, "at " + juce::String(hz, 0) + " Hz");
        }
        // the level ruler: +18 dB at the top, -42 dB at the foot (the box's y 30 is 0 dB)
        float x = 34.0f, y = 30.0f;
        big.transformPoint(x, y);
        expectWithinAbsoluteError(y, rulers.getY() + 18.0f / 60.0f * rulers.getHeight(), 0.01f, "0 dB");
        expectWithinAbsoluteError(pe::resonanceFor(0.4f, 50.0f, 250.0f), 0.6f, 1.0e-5f, "up a fifth of the picture: Res 20 % more");
        juce::Path line;
        line.startNewSubPath(0.0f, 10.0f);
        line.lineTo(100.0f, 30.0f);
        expectWithinAbsoluteError(pe::lineYAt(line, 50.0f).value_or(-1.0f), 20.0f, 0.01f, "the handle on the line");
    }

    R330E_TEST_APART void lfoModel()
    {
        beginTest("The drawn shape's points: add, remove, move, bend, steps, starting shapes");
        namespace pe = r330e::pe;
        auto d = pe::startingShape("Triangle", 0u);
        expectEquals(d.points(), 4, "Triangle 4 points");
        expectEquals(pe::addPoint(d, 0.5f, 0.5f), 2, "a point added between the second and the third");
        expectEquals(d.points(), 5);
        expect(! pe::removePoint(d, 0) && ! pe::removePoint(d, 4), "the first and the last stay");
        expect(pe::removePoint(d, 2) && d.points() == 4, "the added point removed");
        pe::movePoint(d, 1, 0.9f, 1.4f);
        expectWithinAbsoluteError(d.x[1], 0.75f, 1.0e-6f, "held before its next point");
        expectWithinAbsoluteError(d.level[1], 1.0f, 1.0e-6f, "its level at most 1");
        pe::movePoint(d, 0, 0.3f, 0.2f);
        expectWithinAbsoluteError(d.x[0], 0.0f, 1.0e-6f, "the first point at the cycle's start");
        pe::bendLine(d, 0, 0.5f);
        expect(d.bend[0] != 0.0f, "a line bent");
        expectWithinAbsoluteError(d.level[0] + (d.level[1] - d.level[0]) * pe::shareAtMiddle(d.bend[0]), 0.5f, 1.0e-3f, "its middle where it was dragged");
        auto steps = pe::startingShape("Triangle", 0u);
        expect(pe::stepCell(steps, 8, 2, 0.9f), "a step drawn on the third cell of 8");
        const auto s = pe::shapeOf(steps, 0.0f);
        expectWithinAbsoluteError(sv3::drawnLevelAt(s, 0.3), 0.9f, 1.0e-5f, "the cell held at its level");
        expectWithinAbsoluteError(sv3::drawnLevelAt(s, 0.1), sv3::drawnLevelAt(pe::shapeOf(pe::startingShape("Triangle", 0u), 0.0f), 0.1), 1.0e-5f, "before it as it was");
        expectWithinAbsoluteError(sv3::drawnLevelAt(s, 0.6), sv3::drawnLevelAt(pe::shapeOf(pe::startingShape("Triangle", 0u), 0.0f), 0.6), 1.0e-5f, "after it as it was");
        const auto random = pe::startingShape("Random steps", 3u);
        expectEquals(random.points(), 17, "Random steps: 16 steps, 17 points");
        expect(pe::startingShape("Random steps", 3u).level == random.level, "the same seed, the same steps");
        expectEquals(pe::startingShapes().joinIntoString(", "), juce::String("Sine, Triangle, Saw, Square, Random steps"));
        const auto sine = pe::shapeOf(pe::startingShape("Sine", 0u), 0.0f);
        expectWithinAbsoluteError(sv3::drawnValueAt(sine, 0.125), std::sin(juce::MathConstants<float>::pi * 0.25f), 0.01f, "Sine's quarter middles on the sine");
        auto full = r330e::evenShape(17);
        expectEquals(pe::addPoint(full, 0.5f, 0.5f), -1, "17 points at most");
        expectWithinAbsoluteError(pe::snapToGrid(0.252f, 8, 0.005f), 0.25f, 1.0e-6f, "near a grid line: on it");
        expectWithinAbsoluteError(pe::snapToGrid(0.27f, 8, 0.005f), 0.27f, 1.0e-6f, "away from one: where it is");
    }

    R330E_TEST_APART void eightPixels()
    {
        beginTest("The 8 px rule: a card's picture edits while every two handles are 8 px or more apart");
        namespace pe = r330e::pe;
        const juce::Rectangle<float> card { 4.0f, 6.6f, 96.0f, 30.8f }; // the card's 104 by 44 picture's line box
        const auto five = pe::lfoHandles(r330e::evenShape(5), card);
        expect(pe::minGap(five) >= pe::handleGap, "five points: " + juce::String(pe::minGap(five)) + " px");
        const auto dense = pe::lfoHandles(pe::startingShape("Random steps", 5u), card);
        expect(pe::minGap(dense) < pe::handleGap, "Random steps: " + juce::String(pe::minGap(dense)) + " px");
        std::vector<pe::Handle> two { { pe::Handle::Kind::point, 0, { 0.0f, 0.0f } }, { pe::Handle::Kind::point, 1, { 8.0f, 0.0f } } };
        expect(pe::minGap(two) >= pe::handleGap, "8 px apart edits");
        two[1].at.x = 7.9f;
        expect(pe::minGap(two) < pe::handleGap, "7.9 px apart does not");
        expectEquals(pe::nearest(two, { 7.0f, 0.0f }, 6.0f), 1, "the nearest handle");
    }

    R330E_TEST_APART void engineDrawn()
    {
        beginTest("The drawn LFO's output against its points, Smooth");
        sv3::LfoDrawnShape d;
        d.points = 3;
        d.x = {};
        d.level = {};
        d.x[0] = 0.0f; d.x[1] = 0.5f; d.x[2] = 1.0f;
        d.level[0] = 0.0f; d.level[1] = 1.0f; d.level[2] = 0.0f;
        sv3::prepareDrawn(d);
        for (const double p : { 0.0, 0.25, 0.5, 0.75 })
        {
            const float tri = p < 0.5 ? static_cast<float>(4.0 * p - 1.0) : static_cast<float>(3.0 - 4.0 * p);
            expectWithinAbsoluteError(sv3::drawnValueAt(d, p), tri, 1.0e-5f, "a straight line at " + juce::String(p));
        }
        auto stepped = d;
        stepped.step[0] = true;
        sv3::prepareDrawn(stepped);
        expectWithinAbsoluteError(sv3::drawnValueAt(stepped, 0.4), -1.0f, 1.0e-6f, "a step holds its level to the next point");
        auto bent = d;
        bent.bend[0] = 0.5f;
        sv3::prepareDrawn(bent);
        expectWithinAbsoluteError(0.5f * (sv3::drawnValueAt(bent, 0.25) + 1.0f), static_cast<float>(sv3::drawnShare(0.5, 0.5f)), 1.0e-5f, "a bend's middle");
        // Smooth: a box average of up to half a cycle; a square's corner becomes a ramp, its middles stay
        sv3::LfoDrawnShape square;
        square.points = 3;
        square.x[0] = 0.0f; square.x[1] = 0.5f; square.x[2] = 1.0f;
        square.level[0] = 1.0f; square.level[1] = 0.0f; square.level[2] = 1.0f;
        square.step[0] = true; square.step[1] = true;
        square.smooth = 0.2f; // a tenth of a cycle wide
        sv3::prepareDrawn(square);
        expectWithinAbsoluteError(sv3::drawnValueAt(square, 0.5), 0.0f, 1.0e-4f, "at the corner: half way");
        expectWithinAbsoluteError(sv3::drawnValueAt(square, 0.25), 1.0f, 1.0e-4f, "inside a half: its level");
        expectWithinAbsoluteError(sv3::drawnValueAt(square, 0.525), -0.5f, 1.0e-4f, "a quarter into the ramp");
        // the engine reads it as any shape: an LFO set to Drawn plays its points at their phases
        sv3::Lfo lfo;
        lfo.prepare(48000.0, 1);
        sv3::LfoSettings s;
        s.shape = sv3::LfoShape::drawn;
        s.rateHz = 1.0f;
        s.drawn = d;
        float lastValue = 0.0f;
        for (int i = 0; i < 12000; i += 32)
            lastValue = lfo.advance(32, s, {});
        expectWithinAbsoluteError(lastValue, sv3::drawnValueAt(d, 0.25), 0.02f, "a quarter cycle in: the line's value");
    }

    R330E_TEST_APART void parametersDrawn()
    {
        beginTest("The drawn shape's settings saved with the sound and read by the engine");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const juce::String lfo = "pA.glfo1.";
        r330e::setPlain(*synth, lfo + "shape", static_cast<float>(static_cast<int>(sv3::LfoShape::drawn)));
        r330e::setPlain(*synth, lfo + "points", 3.0f);
        r330e::setPlain(*synth, lfo + "point2X", 0.4f);
        r330e::setPlain(*synth, lfo + "point2Level", 0.9f);
        r330e::setPlain(*synth, lfo + "point3X", 1.0f);
        r330e::setPlain(*synth, lfo + "line1Step", 1.0f);
        r330e::setPlain(*synth, lfo + "smooth", 0.25f);
        const auto pointers = pv::bindPartPointers(synth->getValueTreeState(), pv::Part::a);
        sv3::PartSettings settings;
        pv::readPartSettings(pointers, settings);
        const auto& d = settings.globalLfos[0].drawn;
        expect(settings.globalLfos[0].shape == sv3::LfoShape::drawn, "Shape Drawn");
        expect(d.prepared, "prepared on reading");
        expectEquals(d.points, 3);
        expectWithinAbsoluteError(d.x[1], 0.4f, 1.0e-4f, "point 2's phase");
        expectWithinAbsoluteError(d.level[1], 0.9f, 1.0e-4f, "point 2's level");
        expect(d.step[0], "line 1 a step");
        expectWithinAbsoluteError(d.smooth, 0.25f, 1.0e-4f, "Smooth");
        // saved and loaded with the sound
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        auto other = std::make_unique<SynthAudioProcessor>();
        other->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        expectWithinAbsoluteError(r330e::plainOf(*other, lfo + "point2X"), 0.4f, 1.0e-4f, "point 2 loaded");
        expectWithinAbsoluteError(r330e::plainOf(*other, lfo + "smooth"), 0.25f, 1.0e-4f, "Smooth loaded");
        expectEquals(juce::roundToInt(r330e::plainOf(*other, lfo + "shape")), static_cast<int>(sv3::LfoShape::drawn), "Drawn loaded");
        // the host sees Smooth; the points are the editor's
        auto* smooth = r330e::parameter(*synth, lfo + "smooth");
        auto* point = r330e::parameter(*synth, lfo + "point2X");
        expect(smooth != nullptr && smooth->isAutomatable(), "Smooth automatable");
        expect(point != nullptr && ! point->isAutomatable(), "a point's place not automated");
    }

    R330E_TEST_APART void oldSounds()
    {
        beginTest("Old sounds unchanged: a state without the drawn shape loads its LFOs as they were, the points at their defaults");
        auto before = std::make_unique<SynthAudioProcessor>();
        before->setCurrentProgram(juce::jmax(0, r330e::soundNamed("Basic Saw")));
        juce::MemoryBlock state;
        before->getStateInformation(state);
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        expect(xml != nullptr, "the state reads");
        if (xml == nullptr)
            return;
        // the new settings taken out, as a sound saved before 0.33.0 has none
        int removed = 0;
        std::function<void(juce::XmlElement&)> strip = [&](juce::XmlElement& e)
        {
            for (auto* child = e.getFirstChildElement(); child != nullptr;)
            {
                auto* next = child->getNextElement();
                const auto id = child->getStringAttribute("id");
                const auto field = id.fromLastOccurrenceOf(".", false, false);
                if ((id.contains(".lfo") || id.contains(".glfo")) && (field == "smooth" || field == "points" || field.startsWith("point") || field.startsWith("line")))
                {
                    e.removeChildElement(child, true);
                    ++removed;
                }
                else
                    strip(*child);
                child = next;
            }
        };
        strip(*xml);
        xml->setAttribute("formatVersion", 31); // 0.32.0's, which had no drawn shape
        expect(removed >= 68 * 4, "the drawn settings found in the state: " + juce::String(removed));
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
        auto after = std::make_unique<SynthAudioProcessor>();
        r330e::setPlain(*after, "pA.lfo1.points", 9.0f); // a drawn shape before: the old sound does not keep it
        r330e::setPlain(*after, "pA.lfo1.smooth", 0.5f);
        after->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        int differ = 0;
        juce::String first;
        for (auto* p : before->getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                if (auto* q = r330e::parameter(*after, ranged->getParameterID()); q != nullptr && std::abs(q->getValue() - ranged->getValue()) > 1.0e-6f)
                {
                    ++differ;
                    if (first.isEmpty())
                        first = ranged->getParameterID();
                }
        expectEquals(differ, 0, "every setting as before (first: " + first + ")");
        expectEquals(juce::roundToInt(r330e::plainOf(*after, "pA.lfo1.points")), 4, "the points at their default");
    }

    R330E_TEST_APART void envelopeScreen()
    {
        beginTest("Amp EG's big screen: a click on the card's picture opens it; a drag is one undo step and moves the knobs");
        auto o = r330e::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& rack = panel.board().rack();
        expect(r330e::click(panel, "card.A.AMPEG.picture").startsWith("Clicked"), "the picture clicked");
        auto& full = rack.unfolded();
        expect(full.isBig(), "the big screen");
        expectEquals(full.getWidth(), 1040, "1040 wide");
        auto* editor = dynamic_cast<r330e::pe::EnvelopeEditor*>(full.bigEditor());
        expect(editor != nullptr, "its picture edits");
        if (editor == nullptr)
            return;
        expect(editor->getBounds() == juce::Rectangle<int>(16, 50, 592, 250), "the picture 592 by 250 at 16, 50: " + editor->getBounds().toString());
        bool curveKnob = false;
        for (auto* k : full.knobs())
            curveKnob = curveKnob || (k->parameter() != nullptr && k->parameter()->getParameterID().endsWith("Curve"));
        expect(! curveKnob, "no Curve knob on the big screen");
        expect(editor->handlesShown(), "the handles always on a big screen");
        // the decay's point dragged right and down: Decay and Sustain move, one undo step
        const float decay = r330e::plainOf(synth, "pA.env1.decay"), sustain = r330e::plainOf(synth, "pA.env1.sustain");
        const auto hs = editor->handles();
        expect(r330e::click(panel, "card.A.AMPEG.opened.picture.point.decay", {}, "0.5 0.7").startsWith("Clicked"), "the decay's point dragged");
        const float decayNow = r330e::plainOf(synth, "pA.env1.decay"), sustainNow = r330e::plainOf(synth, "pA.env1.sustain");
        expect(decayNow != decay && sustainNow != sustain, "Decay " + juce::String(decayNow) + " ms, Sustain " + juce::String(sustainNow));
        // the place it was dragged to stands for the values set (the frame held through the drag)
        const auto box = editor->frame().box;
        expectWithinAbsoluteError(sustainNow, (box.getBottom() - 0.7f * 250.0f) / box.getHeight(), 0.02f, "Sustain from the height dragged to");
        synth.undo();
        expectWithinAbsoluteError(r330e::plainOf(synth, "pA.env1.decay"), decay, 0.01f, "Decay back on one undo");
        expectWithinAbsoluteError(r330e::plainOf(synth, "pA.env1.sustain"), sustain, 1.0e-4f, "Sustain back on the same undo");
        // a bend: the release's curve
        const float rel = r330e::plainOf(synth, "pA.env1.releaseCurve");
        (void) r330e::click(panel, "card.A.AMPEG.opened.picture.bend.release", 0.15);
        expect(r330e::plainOf(synth, "pA.env1.releaseCurve") != rel, "Rel Curve set by its bend");
        // Ctrl: ten times finer
        const float attack = r330e::plainOf(synth, "pA.env1.attack");
        const auto at = editor->handles().front().at;
        editor->dragHandle(0, at + juce::Point<float>(40.0f, 0.0f), true);
        const float fine = r330e::plainOf(synth, "pA.env1.attack") - attack;
        synth.undo();
        editor->dragHandle(0, at + juce::Point<float>(4.0f, 0.0f), false);
        const float coarse = r330e::plainOf(synth, "pA.env1.attack") - attack;
        expectWithinAbsoluteError(fine, coarse, std::abs(coarse) * 0.05f + 0.05f, "40 px with Ctrl as 4 without");
        juce::ignoreUnused(hs);
        expect(r330e::click(panel, "escape").startsWith("Clicked") || ! rack.bigScreenOpen(), "Escape");
        panel.frameNow();
        expect(! rack.bigScreenOpen(), "closed");
    }

    R330E_TEST_APART void filterHandle()
    {
        beginTest("The filter's handle on the card's picture and the big screen: sideways Cutoff, up and down Resonance");
        auto o = r330e::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.p1.type")))
            t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf("Ladder"))));
        panel.frameNow();
        auto* part = panel.board().map().find("card.A.P1.picture");
        auto* handle = dynamic_cast<r330e::pe::FilterEditor*>(part);
        expect(handle != nullptr, "the card's picture has a handle");
        if (handle == nullptr)
            return;
        expect(! handle->handlesShown(), "hidden at rest");
        handle->setHover(true, handle->picture().getCentre());
        expect(handle->handlesShown(), "shown with the pointer on the picture");
        handle->setHover(false);
        // the settings it moves: the card's Cutoff and Resonance
        const juce::String cutoff = handle->cutoffSetting(), resonance = handle->resonanceSetting();
        expect(cutoff.startsWith("pA.p1.") && resonance.startsWith("pA.p1."), cutoff + ", " + resonance);
        if (auto* p = r330e::parameter(synth, cutoff))
            p->setValueNotifyingHost(0.5f);
        if (auto* p = r330e::parameter(synth, resonance))
            p->setValueNotifyingHost(0.3f);
        panel.frameNow();
        (void) handle->readValues();
        auto* c = r330e::parameter(synth, cutoff);
        auto* res = r330e::parameter(synth, resonance);
        expect(c != nullptr && res != nullptr, "Cutoff " + cutoff + ", Resonance " + resonance);
        if (c == nullptr || res == nullptr)
            return;
        const float cutBefore = c->getValue(), resBefore = res->getValue();
        const auto h = handle->handles().front().at;
        handle->dragHandle(0, h + juce::Point<float>(20.0f, -10.0f));
        expect(c->getValue() > cutBefore, "right: a higher Cutoff");
        expect(res->getValue() > resBefore, "up: more Resonance");
        expectWithinAbsoluteError(c->getValue(), r330e::pe::cutoffPlaceAt(h.x + 20.0f, handle->boxTransform()), 1.0e-4f, "Cutoff where the handle went");
        synth.undo();
        expectWithinAbsoluteError(c->getValue(), cutBefore, 1.0e-6f, "Cutoff back on one undo");
        expectWithinAbsoluteError(res->getValue(), resBefore, 1.0e-6f, "Resonance back on the same undo");
        // the big screen: no Cutoff and Resonance knobs, the handle on the rulers
        expect(r330e::openFullView(panel, "card.A.P1"), "the full view open");
        auto& full = panel.board().rack().unfolded();
        expect(full.isBig(), "a big screen");
        bool cutKnob = false;
        for (auto* k : full.knobs())
            cutKnob = cutKnob || (k->parameter() != nullptr && (k->parameter()->getParameterID() == cutoff || k->parameter()->getParameterID() == resonance));
        expect(! cutKnob, "Cutoff and Resonance leave it");
        auto* big = dynamic_cast<r330e::pe::FilterEditor*>(full.bigEditor());
        expect(big != nullptr && big->handlesShown(), "its handle always shown");
        if (big != nullptr)
        {
            expect(r330e::click(panel, "card.A.P1.opened.picture.handle", {}, "0.5 0.4").startsWith("Clicked"), "dragged by the MCP");
            expectWithinAbsoluteError(c->getValue(), r330e::pe::cutoffPlaceAt(big->atShare(0.5f, 0.4f).x, big->boxTransform()), 1.0e-4f, "Cutoff where it went");
        }
        // EQ and the step modulator are not part of this: no handle on another type
        if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.p1.type")); t != nullptr && t->choices.contains("Formant"))
        {
            (void) r330e::click(panel, "escape");
            t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf("Formant"))));
            panel.frameNow();
            expect(dynamic_cast<r330e::pe::FilterEditor*>(panel.board().map().find("card.A.P1.picture")) == nullptr, "no handle on a Formant");
        }
    }

    R330E_TEST_APART void lfoScreen()
    {
        beginTest("The LFO: Drawn, its editor, the card's picture edits at 8 px, one undo step a drag");
        auto o = r330e::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& rack = panel.board().rack();
        auto* shape = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.lfo1.shape"));
        expect(shape != nullptr && shape->choices.contains("Drawn"), "the Shape has Drawn");
        rack.chooseSource("lfo1");
        panel.frameNow();
        auto* card = dynamic_cast<r330e::pe::LfoEditor*>(panel.board().map().find("modrow.picture"));
        expect(card != nullptr, "the card's picture: modrow.picture");
        if (card == nullptr)
            return;
        expect(! card->editable(), "not Drawn: the picture only");
        expect(r330e::click(panel, "modrow.picture").startsWith("Clicked"), "a click");
        expect(rack.lfoScreen().isOpen(), "opens the editor");
        auto* big = rack.lfoScreen().editor();
        expect(big != nullptr, "its picture");
        if (big == nullptr)
            return;
        expect(big->getBounds() == juce::Rectangle<int>(16, 84, 592, 216), "592 by 216 at 16, 84: " + big->getBounds().toString());
        expectEquals(static_cast<int>(rack.lfoScreen().knobs().size()), 9, "Sync, Rate, Division, Phase, Smooth, Delay, Fade, Retrigger, One Shot");
        // a starting shape: one undo step, the Shape Drawn
        expect(r330e::click(panel, "lfo.shape.Square").startsWith("Clicked"), "Square");
        expectEquals(shape->getCurrentChoiceName(), juce::String("Drawn"), "Drawn");
        expectEquals(big->drawn().points(), 3, "Square's points");
        synth.undo();
        expect(shape->getCurrentChoiceName() != "Drawn", "the starting shape one undo step");
        (void) r330e::click(panel, "lfo.shape.Triangle");
        // the grid typed
        (void) r330e::click(panel, "lfo.grid", 4.0);
        expectEquals(rack.lfoGrid(0, "lfo1"), 4, "the grid 4");
        (void) r330e::click(panel, "lfo.grid", 40.0);
        expectEquals(rack.lfoGrid(0, "lfo1"), 16, "16 at most");
        // a double-click adds a point, another on it removes it
        const auto b = big->box();
        big->doubleClickAt({ b.getX() + 0.5f * b.getWidth(), b.getCentreY() });
        expectEquals(big->drawn().points(), 5, "added");
        const auto added = r330e::pe::lfoPointAt(big->drawn().x[2], big->drawn().level[2], b);
        big->doubleClickAt(added);
        expectEquals(big->drawn().points(), 4, "removed");
        // a drag: one undo step
        const float level = r330e::plainOf(synth, "pA.lfo1.point2Level");
        expect(r330e::click(panel, "lfo.picture.point.2", {}, "0.25 0.1").startsWith("Clicked"), "point 2 moved");
        expectWithinAbsoluteError(r330e::plainOf(synth, "pA.lfo1.point2Level"), 0.1f, 1.0e-3f, "its level");
        synth.undo();
        expectWithinAbsoluteError(r330e::plainOf(synth, "pA.lfo1.point2Level"), level, 1.0e-4f, "back on one undo");
        expect(big->typePoint(1, "30 %") && std::abs(r330e::plainOf(synth, "pA.lfo1.point2Level") - 0.3f) < 1.0e-4f, "a level typed");
        expect(big->deletePoint(1) && big->drawn().points() == 3, "Delete");
        // Shift's steps
        expect(r330e::click(panel, "lfo.picture.step", {}, "0.6 0.9").startsWith("Clicked"), "a step");
        (void) r330e::click(panel, "lfo.shape.Triangle"); // 4 points again, far apart on the card
        expect(r330e::click(panel, "escape").startsWith("Clicked"), "Escape");
        panel.frameNow();
        expect(! rack.lfoScreen().isOpen(), "closed");
        // the card's picture edits a few points, not 16 steps
        card = dynamic_cast<r330e::pe::LfoEditor*>(panel.board().map().find("modrow.picture"));
        if (card == nullptr)
            return;
        (void) card->readValues();
        expect(card->editable(), "a few points: edited on the card (" + card->says() + ")");
        big = nullptr;
        rack.openLfoScreen("lfo1", 0);
        panel.frameNow();
        (void) r330e::click(panel, "lfo.shape.Randomsteps");
        (void) r330e::click(panel, "escape");
        (void) card->readValues();
        expect(! card->editable(), "16 steps: the picture only, a click opens the editor");
    }
};

static Release0330EditTests release0330EditTests;

class Snapshots0330EditTests final : public juce::UnitTest
{
public:
    Snapshots0330EditTests() : juce::UnitTest("PanelSnapshot (0.33.0): editing on the picture", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            envelope(look);
            filter(look);
            lfo(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R330E_TEST_APART void envelope(int look)
    {
        beginTest("panel-0330-edit-envelope, -envelope-big (2x)" + lookWords(look));
        auto o = r330e::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        r330e::setPlain(*o->synth, "pA.env1.attack", 120.0f);
        r330e::setPlain(*o->synth, "pA.env1.decay", 300.0f);
        r330e::setPlain(*o->synth, "pA.env1.sustain", 0.55f);
        r330e::setPlain(*o->synth, "pA.env1.release", 900.0f);
        r330e::setPlain(*o->synth, "pA.env1.releaseCurve", -0.6f);
        (void) r330e::click(panel, "card.A.AMPEG.picture");
        auto& full = panel.board().rack().unfolded();
        r330e::savePicture(*this, r330e::shot(panel), "envelope", look);
        if (auto* editor = full.bigEditor())
        {
            // dragging the release's bend: its read-out and its knob outlined (none: the Curve knobs left)
            const auto hs = editor->handles();
            editor->setHover(true, hs.front().at);
            r330e::savePicture(*this, r330e::shot(panel, r330e::onBoard(panel.board(), full).expanded(14), 2.0f), "envelope-big", look);
        }
    }

    R330E_TEST_APART void filter(int look)
    {
        beginTest("panel-0330-edit-filter-card (2x), -filter-big (2x)" + lookWords(look));
        auto o = r330e::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(o->synth->getValueTreeState().getParameter("pA.p1.type")))
            t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf("Ladder"))));
        panel.frameNow();
        if (auto* handle = dynamic_cast<r330e::pe::FilterEditor*>(panel.board().map().find("card.A.P1.picture")))
        {
            if (auto* p = r330e::parameter(*o->synth, handle->cutoffSetting()))
                p->setValueNotifyingHost(0.55f);
            if (auto* p = r330e::parameter(*o->synth, handle->resonanceSetting()))
                p->setValueNotifyingHost(0.45f);
            panel.frameNow();
            (void) handle->readValues();
            handle->setHover(true, handle->picture().getCentre());
            const auto cardArea = r330e::onBoard(panel.board(), *panel.board().map().find("card.A.P1"));
            r330e::savePicture(*this, r330e::shot(panel, cardArea.expanded(8), 2.0f), "filter-card", look);
            handle->setHover(false);
        }
        if (r330e::openFullView(panel, "card.A.P1"))
            r330e::savePicture(*this, r330e::shot(panel, r330e::onBoard(panel.board(), panel.board().rack().unfolded()).expanded(14), 2.0f), "filter-big", look);
    }

    R330E_TEST_APART void lfo(int look)
    {
        beginTest("panel-0330-edit-lfo-card (2x), -lfo-big (2x), -lfo (the panel)" + lookWords(look));
        auto o = r330e::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        rack.chooseSource("lfo1");
        panel.frameNow();
        rack.openLfoScreen("lfo1", 0);
        panel.frameNow();
        (void) r330e::click(panel, "lfo.shape.Sine");
        (void) r330e::click(panel, "lfo.picture.add", {}, "0.6 0.85");
        r330e::setPlain(*o->synth, "pA.lfo1.smooth", 0.1f);
        panel.frameNow();
        r330e::savePicture(*this, r330e::shot(panel), "lfo", look);
        r330e::savePicture(*this, r330e::shot(panel, r330e::onBoard(panel.board(), rack.lfoScreen()).expanded(14), 2.0f), "lfo-big", look);
        (void) r330e::click(panel, "lfo.shape.Triangle"); // the card's picture edits four points
        (void) r330e::click(panel, "escape");
        if (auto* card = dynamic_cast<r330e::pe::LfoEditor*>(panel.board().map().find("modrow.picture")))
        {
            (void) card->readValues();
            card->setHover(true, card->picture().getCentre());
            r330e::savePicture(*this, r330e::shot(panel, r330e::onBoard(panel.board(), *card).expanded(40), 3.0f), "lfo-card", look);
        }
    }
};

static Snapshots0330EditTests snapshots0330EditTests;
