// The names a DAW shows (0.9.6, K16, docs/design/interface-packages/WP21-confusion-and-leftovers-proposals.md Part 1,
// option A as the user picked it): the place, then the setting. Only the names change: the first group holds every
// parameter's ID, order and range, and the host's program list, against the list written by the 0.9.5 code
// (tests/data/host-parameters-0.9.5.txt; COOLSYNTH_WRITE_HOST_LIST=<file> writes it again). Group "Plugin"; one
// UnitTest class each, the processors and editors on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "KnownState.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

namespace
{
    namespace pv3 = coolsynth::parameters::v3;

    juce::String number(double v) { return juce::String(v, 6); }

    /** One line per parameter: its place in the host's list, ID, version hint, kind, steps, default and range (the
        range's ends, step, skew and five points of its mapping), category and automatable; then the host's programs. */
    juce::StringArray hostList(SynthAudioProcessor& synth)
    {
        juce::StringArray lines;
        const auto& all = synth.getParameters();
        for (int i = 0; i < all.size(); ++i)
        {
            auto* p = all[i];
            juce::String line = juce::String(i);
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p);
            line << "|" << (withId != nullptr ? withId->paramID + "|" + juce::String(withId->getVersionHint()) : juce::String("?|?"));
            juce::String kind = "other";
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p))
                kind = "choice " + juce::String(choice->choices.size());
            else if (dynamic_cast<juce::AudioParameterInt*>(p) != nullptr)
                kind = "int";
            else if (dynamic_cast<juce::AudioParameterBool*>(p) != nullptr)
                kind = "bool";
            else if (dynamic_cast<juce::AudioParameterFloat*>(p) != nullptr)
                kind = "float";
            line << "|" << kind << "|" << p->getNumSteps() << "|" << (p->isDiscrete() ? 1 : 0) << (p->isBoolean() ? 1 : 0)
                 // a knob's own start: since 0.10.4 a pin's or a default's lane answers its setting's (MacroParameter)
                 << "|" << number(dynamic_cast<pv3::MacroParameter*>(p) != nullptr ? static_cast<pv3::MacroParameter*>(p)->ownDefaultValue() : p->getDefaultValue())
                 << "|" << static_cast<int>(p->getCategory()) << (p->isAutomatable() ? 1 : 0);
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
            {
                const auto& r = ranged->getNormalisableRange();
                line << "|" << number(r.start) << " " << number(r.end) << " " << number(r.interval) << " " << number(r.skew)
                     << (r.symmetricSkew ? " s" : "");
                for (const float at : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                    line << " " << number(ranged->convertFrom0to1(at));
            }
            lines.add(line);
        }
        lines.add("programs|" + juce::String(synth.getNumPrograms()));
        for (int i = 0; i < synth.getNumPrograms(); ++i)
            lines.add("program|" + juce::String(i) + "|" + synth.getProgramName(i));
        return lines;
    }

    juce::File listFile()
    {
        return juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/host-parameters-0.9.5.txt");
    }

    struct SlotPlace
    {
        juce::String prefix; // "pA.p2", "f1"
        juce::String place;  // "A Filter 2", "Master Effect 1" (0.30.0, the panel's words)
    };

    std::vector<SlotPlace> everySlot()
    {
        std::vector<SlotPlace> out;
        for (const auto* layer : { "A", "B" })
        {
            const juce::String p = juce::String("p") + layer + ".";
            for (int i = 1; i <= pv3::partGeneratorSlots; ++i)
                out.push_back({ p + "g" + juce::String(i), juce::String(layer) + " Source " + juce::String(i) });
            for (int i = 1; i <= pv3::partProcessorSlots; ++i)
                out.push_back({ p + "p" + juce::String(i), juce::String(layer) + " Filter " + juce::String(i) });
            for (int i = 1; i <= pv3::partInsertSlots; ++i)
                out.push_back({ p + "i" + juce::String(i), juce::String(layer) + " Effect " + juce::String(i) });
        }
        for (int i = 1; i <= pv3::masterEffectSlots; ++i)
            out.push_back({ "f" + juce::String(i), "Master Effect " + juce::String(i) });
        return out;
    }

    /** True when the name holds a slot code as a word of its own: "G1" to "G3", "P1" to "P3", "I1" to "I6", "F1" to "F6". */
    bool holdsSlotCode(const juce::String& name)
    {
        for (const auto& word : juce::StringArray::fromTokens(name, " ", ""))
            if (word.length() == 2 && juce::CharacterFunctions::isDigit(word[1]))
            {
                const int n = word.getTrailingIntValue();
                if (((word[0] == 'G' || word[0] == 'P') && n >= 1 && n <= 3) || ((word[0] == 'I' || word[0] == 'F') && n >= 1 && n <= 6))
                    return true;
            }
        return false;
    }

    /** True when the name holds one of the module words the panel left behind: "Global LFO", "GEnv", "Env 1 ", "Env 2 ",
        or " LFO 1" / " LFO 2" not after "Voice" or "Layer". */
    bool holdsOldModuleWord(const juce::String& name)
    {
        if (name.contains("Global LFO") || name.contains("GEnv") || (name + " ").contains("Env 1 ") || (name + " ").contains("Env 2 "))
            return true;
        for (const auto* lfo : { " LFO 1", " LFO 2" })
            for (int at = name.indexOf(lfo); at >= 0; at = name.indexOf(at + 1, lfo))
                if (! name.substring(0, at).endsWith("Voice") && ! name.substring(0, at).endsWith("Layer"))
                    return true;
        return false;
    }

    void setType(SynthAudioProcessor& synth, const juce::String& prefix, int type)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type")))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(type)));
    }

    int typeNamed(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& name)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type")))
            return choice->choices.indexOf(name);
        return -1;
    }

    juce::String hostName(SynthAudioProcessor& synth, const juce::String& id, int length = 128)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getName(length) : juce::String("(no " + id + ")");
    }
}

