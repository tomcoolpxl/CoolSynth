// Prototyping facts (D557): the engine's facts as plain files for an outside designer's mock-ups, generated from the
// live code so they are never wrong and never stale. Two JSON files and one Markdown file in
// docs/design/prototyping/facts/: settings.json (every parameter), modules.json (every module type per slot kind with
// its knobs) and FACTS.md (the same in prose).
// With COOLSYNTH_WRITE_FACTS=1 the group writes them; otherwise it compares each with the committed file and fails
// with the file's name when they differ. Output is deterministic: fixed key order, at most 6 significant digits,
// UTF-8, LF, two-space indentation, a final newline; no dates, no build paths. The processor on the heap (MSVC Debug
// frames); nothing goes on the screen.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/CardSettings.h"
#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Voice.h"

namespace
{
namespace prototypingFacts
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    namespace mk = coolsynth::ui::mainKnobs;

    // ---- A small ordered JSON value and its writer ----------------------------------------------------------------

    struct Json
    {
        enum class Type { null, boolean, number, string, array, object };
        Type type = Type::null;
        bool flag = false;
        double value = 0.0;
        juce::String text;
        std::vector<Json> items;        // an array's items, an object's values
        std::vector<juce::String> keys; // an object's keys, in order

        static Json none() { return {}; }
        static Json boolean(bool b) { Json j; j.type = Type::boolean; j.flag = b; return j; }
        static Json num(double v) { Json j; j.type = Type::number; j.value = v; return j; }
        static Json str(const juce::String& s) { Json j; j.type = Type::string; j.text = s; return j; }
        static Json array() { Json j; j.type = Type::array; return j; }
        static Json object() { Json j; j.type = Type::object; return j; }
        static Json strings(const juce::StringArray& list)
        {
            auto j = array();
            for (const auto& s : list)
                j.add(str(s));
            return j;
        }
        Json& add(Json v) { items.push_back(std::move(v)); return *this; }
        Json& set(const juce::String& key, Json v) { keys.push_back(key); items.push_back(std::move(v)); return *this; }
        [[nodiscard]] bool scalar() const noexcept { return type != Type::array && type != Type::object; }
    };

    std::string numberText(double v)
    {
        if (! std::isfinite(v))
            return "null";
        if (v == 0.0)
            return "0";
        char buffer[48];
        if (std::abs(v) < 1.0e15 && v == std::floor(v))
            std::snprintf(buffer, sizeof buffer, "%.0f", v);
        else
            std::snprintf(buffer, sizeof buffer, "%.6g", v);
        return buffer;
    }

