// Prototyping facts (D557): the engine's and the panel's facts as plain files for an outside designer's mock-ups,
// generated from the live code so they are never wrong and never stale. Four JSON files and one Markdown file in
// docs/design/prototyping/facts/: settings.json (every parameter), modules.json (every module type per slot kind with
// its knobs), parts.json (the panel's named parts, as the MCP's read_screen and click name them, in three states),
// looks.json (Ice and Fresh, the fonts, the panel's named measures) and FACTS.md (the same in prose).
// With COOLSYNTH_WRITE_FACTS=1 the group writes them; otherwise it compares each with the committed file and fails
// with the file's name when they differ. Output is deterministic: fixed key order, at most 6 significant digits,
// UTF-8, LF, two-space indentation, a final newline; no dates, no build paths. Processors and editors on the heap
// (MSVC Debug frames); nothing goes on the screen.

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
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Voice.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Skin.h"

namespace
{
namespace prototypingFacts
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    namespace mk = coolsynth::panel::mainKnobs;
    namespace kit = coolsynth::kit;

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

    juce::String hexOf(juce::Colour c)
    {
        auto out = juce::String::formatted("#%02x%02x%02x", static_cast<int>(c.getRed()), static_cast<int>(c.getGreen()), static_cast<int>(c.getBlue()));
        if (c.getAlpha() != 255)
            out << juce::String::formatted("%02x", static_cast<int>(c.getAlpha()));
        return out;
    }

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

    struct PartFact
    {
        juce::String name, kind, setting;
        juce::StringArray states;
        juce::Rectangle<int> bounds;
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

    juce::String kindOfPart(const juce::String& name, juce::Component* c, const juce::String& value)
    {
        // read_screen's own word for it first (its line starts "button, ...", "fader, ..."), then its class, then its name
        static const juce::StringArray said { "button", "display", "text", "knob", "text field", "small box", "list", "group", "amount",
                                              "menu", "menu row", "lane", "label", "curve", "switch", "strip", "source", "socket",
                                              "row", "ring", "rest dot", "meter", "macro name", "macro handle", "keys", "hint line",
                                              "grid", "fold", "fader", "chip", "opened card", "filter row", "card", "tab", "read only",
                                              "words", "section", "chooser", "scroll mark" };
        if (const auto lead = value.upToFirstOccurrenceOf(",", false, false).trim(); said.contains(lead))
            return lead;
        if (dynamic_cast<coolsynth::controls::Knob*>(c) != nullptr)
            return "knob";
        if (dynamic_cast<juce::TextEditor*>(c) != nullptr)
            return "text field";
        if (auto* cap = dynamic_cast<coolsynth::panel::CapButton*>(c))
            return cap->switchDot ? "switch" : "button";
        const auto pieces = juce::StringArray::fromTokens(name, ".", {});
        if (pieces[0] == "card" && pieces.size() == 3)
            return "card";
        if (pieces[0] == "tab" && pieces.size() == 2)
            return "tab";
        if (name.endsWith(".lamp"))
            return "switch";
        if (name.endsWith(".name"))
            return "label"; // a knob's name under it (a click opens its box)
        if (pieces[0] == "rack")
            return "lane";
        if (dynamic_cast<coolsynth::panel::Section*>(c) != nullptr)
            return "section";
        if (dynamic_cast<coolsynth::panel::Settable*>(c) != nullptr)
            return "bar";
        if (dynamic_cast<coolsynth::panel::Choosable*>(c) != nullptr)
            return "choice";
        if (dynamic_cast<coolsynth::panel::Clickable*>(c) != nullptr)
            return "button";
        return "part";
    }

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return 0;
    }

    struct PanelFacts
    {
        // 0.25.0 (D604): no lid; heightPlay the Play view with Controls and Keys (the Editor hidden), heightOpen the panel
        // as it first opens (Controls, Editor on layer A, Keys)
        int width = 0, heightPlay = 0, heightOpen = 0;
        juce::String sound;
        std::vector<PartFact> parts;
        std::map<juce::String, int> perState;
    };

    const juce::StringArray& stateNames()
    {
        // 0.25.0 (D604): "play" (Controls, Play and Keys shown, the Editor hidden: what the closed lid was), the Editor on
        // layer A, the Matrix tab
        static const juce::StringArray names { "play", "layerA", "matrix" };
        return names;
    }