class HostListTests final : public juce::UnitTest
{
public:
    HostListTests() : juce::UnitTest("Host names (0.9.6): every ID, its order and range, and the programs as 0.9.5", "Plugin") {}

    void runTest() override
    {
        beginTest("The host's list against the one the 0.9.5 code wrote: IDs, order, ranges, defaults, programs");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto lines = hostList(*synth);
        if (const auto write = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WRITE_HOST_LIST", {}); write.isNotEmpty())
        {
            expect(juce::File(write).replaceWithText(lines.joinIntoString("\n") + "\n"), "written to " + write);
            logMessage(juce::String(lines.size()) + " lines written to " + write);
            return;
        }
        juce::StringArray kept;
        kept.addLines(listFile().loadFileAsString());
        kept.removeEmptyStrings();
        expect(kept.size() > 1000, "the 0.9.5 list is there: " + listFile().getFullPathName());
        expectEquals(lines.size(), kept.size(), "as many lines");
        int differences = 0;
        for (int i = 0; i < juce::jmin(lines.size(), kept.size()); ++i)
            if (lines[i] != kept[i] && ++differences <= 10)
                expectEquals(lines[i], kept[i], "line " + juce::String(i + 1));
        expectEquals(differences, 0, "lines that differ");
        logMessage(juce::String(synth->getParameters().size()) + " parameters and " + juce::String(synth->getNumPrograms()) + " programs, as 0.9.5");
    }
};

static HostListTests hostListTests;

class HostNamesTests final : public juce::UnitTest
{
public:
    HostNamesTests() : juce::UnitTest("Host names (0.9.6): the place, then the setting; none alike; the short name", "Plugin") {}

    void runTest() override
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& state = synth->getValueTreeState();