    std::string quoted(const juce::String& s)
    {
        const std::string bytes = s.toStdString(); // UTF-8
        std::string out = "\"";
        for (const unsigned char c : bytes)
        {
            switch (c)
            {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20)
                    {
                        char buffer[8];
                        std::snprintf(buffer, sizeof buffer, "\\u%04x", static_cast<unsigned int>(c));
                        out += buffer;
                    }
                    else
                        out += static_cast<char>(c);
            }
        }
        return out + "\"";
    }

    /** The value on one line; false as soon as it passes `limit` characters. */
    bool oneLine(const Json& j, std::string& out, std::size_t limit)
    {
        switch (j.type)
        {
            case Json::Type::null: out += "null"; break;
            case Json::Type::boolean: out += j.flag ? "true" : "false"; break;
            case Json::Type::number: out += numberText(j.value); break;
            case Json::Type::string: out += quoted(j.text); break;
            case Json::Type::array:
                if (j.items.empty())
                    out += "[]";
                else
                {
                    out += "[ ";
                    for (std::size_t i = 0; i < j.items.size(); ++i)
                    {
                        if (i > 0)
                            out += ", ";
                        if (! oneLine(j.items[i], out, limit))
                            return false;
                    }
                    out += " ]";
                }
                break;
            case Json::Type::object:
                if (j.items.empty())
                    out += "{}";
                else
                {
                    out += "{ ";
                    for (std::size_t i = 0; i < j.items.size(); ++i)
                    {
                        if (i > 0)
                            out += ", ";
                        out += quoted(j.keys[i]) + ": ";
                        if (out.size() > limit || ! oneLine(j.items[i], out, limit))
                            return false;
                    }
                    out += " }";
                }
                break;
        }
        return out.size() <= limit;
    }

    constexpr std::size_t lineWidth = 160;

    /** Two-space indentation; whatever fits in the line's width on one line; an array of plain values wrapped. */
    void writeJson(const Json& j, std::string& out, std::size_t indent, std::size_t used)
    {
        std::string line;
        if (j.scalar())
        {
            (void) oneLine(j, line, std::numeric_limits<std::size_t>::max());
            out += line;
            return;
        }
        if (oneLine(j, line, used < lineWidth ? lineWidth - used : 0))
        {
            out += line;
            return;
        }
        const std::string pad(indent + 2, ' ');
        if (j.type == Json::Type::array)
        {
            out += "[\n";
            // short plain values (numbers, choices) wrapped as words are; anything longer one to a line
            const bool plain = std::all_of(j.items.begin(), j.items.end(), [](const Json& item)
            {
                std::string one;
                return item.scalar() && oneLine(item, one, 32);
            });
            if (plain)
            {
                std::string row = pad;
                for (std::size_t i = 0; i < j.items.size(); ++i)
                {
                    std::string one;
                    (void) oneLine(j.items[i], one, std::numeric_limits<std::size_t>::max());
                    if (i + 1 < j.items.size())
                        one += ",";
                    if (row.size() > pad.size() && row.size() + 1 + one.size() > lineWidth)
                    {
                        out += row + "\n";
                        row = pad;
                    }
                    if (row.size() > pad.size())
                        row += " ";
                    row += one;
                }
                out += row + "\n";
            }
            else
                for (std::size_t i = 0; i < j.items.size(); ++i)
                {
                    out += pad;
                    writeJson(j.items[i], out, indent + 2, pad.size());
                    out += i + 1 < j.items.size() ? ",\n" : "\n";
                }
            out += std::string(indent, ' ') + "]";
            return;
        }
        out += "{\n";
        for (std::size_t i = 0; i < j.items.size(); ++i)
        {
            const std::string head = pad + quoted(j.keys[i]) + ": ";
            out += head;
            writeJson(j.items[i], out, indent + 2, head.size());
            out += i + 1 < j.items.size() ? ",\n" : "\n";
        }
        out += std::string(indent, ' ') + "}";
    }

    std::string jsonText(const Json& root)
    {
        std::string out;
        writeJson(root, out, 0, 0);
        return out + "\n";
    }

    juce::String utf8(const char* s) { return juce::String(juce::CharPointer_UTF8(s != nullptr ? s : "")); }

    // ---- The facts --------------------------------------------------------------------------------------------------

    struct SettingFact
    {
        juce::String id, name, group, layer, kind, unit;
        double min = 0.0, max = 0.0;
        std::optional<double> def;
        juce::StringArray choices;
        // the indexes of the choices the app's menus and switches offer (pv::offersChoice: Play Mode's Kit is not), where
        // it offers fewer than it has; empty when it offers every one
        std::vector<int> offered;
        bool generic = false;
        juce::StringArray shown; // the text at min and max, where the number shown is not the stored one
    };

    struct KnobFact
    {
        juce::String slot, id, name, lettered, unit, skew;
        double min = 0.0, max = 1.0, def = 0.0;
        juce::StringArray choices;
        bool blends = false; // its choices name stops on a continuous value it blends between (pv::blendsBetweenNames)
        juce::StringArray shown; // 0.22.0: the slot's text at its lowest and highest value, with the type set (Reverb's Size)
    };

    struct TypeFact
    {
        juce::String type, shownName;
        std::map<juce::String, juce::String> shownNames;
        int index = 0;
        std::vector<KnobFact> knobs;
        bool hasCard = false;
        juce::StringArray cardKnobs;
        // 0.22.0: a filter's card in the first slot, P1, shows the Env knob second (pX.voice.env2ToP1, WP34 bundle 2)
        juce::StringArray firstSlotCardKnobs;
        juce::String firstSlotEnvId;
        juce::StringArray restKnobs; // 0.22.0: behind the card's arrow, in order (VA's Level, Pan, Unison, Detune...)
    };

    struct KindFact
    {
        juce::String key, words;
        juce::StringArray slots;
        std::vector<TypeFact> types;
    };

    const juce::StringArray& idScheme()
    {
        static const juce::StringArray lines {
            "pA. / pB.: layer A / layer B (layer \"A\" or \"B\"); an id without either belongs to the whole sound (layer null)",
            "pX.g1-g3: the layer's sources (group source)",
            "pX.p1-p3: the layer's filters and shapers (group filter)",
            "pX.i1-i6: the layer's effects (group effect)",
            "f1-f6: the master effects, after the layers are mixed (group masterEffect)",
            "<slot>.type: the slot's type, one of modules.json's types for that slot kind; Off is a type",
            "<slot>.p1-p12 (pN of a slot): generic knob whose meaning follows the slot's type, see modules.json (generic true, "
            "stored 0 to 1, its name and range the type's)",
            "<slot>.on: the slot's switch; pX.gN.level, .pan, .oct, .semi, .fine, .key, .combine, .amount, .norm: every source "
            "slot's own settings (modules.json sourceExtras)",
            "pX.env1-env3: the layer's envelopes, env1 the amp envelope (group envelope)",
            "pX.lfo1, pX.lfo2: per-voice LFOs (group lfo); pX.glfo1, pX.glfo2: the layer's global LFOs (group layerLfo)",
            "pX.genv: the layer's global envelope (group layerEnvelope)",
            "pX.step: the step sequencer (group stepSequencer); pX.chaos: the chaos source (group chaos)",
            "pX.follow: the layer's envelope follower, Input, Attack, Release and Gain (group follower)",
            "pX.voice: glide, drift and the like (group voice); pX.play: mode, voices, unison, bend (group play)",
            "pX.mix: the layer's volume (the layer fader moves mix.level), pan, transpose, fine, key and velocity range, effects share (group mix)",
            "pX.mod1-mod24: the modulation matrix's rows; pX.fx1-fx8: the effect routes (both group matrix)",
            "chord: the sound's chord, chord.on its switch, chord.type its choice, Custom 1 to 3's notes chord.n1-n5, chord.c2.n1-n5, chord.c3.n1-n5 (group chord)",
            "arp*: the sound's arpeggiator; arpLayers: the layers it plays, A, B or A+B (group arp)",
            "macro1-macro8: the sound's macros (group macro)",
            "part.*: between the layers: mode, velocity split, balance, detune, spread (group mix, layer null)",
            "masterGainDb, brightness, space, volumeFx, volumeMaster, masterBoost and arpInternalTempoBpm "
            "(the tempo while no host plays): the sound's master settings (group master)",
            "anything else: group other"
        };
        return lines;
    }

    const juce::StringArray& unitNotes()
    {
        static const juce::StringArray lines {
            "%: stored 0 to 1 and shown times 100 (0.25 is 25 %)",
            "Hz: shown as kHz from 1000; ms: shown as s from 1000",
            "st: semitones; ct: cents; dB: decibels",
            "an empty unit: a plain number, a choice or a switch",
            "shown (settings.json): the text at min and at max, given where the number shown is not the stored one (a volume "
            "fader's 0 to 1 shown in dB)"
        };
        return lines;
    }

    bool numbered(const juce::String& head, const char* stem)
    {
        const juce::String s(stem);
        return head.startsWith(s) && head.length() > s.length() && head.substring(s.length()).containsOnly("0123456789");
    }

    juce::String groupOf(const juce::String& id)
    {
        const bool layered = id.startsWith("pA.") || id.startsWith("pB.");
        const auto rest = layered ? id.substring(3) : id;
        const auto head = rest.upToFirstOccurrenceOf(".", false, false);
        if (layered)
        {
            if (numbered(head, "g"))
                return "source";
            if (numbered(head, "p"))
                return "filter";
            if (numbered(head, "i"))
                return "effect";
            if (numbered(head, "env"))
                return "envelope";
            if (numbered(head, "lfo"))
                return "lfo";
            if (numbered(head, "glfo"))
                return "layerLfo";
            if (head == "genv")
                return "layerEnvelope";
            if (head == "step")
                return "stepSequencer";
            if (head == "chaos")
                return "chaos";
            if (head == "follow")
                return "follower"; // 0.27.0
            if (head == "voice")
                return "voice";
            if (head == "play")
                return "play";
            if (head == "mix")
                return "mix";
            if (numbered(head, "mod") || numbered(head, "fx"))
                return "matrix";
            return "other";
        }
        if (numbered(head, "f"))
            return "masterEffect";
        if (numbered(head, "macro"))
            return "macro";
        if (head == "chord")
            return "chord";
        if (head == "part")
            return "mix";
        if (head == "arpInternalTempoBpm" || head == "masterGainDb" || head == "brightness" || head == "space" || head.startsWith("volume")
            || head == "masterBoost" || head == "soundOwnTempo") // 0.23.0: a sound's own tempo, beside the tempo
            return "master";
        if (head.startsWith("arp"))
            return "arp";
        return "other";
    }

    /** The unit a parameter's text shows after its number ("25 %", "632.5 Hz"), or empty. */
    juce::String unitOfText(const juce::String& text)
    {
        const auto t = text.trim();
        int i = (t.startsWithChar('-') || t.startsWithChar('+')) ? 1 : 0;
        int digits = 0;
        while (i < t.length() && (juce::CharacterFunctions::isDigit(t[i]) || t[i] == '.'))
        {
            if (juce::CharacterFunctions::isDigit(t[i]))
                ++digits;
            ++i;
        }
        if (digits == 0)
            return {};
        const auto rest = t.substring(i).trim();
        if (rest.isEmpty() || rest.containsChar(' ') || rest.length() > 4)
            return {};
        return rest == "kHz" ? juce::String("Hz") : rest;
    }

    /** True when a text shows `stored` as its number: as it is, times 100 (%) or in thousands (kHz, s). */
    bool textShows(const juce::String& text, double stored)
    {
        const auto t = text.trim();
        int i = (t.startsWithChar('-') || t.startsWithChar('+')) ? 1 : 0;
        const int start = i;
        while (i < t.length() && (juce::CharacterFunctions::isDigit(t[i]) || t[i] == '.'))
            ++i;
        if (i == start)
            return false;
        const double shown = t.substring(0, i).getDoubleValue();
        const auto rest = t.substring(i).trim();
        juce::Array<double> candidates { stored };
        if (rest == "%")
            candidates.add(stored * 100.0);
        if (rest == "kHz" || rest == "s")
            candidates.add(stored / 1000.0);
        for (const double c : candidates)
            if (std::abs(shown - c) <= std::max(0.02 * std::abs(c), 0.051))
                return true;
        return false;
    }

    juce::String unitWord(sv3::Unit unit)
    {
        switch (unit)
        {
            case sv3::Unit::hertz: return "Hz";
            case sv3::Unit::milliseconds: return "ms";
            case sv3::Unit::decibels: return "dB";
            case sv3::Unit::semitones: return "st";
            case sv3::Unit::cents: return "ct";
            case sv3::Unit::percent: return "%";
            case sv3::Unit::generic:
            case sv3::Unit::choice: break;
        }
        return {};
    }

    juce::String skewWord(sv3::Skew skew)
    {
        switch (skew)
        {
            case sv3::Skew::logarithmic: return "logarithmic";
            case sv3::Skew::squared: return "squared";
            case sv3::Skew::linear: break;
        }
        return "linear";
    }

    std::vector<SettingFact> settingsOf(SynthAudioProcessor& synth)
    {
        std::vector<SettingFact> out;
        for (auto* raw : synth.getParameters())
        {
            auto* p = dynamic_cast<juce::RangedAudioParameter*>(raw);
            if (p == nullptr)
                continue;
            SettingFact s;
            s.id = p->paramID;
            s.group = groupOf(s.id);
            s.layer = s.id.startsWith("pA.") ? "A" : s.id.startsWith("pB.") ? "B" : "";
            if (auto* macro = dynamic_cast<pv::MacroParameter*>(p))
            {
                // the fixed name and the knob's own value, whatever sound the processor opened with and whatever the knob
                // is a pin to (5 to 8: Glide, Brightness, Space, Volume by default)
                (void) macro->setSoundName({});
                macro->setTarget(nullptr);
            }
            const auto range = p->getNormalisableRange();
            s.min = range.start;
            s.max = range.end;
            if (dynamic_cast<pv::GenericSlotParameter*>(p) != nullptr)
            {
                // its name and range follow the slot's type: the place and the slot's knob number, stored 0 to 1
                s.generic = true;
                s.kind = "float";
                // "A Filter 2 Param 7" (0.30.0: no bare slot code such as "P2" in a name)
                s.name = pv::hostNameOf(s.id, "Param " + s.id.fromLastOccurrenceOf(".p", false, false), 128);
                out.push_back(s);
                continue;
            }
            s.name = p->getName(128);
            const float ownDefault = pv::ownDefaultOf(*p);
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p))
            {
                s.kind = "choice";
                s.choices = choice->choices;
                for (int k = 0; k < s.choices.size(); ++k)
                    if (pv::offersChoice(*p, k))
                        s.offered.push_back(k);
                if (static_cast<int>(s.offered.size()) == s.choices.size())
                    s.offered.clear();
                s.def = juce::roundToInt(p->convertFrom0to1(ownDefault));
            }
            else if (dynamic_cast<juce::AudioParameterBool*>(p) != nullptr)
            {
                s.kind = "bool";
                s.def = ownDefault >= 0.5f ? 1.0 : 0.0;
            }
            else if (dynamic_cast<juce::AudioParameterInt*>(p) != nullptr)
            {
                s.kind = "int";
                s.def = juce::roundToInt(p->convertFrom0to1(ownDefault));
            }
            else
            {
                s.kind = "float";
                s.def = p->convertFrom0to1(ownDefault);
                for (const float at : { 0.0f, ownDefault, 1.0f })
                    if (s.unit = unitOfText(p->getText(at, 128)); s.unit.isNotEmpty())
                        break;
                if (! textShows(p->getText(0.0f, 128), s.min) || ! textShows(p->getText(1.0f, 128), s.max))
                {
                    s.shown.add(p->getText(0.0f, 128));
                    s.shown.add(p->getText(1.0f, 128));
                }
            }
            out.push_back(s);
        }
        return out;
    }

    struct KindSpec
    {
        const char* key;
        const char* words;
        const char* letter;
        bool layered;
        int slots;
        sv3::SlotTypeTable table;
        mk::Kind cardKind;
        int section;
        const char* probe;
    };

    std::vector<KindFact> modulesOf(SynthAudioProcessor& synth)
    {
        auto& state = synth.getValueTreeState();
        const KindSpec specs[] {
            { "source", "Sources", "g", true, pv::partGeneratorSlots, sv3::GeneratorSlot::typeTable(), mk::Kind::source, 0, "pA.g1" },
            { "filter", "Filters and shapers", "p", true, pv::partProcessorSlots, sv3::ProcessorSlot::typeTable(), mk::Kind::filter, 1, "pA.p1" },
            { "effect", "A layer's effects", "i", true, pv::partInsertSlots, sv3::insertTypeTable(), mk::Kind::effect, 3, "pA.i1" },
            { "masterEffect", "Master effects", "f", false, pv::masterEffectSlots, sv3::insertTypeTable(), mk::Kind::effect, 3, "f1" },
        };
        std::vector<KindFact> out;
        for (const auto& spec : specs)
        {
            KindFact kind;
            kind.key = spec.key;
            kind.words = spec.words;
            for (int s = 1; s <= spec.slots; ++s)
                kind.slots.add(juce::String(spec.letter) + juce::String(s));
            auto* typeParameter = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(juce::String(spec.probe) + ".type"));
            for (int t = 0; t < spec.table.count; ++t)
            {
                if (typeParameter != nullptr && ! coolsynth::parameters::v3::offersType(*typeParameter, t))
                    continue; // 0.21.0 (D590): the source types that left, offered by no menu; their numbers stay taken
                const auto& d = spec.table.descriptor(t);
                TypeFact type;
                type.type = utf8(d.name);
                type.index = t;
                type.shownName = coolsynth::ui::names::shownType(spec.section, type.type);
                // the panel's words for its knobs: the slot set to the type, as a card reads it
                std::map<juce::String, std::pair<juce::String, juce::String>> panelNames; // "p3": name, lettered
                if (typeParameter != nullptr)
                {
                    typeParameter->setValueNotifyingHost(typeParameter->convertTo0to1(static_cast<float>(t)));
                    const auto shown = mk::panelWords(mk::settingsOf(state, spec.cardKind, spec.probe, type.type), spec.cardKind, type.type);
                    const auto note = [&](const mk::Setting& one)
                    {
                        if (one.id.startsWith(juce::String(spec.probe) + ".p"))
                            panelNames[one.id.fromLastOccurrenceOf(".", false, false)] = { one.name, one.lettered };
                    };
                    for (const auto& one : shown.main)
                        note(one);
                    for (const auto& one : shown.rest)
                        note(one);
                    type.hasCard = mk::find(spec.cardKind, type.type) != nullptr && t != 0;
                    if (type.hasCard)
                        for (const auto& one : shown.main)
                            if (one.id.isNotEmpty())
                                type.cardKnobs.add(one.name);
                    if (type.hasCard)
                        for (const auto& one : shown.rest)
                            if (one.id.isNotEmpty())
                                type.restKnobs.add(one.name);
                    if (type.hasCard && spec.cardKind == mk::Kind::filter)
                    {
                        for (const auto& one : shown.main) // 0.34.0 (D664): no Env on the first filter's card (Env Amount is Filter Env's)
                            if (one.id.isNotEmpty())
                                type.firstSlotCardKnobs.add(one.name);
                        type.firstSlotEnvId = {}; // 0.34.0 (D664): none; Env Amount (mk::egIntId) is on Filter Env
                    }
                }
                for (int k = 0; k < d.usedParams; ++k)
                {
                    const auto& p = d.params[static_cast<std::size_t>(k)];
                    KnobFact knob;
                    knob.slot = "p" + juce::String(k + 1);
                    knob.id = utf8(p.id);
                    knob.name = utf8(p.name);
                    if (const auto found = panelNames.find(knob.slot); found != panelNames.end())
                    {
                        knob.name = found->second.first;
                        if (found->second.second.isNotEmpty() && found->second.second != knob.name)
                            knob.lettered = found->second.second;
                    }
                    knob.min = p.min;
                    knob.max = p.max;
                    knob.def = p.def;
                    knob.unit = unitWord(p.unit);
                    knob.skew = skewWord(p.skew);
                    knob.blends = pv::blendsBetweenNames(p);
                    if (p.options != nullptr)
                        knob.choices = juce::StringArray::fromTokens(utf8(p.options), "|", {});
                    else if (auto* slotParameter = state.getParameter(juce::String(spec.probe) + "." + knob.slot); slotParameter != nullptr && typeParameter != nullptr)
                    {
                        const auto low = slotParameter->getText(0.0f, 128), high = slotParameter->getText(1.0f, 128);
                        if (! textShows(low, knob.min) || ! textShows(high, knob.max))
                            knob.shown.addArray(juce::StringArray { low, high });
                    }
                    type.knobs.push_back(knob);
                }
                kind.types.push_back(type);
            }
            if (typeParameter != nullptr)
                typeParameter->setValueNotifyingHost(static_cast<juce::AudioProcessorParameter*>(typeParameter)->getDefaultValue());
            out.push_back(kind);
        }
        // a type shown under two names by slot kind (Drive: "Saturator" as a shaper, "Distortion" as an effect)
        std::map<juce::String, std::map<juce::String, juce::String>> shownBy;
        for (const auto& kind : out)
            for (const auto& type : kind.types)
                shownBy[type.type][kind.key] = type.shownName;
        for (auto& kind : out)
            for (auto& type : kind.types)
            {
                const auto& names = shownBy[type.type];
                juce::StringArray distinct;
                for (const auto& entry : names)
                    distinct.addIfNotAlreadyThere(entry.second);
                if (distinct.size() > 1)
                    type.shownNames = names;
            }
        return out;
    }

    // ---- The files ----------------------------------------------------------------------------------------------------

    Json versioned()
    {
        auto j = Json::object();
        j.set("version", Json::str(COOLSYNTH_BUILD_VERSION));
        return j;
    }

    Json settingsJson(const std::vector<SettingFact>& settings)
    {
        auto root = versioned();
        root.set("count", Json::num(static_cast<double>(settings.size())));
        root.set("idScheme", Json::strings(idScheme()));
        root.set("unitNotes", Json::strings(unitNotes()));
        auto list = Json::array();
        for (const auto& s : settings)
        {
            auto one = Json::object();
            one.set("id", Json::str(s.id)).set("name", Json::str(s.name)).set("group", Json::str(s.group))
                .set("layer", s.layer.isEmpty() ? Json::none() : Json::str(s.layer)).set("kind", Json::str(s.kind))
                .set("min", Json::num(s.min)).set("max", Json::num(s.max)).set("default", s.def ? Json::num(*s.def) : Json::none())
                .set("unit", Json::str(s.unit));
            if (! s.shown.isEmpty())
                one.set("shown", Json::strings(s.shown));
            if (s.kind == "choice")
                one.set("choices", Json::strings(s.choices));
            if (! s.offered.empty())
            {
                auto offered = Json::array();
                for (const int k : s.offered)
                    offered.add(Json::num(static_cast<double>(k)));
                one.set("offered", offered);
            }
            if (s.generic)
                one.set("generic", Json::boolean(true));
            list.add(one);
        }
        root.set("settings", list);
        return root;
    }

    Json knobJson(const KnobFact& k)
    {
        auto one = Json::object();
        one.set("slot", Json::str(k.slot)).set("id", Json::str(k.id)).set("name", Json::str(k.name));
        if (k.lettered.isNotEmpty())
            one.set("lettered", Json::str(k.lettered));
        one.set("min", Json::num(k.min)).set("max", Json::num(k.max)).set("default", Json::num(k.def)).set("unit", Json::str(k.unit))
            .set("skew", Json::str(k.skew));
        if (! k.choices.isEmpty())
            one.set("choices", Json::strings(k.choices));
        if (k.blends)
            one.set("blends", Json::boolean(true));
        if (! k.shown.isEmpty())
            one.set("shown", Json::strings(k.shown));
        return one;
    }

    Json modulesJson(const std::vector<KindFact>& kinds, const std::vector<SettingFact>& extras)
    {
        auto root = versioned();
        root.set("unitNotes", Json::strings(unitNotes()));
        auto slotKinds = Json::object();
        for (const auto& kind : kinds)
        {
            auto types = Json::array();
            for (const auto& t : kind.types)
            {
                auto one = Json::object();
                one.set("type", Json::str(t.type)).set("shownName", Json::str(t.shownName));
                if (! t.shownNames.empty())
                {
                    auto names = Json::object();
                    for (const auto& [k, shown] : t.shownNames)
                        names.set(k, Json::str(shown));
                    one.set("shownNames", names);
                }
                one.set("index", Json::num(t.index));
                auto knobs = Json::array();
                for (const auto& k : t.knobs)
                    knobs.add(knobJson(k));
                one.set("knobs", knobs);
                if (t.hasCard)
                    one.set("cardKnobs", Json::strings(t.cardKnobs));
                if (! t.restKnobs.isEmpty())
                    one.set("restKnobs", Json::strings(t.restKnobs));
                if (! t.firstSlotCardKnobs.isEmpty())
                    one.set("firstSlotCardKnobs", Json::strings(t.firstSlotCardKnobs)).set("firstSlotEnv", Json::str(t.firstSlotEnvId));
                types.add(one);
            }
            auto one = Json::object();
            one.set("slots", Json::strings(kind.slots)).set("types", types);
            slotKinds.set(kind.key, one);
        }
        root.set("slotKinds", slotKinds);
        auto list = Json::array();
        for (const auto& s : extras)
        {
            auto one = Json::object();
            one.set("suffix", Json::str(s.id.fromLastOccurrenceOf(".", false, false))).set("name", Json::str(s.name)).set("kind", Json::str(s.kind))
                .set("min", Json::num(s.min)).set("max", Json::num(s.max)).set("default", s.def ? Json::num(*s.def) : Json::none())
                .set("unit", Json::str(s.unit));
            if (! s.shown.isEmpty())
                one.set("shown", Json::strings(s.shown));
            if (s.kind == "choice")
                one.set("choices", Json::strings(s.choices));
            list.add(one);
        }
        root.set("sourceExtras", list);
        return root;
    }

    // ---- FACTS.md ---------------------------------------------------------------------------------------------------

    std::string md(const juce::String& s) { return s.toStdString(); }

    std::string rangeText(const SettingFact& s)
    {
        if (s.kind == "bool")
            return "off or on, default " + std::string(s.def && *s.def > 0.5 ? "on" : "off");
        if (s.kind == "choice")
        {
            const int shown = std::min(12, s.choices.size());
            juce::StringArray first;
            for (int i = 0; i < shown; ++i)
                first.add(s.choices[i]);
            std::string out = "choice of " + std::to_string(s.choices.size()) + ": " + md(first.joinIntoString(", "));
            if (s.choices.size() > shown)
                out += " and " + std::to_string(s.choices.size() - shown) + " more";
            if (s.def)
                out += "; default " + md(s.choices[juce::roundToInt(*s.def)]);
            return out;
        }
        std::string out = numberText(s.min) + " to " + numberText(s.max) + (s.unit.isNotEmpty() ? " " + md(s.unit) : "");
        if (s.def)
            out += ", default " + numberText(*s.def);
        if (s.shown.size() == 2)
            out += " (shown " + md(s.shown[0]) + " to " + md(s.shown[1]) + ")";
        return out;
    }

    std::string factsText(const std::vector<SettingFact>& settings, const std::vector<KindFact>& kinds, const std::vector<SettingFact>& extras)
    {
        std::string out;
        const auto line = [&out](const std::string& s) { out += s + "\n"; };
        line("# CoolSynth's facts for prototypes");
        line("");
        line("Version " + std::string(COOLSYNTH_BUILD_VERSION) + ".");
        line("Generated from the code by the test group \"Prototyping facts\" (tests/PrototypingFactsTests.cpp): never edit by hand.");
        line("After a change to the code, run that group with COOLSYNTH_WRITE_FACTS=1 and commit the result; without it the group fails while a file is stale.");
        line("");
        line("## The files");
        line("");
        line("- settings.json: every parameter of the plugin, in the host's order: id, the name a DAW shows, group, layer, kind, range, default, unit, choices; offered: the indexes of the choices the app offers, where it offers fewer (Play Mode's Kit is not).");
        line("- modules.json: every module type per slot kind (sources, filters and shapers, a layer's effects, master effects) with its knobs, as the engine describes them and the panel names them; blends: a knob whose choices name stops on a value it blends between (VA's Shape).");
        line("  - cardKnobs: the knobs a card shows at normal size, in the card's order.");
        line("  - firstSlotCardKnobs: a filter's card in P1, the Env knob second; firstSlotEnv is the setting Env moves (layer A's id).");
        line("  - restKnobs: the knobs behind a card's arrow, in order; shown: a setting's words at its lowest and highest value.");
        line("  - sourceExtras: the settings every source slot has besides its type's knobs.");
        line("- FACTS.md: this page, the same facts in short lines.");
        line("");
        line("## Reading an id");
        line("");
        for (const auto& s : idScheme())
            line("- " + md(s));
        line("");
        line("Units:");
        line("");
        for (const auto& s : unitNotes())
            line("- " + md(s));
        line("");
        line("## Counts");
        line("");
        line("- " + std::to_string(settings.size()) + " settings.");
        {
            std::map<juce::String, int> byGroup;
            for (const auto& s : settings)
                ++byGroup[s.group];
            for (const auto& [group, n] : byGroup)
                line("  - " + md(group) + ": " + std::to_string(n));
        }
        for (const auto& kind : kinds)
            line("- " + md(kind.key) + " slots (" + md(kind.slots.joinIntoString(", ")) + "): " + std::to_string(kind.types.size()) + " types, Off included.");
        line("");
        line("## Module types and their knobs");
        line("");
        line("Each type: its stored name, the name the panel shows, its index in the type choice, then its knobs p1, p2 ... in order.");
        line("A sub-line gives the card's knobs at normal size, in the card's order.");
        for (std::size_t k = 0; k < kinds.size(); ++k)
        {
            const auto& kind = kinds[k];
            line("");
            line("### " + md(kind.words) + " (" + md(kind.key) + ": " + md(kind.slots.joinIntoString(", ")) + ")");
            line("");
            // master effects: the same types as a layer's effects, said once
            if (k > 0 && kind.types.size() == kinds[k - 1].types.size())
            {
                bool same = true;
                for (std::size_t t = 0; t < kind.types.size() && same; ++t)
                    same = kind.types[t].type == kinds[k - 1].types[t].type && kind.types[t].shownName == kinds[k - 1].types[t].shownName
                           && kind.types[t].knobs.size() == kinds[k - 1].types[t].knobs.size();
                if (same)
                {
                    line("- The same types and knobs as " + md(kinds[k - 1].key) + ".");
                    continue;
                }
            }
            for (const auto& t : kind.types)
            {
                juce::StringArray knobNames;
                for (const auto& knob : t.knobs)
                    knobNames.add(knob.name);
                std::string head = "- " + md(t.type);
                if (t.shownName != t.type)
                    head += ", shown as " + md(t.shownName);
                head += " (index " + std::to_string(t.index) + ")";
                line(head + (knobNames.isEmpty() ? ": no knobs" : ": " + md(knobNames.joinIntoString(", "))));
                if (t.hasCard && ! t.cardKnobs.isEmpty())
                    line("  - card: " + md(t.cardKnobs.joinIntoString(", ")));
                if (! t.restKnobs.isEmpty())
                    line("  - behind the arrow: " + md(t.restKnobs.joinIntoString(", ")));
                for (const auto& knob : t.knobs)
                    if (! knob.shown.isEmpty())
                        line("  - " + md(knob.name) + " reads " + md(knob.shown.joinIntoString(" to ")));
                if (! t.firstSlotCardKnobs.isEmpty())
                    line("  - card in P1: " + md(t.firstSlotCardKnobs.joinIntoString(", ")) + " (Env is " + md(t.firstSlotEnvId) + ")");
            }
        }
        line("");
        line("### Every source slot's own settings (sourceExtras)");
        line("");
        for (const auto& s : extras)
            line("- " + md(s.id.fromLastOccurrenceOf(".", false, false)) + ": " + md(s.name) + ", " + rangeText(s));
        line("");
        line("## Settings outside the slots");
        line("");
        line("Layer A's are listed; layer B has the same under pB. Matrix rows mod2 to mod24, effect routes fx2 to fx8 and steps s2 to s16");
        line("have the same fields as the first.");
        const juce::StringArray slotGroups { "source", "filter", "effect", "masterEffect" };
        juce::StringArray groupsInOrder;
        for (const auto& s : settings)
            if (! slotGroups.contains(s.group))
                groupsInOrder.addIfNotAlreadyThere(s.group);
        const auto repeated = [](const juce::String& id)
        {
            // pA.mod7.amount, pA.fx3.dst, pA.step.s9, pA.step.slide9: shown by their first only
            const auto rest = id.substring(3);
            const auto head = rest.upToFirstOccurrenceOf(".", false, false);
            if ((numbered(head, "mod") && head != "mod1") || (numbered(head, "fx") && head != "fx1"))
                return true;
            if (head == "step")
            {
                const auto field = rest.fromFirstOccurrenceOf(".", false, false);
                return (numbered(field, "s") && field != "s1") || (numbered(field, "slide") && field != "slide1");
            }
            return false;
        };
        for (const auto& group : groupsInOrder)
        {
            line("");
            line("### " + md(group));
            line("");
            for (const auto& s : settings)
            {
                if (s.group != group || s.layer == "B" || (s.layer == "A" && repeated(s.id)))
                    continue;
                line("- " + md(s.id) + ": " + md(s.name) + ", " + rangeText(s));
            }
        }
        return out;
    }
}
}