    PanelFacts panelOf()
    {
        PanelFacts facts;
        facts.sound = "Supersaw";
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        synth->setCurrentProgram(soundNamed(facts.sound));
        facts.sound = synth->getPatchName();
        // the panel as it first opens on any computer: this computer's folds and card sizes forgotten
        synth->getViewState() = coolsynth::ui::ViewState {};
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        if (panel == nullptr)
            return facts;
        panel->board().setSkin(1, true); // Ice, the look the app opens in
        panel->frameNow();
        facts.width = PanelEditor::designWidth;
        std::map<juce::String, PartFact> parts;
        const auto collect = [&](const juce::String& state)
        {
            panel->frameNow();
            panel->frameNow();
            auto& board = panel->board();
            const auto area = board.getLocalBounds();
            for (const auto& e : board.map().all())
            {
                if (e.component == nullptr || ! board.isParentOf(e.component))
                    continue;
                bool shown = true;
                for (auto* at = e.component; at != nullptr && at != &board; at = at->getParentComponent())
                    if (! at->isVisible())
                        shown = false;
                const auto r = board.getLocalArea(e.component, e.component->getLocalBounds());
                if (! shown || r.isEmpty() || r.getIntersection(area).isEmpty())
                    continue;
                auto& p = parts[e.name];
                if (p.name.isEmpty())
                {
                    p.name = e.name;
                    p.kind = kindOfPart(e.name, e.component, e.valueText ? e.valueText() : juce::String());
                    p.bounds = r;
                    if (auto* control = dynamic_cast<coolsynth::controls::SettingControl*>(e.component))
                        if (auto* parameter = control->parameter())
                            p.setting = parameter->paramID;
                }
                p.states.addIfNotAlreadyThere(state);
                ++facts.perState[state];
            }
        };
        // 0.25.0 (D604): the view switch's Play shown and Editor hidden, then Play hidden and the Editor shown on layer A
        // (a tab's click shows the Editor)
        {
            auto& board = panel->board();
            const auto& view = synth->getViewState();
            if (! view.playOpen)
                board.togglePlay();
            if (view.lidOpen)
                board.toggleLid();
        }
        collect("play");
        facts.heightPlay = panel->designHeight();
        if (synth->getViewState().playOpen)
            panel->board().togglePlay();
        (void) panel->clickForMcp("tab.layerA");
        collect("layerA");
        facts.heightOpen = panel->designHeight();
        (void) panel->clickForMcp("tab.matrix");
        collect("matrix");
        for (const auto& entry : parts)
            facts.parts.push_back(entry.second);
        std::sort(facts.parts.begin(), facts.parts.end(), [](const PartFact& a, const PartFact& b) { return a.name.compareNatural(b.name) < 0; });
        editor.reset();
        return facts;
    }

    // ---- The looks ----------------------------------------------------------------------------------------------------

