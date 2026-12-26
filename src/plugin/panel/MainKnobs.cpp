#include "plugin/panel/MainKnobs.h"

#include <cmath>
#include <map>

#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Voice.h"

namespace coolsynth::panel::mainKnobs
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        namespace ids = coolsynth::parameters::ids;
    }

    // docs/design/interface-packages/WP06-main-knobs.md, line by line. A corrected line there is one changed line here.
    const std::vector<Line>& table()
    {
        static const std::vector<Line> lines {
            // Sources
            // WP38 (Q4 B, the layout draft's order): Shape, Semitone, Fine, Oct, Level, then Pan, Unison and Detune
            { Kind::source, "VA", { "Shape", "Semitone", "Fine", "Octave" }, { "Level", "Pan", "Unison", "Detune" } },
            { Kind::source, "Noise", { "Type", "Tone", "Resonance", "Level" } },
            { Kind::source, "FM2", { "Ratio", "Index", "Feedback", "Level" } },
            { Kind::source, "FM4", { "Algorithm", "Op 2 Level", "Feedback", "Level" } },
            { Kind::source, "Wavetable", { "Table", "Position", "Detune", "Level" } },
            { Kind::source, "String", { "Decay", "Damping", "Pick Position", "Level" } },
            { Kind::source, "Modal", { "Material", "Decay", "Hardness", "Level" } },
            // 0.28.0: End directly after Start, Level first behind the four as on the VA card
            { Kind::source, "Sample", { "Sample", "Start", "End", "Loop" }, { "Level" } },
            { Kind::source, "Grain", { "Sample", "Position", "Size", "Level" } },
            { Kind::source, "Chip", { "Chip", "Wave", "Duty", "Level" } },
            // Filters and shapers
            { Kind::filter, "Ladder", { "Cutoff", "Resonance", "Mode", "Drive" } },
            { Kind::filter, "SVF", { "Cutoff", "Resonance", "Mode", "Drive" } },
            { Kind::filter, "Crusher", { "Bits", "Rate", "Mix", "" } },
            { Kind::filter, "Folder", { "Drive", "Symmetry", "Mix", "" } },
            { Kind::filter, "Drive", { "Drive", "Curve", "Tone", "Mix" } },
            { Kind::filter, "Formant", { "Vowel", "Size", "Resonance", "Mix" } },
            { Kind::filter, "Comb", { "Tune", "Feedback", "Damping", "Mix" } },
            // 0.20.0 (D588); 0.23.0: its Mode (LP, BP, HP) third, as the Ladder's and the SVF's, Key Track behind the arrow
            { Kind::filter, "Diode", { "Cutoff", "Resonance", "Mode", "Drive" } },
            // Effects, a layer's and the master's
            { Kind::effect, "Drive", { "Amount", "Mix", "", "" } },
            { Kind::effect, "LoFi", { "Wow", "Bandwidth", "Bits", "Mix" } },
            { Kind::effect, "Phaser", { "Rate", "Depth", "", "" } },
            { Kind::effect, "Flanger", { "Rate", "Depth", "Feedback", "Mix" } },
            { Kind::effect, "Chorus", { "Rate", "Depth", "Mix", "" } },
            { Kind::effect, "Delay", { "Time", "Feedback", "Mix", "Mode" } },
            { Kind::effect, "Reverb", { "Size", "Damping", "Mix", "Shimmer" } },
            { Kind::effect, "Compressor", { "Amount", "Mix", "", "" } },
            // 0.35.0: the four bands' gains; their frequencies are set on the big screen's picture
            { Kind::effect, "EQ", { "Band 1 Gain", "Band 2 Gain", "Band 3 Gain", "Band 4 Gain" } },
            { Kind::effect, "Pump", { "Depth", "Division", "Release", "" } },
            { Kind::effect, "Grain", { "Size", "Density", "Pitch", "Mix" } },
            { Kind::effect, "Room", { "Size", "Damping", "Width", "Mix" } },
            { Kind::effect, "Pitch", { "Pitch", "Fine", "Spread", "Mix" } },
            { Kind::effect, "Stutter", { "Interval", "Chance", "Roll", "Mode" } },
            // 0.26.0 (D609, D612): Low Cut behind the arrow, as the Reverb's
            { Kind::effect, "Vintage Chorus", { "Rate", "Depth", "Mix", "Width" } },
            // 0.33.0: Mix, Sync and Division behind the arrow
            { Kind::effect, "Tremolo", { "Rate", "Depth", "Shape", "Phase" } },
            // The two cards that are not slots: the layer's level, pan and transpose and envelope 1's velocity; the
            // Voice page. Their settings are named in ampSettings and notesSettings below.
            { Kind::amp, "Amp", { "Level", "Pan", "Pitch", "Velocity" } },
            { Kind::notes, "Notes", { "Mode", "Voices", "Glide", "Bend" } },
        };
        return lines;
    }

    // D383: the short names the user has seen, proposed and open to correction. A new one is added only once the user
    // has it; the names still too long are listed in WP06-rack.md ("Names too long for their knob").
    const std::vector<ShortName>& shortNames()
    {
        static const std::vector<ShortName> names {
            { Kind::source, "String", "Pick Position", "Pick Pos" },
            { Kind::source, "FM4", "Op 2 Level", "Op 2 Lvl" },
            // D385: the unfolded card's further names
            { Kind::source, "String", "Release Damp", "Rel Damp" },
            { Kind::source, "Modal", "Release Damp", "Rel Damp" },
            // 0.35.0: the EQ's bands (the drawing edit-eq-step-2026-12-23: Type, Width and Level under each band's caption)
            { Kind::effect, "EQ", "Band 1 Gain", "Gain 1" }, { Kind::effect, "EQ", "Band 2 Gain", "Gain 2" },
            { Kind::effect, "EQ", "Band 3 Gain", "Gain 3" }, { Kind::effect, "EQ", "Band 4 Gain", "Gain 4" },
            { Kind::effect, "EQ", "Band 1 Freq", "Freq 1" }, { Kind::effect, "EQ", "Band 2 Freq", "Freq 2" },
            { Kind::effect, "EQ", "Band 3 Freq", "Freq 3" }, { Kind::effect, "EQ", "Band 4 Freq", "Freq 4" },
            { Kind::effect, "EQ", "Band 1 Type", "Type" }, { Kind::effect, "EQ", "Band 2 Type", "Type" },
            { Kind::effect, "EQ", "Band 3 Type", "Type" }, { Kind::effect, "EQ", "Band 4 Type", "Type" },
            { Kind::effect, "EQ", "Band 1 Width", "Width" }, { Kind::effect, "EQ", "Band 2 Width", "Width" },
            { Kind::effect, "EQ", "Band 3 Width", "Width" }, { Kind::effect, "EQ", "Band 4 Width", "Width" },
            { Kind::effect, "EQ", "Output", "Level" },
        };
        return names;
    }

    juce::String panelShortName(const juce::String& setting)
    {
        // WP37: the layout draft's short names, every type alike; the DAW, the hint line, the box and the Matrix keep
        // the whole word
        static const std::pair<const char*, const char*> names[] { { "Octave", "Oct" }, { "Resonance", "Res" } };
        for (const auto& [whole, lettered] : names)
            if (setting == whole)
                return lettered;
        return {};
    }

    juce::String shortNameOf(Kind kind, const juce::String& type, const juce::String& setting)
    {
        for (const auto& s : shortNames())
            if (s.kind == kind && type == s.type && setting == s.setting)
                return juce::String(juce::CharPointer_UTF8(s.lettered));
        return panelShortName(setting);
    }

    const Line* find(Kind kind, const juce::String& type)
    {
        for (const auto& line : table())
            if (line.kind == kind && type == line.type)
                return &line;
        return nullptr;
    }

    namespace
    {
        /** A source's own settings, beside its type's: the name a card prints, the parameter's last part. */
        struct Fixed
        {
            const char* name;
            const char* suffix;
        };
        constexpr std::array<Fixed, 8> fixedSettings { { { "Level", "level" }, { "Pan", "pan" }, { "Octave", "oct" }, { "Fine", "fine" },
                                                         { "Semitone", "semi" }, { "Key Track", "key" }, { "Combine", "combine" },
                                                         { "Amount", "amount" } } };

        // 0.28.0: a source slot's End ("pA.g1.end"), which only the Sample's line names; not in fixedSettings, so no other
        // source's card gets it
        constexpr Fixed endSetting { "End", "end" };

        const Fixed* fixedNamed(const juce::String& name)
        {
            for (const auto& f : fixedSettings)
                if (name == f.name)
                    return &f;
            if (name == endSetting.name)
                return &endSetting;
            return nullptr;
        }

        sv3::SlotTypeTable tableOf(Kind kind)
        {
            switch (kind)
            {
                case Kind::source: return sv3::GeneratorSlot::typeTable();
                case Kind::filter: return sv3::ProcessorSlot::typeTable();
                default: return sv3::insertTypeTable();
            }
        }

        /** The settings that read a file or a sample in: chosen from a list on a card (Setting::chooser). */
        bool readsIn(const juce::String& type, const juce::String& name)
        {
            return (type == "Sample" && (name == "Sample" || name == "Style")) || (type == "Grain" && name == "Sample");
        }

        int indexIn(const sv3::ModuleDescriptor& d, const juce::String& name)
        {
            for (int i = 0; i < d.usedParams; ++i)
                if (name == d.params[static_cast<std::size_t>(i)].name)
                    return i;
            return -1;
        }
    }

    Settings settingsOf(juce::AudioProcessorValueTreeState& state, Kind kind, const juce::String& prefix, const juce::String& type)
    {
        Settings out;
        auto* first = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(prefix + ".p1"));
        const auto* line = find(kind, type);
        if (first == nullptr || line == nullptr)
            return out;
        const auto& d = first->currentDescriptor();
        std::vector<bool> taken(static_cast<std::size_t>(d.usedParams), false);
        juce::StringArray fixedTaken;
        for (std::size_t k = 0; k < 4; ++k)
        {
            const juce::String name(juce::CharPointer_UTF8(line->knobs[k]));
            if (name.isEmpty())
                continue;
            if (const int i = indexIn(d, name); i >= 0)
            {
                out.main[k] = { prefix + ".p" + juce::String(i + 1), name };
                taken[static_cast<std::size_t>(i)] = true;
            }
            else if (const auto* f = kind == Kind::source ? fixedNamed(name) : nullptr)
            {
                out.main[k] = { prefix + "." + f->suffix, name };
                fixedTaken.add(name);
            }
        }
        // WP38: what the line says follows the four, in its order, before the rest
        for (const char* next : line->then)
        {
            const juce::String name(juce::CharPointer_UTF8(next != nullptr ? next : ""));
            if (name.isEmpty())
                continue;
            if (const int i = indexIn(d, name); i >= 0)
            {
                if (! taken[static_cast<std::size_t>(i)])
                {
                    out.rest.push_back({ prefix + ".p" + juce::String(i + 1), name });
                    taken[static_cast<std::size_t>(i)] = true;
                }
            }
            else if (const auto* f = kind == Kind::source ? fixedNamed(name) : nullptr; f != nullptr && ! fixedTaken.contains(name))
            {
                out.rest.push_back({ prefix + "." + f->suffix, name });
                fixedTaken.add(name);
            }
        }
        for (int i = 0; i < d.usedParams; ++i)
            if (! taken[static_cast<std::size_t>(i)])
                out.rest.push_back({ prefix + ".p" + juce::String(i + 1), juce::String(juce::CharPointer_UTF8(d.params[static_cast<std::size_t>(i)].name)) });
        if (kind == Kind::source)
        {
            for (auto& s : out.main)
                s.chooser = s.id.isNotEmpty() && readsIn(type, s.name);
            for (auto& s : out.rest)
                s.chooser = readsIn(type, s.name);
        }
        if (kind == Kind::source)
        {
            // G2 and G3 are linked to the slot before them; G1 has no link
            const bool linked = ! prefix.endsWith("g1");
            for (const auto& f : fixedSettings)
            {
                const juce::String name(f.name);
                if (! fixedTaken.contains(name) && (linked || (name != "Combine" && name != "Amount")))
                    out.rest.push_back({ prefix + "." + f.suffix, name });
                // a player's file levelled or not (D446): on the Sample and Grain cards, after Key Track
                if (name == "Key Track" && (type == "Sample" || type == "Grain"))
                {
                    out.rest.push_back({ prefix + ".norm", "Normalize" });
                    out.rest.push_back({ prefix + ".tune", "Tune" });      // 0.26.0: the file played from its own note
                    if (type == "Sample")
                        out.rest.push_back({ prefix + ".files", "Files" }); // 0.26.0: how a folder plays
                }
            }
        }
        for (auto& s : out.main)
            s.lettered = shortNameOf(kind, type, s.name);
        for (auto& s : out.rest)
            s.lettered = shortNameOf(kind, type, s.name);
        return out;
    }

    juce::String panelName(Kind kind, const juce::String& type, const juce::String& setting, juce::String* lettered)
    {
        // the lead's pick in D524: "Src 3 > Cut" under the knob, the whole words on the hint line; the third source
        // by its place's words, not its type (that changes with the sound and is too long)
        struct Word
        {
            Kind kind;
            const char *type, *setting, *name, *lettered;
        };
        static const Word words[] { { Kind::filter, "Ladder", "G3 To Cutoff", "Source 3 To Cutoff", "Src 3 > Cut" } };
        for (const auto& w : words)
            if (w.kind == kind && type == w.type && setting == w.setting)
            {
                if (lettered != nullptr)
                    *lettered = w.lettered;
                return w.name;
            }
        return setting;
    }

    Settings panelWords(Settings s, Kind kind, const juce::String& type)
    {
        const auto inWords = [&](Setting& one)
        {
            juce::String lettered;
            if (const auto name = panelName(kind, type, one.name, &lettered); name != one.name)
            {
                one.name = name;
                one.lettered = lettered;
            }
        };
        for (auto& one : s.main)
            inWords(one);
        for (auto& one : s.rest)
            inWords(one);
        return s;
    }

    Settings ampSettings(int layer)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        Settings out;
        out.main = { Setting { pv::mixParameterId(part, "level"), "Level" }, Setting { pv::mixParameterId(part, "pan"), "Pan" },
                     Setting { pv::mixParameterId(part, "transpose"), "Pitch" }, Setting { pv::envelopeParameterId(part, 1, "velocity"), "Velocity" } };
        return out;
    }

    Settings ampEgSettings(int layer)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        const auto env = [part](const char* field) { return pv::envelopeParameterId(part, 1, field); };
        Settings out;
        out.main = { Setting { env("attack"), "Attack" }, Setting { env("decay"), "Decay" }, Setting { env("sustain"), "Sustain" },
                     Setting { env("release"), "Release" } };
        // 0.34.0 (D665): the layer's Level, Pan and Pitch left for the Layer lane's Output card
        out.rest = { { env("velocity"), "Velocity" }, { env("times"), "Times" },
                     { env("delay"), "Delay" }, { env("hold"), "Hold" }, { env("attackCurve"), "Atk Curve" }, { env("decayCurve"), "Dec Curve" },
                     { env("releaseCurve"), "Rel Curve" }, { env("keyTime"), "Key Time" }, { env("loop"), "Loop" }, { env("oneShot"), "One Shot" } };
        return out;
    }

    Settings egSettings(int layer)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        const auto env = [part](const char* field) { return pv::envelopeParameterId(part, 2, field); };
        Settings out;
        // 0.18.1 (the owner's pick, "His four, Release hidden"): the designer's Attack, Decay, EG int, Sustain; EG int is
        // the first filter's Env (`pX.voice.env2ToP1`), a second view of one setting; Release first behind the arrow.
        // 0.19.0 (D582): his Target switch fourth, where his card has it; Sustain first behind the arrow, then Release
        // 0.34.0 (D664, D665): EG int is "Env Amount", beside Target
        out.main = { Setting { env("attack"), "Attack" }, Setting { env("decay"), "Decay" }, Setting { egIntId(layer), pv::envAmountName },
                     Setting { egTargetId(layer), "Target" } };
        out.rest = { { env("sustain"), "Sustain" }, { env("release"), "Release" }, { env("velocity"), "Velocity" }, { env("times"), "Times" }, { env("delay"), "Delay" }, { env("hold"), "Hold" },
                     { env("attackCurve"), "Atk Curve" }, { env("decayCurve"), "Dec Curve" }, { env("releaseCurve"), "Rel Curve" },
                     { env("keyTime"), "Key Time" }, { env("loop"), "Loop" }, { env("oneShot"), "One Shot" } };
        return out;
    }

    juce::String egIntId(int layer) { return pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2ToP1"); }
    juce::String egTargetId(int layer) { return pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2Target"); }

    juce::String splitId(bool splitByKey)
    {
        return splitByKey ? pv::mixParameterId(pv::Part::b, "keyLow") : juce::String(pv::velocitySplitParameterId);
    }

    juce::String splitHighId() { return pv::mixParameterId(pv::Part::a, "keyHigh"); }

    SplitPlaces splitPlaces(const juce::RangedAudioParameter& bLow, const juce::RangedAudioParameter& aHigh, float at)
    {
        const int note = juce::roundToInt(bLow.convertFrom0to1(juce::jlimit(0.0f, 1.0f, at)));
        return { bLow.convertTo0to1(static_cast<float>(note)), aHigh.convertTo0to1(static_cast<float>(juce::jmax(0, note - 1))) };
    }

    juce::String shortForm(const juce::String& value)
    {
        static const std::map<juce::String, juce::String> lists { { "Tri+Saw+Pulse", "Tri+Saw+Pls" }, { "Buzz Triangle", "Buzz Tri" },
                                                                  { "Stack Plus One", "Stack + One" }, { "One Into Three", "One Into Thr" } };
        if (const auto found = lists.find(value); found != lists.end())
            return found->second;
        static const std::map<juce::String, juce::String> words { { "Wood", "Wd" },  { "Metal", "Mtl" }, { "Glass", "Glss" },
                                                                  { "Tine", "Tn" },  { "Sine", "Sin" },  { "Triangle", "Tri" },
                                                                  { "Saw", "Saw" }, { "Pulse", "Pls" } };
        // "<word> > <word> <n> %"
        if (! value.contains(" > ") || ! value.endsWith(" %"))
            return {};
        const auto from = value.upToFirstOccurrenceOf(" > ", false, false);
        const auto rest = value.fromFirstOccurrenceOf(" > ", false, false).dropLastCharacters(2); // "<word> <n>"
        const auto to = rest.upToLastOccurrenceOf(" ", false, false), amount = rest.fromLastOccurrenceOf(" ", false, false);
        const auto a = words.find(from), b = words.find(to);
        if (a == words.end() || b == words.end() || amount.isEmpty() || ! amount.containsOnly("0123456789"))
            return {};
        return a->second + ">" + b->second + " " + amount + "%";
    }

    juce::StringPairArray shortWords(ShortWords part, const juce::String& id)
    {
        juce::StringPairArray out;
        switch (part)
        {
            case ShortWords::arp:
                // WP30: a value over 8 letters printed short under the knob; the hint line keeps the whole word
                out.set("As Played", "Played");
                out.set("Random Walk", "Rnd walk");
                // 0.35.0 (D672): the new orders' long names
                out.set("Up then Down", "Up>Down");
                out.set("Down then Up", "Down>Up");
                out.set("Thumb Down", "Thumb Dn");
                out.set("Pinky Down", "Pinky Dn");
                out.set("Diverge Up", "Div Up");
                break;
            case ShortWords::chord: out.set("Dominant 7", "Dom 7"); break;
            case ShortWords::card:
                out.set("High shelf", "Hi shelf"); // 0.35.0: an EQ band's Type, wider than its line
                // 0.31.0: Target's third printed "C + P" on the switch and under it (the designer's words), as WP30's long
                // value words are; the hint, read_screen and the host keep "Cutoff + Pitch"
                if (id.endsWith(".voice.env2Target"))
                    out.set("Cutoff + Pitch", "C + P");
                // 0.34.0 (D665, the drawing): the Layers card's Mode, an upright switch of three, "Layer | Split | Vel"
                else if (id == pv::partModeParameterId)
                    out.set("Velocity", "Vel");
                break;
            case ShortWords::modulator:
                // 0.11.0 bundle 3: an LFO's "Smooth Random" (78 wide in mono 10) cut in its 56; printed as u-he's word for
                // it, "rand glide" (Hive 2 and Diva user guides), in WP30's short form ("Rnd walk"), 54 wide. The DAW, the
                // hint and read_screen keep "Smooth Random"
                out.set("Smooth Random", "Rnd glide");
                // 0.18.1 (the overlap check): Layer env's Trigger, "First Note" and "Every Note" 60 wide in mono 10, past its 56
                out.set("First Note", "1st note");
                out.set("Every Note", "Each note");
                // 0.27.0: the Env follower's Input, "This layer" and "Other layer" 60 and 66 wide, past its 56
                out.set("This layer", "This");
                out.set("Other layer", "Other");
                break;
        }
        return out;
    }

    juce::String strumShort(const juce::String& wholeText)
    {
        if (! wholeText.endsWith(" ms"))
            return juce::String();
        const double ms = wholeText.upToFirstOccurrenceOf(" ", false, false).getDoubleValue();
        return std::abs(ms) >= 99.95 ? juce::String(juce::roundToInt(ms)) + " ms" : juce::String();
    }

    juce::String shortValueOf(const juce::String& id, const juce::String& text)
    {
        // the part a setting's knob is on: the sound's arp and chord by their ids; a rack card's or a modulator's word
        // belongs to one setting each, so both tables are asked
        const bool arp = id.startsWith("arp"), chord = id.startsWith("chord.");
        const auto word = [&](ShortWords part) { return shortWords(part, id).getValue(text, {}); };
        juce::String found = arp ? word(ShortWords::arp) : chord ? word(ShortWords::chord) : word(ShortWords::card);
        if (found.isEmpty() && ! arp && ! chord)
            found = word(ShortWords::modulator);
        if (found.isEmpty() && chord)
            found = strumShort(text);
        return found.isNotEmpty() ? found : shortForm(text);
    }

    const std::array<ArpKnob, arpKnobCount>& arpKnobs()
    {
        static const std::array<ArpKnob, arpKnobCount> knobs {{
            { ids::arpRateDivision, "Div", "Div", "rate" },
            { ids::arpPattern, "Pattern", "Pattern", "pattern" },
            { ids::arpOctaveRange, "Oct", "Oct", "octaves" },
            { ids::arpGate, "Gate", "Gate", "gate" },
            { ids::arpSwing, "Swing", "Swing", "swing" },
            { ids::arpChance, "Chance", "Chance", "chance" },
            { ids::arpOffset, "Rotate", "Rotate", "rotation" }, // 0.34.0 (D664): "Rotate", in the Euclid group (was "Offset")
            { ids::arpEuclideanSteps, "Length", "Trigger loop Length", "steps" },
            { ids::arpEuclideanPulses, "Triggers", "Trigger loop Triggers", "pulses" },
            { ids::arpNoteSteps, "Length", "Note loop Length", "noteSteps" },
            { ids::arpNotePulses, "Triggers", "Note loop Triggers", "notePulses" },
        }};
        return knobs;
    }

    std::vector<Group> playCardGroups(PlayCard card)
    {
        // a knob's Setting: its whole name, lettered by its short one where they differ ("Trigger loop Length" as "Length")
        const auto knob = [](const ArpKnob& k)
        {
            return Setting { k.id, k.whole, false, juce::String(k.name) != k.whole ? juce::String(k.name) : juce::String() };
        };
        const auto group = [](juce::String caption, std::vector<Setting> settings, std::vector<bool> lamp = {})
        {
            lamp.resize(settings.size(), false);
            return Group { std::move(caption), std::move(settings), std::move(lamp) };
        };
        if (card == PlayCard::chord)
            return { group({}, { Setting { pv::soundChordParameterId("on"), "Chord" } }),
                     group({}, { Setting { pv::soundChordParameterId("learn"), "Learn" }, Setting { pv::soundChordParameterId("type"), "Chord" },
                                 Setting { pv::soundChordParameterId("strum"), "Strum" } },
                           { true, false, false }) };
        const auto& k = arpKnobs();
        return { group({}, { Setting { ids::arpEnabled, "Arp" }, Setting { ids::arpLayers, "Plays" }, Setting { ids::arpLatch, "Hold" } }),
                 group({}, { knob(k[0]), knob(k[1]), knob(k[2]), knob(k[3]), knob(k[4]), knob(k[5]) }),
                 group({}, { Setting { ids::arpRhythm, "Euclid" }, knob(k[6]) }),
                 group("Trigger loop", { knob(k[7]), knob(k[8]) }),
                 group("Note loop", { knob(k[9]), knob(k[10]) }) };
    }

    Settings layerSettings(LayerCard card, int layer, bool unison, bool splitByKey)
    {
        // 0.34.0 (D665, the drawing low-row-2-2026-12-23): the Layer lane's four cards
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        const auto mix = [part](const char* field) { return pv::mixParameterId(part, field); };
        Settings out;
        switch (card)
        {
            case LayerCard::output:
                out.main = { Setting { mix("level"), "Volume" }, Setting { mix("pan"), "Pan" }, Setting { mix("transpose"), "Transpose" },
                             Setting { mix("fine"), "Fine" } };
                break;
            case LayerCard::range:
                out.main = { Setting { mix("keyLow"), "Low key" }, Setting { mix("keyHigh"), "High key" }, Setting { mix("velLow"), "Low vel" },
                             Setting { mix("velHigh"), "High vel" } };
                break;
            case LayerCard::voices:
                out.main = { Setting { pv::playParameterId(part, "mode"), "Mode" }, Setting { pv::playParameterId(part, "voices"), "Voices" },
                             Setting { pv::voiceParameterId(part, "glide"), "Glide" }, Setting { pv::playParameterId(part, "bendRange"), "Bend" } };
                // while Mode is Unison its three right after the four (the big screen's "Unison" group)
                if (unison)
                    out.rest = { { pv::playParameterId(part, "unison"), "Voices" }, { pv::playParameterId(part, "unisonDetune"), "Detune" },
                                 { pv::playParameterId(part, "unisonSpread"), "Spread" } };
                out.rest.insert(out.rest.end(), { { pv::voiceParameterId(part, "accent"), "Accent" }, { pv::voiceParameterId(part, "accentThreshold"), "Threshold" },
                                                  { pv::voiceParameterId(part, "slide"), "Slide" }, { pv::voiceParameterId(part, "glideMode"), "Glide Mode" },
                                                  { pv::playParameterId(part, "priority"), "Priority" } });
                break;
            case LayerCard::layers:
                out.main = { Setting { pv::partModeParameterId, "Mode" }, Setting { splitId(splitByKey), "Split" },
                             Setting { pv::layerBalanceParameterId, "Balance" }, Setting { pv::velocityFadeParameterId, "Fade" } };
                out.rest = { { pv::layerDetuneParameterId, "Detune" }, { pv::layerSpreadParameterId, "Spread" } };
                break;
            case LayerCard::more:
                // 0.34.0 (the owner's correction): one layer's big screen from the strip's low row: everything of the
                // layer in groups: Output, Voices, Unison (while Mode is Unison), then Glide Down, Drift, Voice Spread
                // and Glide Legato Only (a switch: the head line)
                out.main = { Setting { mix("level"), "Volume" }, Setting { mix("pan"), "Pan" }, Setting { mix("transpose"), "Transpose" },
                             Setting { mix("fine"), "Fine" } };
                out.rest = { { pv::playParameterId(part, "mode"), "Mode" }, { pv::playParameterId(part, "voices"), "Voices" },
                             { pv::voiceParameterId(part, "glide"), "Glide" }, { pv::playParameterId(part, "bendRange"), "Bend" },
                             { pv::voiceParameterId(part, "accent"), "Accent" }, { pv::voiceParameterId(part, "accentThreshold"), "Threshold" },
                             { pv::voiceParameterId(part, "slide"), "Slide" }, { pv::voiceParameterId(part, "glideMode"), "Glide Mode" },
                             { pv::playParameterId(part, "priority"), "Priority" } };
                if (unison)
                    out.rest.insert(out.rest.end(), { { pv::playParameterId(part, "unison"), "Voices" }, { pv::playParameterId(part, "unisonDetune"), "Detune" },
                                                      { pv::playParameterId(part, "unisonSpread"), "Spread" } });
                out.rest.insert(out.rest.end(), { { pv::voiceParameterId(part, "glideDown"), "Glide Down" }, { pv::voiceParameterId(part, "drift"), "Drift" },
                                                  { pv::playParameterId(part, "voiceSpread"), "Voice Spread" },
                                                  { pv::playParameterId(part, "glideLegato"), "Glide Legato Only" } });
                break;
        }
        return out;
    }

    const char* layerCardName(LayerCard card)
    {
        switch (card)
        {
            case LayerCard::output: return "Output";
            case LayerCard::range: return "Range";
            case LayerCard::voices: return "Voices";
            case LayerCard::layers: return "Layers";
            case LayerCard::more: break;
        }
        return "Layer";
    }

    bool layerCardShown(LayerCard card, bool twoLayers)
    {
        switch (card)
        {
            case LayerCard::output:
            case LayerCard::voices: return true;
            case LayerCard::range:
            case LayerCard::layers: return twoLayers;
            case LayerCard::more: break;
        }
        return ! twoLayers;
    }

    namespace
    {
        // the choices' places in their parameters (PartParameters.cpp): Mode's Poly, Mono, Legato, Unison, Kit; the
        // Layer Mode's Layer, Split, Velocity
        constexpr int unisonChoice = 3, splitChoice = 1;

        int choiceOf(const juce::AudioProcessorValueTreeState& state, const juce::String& id)
        {
            auto* p = state.getRawParameterValue(id);
            return p == nullptr ? 0 : juce::roundToInt(p->load());
        }
    }

    bool unisonMode(const juce::AudioProcessorValueTreeState& state, int layer)
    {
        return choiceOf(state, pv::playParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "mode")) == unisonChoice;
    }

    bool splitByKeyMode(const juce::AudioProcessorValueTreeState& state) { return choiceOf(state, pv::partModeParameterId) == splitChoice; }

    Settings notesSettings(int layer)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        Settings out;
        out.main = { Setting { pv::playParameterId(part, "mode"), "Mode" }, Setting { pv::playParameterId(part, "voices"), "Voices" },
                     Setting { pv::voiceParameterId(part, "glide"), "Glide" }, Setting { pv::playParameterId(part, "bendRange"), "Bend" } };
        // 0.20.0 (D588): the layer's Accent, its threshold and Slide first behind the arrow, the Voices card's second row
        out.rest = { { pv::voiceParameterId(part, "accent"), "Accent" }, { pv::voiceParameterId(part, "accentThreshold"), "Threshold" },
                     { pv::voiceParameterId(part, "slide"), "Slide" } };
        // under "7 more": the sound's arp, then its chord (0.29.0: a layer has none of its own)
        out.rest.insert(out.rest.end(), { { ids::arpRateDivision, "Div" }, { ids::arpPattern, "Pattern" },
                     { ids::arpOctaveRange, "Oct" }, { ids::arpGate, "Gate" },
                     { ids::arpSwing, "Swing" }, { pv::soundChordParameterId("type"), "Chord" }, { pv::soundChordParameterId("strum"), "Strum" } });
        return out;
    }

    juce::StringArray problems()
    {
        juce::StringArray out;
        for (const auto kind : { Kind::source, Kind::filter, Kind::effect })
        {
            const auto types = tableOf(kind);
            juce::StringArray engineTypes;
            for (int t = 1; t < types.count; ++t) // 0 is Off
            {
                if (kind == Kind::source && coolsynth::parameters::v3::isRetiredSourceType(t))
                    continue; // 0.21.0 (D590): the sources that left, silent Off types with no card
                const auto& d = types.descriptor(t);
                const juce::String type(juce::CharPointer_UTF8(d.name));
                engineTypes.add(type);
                const auto* line = find(kind, type);
                if (line == nullptr)
                {
                    out.add("no line for " + type);
                    continue;
                }
                for (const auto* names : { &line->knobs, &line->then })
                    for (const char* knob : *names)
                    {
                        const auto name = juce::String(juce::CharPointer_UTF8(knob != nullptr ? knob : ""));
                        if (name.isNotEmpty() && indexIn(d, name) < 0 && (kind != Kind::source || fixedNamed(name) == nullptr))
                            out.add(type + " has no setting called " + name);
                    }
                // WP38: a name named twice, among the four or in what follows them
                juce::StringArray named;
                for (const auto* names : { &line->knobs, &line->then })
                    for (const char* knob : *names)
                        if (const auto name = juce::String(juce::CharPointer_UTF8(knob != nullptr ? knob : "")); name.isNotEmpty())
                        {
                            if (named.contains(name))
                                out.add(type + " names " + name + " twice");
                            named.add(name);
                        }
            }
            for (const auto& line : table())
                if (line.kind == kind && ! engineTypes.contains(juce::String(juce::CharPointer_UTF8(line.type))))
                    out.add(juce::String("a line for no type: ") + line.type);
        }
        return out;
    }
}