        beginTest("Option A's names in the panel's words (0.30.0): \"A Filter 2 Cutoff\", \"Master Effect 1 Size\", \"A Amp Env Attack\", \"A Filter 3 (unused 7)\"");
        setType(*synth, "pA.p2", typeNamed(*synth, "pA.p2", "Ladder"));
        expectEquals(hostName(*synth, "pA.p2.p1"), juce::String("A Filter 2 Cutoff"));
        expectEquals(hostName(*synth, "pA.p2.type"), juce::String("A Filter 2 Type"));
        setType(*synth, "f1", typeNamed(*synth, "f1", "Reverb"));
        expectEquals(hostName(*synth, "f1.p1").fromFirstOccurrenceOf("Master Effect 1 ", false, false), hostName(*synth, "f1.p1", 11),
                     "Master Effect 1's setting after its place");
        expect(hostName(*synth, "f1.p1").startsWith("Master Effect 1 "), hostName(*synth, "f1.p1"));
        bool size = false;
        for (int k = 1; k <= pv3::genericParameterCount; ++k)
            size = size || hostName(*synth, "f1.p" + juce::String(k)) == "Master Effect 1 Size";
        expect(size, "a Reverb in master effect 1 lists \"Master Effect 1 Size\"");
        // 0.34.0 (D664): the envelopes Amp Env, Filter Env, Env 3 and Layer Env (Amp EG, EG, Env 3, Layer env before)
        expectEquals(hostName(*synth, "pA.env1.attack"), juce::String("A Amp Env Attack"));
        expectEquals(hostName(*synth, "pB.env1.attack"), juce::String("B Amp Env Attack"));
        expectEquals(hostName(*synth, "pA.env2.attack"), juce::String("A Filter Env Attack"));
        expectEquals(hostName(*synth, "pA.env3.attack"), juce::String("A Env 3 Attack"), "Env 3 keeps its name");
        expectEquals(hostName(*synth, "pA.env1.attackCurve"), juce::String("A Amp Env Attack Curve"));
        expectEquals(hostName(*synth, "pA.lfo1.rate"), juce::String("A Voice LFO 1 Rate"));
        expectEquals(hostName(*synth, "pA.lfo2.fade"), juce::String("A Voice LFO 2 Fade"));
        expectEquals(hostName(*synth, "pA.glfo1.rate"), juce::String("A Layer LFO 1 Rate"));
        expectEquals(hostName(*synth, "pA.genv.attack"), juce::String("A Layer Env Attack"));
        expectEquals(hostName(*synth, "pA.step.division"), juce::String("A Step Seq Division"));
        expectEquals(hostName(*synth, "pA.step.s5"), juce::String("A Step 5"), "a step keeps its name");
        expectEquals(hostName(*synth, "pA.mod1.src"), juce::String("A Mod 1 Source"));
        expectEquals(hostName(*synth, "pA.mod1.dst"), juce::String("A Mod 1 Target"));
        expectEquals(hostName(*synth, "pA.mod1.via"), juce::String("A Mod 1 Scaled by"));
        expectEquals(hostName(*synth, "pB.fx1.dst"), juce::String("B FX Route 1 Target"));
        expectEquals(hostName(*synth, "pB.fx1.via"), juce::String("B FX Route 1 Scaled by"));
        expectEquals(hostName(*synth, "pA.env1.times"), juce::String("A Amp Env Times"));
        expectEquals(hostName(*synth, "pA.env2.times"), juce::String("A Filter Env Times"));
        expectEquals(hostName(*synth, "pA.genv.times"), juce::String("A Layer Env Times"));
        expectEquals(hostName(*synth, "pA.voice.env2ToP1"), juce::String("A Env Amount"));
        expectEquals(hostName(*synth, "pA.voice.velToP1"), juce::String("A Velocity to Cutoff"));
        expectEquals(hostName(*synth, "pA.voice.wheelToLfo1"), juce::String("A Voice LFO 1 Wheel"));
        // 0.34.0 (D664): the layer's own settings as the layer's, not the Matrix's voice targets "Amp Level, Pan, Pitch"
        expectEquals(hostName(*synth, "pA.mix.level"), juce::String("A Layer Volume"));
        expectEquals(hostName(*synth, "pA.mix.pan"), juce::String("A Layer Pan"));
        expectEquals(hostName(*synth, "pA.mix.transpose"), juce::String("A Layer Transpose"));
        expectEquals(hostName(*synth, "pA.mix.fine"), juce::String("A Layer Fine"));
        expectEquals(hostName(*synth, "volumeFx"), juce::String("FX Mix"));
        expectEquals(hostName(*synth, "volumeMaster"), juce::String("Volume"));
        expectEquals(hostName(*synth, "arpInternalTempoBpm"), juce::String("Tempo"));
        setType(*synth, "pA.p3", 0); // Off: no setting of its own
        expectEquals(hostName(*synth, "pA.p3.p7"), juce::String("A Filter 3 (unused 7)"));
        expectEquals(hostName(*synth, "pA.p3.p7", 8), juce::String("Unused 7"), "its short name: no slot code");
        expectEquals(hostName(*synth, "pA.g1.amount"), juce::String("A Source 1 Combine Amount"));
        setType(*synth, "pA.g2", typeNamed(*synth, "pA.g2", "Noise"));
        juce::StringArray noise;
        for (int k = 1; k <= pv3::genericParameterCount; ++k)
            noise.add(hostName(*synth, "pA.g2.p" + juce::String(k)));
        expect(noise.contains("A Source 2 Noise Type"), "Noise's own Type beside the slot's: " + noise.joinIntoString(", "));
        expectEquals(hostName(*synth, "pA.g2.type"), juce::String("A Source 2 Type"));
        expectEquals(hostName(*synth, "pA.g1.level"), juce::String("A Source 1 Level"));
        expectEquals(hostName(*synth, "pA.g1.on"), juce::String("A Source 1 On"), "D391's name, its place in the panel's words");
        expectEquals(hostName(*synth, "f3.on"), juce::String("Master Effect 3 On"));
        expectEquals(hostName(*synth, "pA.voice.glide"), juce::String("A Glide"), "as it was");
        {
            // the Ladder's "G3 To Cutoff" in the panel's word; the engine's name stays
            bool fm = false;
            for (int k = 1; k <= pv3::genericParameterCount; ++k)
                fm = fm || hostName(*synth, "pA.p2.p" + juce::String(k)) == "A Filter 2 Source 3 To Cutoff";
            expect(fm, "a Ladder in filter 2 lists \"A Filter 2 Source 3 To Cutoff\"");
        }
        // 0.19.0 (D582): the EG card's Target and the Wheel on Layer LFO 1, in the panel's words since 0.30.0
        expectEquals(hostName(*synth, "pA.voice.env2Target"), juce::String("A Filter Env Target")); // 0.34.0: the envelope's name
        expectEquals(hostName(*synth, "pB.voice.wheelToGlfo1"), juce::String("B Layer LFO 1 Wheel"));
        // 0.20.0 (D588): each layer's Accent, its threshold and Slide
        expectEquals(hostName(*synth, "pA.voice.accent"), juce::String("A Accent"));
        expectEquals(hostName(*synth, "pA.voice.accentThreshold"), juce::String("A Accent Threshold"));
        expectEquals(hostName(*synth, "pB.voice.slide"), juce::String("B Slide"));
        // 0.23.0: each step's accent; the EG Target's fourth stop and the Matrix's two destinations at the ends of their lists
        expectEquals(hostName(*synth, "pA.step.accent1"), juce::String("A Step 1 Accent"));
        expectEquals(hostName(*synth, "pB.step.accent16"), juce::String("B Step 16 Accent"));
        expectEquals(hostName(*synth, "soundOwnTempo"), juce::String("Own Tempo"), "the sound's own: no place");
        {
            const auto& all = synth->getParameters();
            auto* last = dynamic_cast<juce::AudioProcessorParameterWithID*>(all.getLast());
            expect(last != nullptr && last->paramID == "pB.g3.end", "0.28.0's B G3 End last in the host's list, after B Follower Gain");
            expectEquals(hostName(*synth, "pB.g3.files"), juce::String("B Source 3 Files"));
            expectEquals(hostName(*synth, "pA.follow.input"), juce::String("A Env Follower Input"));
            expectEquals(hostName(*synth, "pB.follow.gain"), juce::String("B Env Follower Gain"));
            expectEquals(hostName(*synth, "pA.g1.end"), juce::String("A Source 1 End"));
            expectEquals(hostName(*synth, "pB.g3.end"), juce::String("B Source 3 End"));
        }
        if (auto* target = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.voice.env2Target")))
            expectEquals(target->choices.joinIntoString("|"), juce::String("Cutoff|Pitch|Cutoff + Pitch")); // 0.31.0, the designer's point 8
        if (auto* destination = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.mod1.dst")))
            expectEquals(destination->choices.joinIntoString("|").fromLastOccurrenceOf("Filter 3 Param 12|", false, false),
                         juce::String("Voices Accent|Voices Slide|Source 1 End|Source 2 End|Source 3 End")); // 0.28.0's three after 0.23.0's two
        expectEquals(hostName(*synth, "pA.mod1.bypass"), juce::String("A Mod 1 Bypass"), "as it was");
        expectEquals(hostName(*synth, "chord.type"), juce::String("Chord"), "the sound's own chord: no place");
        // 0.29.0: one arp for the sound in the panel's words, a switch per layer; no layer has a chord of its own
        expect(state.getParameter("pA.chord.type") == nullptr, "no layer's chord");
        // 0.31.0: the switch "Arp On" (H) and one choice of the layers it plays for the two layer switches (D640)
        expect(state.getParameter("pA.arpLayer") == nullptr && state.getParameter("pB.arpLayer") == nullptr, "no layer's arp switch");
        const std::pair<const char*, const char*> arpNames[] { { "arpEnabled", "Arp On" }, { "arpLayers", "Arp Layers" }, { "arpRateDivision", "Arp Div" },
                                                               { "arpLatch", "Arp Hold" }, { "arpOctaveRange", "Arp Oct" }, { "arpRhythm", "Arp Euclid" },
                                                               { "arpOffset", "Arp Rotate" }, { "arpEuclideanSteps", "Arp Trigger Loop Length" }, // Rotate: 0.34.0
                                                               { "arpEuclideanPulses", "Arp Trigger Loop Triggers" }, { "arpNoteSteps", "Arp Note Loop Length" },
                                                               { "arpNotePulses", "Arp Note Loop Triggers" }, { "chord.on", "Chord On" } };
        for (const auto& [id, name] : arpNames)
            expectEquals(hostName(*synth, id), juce::String(name), id);

        beginTest("0.31.0: a switch's short name says whose switch it is, \"Arp On\", \"Filter 2 On\", never a word cut");
        {
            expectEquals(hostName(*synth, "pA.p2.on"), juce::String("A Filter 2 On"), "the whole name where it fits");
            expectEquals(hostName(*synth, "pA.p2.on", 12), juce::String("Filter 2 On"));
            expectEquals(hostName(*synth, "pA.p2.on", 8), juce::String("Flt 2 On"), "VST3's short title");
            expectEquals(hostName(*synth, "pB.g1.on", 8), juce::String("Src 1 On"));
            expectEquals(hostName(*synth, "pA.i3.on", 8), juce::String("FX 3 On"));
            expectEquals(hostName(*synth, "f3.on", 8), juce::String("MFX 3 On"));
            expectEquals(hostName(*synth, "f3.on", 16), juce::String("MFX 3 On"), "Master Effect 3 On is 18 long");
            expectEquals(hostName(*synth, "arpEnabled", 8), juce::String("Arp On"));
            expectEquals(hostName(*synth, "chord.on", 8), juce::String("Chord On"));
            expectEquals(hostName(*synth, "arpLatch", 8), juce::String("Arp Hold"));
            expectEquals(hostName(*synth, "arpStepOn12", 12), juce::String("Step 12 On"), "0.33.0: an arp step's switch");
            expectEquals(hostName(*synth, "arpStepOn12", 8), juce::String("S12 On"));
            expectEquals(hostName(*synth, "pA.g2.norm", 8), juce::String("Src 2"), "whole words only, never \"Normaliz\"");
            expectEquals(hostName(*synth, "pA.g2.norm", 18), juce::String("Source 2 Normalize"));
            int cut = 0;
            for (auto* p : synth->getParameters())
                if (auto* b = dynamic_cast<juce::AudioParameterBool*>(p))
                    for (const int room : { 8, 12, 16 })
                    {
                        const auto shortName = b->getName(room);
                        const auto whole = b->getName(1024);
                        const auto wholeWords = juce::StringArray::fromTokens(whole, " ", "");
                        bool wordsOfIt = shortName.isNotEmpty() && shortName.length() <= room;
                        for (const auto& word : juce::StringArray::fromTokens(shortName, " ", ""))
                            wordsOfIt = wordsOfIt && (wholeWords.contains(word) || juce::StringArray { "Src", "Flt", "FX", "MFX" }.contains(word)
                                                      || (whole.startsWith("Arp Step ") && word == "S" + wholeWords[2])); // 0.33.0: "S12 On"
                        if (! wordsOfIt && ++cut <= 10)
                            expect(false, "\"" + shortName + "\" for \"" + whole + "\" in " + juce::String(room));
                        if (whole.endsWith(" On") && room >= 8 && ! shortName.endsWith("On") && ++cut <= 10)
                            expect(false, "\"" + shortName + "\" loses its On, \"" + whole + "\" in " + juce::String(room));
                    }
            expectEquals(cut, 0, "switch names cut or without their On");
        }

        beginTest("0.31.0: a route's choices in the panel's words, the Target by the slot's setting now; saved by place");
        {
            auto* dst = state.getParameter("pA.mod1.dst");
            auto* src = state.getParameter("pA.mod1.src");
            auto* fx = state.getParameter("pA.fx1.dst");
            expect(dst != nullptr && src != nullptr && fx != nullptr);
            if (dst != nullptr && src != nullptr && fx != nullptr)
            {
                namespace md = coolsynth::synth::v3::modDestination;
                namespace ed = coolsynth::synth::v3::effectDestination;
                setType(*synth, "pA.p2", 1);
                const auto ladder = dynamic_cast<pv3::GenericSlotParameter*>(state.getParameter("pA.p2.p1"))->settingName();
                const auto at = [](juce::RangedAudioParameter& p, int index) { return p.getText(p.convertTo0to1(static_cast<float>(index)), 128); };
                expectEquals(at(*dst, md::processorParameter(1, 0)), "Filter 2 " + ladder, "the setting's name now");
                expectEquals(at(*dst, md::generator(0, md::generatorField::level)), juce::String("Source 1 Level"));
                expectEquals(at(*dst, md::pitch), juce::String("Amp Pitch"));
                expectEquals(at(*src, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1)), juce::String("Voice LFO 1"));
                expectEquals(at(*src, static_cast<int>(coolsynth::synth::v3::ModSource::glfo1)), juce::String("Layer LFO 1"));
                expectEquals(at(*dst, md::processorParameter(2, 6)), juce::String("Filter 3 (unused 7)"), "an unused one, as the host names it");
                expect(at(*fx, ed::master(0, 0)).startsWith("Master Effect 1 "), at(*fx, ed::master(0, 0)));
                // a text a host or the MCP server types back: today's words, the code before 0.31.0, the plain words
                expectEquals(juce::roundToInt(dst->convertFrom0to1(dst->getValueForText("Filter 2 " + ladder))), md::processorParameter(1, 0));
                expectEquals(juce::roundToInt(dst->convertFrom0to1(dst->getValueForText("P2 Param 1"))), md::processorParameter(1, 0));
                expectEquals(juce::roundToInt(dst->convertFrom0to1(dst->getValueForText("Filter 2 Param 1"))), md::processorParameter(1, 0));
                expectEquals(juce::roundToInt(src->convertFrom0to1(src->getValueForText("GLFO 1"))), static_cast<int>(coolsynth::synth::v3::ModSource::glfo1));
                // a saved sound keeps the place, not the words: the state holds the number
                dst->setValueNotifyingHost(dst->convertTo0to1(static_cast<float>(md::processorParameter(1, 0))));
                const auto saved = synth->getValueTreeState().copyState();
                bool number = false;
                for (const auto& child : saved)
                    if (child.getProperty("id").toString() == "pA.mod1.dst")
                        number = juce::roundToInt(static_cast<float>(child.getProperty("value"))) == md::processorParameter(1, 0);
                expect(number, "pA.mod1.dst saved as its place");
            }
        }

        beginTest("Under 12 characters of room the setting alone, cut to the room: \"Cutoff\", not \"A Filter\"");
        expectEquals(hostName(*synth, "pA.p2.p1", 8), juce::String("Cutoff"), "VST3's short title, getName(8)");
        expectEquals(hostName(*synth, "pA.p2.p1", 11), juce::String("Cutoff"));
        expectEquals(hostName(*synth, "pA.p2.p1", 12), juce::String("Cutoff"), "never a name cut short (0.30.0)");
        expectEquals(hostName(*synth, "pA.p2.p1", 17), juce::String("A Filter 2 Cutoff"), "the whole name where it fits");
        expectEquals(hostName(*synth, "pA.env1.attack", 8), juce::String("Amp Env"), "0.34.0's name cut to 8, no space at its end");

        beginTest("Every slot's every type: each used setting \"<place> <setting>\", each unused \"<place> (unused n)\"; no two names alike");
        int wrong = 0, alike = 0, longest = 0;
        juce::String longestName;
        for (const auto& slot : everySlot())
        {
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slot.prefix + ".type"));
            expect(type != nullptr, slot.prefix);
            if (type == nullptr)
                continue;
            const int before = type->getIndex();
            juce::StringArray own; // the slot's own settings, Type, Level, Fine ..., by their names on the panel
            for (auto* p : synth->getParameters())
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p); withId != nullptr && withId->paramID.startsWith(slot.prefix + ".")
                    && ! withId->paramID.fromLastOccurrenceOf(".", false, false).trimCharactersAtStart("p").containsOnly("0123456789"))
                    own.add(pv3::settingNameOf(*p));
            for (int t = 0; t < type->choices.size(); ++t)
            {
                setType(*synth, slot.prefix, t);
                for (int k = 1; k <= pv3::genericParameterCount; ++k)
                {
                    auto* g = dynamic_cast<pv3::GenericSlotParameter*>(state.getParameter(slot.prefix + ".p" + juce::String(k)));
                    if (g == nullptr)
                        continue;
                    // the Ladder's "G3 To Cutoff" in the panel's word (0.30.0)
                    const auto engineSetting = g->nameForType(t);
                    const auto setting = engineSetting == "G3 To Cutoff" ? juce::String("Source 3 To Cutoff") : engineSetting;
                    // a type's setting named as a slot's own (Noise's Type, FM2's Fine) takes the type's name too
                    const bool slotsOwn = own.contains(setting);
                    const auto wanted = setting.isEmpty() ? slot.place + " (unused " + juce::String(k) + ")"
                                      : slotsOwn         ? slot.place + " " + type->choices[t] + " " + setting
                                                         : slot.place + " " + setting;
                    if (g->getName(128) != wanted && ++wrong <= 10)
                        expectEquals(g->getName(128), wanted, slot.prefix + " as " + type->choices[t]);
                    if (setting.isNotEmpty() && g->getName(8) != setting.substring(0, 8).trimEnd() && ++wrong <= 10)
                        expectEquals(g->getName(8), setting.substring(0, 8).trimEnd(), "the short name: the setting alone, no space at its end");
                }
                std::set<juce::String> seen;
                for (auto* p : synth->getParameters())
                {
                    const auto listed = p->getName(128);
                    if (! seen.insert(listed).second && ++alike <= 10)
                        expect(false, "\"" + listed + "\" twice, with " + slot.place + " as " + type->choices[t]);
                    if (listed.length() > longest && ! dynamic_cast<juce::AudioProcessorParameterWithID*>(p)->paramID.startsWith("macro"))
                    {
                        longest = listed.length();
                        longestName = listed;
                    }
                }
            }
            setType(*synth, slot.prefix, before);
        }
        // COOLSYNTH_HOST_NAMES_FILE=<file>: the opening sound's every name as 0.9.5 listed it (the setting alone) against
        // 0.9.6's, for the release's papers
        if (const auto file = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_HOST_NAMES_FILE", {}); file.isNotEmpty())
        {
            auto opened = std::make_unique<SynthAudioProcessor>();
            juce::StringArray lines;
            for (auto* p : opened->getParameters())
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
                {
                    auto* g = dynamic_cast<pv3::GenericSlotParameter*>(p);
                    const auto before = g != nullptr && ! g->isUsedByCurrentType() ? g->settingName() : pv3::settingNameOf(*p);
                    lines.add(withId->paramID + " | " + before + " | " + p->getName(128));
                }
            (void) juce::File(file).replaceWithText(lines.joinIntoString("\n") + "\n");
        }
        expectEquals(wrong, 0, "names not as option A");
        expectEquals(alike, 0, "names alike");
        logMessage("the longest name: \"" + longestName + "\", " + juce::String(longest) + " characters");
    }
};