    // Every colour of kit::Palette by its field name (the array `macro` apart); the test checks the struct's size against
    // this list, so a colour added to the Palette and not here fails it.
#define COOLSYNTH_FACT_COLOURS(X)                                                                                          \
    X(desk) X(panel) X(panelEdge) X(plate) X(plateEdge) X(line) X(ink) X(dim) X(number) X(numberOnKnob) X(screen)         \
    X(barGround) X(barFill) X(knobLit) X(knobMid) X(knobDark) X(knobEdge) X(pointer) X(tick) X(paleLine) X(trace)         \
    X(lampOn) X(lampOff) X(onTag) X(alarm) X(alarmOnDark) X(source) X(filter) X(effect) X(valueBand) X(envelope) X(lfo)    \
    X(strip) X(panelLit) X(live) X(floatShadow) X(boxEdge) X(capTop) X(capBottom) X(capEdge) X(capInk) X(capLit)          \
    X(capDrop) X(wellEdge) X(wellInk) X(wellName) X(wellUnit) X(wellHint) X(lensOn) X(lensHalo) X(selection) X(dash)      \
    X(keysGround) X(whiteKeyTop) X(whiteKeyBottom) X(blackKey) X(glassGround) X(glassScreen) X(glassInk) X(glassAmber)    \
    X(glassTagInk) X(glassSource) X(glassFilter) X(glassEffect) X(glassAmp) X(hotTop) X(hotBottom) X(hotEdge) X(hotInk)   \
    X(stripe) X(barFill2) X(screenInk) X(barTint) X(cellNumber) X(cellRing) X(cellDot) X(cellDotRim) X(socket) X(well)   \
    X(wellDim) X(offInk) X(amp) X(track) X(knobCap) X(hair) X(floatGround) X(raisedInner) X(raisedOuter) X(sideTabPlate)   \
    X(sideTabEdge) X(topInk) X(topDim) X(topButton) X(button) X(buttonInk) X(buttonEdge) X(tabOn) X(tabOnInk)             \
    X(ringEnvelope) X(ringLfo) X(amber) X(amberInk) X(red) X(logoSecond) X(laneSources) X(laneFilters) X(laneEffects)     \
    X(laneAmp) X(laneModulation) X(labelInk) X(keyRange) X(thumb) X(thumbEdge) X(amberOnWell) X(keyOffWell) X(barTrack) X(barAmber)    \
    X(barTick) X(barMark) X(meterTrack) X(meterFill) X(meterAmber) X(meterTick) X(meterOver) X(laneModulationHue)         \
    X(laneEnvelopeHue) X(laneIdle) X(laneIdleInk) X(lfoOnPlate) X(envelopeOnPlate) X(labelFill) X(levelFill) X(shadowInk)  \
    X(dotRing) X(optionOffInk) X(fadersLine) X(smallFill) X(combineFill) X(combineOffFill) X(offArc) X(envelopeArc)     \
    X(plateLine) X(page) X(plusFill) X(plusDash) X(plusInk) X(pinnedPlace) X(pinnedEmptyFill) X(pinnedEmptyDots)          \
    X(badgeInk) X(seqHue) X(volumeFill) X(nameWell) X(scopeTrace) X(arp) X(seqOnPlate) X(ringSeq) X(picked)

#define COOLSYNTH_FACT_FLOATS(X) X(brush) X(plateLit) X(plateNear) X(plateFar) X(floatNear) X(floatFar) X(glassLine) X(chosenFill) \
    X(buttonNear) X(tagShadow) X(patternOpacity)
#define COOLSYNTH_FACT_BOOLS(X) X(light) X(labelTabs)

    int listedColours()
    {
        int n = 0;
#define COOLSYNTH_COUNT(f) ++n;
        COOLSYNTH_FACT_COLOURS(COOLSYNTH_COUNT)
#undef COOLSYNTH_COUNT
        return n;
    }

    Json lookOf(const kit::Palette& p)
    {
        auto colours = Json::object();
#define COOLSYNTH_COLOUR(f) colours.set(#f, Json::str(hexOf(p.f)));
        COOLSYNTH_FACT_COLOURS(COOLSYNTH_COLOUR)
#undef COOLSYNTH_COLOUR
        for (std::size_t m = 0; m < p.macro.size(); ++m)
            colours.set("macro" + juce::String(static_cast<int>(m) + 1), Json::str(hexOf(p.macro[m])));
        auto sections = Json::object();
        sections.set("source", Json::str(hexOf(p.source)))
            .set("filter", Json::str(hexOf(p.filter)))
            .set("effect", Json::str(hexOf(p.effect)))
            .set("amp", Json::str(hexOf(p.amp)))
            .set("envelope", Json::str(hexOf(p.envelope)))
            .set("lfo", Json::str(hexOf(p.lfo)));
        auto lanes = Json::object();
        lanes.set("sources", Json::str(hexOf(p.laneSources)))
            .set("filters", Json::str(hexOf(p.laneFilters)))
            .set("effects", Json::str(hexOf(p.laneEffects)))
            .set("amp", Json::str(hexOf(p.laneAmp)))
            .set("modulation", Json::str(hexOf(p.laneModulation)));
        sections.set("lanes", lanes);
        auto values = Json::object();
#define COOLSYNTH_FLOAT(f) values.set(#f, Json::num(static_cast<double>(p.f)));
        COOLSYNTH_FACT_FLOATS(COOLSYNTH_FLOAT)
#undef COOLSYNTH_FLOAT
#define COOLSYNTH_BOOL(f) values.set(#f, Json::boolean(p.f));
        COOLSYNTH_FACT_BOOLS(COOLSYNTH_BOOL)
#undef COOLSYNTH_BOOL
        auto look = Json::object();
        look.set("colours", colours).set("sectionColours", sections).set("values", values);
        return look;
    }

