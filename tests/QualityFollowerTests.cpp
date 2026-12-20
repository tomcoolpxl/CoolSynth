// 0.27.0 (D624, D626): the Quality setting in Preferences, Standard and High, the computer's and no host parameter; each
// layer's envelope follower, its eight settings at the very end of the host's list, its tile with the envelopes, its card
// with Input, Attack, Release and Gain, a source in the Matrix after the rest; and the Audio Unit's parameter numbers,
// JUCE's hashes of the parameter IDs, all different. Pictures panel-0270-*.png beside the test program. The engine's
// own tests (V3QualityFollowerTests) hear what they do. Processors and editors on the heap, each check in a member
// function of its own (MSVC Debug frames). No test writes the computer's settings: the processor writes them only for a
// host or the app.

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define QF_TEST_APART __declspec(noinline)
#else
 #define QF_TEST_APART
#endif

namespace
{
namespace qf
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    void setText(SynthAudioProcessor& synth, const juce::String& id, const juce::String& text)
    {
        if (auto* p = parameterOf(synth, id))
            p->setValueNotifyingHost(p->getValueForText(text));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1000.0f;
    }

    juce::String hostName(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->getName(100) : juce::String();
    }

    /** A processor at 48 kHz and 256 samples on a sound, its load time ignored. */
    std::unique_ptr<SynthAudioProcessor> prepared(const juce::String& sound, bool high = false)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setHighQuality(high);
        synth->setPlayConfigDetails(0, 2, kRate, kBlock);
        synth->prepareToPlay(kRate, kBlock);
        synth->ignoreLoadForTesting(true);
        synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        return synth;
    }

    /** Left channel: a note held `held` seconds from the second block, then `tail` seconds after it. */
    std::vector<float> play(SynthAudioProcessor& synth, int note, double held, double tail)
    {
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(2, kBlock);
        juce::MidiBuffer midi;
        const int heldBlocks = static_cast<int>(held * kRate / kBlock), tailBlocks = static_cast<int>(tail * kRate / kBlock);
        for (int b = 0; b < 1 + heldBlocks + tailBlocks; ++b)
        {
            midi.clear();
            if (b == 1)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
            if (b == 1 + heldBlocks)
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            buffer.clear();
            synth.processBlock(buffer, midi);
            for (int i = 0; i < kBlock; ++i)
                out.push_back(buffer.getSample(0, i));
        }
        return out;
    }

    double rmsDb(const std::vector<float>& x, std::size_t from, std::size_t to)
    {
        double sum = 0.0;
        for (std::size_t i = from; i < to; ++i)
            sum += static_cast<double>(x[i]) * x[i];
        return 10.0 * std::log10(sum / static_cast<double>(std::max<std::size_t>(1, to - from)) + 1.0e-20);
    }

    /** The share (dB) of a stretch's energy farther than 30 Hz from every harmonic of f0, 40 Hz to 20 kHz in 5 Hz steps,
        Hann window: what folded down, and any of the sound's own that is not a harmonic (alike at both steps). */
    double foldedDb(const std::vector<float>& x, std::size_t from, int length, double f0)
    {
        double folded = 0.0, total = 0.0;
        for (double hz = 40.0; hz < 20000.0; hz += 5.0)
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < length; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos(2.0 * juce::MathConstants<double>::pi * i / (length - 1));
                const double v = w * x[from + static_cast<std::size_t>(i)];
                re += v * std::cos(2.0 * juce::MathConstants<double>::pi * hz * i / kRate);
                im -= v * std::sin(2.0 * juce::MathConstants<double>::pi * hz * i / kRate);
            }
            const double e = re * re + im * im;
            total += e;
            if (std::abs(hz - std::round(hz / f0) * f0) > 30.0)
                folded += e;
        }
        return 10.0 * std::log10(folded / std::max(total, 1.0e-30));
    }

    /** Clicks, as the click detector's rule (D171): 1 ms windows whose roughness (the largest second difference) is
        over six times the median of the sounding windows'. */
    int clicks(const std::vector<float>& x)
    {
        constexpr std::size_t window = 48;
        std::vector<float> rough;
        for (std::size_t w = 2; w + window <= x.size(); w += window)
        {
            float r = 0.0f;
            for (std::size_t i = w; i < w + window; ++i)
                r = std::max(r, std::abs(x[i] - 2.0f * x[i - 1] + x[i - 2]));
            rough.push_back(r);
        }
        std::vector<float> sounding;
        for (const float r : rough)
            if (r > 1.0e-5f)
                sounding.push_back(r);
        if (sounding.empty())
            return 0;
        auto sorted = sounding;
        std::nth_element(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2), sorted.end());
        const float median = sorted[sorted.size() / 2];
        int n = 0;
        for (const float r : rough)
            n += r > 6.0f * median ? 1 : 0;
        return n;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the Editor view shown on layer A. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Supersaw")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->rememberHighQuality = [](bool) {}; // nothing to this computer's settings
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = true;
        o->synth->getViewState().playOpen = false;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0270-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::String lineOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(not in the map)";
    }
}
}