static HostNamesTests hostNamesTests;

class HostNamesPanelWordsTests final : public juce::UnitTest
{
public:
    HostNamesPanelWordsTests() : juce::UnitTest("Host names (0.30.0): the panel's words, no slot code, no old module word", "Plugin") {}

    void runTest() override
    {
        beginTest("Every parameter's host name: no bare G1-G3, P1-P3, I1-I6, F1-F6; no \"Global LFO\", \"GEnv\", \"Env 1\", \"Env 2\", bare \"LFO 1\"");
        auto synth = std::make_unique<SynthAudioProcessor>();
        int coded = 0, old = 0;
        for (auto* p : synth->getParameters())
        {
            const auto listed = p->getName(1024);
            if (holdsSlotCode(listed) && ++coded <= 10)
                expect(false, "a slot code in \"" + listed + "\"");
            if (holdsOldModuleWord(listed) && ++old <= 10)
                expect(false, "an old module word in \"" + listed + "\"");
        }
        expectEquals(coded, 0, "names with a slot code");
        expectEquals(old, 0, "names with an old module word");

        beginTest("The checks themselves catch what they are for");
        expect(holdsSlotCode("A P2 Cutoff") && holdsSlotCode("F1 Size") && holdsSlotCode("A I6 Mix"));
        expect(! holdsSlotCode("A Filter 2 Cutoff") && ! holdsSlotCode("A Step 5") && ! holdsSlotCode("A I7 Mix"));
        expect(holdsOldModuleWord("A Global LFO 1 Rate") && holdsOldModuleWord("A GEnv Attack") && holdsOldModuleWord("A Env 1 Attack")
               && holdsOldModuleWord("A LFO 2 Rate") && holdsOldModuleWord("B Wheel to LFO 1"));
        expect(! holdsOldModuleWord("A Voice LFO 1 Rate") && ! holdsOldModuleWord("A Layer LFO 2 Wheel") && ! holdsOldModuleWord("A Env 3 Attack")
               && ! holdsOldModuleWord("A Env Follower Gain"));
    }
};