    int weightOf(const juce::String& style)
    {
        if (style.containsIgnoreCase("extrabold"))
            return 800;
        if (style.containsIgnoreCase("semibold"))
            return 600;
        if (style.containsIgnoreCase("bold"))
            return 700;
        if (style.containsIgnoreCase("medium"))
            return 500;
        return 400;
    }

    struct FontFact
    {
        juce::String role, family, style, file;
        int weight = 400;
        std::vector<std::pair<juce::String, double>> sizes;
    };

    std::vector<FontFact> fontsOf()
    {
        namespace type = coolsynth::panel::type;
        const std::pair<kit::Face, const char*> faces[] { { kit::Face::label, "label" }, { kit::Face::labelBold, "labelBold" },
                                                          { kit::Face::title, "title" }, { kit::Face::body, "body" },
                                                          { kit::Face::stencil, "stencil" }, { kit::Face::mono, "mono" },
                                                          { kit::Face::monoBold, "monoBold" } };
        // the font files, by the name and style each holds
        std::vector<std::pair<juce::String, juce::String>> files; // "family|style", file name
        auto found = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("resources/fonts").findChildFiles(juce::File::findFiles, false, "*.ttf");
        found.sort();
        for (const auto& f : found)
        {
            juce::MemoryBlock data;
            if (! f.loadFileAsData(data))
                continue;
            if (auto face = juce::Typeface::createSystemTypefaceFor(data.getData(), data.getSize()))
                files.emplace_back(face->getName() + "|" + face->getStyle(), f.getFileName());
        }
        const std::pair<const char*, juce::Font> roles[] {
            { "type::silk", type::silk() }, { "type::cap", type::cap() }, { "type::capBig", type::capBig() },
            { "type::logo", type::logo() }, { "type::wellNumber", type::wellNumber() }, { "type::wellUnit", type::wellUnit() },
            { "type::wellName", type::wellName() }, { "type::wellNameUnit", type::wellNameUnit() }, { "type::item", type::item() },
            { "type::itemKind", type::itemKind() }, { "type::engine", type::engine() }, { "type::hint", type::hint() },
            { "type::glassName", type::glassName() }, { "type::glassLetter", type::glassLetter() }, { "type::glassTag", type::glassTag() },
            { "Knob::nameFont", coolsynth::controls::Knob::nameFont() }, { "Knob::numberFont", coolsynth::controls::Knob::numberFont() }
        };
        std::vector<FontFact> out;
        for (const auto& [face, roleName] : faces)
        {
            const auto font = kit::fontOf(face, 12.0f);
            auto typeface = font.getTypefacePtr();
            FontFact fact;
            fact.role = roleName;
            if (typeface != nullptr)
            {
                fact.family = typeface->getName();
                fact.style = typeface->getStyle();
            }
            fact.weight = weightOf(fact.style);
            for (const auto& [key, file] : files)
                if (key == fact.family + "|" + fact.style)
                    fact.file = file;
            for (const auto& [use, f] : roles)
                if (f.getTypefacePtr() == typeface)
                    fact.sizes.emplace_back(use, static_cast<double>(f.getHeightInPoints()));
            out.push_back(fact);
        }
        return out;
    }