class PrototypingFactsTests final : public juce::UnitTest
{
public:
    PrototypingFactsTests() : juce::UnitTest("Prototyping facts", "CoolSynth") {}

    void runTest() override
    {
        namespace pf = prototypingFacts;
        beginTest("The facts files follow the code (docs/design/prototyping/facts)");

        // the engine's facts from a processor of their own: its slots' types are set in turn
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto settings = pf::settingsOf(*synth);
        std::vector<pf::SettingFact> extras;
        for (const auto& s : settings)
            if (s.id.startsWith("pA.g1.") && ! s.generic && ! s.id.endsWith(".type"))
            {
                auto one = s;
                if (auto* p = synth->getValueTreeState().getParameter(s.id))
                    one.name = coolsynth::parameters::v3::settingNameOf(*p);
                // the slot's place out of a name that holds it ("A Source 1 On": "On")
                if (const auto place = coolsynth::parameters::v3::hostPlaceOf(s.id) + " "; one.name.startsWith(place))
                    one.name = one.name.substring(place.length());
                extras.push_back(one);
            }
        const auto kinds = pf::modulesOf(*synth);
        synth.reset();

        expect(settings.size() > 1000, "every parameter: " + juce::String(static_cast<int>(settings.size())));
        expectEquals(static_cast<int>(kinds.size()), 4, "four slot kinds");
        for (const auto& s : settings)
            expect(s.group != "other", s.id + " has no group in the id scheme");

        const std::vector<std::pair<juce::String, std::string>> files {
            { "settings.json", pf::jsonText(pf::settingsJson(settings)) },
            { "modules.json", pf::jsonText(pf::modulesJson(kinds, extras)) },
            { "FACTS.md", pf::factsText(settings, kinds, extras) },
        };
        const auto folder = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("docs/design/prototyping/facts");
        const bool write = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WRITE_FACTS", {}) == "1";
        for (const auto& [fileName, text] : files)
        {
            const auto made = juce::String::fromUTF8(text.data(), static_cast<int>(text.size()));
            const auto file = folder.getChildFile(fileName);
            if (write)
            {
                (void) folder.createDirectory();
                expect(file.replaceWithText(made, false, false, "\n"), "could not write " + file.getFullPathName());
                logMessage("wrote " + fileName + ", " + juce::String(static_cast<int>(text.size())) + " bytes");
            }
            else
            {
                // the version line (JSON's "version", FACTS.md's "Version x.y.z.") is the build's, written but not
                // compared: the facts follow the code, and a release does not make them stale (0.43.0)
                const auto unversioned = [](const juce::String& text)
                {
                    auto lines = juce::StringArray::fromLines(text);
                    for (auto& l : lines)
                        if (l.trimStart().startsWith("\"version\": ") || (l.startsWith("Version ") && l.endsWith(".")))
                            l = "(version)";
                    return lines.joinIntoString("\n");
                };
                const auto committed = unversioned(file.loadFileAsString().replace("\r\n", "\n"));
                const auto madeHere = unversioned(made);
                expect(committed == madeHere, fileName + " differs from the code: run the group Prototyping facts with COOLSYNTH_WRITE_FACTS=1 and commit the result");
                if (committed != madeHere)
                {
                    // the first line that differs, both ways, so a run on another system (the Mac's) names what it reads
                    // differently without its files
                    const auto a = juce::StringArray::fromLines(committed), b = juce::StringArray::fromLines(madeHere);
                    for (int i = 0; i < juce::jmax(a.size(), b.size()); ++i)
                        if (a[i] != b[i])
                        {
                            logMessage(fileName + " line " + juce::String(i + 1) + ": committed '" + a[i].substring(0, 300) + "', made '" + b[i].substring(0, 300)
                                       + "' (" + juce::String(a.size()) + " and " + juce::String(b.size()) + " lines)");
                            break;
                        }
                }
            }
        }
    }
};

static PrototypingFactsTests prototypingFactsTests;