static HostNamesPanelWordsTests hostNamesPanelWordsTests;

class HostMenuLinesTests final : public juce::UnitTest
{
public:
    HostMenuLinesTests() : juce::UnitTest("Host names (0.9.6): Host > says the DAW's name and what the lane follows", "Plugin") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        coolsynth::testing::startFromKnownState();
        beginTest("A · P2 Ladder · Cutoff: two dim lines over the DAW's own rows; the card still says Cutoff");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        setType(*synth, "pA.p2", typeNamed(*synth, "pA.p2", "Ladder"));
        if (! panel->describeForMcp(false).contains("the lid open"))
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();
        auto& board = panel->board();
        auto& menu = board.menu();
        auto* knob = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("card.A.P2.knob.1"));
        expect(knob != nullptr);
        if (knob == nullptr)
            return;
        expectEquals(knob->name, juce::String("Cutoff"), "the card's own word: the setting alone");
        panel->hostMenuForTesting = [](const juce::RangedAudioParameter&)
        {
            juce::PopupMenu host;
            host.addItem("Show automation", [] {});
            return host;
        };
        expect(panel->clickForMcp("card.A.P2.knob.1.menu").startsWith("Clicked"));
        expect(panel->clickForMcp("card.A.P2.knob.1.menu.Host").startsWith("Clicked"));
        juce::StringArray rows;
        for (const auto& r : menu.subRows())
            rows.add(r.text + (r.enabled ? juce::String() : juce::String(" (dim)")));
        expectEquals(rows.joinIntoString(" | "),
                     juce::String("In your DAW: A Filter 2 Cutoff (dim) | Automation follows Filter 2, whatever type it holds (dim) | Show automation"),
                     "as drawn: the name, what the lane follows, then the DAW's rows");
        expect(panel->describeForMcp().contains("In your DAW: A Filter 2 Cutoff"), "read_screen says it");
        menu.close();
        panel->hostMenuForTesting = nullptr;
    }
};