class QualityFollowerTests final : public juce::UnitTest
{
public:
    QualityFollowerTests() : juce::UnitTest("0.27.0: Quality and the envelope follower", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        hostList();
        auParameterNumbers();
        savedAndOld();
        qualityApplied();
        highSounds();
        followerOnThePanel();
    }

private:
    QF_TEST_APART void hostList()
    {
        beginTest("the follower's eight settings at the end of the host's list, before 0.28.0's six End, with their names and defaults");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto& all = synth->getParameters();
        constexpr int after = 6; // 0.28.0's End of each source slot, after the followers (D630)
        juce::StringArray last;
        for (int i = all.size() - after - 8; i < all.size() - after; ++i)
            if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[i]))
                last.add(p->paramID);
        expectEquals(last.joinIntoString(" "), juce::String("pA.follow.input pA.follow.attack pA.follow.release pA.follow.gain "
                                                            "pB.follow.input pB.follow.attack pB.follow.release pB.follow.gain"));
        if (auto* before = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[all.size() - after - 9]))
            expectEquals(before->paramID, juce::String("pB.g3.files"), "after 0.26.0's last");
        expectEquals(qf::hostName(*synth, "pA.follow.input"), juce::String("A Follower Input"));
        expectEquals(qf::hostName(*synth, "pB.follow.release"), juce::String("B Follower Release"));
        expectEquals(qf::parameterOf(*synth, "pA.follow.input")->getCurrentValueAsText(), juce::String("This layer"));
        expectWithinAbsoluteError(qf::plainOf(*synth, "pA.follow.attack"), 10.0f, 0.01f, "Attack 10 ms");
        expectWithinAbsoluteError(qf::plainOf(*synth, "pA.follow.release"), 200.0f, 0.1f, "Release 200 ms");
        expectWithinAbsoluteError(qf::plainOf(*synth, "pA.follow.gain"), 0.0f, 0.001f, "Gain 0 dB");
        qf::setText(*synth, "pA.follow.attack", "0.1 ms"); // a bare number is seconds, as every time setting reads it
        expectWithinAbsoluteError(qf::plainOf(*synth, "pA.follow.attack"), 0.1f, 0.001f, "Attack down to 0.1 ms");
        qf::setText(*synth, "pA.follow.release", "5 s");
        expectWithinAbsoluteError(qf::plainOf(*synth, "pA.follow.release"), 5000.0f, 5.0f, "Release up to 5 s");
        qf::setText(*synth, "pA.follow.gain", "-24");
        expectWithinAbsoluteError(qf::plainOf(*synth, "pA.follow.gain"), -24.0f, 0.01f);
        qf::setText(*synth, "pA.follow.gain", "24");
        expectEquals(qf::parameterOf(*synth, "pA.follow.gain")->getCurrentValueAsText(), juce::String("+24.0 dB"));
        // the source in the Matrix's lists, at the end
        const auto& names = coolsynth::parameters::v3::modSourceNames();
        expectEquals(names[names.size() - 1], juce::String("Env Follower"), "the last source");
        if (auto* src = dynamic_cast<juce::AudioParameterChoice*>(qf::parameterOf(*synth, "pA.m1.src")))
            expectEquals(src->choices[src->choices.size() - 1], juce::String("Env Follower"), "a matrix row's Source");
        // no Quality among them: it is the computer's
        for (auto* p : all)
            expect(! p->getName(100).containsIgnoreCase("Quality"), "no host parameter for Quality");
    }

    QF_TEST_APART void auParameterNumbers()
    {
        // JUCE's Audio Unit wrapper numbers each parameter by its ID's juce::String::hashCode(), its top bit cleared
        // (juce_audio_plugin_client_AU_1.mm, generateAUParameterID, JUCE_USE_STUDIO_ONE_COMPATIBLE_PARAMETERS on); two IDs
        // with one number would make two parameters one in a Mac host
        beginTest("no two host parameter IDs give the Audio Unit the same parameter number");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::map<juce::uint32, juce::String> numbers;
        int clashes = 0;
        for (auto* p : synth->getParameters())
        {
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p);
            expect(withId != nullptr, "every parameter has an ID");
            if (withId == nullptr)
                continue;
            const auto number = static_cast<juce::uint32>(withId->paramID.hashCode()) & 0x7fffffffu;
            if (const auto found = numbers.find(number); found != numbers.end())
            {
                ++clashes;
                logMessage("AU number clash: " + found->second + " and " + withId->paramID);
            }
            else
                numbers.emplace(number, withId->paramID);
        }
        logMessage(juce::String(static_cast<int>(numbers.size())) + " parameters, " + juce::String(clashes) + " clashes");
        expectEquals(clashes, 0, "every Audio Unit parameter number its own");
    }

    QF_TEST_APART void savedAndOld()
    {
        beginTest("saved and loaded; a state from before 0.27.0 loads the follower at its defaults");
        auto source = std::make_unique<SynthAudioProcessor>();
        qf::setText(*source, "pB.follow.input", "Other layer");
        qf::setText(*source, "pB.follow.attack", "2 ms");
        qf::setText(*source, "pB.follow.gain", "12");
        juce::MemoryBlock block;
        source->getStateInformation(block);
        auto opened = std::make_unique<SynthAudioProcessor>();
        opened->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        expectEquals(qf::parameterOf(*opened, "pB.follow.input")->getCurrentValueAsText(), juce::String("Other layer"));
        expectWithinAbsoluteError(qf::plainOf(*opened, "pB.follow.attack"), 2.0f, 0.01f);
        expectWithinAbsoluteError(qf::plainOf(*opened, "pB.follow.gain"), 12.0f, 0.01f);

        // the same state as 0.26.0 wrote it: version 27, no follower
        auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        expectEquals(root->getIntAttribute("formatVersion"), 29, "this version's (0.28.0's since D630)");
        root->setAttribute("formatVersion", 27);
        if (auto* parameters = root->getChildByName(source->getParameterStateTypeName()))
        {
            std::vector<juce::XmlElement*> gone;
            for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                if (child->getStringAttribute("id").contains(".follow."))
                    gone.push_back(child);
            expectEquals(static_cast<int>(gone.size()), 8, "its eight");
            for (auto* g : gone)
                parameters->removeChildElement(g, true);
        }
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*root, old);
        auto older = std::make_unique<SynthAudioProcessor>();
        qf::setText(*older, "pB.follow.gain", "-6"); // changed first: the load must set it back
        older->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expect(older->takeStateNotice().isEmpty(), "no notice");
        expectEquals(qf::parameterOf(*older, "pB.follow.input")->getCurrentValueAsText(), juce::String("This layer"));
        expectWithinAbsoluteError(qf::plainOf(*older, "pB.follow.gain"), 0.0f, 0.001f, "Gain at its default");
    }

    QF_TEST_APART void qualityApplied()
    {
        beginTest("Quality High prepares the engine again at once, with its own latency; Standard plays as before, bit for bit");
        auto fresh = qf::prepared("Basic Saw");
        auto changed = qf::prepared("Basic Saw");
        const int standardLatency = changed->getLatencySamples();
        changed->setHighQuality(true);
        expect(changed->engineForTesting().highQualityPrepared(), "prepared at High");
        const int highLatency = changed->getLatencySamples();
        logMessage("latency at 48 kHz: Standard " + juce::String(standardLatency) + ", High " + juce::String(highLatency) + " samples");
        expect(highLatency > 0, "a latency reported");
        auto highOne = qf::prepared("Basic Saw", true); // played on its own: a played processor's free-running parts move on
        const auto high = qf::play(*highOne, 69, 0.3, 0.1);
        expect(qf::rmsDb(high, static_cast<std::size_t>(qf::kBlock * 4), static_cast<std::size_t>(qf::kBlock * 50)) > -40.0, "it plays at High");
        changed->setHighQuality(false);
        expect(! changed->engineForTesting().highQualityPrepared(), "back at Standard");
        expectEquals(changed->getLatencySamples(), standardLatency, "Standard's latency again");
        const auto a = qf::play(*fresh, 57, 0.4, 0.2);
        const auto b = qf::play(*changed, 57, 0.4, 0.2);
        int differ = 0;
        for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
            differ += a[i] != b[i] ? 1 : 0;
        expectEquals(differ, 0, "after High and back, Standard plays bit for bit as a processor that never left it");
        expect(! changed->highQuality(), "the choice read back");
    }

    QF_TEST_APART void highSounds()
    {
        // a saw, a driven filter, FM, a sync lead and a Drive effect, high up where folding is heard: High within 0.5 dB
        // of Standard, no click Standard has not, less energy away from the harmonics
        struct Case
        {
            const char* label;
            const char* sound;
            std::vector<std::pair<const char*, const char*>> settings;
            bool lessFolded = true; // FM holds its index under folding at Standard already, and the sync lead's detuned
                                    // voices are off the harmonics at either: for those two, no more than Standard
        };
        const std::vector<Case> cases {
            { "a saw", "Basic Saw", {} },
            { "a driven filter", "Basic Saw", { { "pA.p1.type", "Ladder" }, { "pA.p1.p3", "24 dB" } } }, // the Ladder's Drive, all the way
            { "FM", "Basic FM", {}, false },
            { "a sync lead", "Sync Lead", {}, false },
            { "a Drive effect", "Basic Saw", { { "pA.i1.type", "Drive" }, { "pA.i1.p1", "100 %" }, { "pA.i1.p2", "100 %" } } },
        };
        for (const auto& c : cases)
        {
            beginTest(juce::String("Quality High: ") + c.label);
            std::vector<float> renders[2];
            for (const bool high : { false, true })
            {
                auto synth = qf::prepared(c.sound, high);
                for (const auto& [id, text] : c.settings)
                    qf::setText(*synth, id, text);
                renders[high ? 1 : 0] = qf::play(*synth, 93, 1.0, 0.3); // A6, 1760 Hz
            }
            const std::size_t from = 24000, to = 48000;
            const double levelS = qf::rmsDb(renders[0], from, to), levelH = qf::rmsDb(renders[1], from, to);
            const double foldS = qf::foldedDb(renders[0], from, 8192, 1760.0), foldH = qf::foldedDb(renders[1], from, 8192, 1760.0);
            const int clicksS = qf::clicks(renders[0]), clicksH = qf::clicks(renders[1]);
            logMessage(juce::String(c.label) + ": Standard " + juce::String(levelS, 2) + " dB, folded " + juce::String(foldS, 1) + " dB, "
                       + juce::String(clicksS) + " clicks; High " + juce::String(levelH, 2) + " dB, folded " + juce::String(foldH, 1) + " dB, "
                       + juce::String(clicksH) + " clicks");
            expect(levelS > -50.0, "it plays");
            expectWithinAbsoluteError(levelH, levelS, 0.5, "within 0.5 dB of Standard");
            expect(clicksH <= clicksS, "no click Standard has not");
            if (c.lessFolded)
                expectLessThan(foldH, foldS - 0.5, "less folded down at High");
            else
                expectLessOrEqual(foldH, foldS + 0.2, "no more folded down at High");
        }
    }

    QF_TEST_APART void followerOnThePanel()
    {
        beginTest("the Env follower's tile with the envelopes, its card's four settings, the MCP's names, the Matrix");
        auto o = qf::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& map = panel.board().map();
        auto& rack = panel.board().rack();
        const auto* source = coolsynth::panel::sources::find("follower");
        expect(source != nullptr && coolsynth::panel::sources::lettered(*source) == "Env follower", "lettered Env follower");
        expect(coolsynth::panel::sources::groups().front().keys.contains("follower"), "listed under Envelopes");
        expect(rack.strip().addable().contains("Env follower"), "+ Add modulator offers it: " + rack.strip().addable().joinIntoString(", "));
        rack.strip().addSource("follower");
        panel.frameNow();
        auto& row = rack.modulatorRow();
        expect(row.source() != nullptr && row.source()->key == "follower", "its card");
        expect(map.find("source.follower") != nullptr, "its tile named source.follower");
        const auto boundTo = [&](const juce::String& nameText) -> juce::String
        {
            auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(nameText));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        expectEquals(boundTo("modrow.input"), juce::String("pA.follow.input"));
        expectEquals(boundTo("modrow.attack"), juce::String("pA.follow.attack"));
        expectEquals(boundTo("modrow.release"), juce::String("pA.follow.release"));
        expectEquals(boundTo("modrow.gain"), juce::String("pA.follow.gain"));
        expectEquals(static_cast<int>(row.knobs().size()), 4, "four settings");
        const auto screen = panel.describeForMcp();
        for (const char* name : { "source.follower", "modrow.input", "modrow.attack", "modrow.release", "modrow.gain" })
            expect(screen.contains("  " + juce::String(name) + ": "), juce::String("read_screen lists ") + name);
        expectEquals(row.sentence(), juce::String("Follows a layer's loudness."), "the card's sentence");
        // set through the MCP's click with a value, as one drag of a player's knob
        expect(panel.clickForMcp("modrow.gain", 0.75).startsWith("Clicked"), "Gain by name");
        expectWithinAbsoluteError(qf::plainOf(*o->synth, "pA.follow.gain"), 12.0f, 0.05f, "Gain set by name: " + qf::lineOf(panel, "modrow.gain"));
        expect(panel.clickForMcp("modrow.input", 1.0).startsWith("Clicked"), "Input by name");
        expectEquals(qf::parameterOf(*o->synth, "pA.follow.input")->getCurrentValueAsText(), juce::String("Other layer"), "Input set by name");
        // routed: its tile used
        const int index = static_cast<int>(source - coolsynth::panel::sources::all().data());
        expect(! rack.strip().used(index), "moves nothing yet");
        const int added = o->synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::follower), "pA.g1.p1", 0.4f);
        expect(added >= 0, "a free matrix row");
        panel.frameNow();
        expect(rack.strip().used(index), "used once it moves VA's Shape");
    }
};

static QualityFollowerTests qualityFollowerTests;

class QualityFollowerSnapshotTests final : public juce::UnitTest
{
public:
    QualityFollowerSnapshotTests() : juce::UnitTest("PanelSnapshot (0.27.0): the Env follower", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    QF_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("panel-0270-follower, -follower-routed") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = qf::open(look);
        if (o->panel == nullptr)
            return;
        auto& rack = o->panel->board().rack();
        rack.strip().addSource("follower");
        qf::savePicture(*this, *o->panel, "follower", look);
        (void) o->synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::follower), "pA.g1.p1", 0.4f);
        qf::setText(*o->synth, "pA.follow.input", "Other layer");
        qf::setText(*o->synth, "pA.follow.gain", "24");
        qf::savePicture(*this, *o->panel, "follower-routed", look);
    }
};

static QualityFollowerSnapshotTests qualityFollowerSnapshotTests;