    Json measuresOf()
    {
        namespace h = coolsynth::ui::designHeights;
        namespace lid = coolsynth::panel::closedLid;
        namespace top = coolsynth::panel::topLayout;
        namespace row = coolsynth::panel::effectsRow;
        using coolsynth::panel::Matrix;
        auto m = Json::object();
        const auto put = [&m](const char* name, double v) { m.set(name, Json::num(v)); };
        put("Board::designWidth", coolsynth::panel::Board::designWidth);
        // 0.25.0 (D604): the four views' heights (ViewState::exactDesignHeight); the lid's (topStrip, macroStrip,
        // lanesClosed, groundClosed, lidClosed, tabRow, layerOpen, keysFolded) went with the lid
        put("designHeights::stripTop", h::stripTop);
        put("designHeights::bar", h::bar);
        put("designHeights::sectionGap", h::sectionGap);
        put("designHeights::controls", h::controls);
        put("designHeights::play", h::play);
        put("designHeights::editorLanes", h::editorLanes);
        put("designHeights::hintLine", h::hintLine);
        put("designHeights::keys", h::keys);
        put("designHeights::keysHidden", h::keysHidden);
        put("designHeights::effectsToHint", h::effectsToHint);
        put("designHeights::laneGap", h::laneGap);
        // the lanes as the panel draws them since 0.34.0 (D666): 102, the Mods lane 150, the Layer lane 99, a card 4 in
        put("designHeights::lane", h::tightLane);
        put("designHeights::modulationLane", h::tightModulationLane);
        put("designHeights::layerLane", h::layerLane);
        put("designHeights::laneTopPad", h::laneTopPad);
        put("designHeights::modulatorLine", h::modulatorLine);
        put("designHeights::modulatorRowFolded", h::modulatorRowFolded);
        put("PlayStrip::height", coolsynth::panel::PlayStrip::height);
        put("PlayStrip::pinnedBarHeight", coolsynth::panel::PlayStrip::pinnedBarHeight);
        put("PlayStrip::chipFullWidth", coolsynth::panel::PlayStrip::chipFullWidth);
        put("HintLine::height", coolsynth::panel::HintLine::height);
        put("KeysRow::height", coolsynth::panel::KeysRow::height);
        // the top bar, the top card and the bar under it (TopLayout.h)
        put("topLayout::left", top::left);
        put("topLayout::right", top::right);
        put("topLayout::topBarHeight", top::topBarHeight);
        put("topLayout::cardTop", top::cardTop);
        put("topLayout::cardBottom", top::cardBottom);
        put("topLayout::cardPad", top::cardPad);
        put("topLayout::platesBottom", top::platesBottom);
        put("topLayout::fadersWidth", top::fadersWidth);
        put("topLayout::platesGap", top::platesGap);
        put("topLayout::lowRowTop", top::lowRowTop);       // 0.34.0 (D667): the low row (0.33.0's stripBarTop)
        put("topLayout::lowRowHeight", top::lowRowHeight); // (0.33.0's stripBarHeight)
        put("topLayout::navLeft", top::navLeft);
        put("topLayout::barTop", top::barTop);
        put("topLayout::barPlateHeight", top::barPlateHeight);
        put("topLayout::barPad", top::barPad);
        put("topLayout::buttonHeight", top::buttonHeight);
        put("topLayout::middlePlateWidth", top::middlePlateWidth);
        put("topLayout::navGroupGap", top::navGroupGap);
        put("topLayout::pinnedLaneHeight", top::pinnedLaneHeight);
        put("topLayout::playLanesHeight", top::playLanesHeight);
        // the sound list's popup (D604)
        put("SoundList::plateHeight", coolsynth::panel::SoundList::plateHeight);
        put("SoundList::visibleRows", coolsynth::panel::SoundList::visibleRows);
        // the Play view's lanes (ClosedLid.h keeps its name)
        put("closedLid::lanesTop (Controls shown)", lid::lanesTop);
        put("closedLid::laneHeight", lid::laneHeight);
        put("closedLid::left", lid::left);
        put("closedLid::right", lid::right);
        put("closedLid::gap", lid::gap);
        put("closedLid::pad", lid::pad);
        put("closedLid::labelWidth", lid::labelWidth);
        put("closedLid::labelGap", lid::labelGap);
        put("closedLid::cardInset", lid::cardInset);
        put("closedLid::cardHeight", lid::cardHeight);
        put("closedLid::chordWidth", lid::chordWidth);
        put("effectsRow::base (a card's width without knobs)", row::base);
        put("effectsRow::pitch (a card's width per knob)", row::pitch);
        put("effectsRow::gap", row::gap);
        put("effectsRow::slimWidth", row::slimWidth);
        put("effectsRow::tabWidth", row::tabWidth);
        put("windowMeasure::cardWidth", kit::windowMeasure::cardWidth);
        put("windowMeasure::screenWidth", kit::windowMeasure::screenWidth);
        put("windowMeasure::screenHeight", kit::windowMeasure::screenHeight);
        put("kit::screenCorner", kit::screenCorner);
        put("screens::boxWidth", coolsynth::panel::screens::boxWidth);
        put("screens::boxHeight", coolsynth::panel::screens::boxHeight);
        put("SourceStrip::laneX", coolsynth::panel::SourceStrip::laneX);
        put("SourceStrip::laneWidth", coolsynth::panel::SourceStrip::laneWidth);
        put("SourceStrip::labelWidth", coolsynth::panel::SourceStrip::labelWidth);
        put("SourceStrip::stripWidth", coolsynth::panel::SourceStrip::stripWidth);
        put("SourceStrip::chipsX", coolsynth::panel::SourceStrip::chipsX);
        put("SourceStrip::chipWidth", coolsynth::panel::SourceStrip::chipWidth);
        put("SourceStrip::chipMin", coolsynth::panel::SourceStrip::chipMin);
        put("SourceStrip::chipGap", coolsynth::panel::SourceStrip::chipGap);
        put("SourceStrip::chipHeight", coolsynth::panel::SourceStrip::chipHeight);
        put("SourceStrip::addWidth", coolsynth::panel::SourceStrip::addWidth);
        put("SourceStrip::lineStep", coolsynth::panel::SourceStrip::lineStep);
        put("ModulatorRow::plateHeight", coolsynth::panel::ModulatorRow::plateHeight);
        put("ModulatorRow::foldHeight", coolsynth::panel::ModulatorRow::foldHeight);
        put("ModulatorRow::plateWidth", coolsynth::panel::ModulatorRow::plateWidth);
        put("Matrix::Grid::columnWidth", Matrix::Grid::columnWidth);
        put("Matrix::Grid::rowHeight", Matrix::Grid::rowHeight);
        put("Matrix::Grid::knob", Matrix::Grid::knob);
        put("Matrix::Grid::socketRadius", Matrix::Grid::socketRadius);
        put("Matrix::Grid::ringRadius", Matrix::Grid::ringRadius);
        put("Menu::rowHeight", coolsynth::panel::Menu::rowHeight);
        // 0.33.0 (D661): the big screens and the LFO editor, and the handles' 8 px rule (PictureEdit.h)
        {
            using coolsynth::panel::Unfolded;
            using coolsynth::panel::LfoScreen;
            namespace pe = coolsynth::panel::pictureEdit;
            put("Unfolded::bigWidth", Unfolded::bigWidth);
            put("Unfolded::bigHeight", Unfolded::bigHeight);
            put("Unfolded::bigPictureX", Unfolded::bigPictureX);
            put("Unfolded::bigPictureY", Unfolded::bigPictureY);
            put("Unfolded::bigPictureW", Unfolded::bigPictureW);
            put("Unfolded::bigPictureH", Unfolded::bigPictureH);
            put("Unfolded::bigKnobX (the first knob's centre)", Unfolded::bigKnobX);
            put("Unfolded::bigKnobY", Unfolded::bigKnobY);
            put("Unfolded::bigPitch", Unfolded::bigPitch);
            put("Unfolded::bigRowPitch", Unfolded::bigRowPitch);
            put("LfoScreen::pictureX", LfoScreen::pictureX);
            put("LfoScreen::pictureY", LfoScreen::pictureY);
            put("LfoScreen::pictureW", LfoScreen::pictureW);
            put("LfoScreen::pictureH", LfoScreen::pictureH);
            put("LfoScreen::shapesY", LfoScreen::shapesY);
            put("LfoScreen::shapeButtonHeight", LfoScreen::shapeButtonHeight);
            put("pictureEdit::handleGap (a card's picture edits at this gap or more)", pe::handleGap);
            put("pictureEdit::mostGrid", pe::mostGrid);
            put("LfoDrawnShape::mostPoints", coolsynth::synth::v3::LfoDrawnShape::mostPoints);
        }
        put("Knob::nameSize", coolsynth::controls::Knob::nameSize);
        put("Knob::numberSize", coolsynth::controls::Knob::numberSize);
        put("Knob::markRingWidth", coolsynth::controls::Knob::markRingWidth);
        put("Knob::learnTagWidth", coolsynth::controls::Knob::learnTagWidth);
        put("Knob::learnTagHeight", coolsynth::controls::Knob::learnTagHeight);
        // the knob's drawing at the three sizes Draw.h names (58 the Play strip's, 44 a card's, 18 a very narrow card's)
        auto knobs = Json::object();
        for (const float size : { 58.0f, 44.0f, 18.0f })
        {
            const auto g = kit::knobGeometry(kit::KnobLook { size, 0.0f, juce::Colour(), false });
            auto one = Json::object();
            one.set("outer", Json::num(g.outer)).set("cap", Json::num(g.cap)).set("middle", Json::num(g.middle)).set("width", Json::num(g.width))
                .set("pointerFrom", Json::num(g.pointerFrom)).set("pointerTo", Json::num(g.pointerTo)).set("pointerWidth", Json::num(g.pointerWidth))
                .set("dot", Json::num(g.dot)).set("liveDot", Json::num(g.liveDot)).set("pin", Json::num(g.pin));
            knobs.set("size " + juce::String(juce::roundToInt(size)), one);
        }
        m.set("kit::knobGeometry", knobs);
        return m;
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

    Json partsJson(const PanelFacts& panel)
    {
        auto root = versioned();
        auto size = Json::object();
        size.set("width", Json::num(panel.width)).set("heightPlay", Json::num(panel.heightPlay)).set("heightOpen", Json::num(panel.heightOpen));
        root.set("panel", size);
        root.set("sound", Json::str(panel.sound));
        root.set("look", Json::str("ice"));
        root.set("states", Json::strings(stateNames()));
        auto list = Json::array();
        for (const auto& p : panel.parts)
        {
            auto one = Json::object();
            one.set("name", Json::str(p.name)).set("kind", Json::str(p.kind)).set("states", Json::strings(p.states));
            if (p.setting.isNotEmpty())
                one.set("setting", Json::str(p.setting));
            auto bounds = Json::array();
            bounds.add(Json::num(p.bounds.getX())).add(Json::num(p.bounds.getY())).add(Json::num(p.bounds.getWidth())).add(Json::num(p.bounds.getHeight()));
            one.set("bounds", bounds);
            list.add(one);
        }
        root.set("parts", list);
        return root;
    }

    Json looksJson(const std::vector<FontFact>& fonts)
    {
        auto root = versioned();
        auto looks = Json::object();
        looks.set("ice", lookOf(kit::ice())).set("fresh", lookOf(kit::fresh()));
        root.set("looks", looks);
        auto list = Json::object();
        for (const auto& f : fonts)
        {
            auto one = Json::object();
            one.set("family", Json::str(f.family)).set("style", Json::str(f.style)).set("file", Json::str(f.file)).set("weight", Json::num(f.weight));
            auto sizes = Json::array();
            for (const auto& [use, px] : f.sizes)
            {
                auto s = Json::object();
                s.set("use", Json::str(use)).set("px", Json::num(px));
                sizes.add(s);
            }
            one.set("sizesUsed", sizes);
            list.set(f.role, one);
        }
        root.set("fonts", list);
        root.set("measures", measuresOf());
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

    std::string factsText(const std::vector<SettingFact>& settings, const std::vector<KindFact>& kinds, const std::vector<SettingFact>& extras,
                          const PanelFacts& panel, const std::vector<FontFact>& fonts)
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
        line("- parts.json: the panel's named parts, the names the app's MCP server reads and clicks, with kind, the setting each moves and its bounds in the 1280-wide panel's pixels.");
        line("  - Three states of the bar's view switch: Controls, Play and Keys shown with the Editor hidden (play), Controls, the Editor on layer A and Keys, as the panel first opens (layerA), "
             "the Matrix tab (matrix); the sound " + md(panel.sound) + ", the Ice look.");
        line("- looks.json: the two looks, Ice and Fresh, every colour by the code's name; the fonts with their files and sizes; the panel's named measures.");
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
        line("- Parts: " + std::to_string(panel.parts.size()) + " names in all.");
        for (const auto& state : stateNames())
        {
            const auto found = panel.perState.find(state);
            line("  - " + md(state) + ": " + std::to_string(found != panel.perState.end() ? found->second : 0));
        }
        line("- Panel: " + std::to_string(panel.width) + " wide, " + std::to_string(panel.heightPlay) + " high in the play state, "
             + std::to_string(panel.heightOpen) + " as it first opens.");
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
        line("");
        line("## The fonts");
        line("");
        for (const auto& f : fonts)
        {
            line("- " + md(f.role) + ": " + md(f.family) + " " + md(f.style) + ", weight " + std::to_string(f.weight) + ", " + md(f.file));
            if (! f.sizes.empty())
            {
                std::string sizes;
                for (const auto& [use, px] : f.sizes)
                    sizes += (sizes.empty() ? "" : ", ") + md(use) + " " + numberText(px);
                line("  - sizes used (px): " + sizes);
            }
        }
        line("");
        line("## The panel's parts by state");
        line("");
        line("Grouped by the name's first part; kinds, settings and bounds are in parts.json.");
        for (const auto& state : stateNames())
        {
            line("");
            line("### " + md(state));
            line("");
            juce::StringArray heads;
            std::map<juce::String, juce::StringArray> byHead;
            for (const auto& p : panel.parts)
                if (p.states.contains(state))
                {
                    const auto head = p.name.upToFirstOccurrenceOf(".", false, false);
                    heads.addIfNotAlreadyThere(head);
                    byHead[head].add(p.name);
                }
            for (const auto& head : heads)
                line("- " + md(head) + ": " + md(byHead[head].joinIntoString(", ")));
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
        const auto panel = pf::panelOf();
        const auto fonts = pf::fontsOf();

        expect(settings.size() > 1000, "every parameter: " + juce::String(static_cast<int>(settings.size())));
        expectEquals(static_cast<int>(kinds.size()), 4, "four slot kinds");
        expect(! panel.parts.empty(), "the panel's parts");
        for (const auto& s : settings)
            expect(s.group != "other", s.id + " has no group in the id scheme");
        // every colour of the Palette listed (the array macro, 11 floats and 2 bools besides): what the struct holds beyond
        // them is at most the padding after the two bools, 3 bytes each; a colour left out is 4 more
        {
            const int fields = static_cast<int>(sizeof(juce::Colour)) * (pf::listedColours() + 8) + static_cast<int>(sizeof(float)) * 11
                               + static_cast<int>(sizeof(bool)) * 2;
            const int beyond = static_cast<int>(sizeof(coolsynth::kit::Palette)) - fields;
            expect(beyond >= 0 && beyond <= 6, "a colour of kit::Palette is missing from COOLSYNTH_FACT_COLOURS (" + juce::String(beyond) + " bytes unlisted)");
        }
        for (const auto& f : fonts)
            expect(f.file.isNotEmpty(), "the font file of " + f.role);

        beginTest("The facts' lane heights are the panel's: the editor's lanes add up from them");
        {
            const auto m = pf::measuresOf();
            const auto of = [&m](const char* key)
            {
                for (std::size_t i = 0; i < m.keys.size(); ++i)
                    if (m.keys[i] == key)
                        return m.items[i].value;
                return -1.0;
            };
            expectEquals(of("designHeights::editorLanes"), 5.0 * of("designHeights::laneGap") + of("designHeights::layerLane")
                                                               + 3.0 * of("designHeights::lane") + of("designHeights::modulationLane"));
            expect(of("designHeights::laneTopPad") > 0.0, "a card's distance from its lane's top");
        }

        const std::vector<std::pair<juce::String, std::string>> files {
            { "settings.json", pf::jsonText(pf::settingsJson(settings)) },
            { "modules.json", pf::jsonText(pf::modulesJson(kinds, extras)) },
            { "parts.json", pf::jsonText(pf::partsJson(panel)) },
            { "looks.json", pf::jsonText(pf::looksJson(fonts)) },
            { "FACTS.md", pf::factsText(settings, kinds, extras, panel, fonts) },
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
                const auto committed = file.loadFileAsString().replace("\r\n", "\n");
                expect(committed == made, fileName + " differs from the code: run the group Prototyping facts with COOLSYNTH_WRITE_FACTS=1 and commit the result");
                if (committed != made)
                {
                    // the first line that differs, both ways, so a run on another system (the Mac's) names what it reads
                    // differently without its files
                    const auto a = juce::StringArray::fromLines(committed), b = juce::StringArray::fromLines(made);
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