static HostMenuLinesTests hostMenuLinesTests;

class KilohertzTextTests final : public juce::UnitTest
{
public:
    KilohertzTextTests() : juce::UnitTest("Card values (0.9.6): one decimal from 10 kHz, \"20.0 kHz\"", "Plugin") {}

    void runTest() override
    {
        beginTest("A frequency from 10 kHz has one decimal (TODO 62: \"20.00 kHz\" touched the screen's edge); below, as before");
        coolsynth::synth::v3::ParameterDescriptor hz { "cutoff", "Cutoff", 20.0f, 20000.0f, 1000.0f,
                                                       coolsynth::synth::v3::Skew::logarithmic, coolsynth::synth::v3::Unit::hertz, true };
        expectEquals(pv3::formatDescriptorValue(hz, 20000.0f), juce::String("20.0 kHz"));
        expectEquals(pv3::formatDescriptorValue(hz, 12345.0f), juce::String("12.3 kHz"));
        expectEquals(pv3::formatDescriptorValue(hz, 10000.0f), juce::String("10.0 kHz"));
        expectEquals(pv3::formatDescriptorValue(hz, 9990.0f), juce::String("9.99 kHz"), "below 10 kHz two decimals, as before");
        expectEquals(pv3::formatDescriptorValue(hz, 632.5f), juce::String("632.5 Hz"));
        float units = 0.0f;
        expect(pv3::parseDescriptorValue(hz, "20.0 kHz", units) && std::abs(units - 20000.0f) < 0.01f, "read back");
    }
};

static KilohertzTextTests kilohertzTextTests;
