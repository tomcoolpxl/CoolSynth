#include "SlotClipboard.h"

#include <map>

#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/PatchState.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/ModMatrix.h"

namespace coolsynth::ui::clip
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using Kind = Spot::Kind;

        constexpr char copyTag[] = "COOLSYNTH_COPY";
        const juce::String dot { juce::CharPointer_UTF8(" \xc2\xb7 ") };

        juce::String layerPrefix(int layer) { return layer == 1 ? "pB" : "pA"; }
        juce::String layerLetter(int layer) { return layer == 1 ? "B" : "A"; }
        pv::Part partOf(int layer) { return layer == 1 ? pv::Part::b : pv::Part::a; }

        bool inProgram = false;
        juce::String programText;

        /** Every ranged parameter whose id starts with `start`, by the rest of its id. */
        std::map<juce::String, juce::RangedAudioParameter*> parametersUnder(SynthAudioProcessor& synth, const juce::String& start)
        {
            std::map<juce::String, juce::RangedAudioParameter*> out;
            for (auto* base : synth.getParameters())
                if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(base); p != nullptr && p->paramID.startsWith(start))
                    out.emplace(p->paramID.substring(start.length()), p);
            return out;
        }

        /** A choice or a value, set as a plain value; inside performUndoableEdit, no gesture of its own. */
        void setPlain(juce::RangedAudioParameter& p, float plain)
        {
            if (const float normalised = p.convertTo0to1(plain); p.getValue() != normalised)
                p.setValueNotifyingHost(normalised);
        }

        void setNormalised(juce::RangedAudioParameter& p, float normalised)
        {
            if (p.getValue() != normalised)
                p.setValueNotifyingHost(normalised);
        }

        /** A setting's start for the slot's type now: a generic one's from its type, the rest their own. */
        float startOf(juce::RangedAudioParameter& p)
        {
            if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(&p))
                return generic->currentTypeDefault();
            return p.getDefaultValue();
        }

        juce::AudioParameterChoice* typeOf(SynthAudioProcessor& synth, const Spot& s)
        {
            return s.slot() ? dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(s.prefix() + ".type")) : nullptr;
        }

        std::unique_ptr<juce::XmlElement> parse(const juce::String& text)
        {
            auto x = juce::parseXML(text);
            if (x == nullptr || ! x->hasTagName(copyTag) || x->getIntAttribute("version", -1) != coolsynth::presets::patchFormatVersion)
                return nullptr;
            return x;
        }

        // ---- the routings that end in a slot ------------------------------------------------------------------------

        /** A matrix row or an effect route of a layer. */
        struct Row
        {
            bool matrix = true;
            int layer = 0, index = 0; // index 1-based
            [[nodiscard]] juce::String id(const char* field) const
            {
                return matrix ? pv::matrixParameterId(partOf(layer), index, field) : pv::effectRouteParameterId(partOf(layer), index, field);
            }
        };

        /** What a row holds, its destination inside its slot ("Param 3", "Pitch"). */
        struct Held
        {
            int src = 0, via = 0, curve = 0;
            float amount = 0.0f;
            juce::String within;
            int layer = 0; // the row's layer
        };

        const juce::StringArray& destinationNames(bool matrix) { return matrix ? pv::modDestinationNames() : pv::effectDestinationNames(); }
        bool reachedByMatrix(const Spot& s) { return s.kind == Kind::source || s.kind == Kind::filter; }

        float plain(SynthAudioProcessor& synth, const juce::String& id)
        {
            auto* p = synth.getValueTreeState().getParameter(id);
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
        }

        void setPlainId(SynthAudioProcessor& synth, const juce::String& id, float value)
        {
            if (auto* p = synth.getValueTreeState().getParameter(id))
                setPlain(*p, value);
        }

        /** The layers whose rows can end in the slot: its own, or both for a master effect. */
        std::vector<int> layersReaching(const Spot& s)
        {
            if (s.kind == Kind::master)
                return { 0, 1 };
            return { s.layer };
        }

        /** Every row of the kind that reaches the slot whose destination is in it. */
        std::vector<std::pair<Row, Held>> rowsEndingIn(SynthAudioProcessor& synth, const Spot& s)
        {
            std::vector<std::pair<Row, Held>> out;
            if (! s.slot())
                return out;
            const bool matrix = reachedByMatrix(s);
            const auto& names = destinationNames(matrix);
            const auto start = s.code() + " ";
            for (const int layer : layersReaching(s))
                for (int i = 1; i <= (matrix ? sv3::matrixSlotCount : sv3::effectRouteCount); ++i)
                {
                    const Row r { matrix, layer, i };
                    const auto dst = names[juce::roundToInt(plain(synth, r.id("dst")))];
                    if (! dst.startsWith(start))
                        continue;
                    out.push_back({ r, { juce::roundToInt(plain(synth, r.id("src"))), juce::roundToInt(plain(synth, r.id("via"))),
                                         juce::roundToInt(plain(synth, r.id("curve"))), plain(synth, r.id("amount")), dst.substring(start.length()), layer } });
                }
            return out;
        }

        bool rowFree(SynthAudioProcessor& synth, const Row& r)
        {
            return juce::roundToInt(plain(synth, r.id("src"))) == 0 && juce::roundToInt(plain(synth, r.id("dst"))) == 0 && plain(synth, r.id("amount")) == 0.0f;
        }

        void clearRow(SynthAudioProcessor& synth, const Row& r)
        {
            for (const char* field : { "src", "dst", "amount", "via", "curve" })
                setPlainId(synth, r.id(field), 0.0f);
        }

        /** Writes a held row into the slot, in a free row of the layer: false when it has none or the slot has no such
            destination. A row the same as one there (source and destination) is there already: true, nothing made. */
        bool place(SynthAudioProcessor& synth, const Held& h, const Spot& to)
        {
            const bool matrix = reachedByMatrix(to);
            const int destination = destinationNames(matrix).indexOf(to.code() + " " + h.within);
            if (destination <= 0)
                return false;
            const int layer = to.kind == Kind::master ? h.layer : to.layer;
            const int count = matrix ? sv3::matrixSlotCount : sv3::effectRouteCount;
            for (int i = 1; i <= count; ++i)
            {
                const Row r { matrix, layer, i };
                if (juce::roundToInt(plain(synth, r.id("src"))) == h.src && juce::roundToInt(plain(synth, r.id("dst"))) == destination)
                    return true;
            }
            for (int i = 1; i <= count; ++i)
                if (const Row r { matrix, layer, i }; rowFree(synth, r))
                {
                    setPlainId(synth, r.id("src"), static_cast<float>(h.src));
                    setPlainId(synth, r.id("dst"), static_cast<float>(destination));
                    setPlainId(synth, r.id("amount"), h.amount);
                    setPlainId(synth, r.id("via"), static_cast<float>(h.via));
                    setPlainId(synth, r.id("curve"), static_cast<float>(h.curve));
                    return true;
                }
            return false;
        }

        juce::String leftOut(int count)
        {
            if (count == 0)
                return {};
            return "; " + juce::String(count) + (count == 1 ? " modulation" : " modulations") + " left out: no free row";
        }

        // ---- a slot's settings as text and back -----------------------------------------------------------------------

        juce::String typeNameOf(SynthAudioProcessor& synth, const Spot& s)
        {
            auto* type = typeOf(synth, s);
            return type != nullptr ? type->getCurrentChoiceName() : juce::String();
        }

        /** The spot's settings, type, file and (with modulation) routings, as one element. */
        std::unique_ptr<juce::XmlElement> describe(SynthAudioProcessor& synth, const Spot& s, bool withModulation)
        {
            auto x = std::make_unique<juce::XmlElement>(copyTag);
            x->setAttribute("version", coolsynth::presets::patchFormatVersion);
            x->setAttribute("what", s.family());
            x->setAttribute("from", s.label());
            if (s.slot())
                x->setAttribute("type", typeNameOf(synth, s));
            for (const auto& [id, p] : parametersUnder(synth, s.prefix() + "."))
            {
                auto* e = x->createNewChildElement("PARAM");
                e->setAttribute("id", id);
                e->setAttribute("value", p->convertFrom0to1(p->getValue()));
            }
            if (s.kind == Kind::source)
                if (const auto file = synth.getUserFile(s.layer, s.index); file.isNotEmpty())
                {
                    auto* e = x->createNewChildElement("FILE");
                    e->setAttribute("name", file);
                    e->setAttribute("gainDb", synth.getUserFileGain(s.layer, s.index));
                }
            if (withModulation)
                for (const auto& [row, held] : rowsEndingIn(synth, s))
                {
                    auto* e = x->createNewChildElement("ROUTE");
                    e->setAttribute("src", held.src);
                    e->setAttribute("dst", held.within);
                    e->setAttribute("amount", held.amount);
                    e->setAttribute("via", held.via);
                    e->setAttribute("curve", held.curve);
                    e->setAttribute("layer", held.layer);
                }
            return x;
        }

        /** Sets the spot from a description: its type by name, each setting it names, the others to the type's start,
            a source's file. Inside performUndoableEdit. */
        void apply(SynthAudioProcessor& synth, const juce::XmlElement& x, const Spot& to)
        {
            if (auto* type = typeOf(synth, to))
                if (const int index = type->choices.indexOf(x.getStringAttribute("type")); index >= 0)
                    setPlain(*type, static_cast<float>(index));
            std::map<juce::String, float> values;
            for (auto* e : x.getChildWithTagNameIterator("PARAM"))
                values[e->getStringAttribute("id")] = static_cast<float>(e->getDoubleAttribute("value"));
            for (const auto& [id, p] : parametersUnder(synth, to.prefix() + "."))
            {
                if (id == "type")
                    continue;
                if (const auto found = values.find(id); found != values.end())
                    setPlain(*p, found->second);
                else
                    setNormalised(*p, startOf(*p));
            }
            if (to.kind == Kind::source)
            {
                const auto* file = x.getChildByName("FILE");
                synth.setUserFile(to.layer, to.index, file != nullptr ? file->getStringAttribute("name") : juce::String());
                if (file != nullptr)
                    synth.setUserFileGain(to.layer, to.index, static_cast<float>(file->getDoubleAttribute("gainDb")));
            }
        }

        std::vector<Held> routesOf(const juce::XmlElement& x)
        {
            std::vector<Held> out;
            for (auto* e : x.getChildWithTagNameIterator("ROUTE"))
                out.push_back({ e->getIntAttribute("src"), e->getIntAttribute("via"), e->getIntAttribute("curve"),
                                static_cast<float>(e->getDoubleAttribute("amount")), e->getStringAttribute("dst"),
                                juce::jlimit(0, 1, e->getIntAttribute("layer")) });
            return out;
        }

        /** The spot's name with its type, as the notices say it: "A · P2 Ladder", "B · LFO 1". */
        juce::String named(SynthAudioProcessor& synth, const Spot& s)
        {
            const auto type = typeNameOf(synth, s);
            return s.label() + (type.isNotEmpty() && type != "Off" ? " " + type : juce::String());
        }
    }

    // ---- Spot -----------------------------------------------------------------------------------------------------

    juce::String Spot::prefix() const
    {
        const auto layerStart = layerPrefix(layer) + ".";
        switch (kind)
        {
            case Kind::source:         return layerStart + "g" + juce::String(index);
            case Kind::filter:         return layerStart + "p" + juce::String(index);
            case Kind::insert:         return layerStart + "i" + juce::String(index);
            case Kind::master:         return "f" + juce::String(index);
            case Kind::envelope:       return layerStart + "env" + juce::String(index);
            case Kind::globalEnvelope: return layerStart + "genv";
            case Kind::lfo:            return layerStart + "lfo" + juce::String(index);
            case Kind::globalLfo:      return layerStart + "glfo" + juce::String(index);
            case Kind::step:           return layerStart + "step";
        }
        return {};
    }

    juce::String Spot::code() const
    {
        switch (kind)
        {
            case Kind::source:         return "G" + juce::String(index);
            case Kind::filter:         return "P" + juce::String(index);
            case Kind::insert:         return "I" + juce::String(index);
            case Kind::master:         return "F" + juce::String(index);
            case Kind::envelope:       return "Env " + juce::String(index);
            case Kind::globalEnvelope: return "Global Env";
            case Kind::lfo:            return "LFO " + juce::String(index);
            case Kind::globalLfo:      return "Global LFO " + juce::String(index);
            case Kind::step:           return "Step Seq";
        }
        return {};
    }

    juce::String Spot::label() const
    {
        return (kind == Kind::master ? juce::String("Master") : layerLetter(layer)) + dot + code();
    }

    juce::String Spot::family() const
    {
        switch (kind)
        {
            case Kind::source:         return "source";
            case Kind::filter:         return "filter or shaper";
            case Kind::insert:
            case Kind::master:         return "effect";
            case Kind::envelope:       return "envelope";
            case Kind::globalEnvelope: return "global envelope";
            case Kind::lfo:
            case Kind::globalLfo:      return "LFO";
            case Kind::step:           return "step sequencer";
        }
        return {};
    }

    std::optional<Spot> Spot::ofCard(const juce::String& code, int layer)
    {
        if (code.length() != 2)
            return std::nullopt;
        const int index = code.substring(1).getIntValue();
        Spot s;
        s.layer = juce::jlimit(0, 1, layer);
        s.index = index;
        switch (code[0])
        {
            case 'G': s.kind = Kind::source; return index >= 1 && index <= pv::partGeneratorSlots ? std::optional<Spot>(s) : std::nullopt;
            case 'P': s.kind = Kind::filter; return index >= 1 && index <= pv::partProcessorSlots ? std::optional<Spot>(s) : std::nullopt;
            case 'I': s.kind = Kind::insert; return index >= 1 && index <= pv::partInsertSlots ? std::optional<Spot>(s) : std::nullopt;
            case 'F': s.kind = Kind::master; return index >= 1 && index <= pv::masterEffectSlots ? std::optional<Spot>(s) : std::nullopt;
            default: return std::nullopt;
        }
    }

    std::optional<Spot> Spot::ofSource(const juce::String& key, int layer)
    {
        Spot s;
        s.layer = juce::jlimit(0, 1, layer);
        const int last = key.getTrailingIntValue();
        if (key.startsWith("env") && last >= 1 && last <= pv::partEnvelopes) { s.kind = Kind::envelope; s.index = last; }
        else if (key == "genv") s.kind = Kind::globalEnvelope;
        else if (key.startsWith("lfo") && last >= 1 && last <= pv::partLocalLfos) { s.kind = Kind::lfo; s.index = last; }
        else if (key.startsWith("glfo") && last >= 1 && last <= pv::partGlobalLfos) { s.kind = Kind::globalLfo; s.index = last; }
        else if (key == "step") s.kind = Kind::step;
        else
            return std::nullopt;
        return s;
    }

    // ---- the clipboard --------------------------------------------------------------------------------------------

    void setText(const juce::String& t)
    {
        if (inProgram)
            programText = t;
        else
            juce::SystemClipboard::copyTextToClipboard(t);
    }

    juce::String text() { return inProgram ? programText : juce::SystemClipboard::getTextFromClipboard(); }

    void keepInProgramForTesting()
    {
        inProgram = true;
        programText = {};
    }

    // ---- copy and paste -------------------------------------------------------------------------------------------

    juce::String copy(SynthAudioProcessor& synth, const Spot& s, bool withModulation)
    {
        return describe(synth, s, withModulation && s.slot())->toString();
    }

    juce::String copyLayer(SynthAudioProcessor& synth, int layer)
    {
        layer = juce::jlimit(0, 1, layer);
        juce::XmlElement x(copyTag);
        x.setAttribute("version", coolsynth::presets::patchFormatVersion);
        x.setAttribute("what", "layer");
        const auto& sound = synth.layerSound(layer);
        x.setAttribute("name", sound.name);
        x.setAttribute("program", sound.program);
        x.setAttribute("mySound", sound.mySound.getFullPathName());
        for (const auto& [id, p] : parametersUnder(synth, layerPrefix(layer) + "."))
        {
            auto* e = x.createNewChildElement("PARAM");
            e->setAttribute("id", id);
            e->setAttribute("value", p->convertFrom0to1(p->getValue()));
        }
        for (int slot = 1; slot <= pv::partGeneratorSlots; ++slot)
            if (const auto file = synth.getUserFile(layer, slot); file.isNotEmpty())
            {
                auto* e = x.createNewChildElement("FILE");
                e->setAttribute("slot", slot);
                e->setAttribute("name", file);
                e->setAttribute("gainDb", synth.getUserFileGain(layer, slot));
            }
        return x.toString();
    }

    juce::String familyOf(const juce::String& text)
    {
        const auto x = parse(text);
        return x != nullptr ? x->getStringAttribute("what") : juce::String();
    }

    bool fits(SynthAudioProcessor& synth, const juce::String& text, const Spot& to)
    {
        const auto x = parse(text);
        if (x == nullptr || x->getStringAttribute("what") != to.family())
            return false;
        if (! to.slot())
            return true;
        auto* type = typeOf(synth, to);
        return type != nullptr && type->choices.contains(x->getStringAttribute("type"));
    }

    bool paste(SynthAudioProcessor& synth, const juce::String& text, const Spot& to, juce::String& said)
    {
        const auto x = parse(text);
        if (x == nullptr)
        {
            said = "Paste: the clipboard holds no CoolSynth copy";
            return false;
        }
        if (! fits(synth, text, to))
        {
            said = "Paste: the clipboard holds " + juce::String(x->getStringAttribute("what") == "effect" ? "an " : "a ")
                   + x->getStringAttribute("what") + ", not " + (to.family() == "effect" ? "an " : "a ") + to.family();
            if (x->getStringAttribute("what") == to.family())
                said = "Paste: " + to.label() + " takes no " + x->getStringAttribute("type");
            return false;
        }
        int dropped = 0;
        synth.performUndoableEdit("Paste " + to.label(), [&]
        {
            apply(synth, *x, to);
            if (to.slot())
                for (const auto& held : routesOf(*x))
                    if (! place(synth, held, to))
                        ++dropped;
        });
        synth.structureChanged();
        said = "Pasted " + x->getStringAttribute("from") + (x->getStringAttribute("type").isNotEmpty() ? " " + x->getStringAttribute("type") : juce::String())
               + " into " + to.label() + leftOut(dropped);
        return true;
    }

    bool pasteLayer(SynthAudioProcessor& synth, const juce::String& text, int layer, juce::String& said)
    {
        layer = juce::jlimit(0, 1, layer);
        const auto x = parse(text);
        if (x == nullptr || x->getStringAttribute("what") != "layer")
        {
            said = "Paste: the clipboard holds no layer";
            return false;
        }
        synth.performUndoableEdit("Paste into layer " + layerLetter(layer), [&]
        {
            std::map<juce::String, float> values;
            for (auto* e : x->getChildWithTagNameIterator("PARAM"))
                values[e->getStringAttribute("id")] = static_cast<float>(e->getDoubleAttribute("value"));
            const auto all = parametersUnder(synth, layerPrefix(layer) + ".");
            // the types first, so each generic setting reads its own type's range
            for (const auto& [id, p] : all)
                if (id.endsWith(".type"))
                    if (const auto found = values.find(id); found != values.end())
                        setPlain(*p, found->second);
            for (const auto& [id, p] : all)
                if (! id.endsWith(".type"))
                {
                    if (const auto found = values.find(id); found != values.end())
                        setPlain(*p, found->second);
                    else
                        setNormalised(*p, startOf(*p));
                }
            for (int slot = 1; slot <= pv::partGeneratorSlots; ++slot)
                synth.setUserFile(layer, slot, {});
            for (auto* e : x->getChildWithTagNameIterator("FILE"))
                if (const int slot = e->getIntAttribute("slot"); slot >= 1 && slot <= pv::partGeneratorSlots)
                {
                    synth.setUserFile(layer, slot, e->getStringAttribute("name"));
                    synth.setUserFileGain(layer, slot, static_cast<float>(e->getDoubleAttribute("gainDb")));
                }
            const juce::File mySound = x->getStringAttribute("mySound").isNotEmpty() ? juce::File(x->getStringAttribute("mySound")) : juce::File();
            synth.setLayerSound(layer, x->getIntAttribute("program", -1), mySound.existsAsFile() ? mySound : juce::File(), x->getStringAttribute("name"));
        });
        synth.structureChanged();
        said = "Pasted " + (x->getStringAttribute("name").isNotEmpty() ? x->getStringAttribute("name") : juce::String("a layer")) + " into layer " + layerLetter(layer);
        return true;
    }

    // ---- swap, reset, clear ---------------------------------------------------------------------------------------

    std::vector<Spot> swapPartners(const Spot& s)
    {
        std::vector<Spot> out;
        if (! s.slot())
            return out;
        const auto add = [&](Kind kind, int layer, int count)
        {
            for (int i = 1; i <= count; ++i)
                if (Spot other { kind, layer, i }; ! (other.kind == s.kind && other.index == s.index && (kind == Kind::master || other.layer == s.layer)))
                    out.push_back(other);
        };
        for (int layer = 0; layer < 2; ++layer)
            switch (s.kind)
            {
                case Kind::source: add(Kind::source, layer, pv::partGeneratorSlots); break;
                case Kind::filter: add(Kind::filter, layer, pv::partProcessorSlots); break;
                case Kind::insert:
                case Kind::master: add(Kind::insert, layer, pv::partInsertSlots); break;
                default: break;
            }
        if (s.kind == Kind::insert || s.kind == Kind::master)
            add(Kind::master, 0, pv::masterEffectSlots);
        return out;
    }

    bool swap(SynthAudioProcessor& synth, const Spot& a, const Spot& b, juce::String& said)
    {
        if (! a.slot() || ! b.slot() || a.family() != b.family() || a == b || (a.kind == Kind::master && b.kind == Kind::master && a.index == b.index))
        {
            said = "Swap: " + a.label() + " and " + b.label() + " do not swap";
            return false;
        }
        const auto da = describe(synth, a, false), db = describe(synth, b, false);
        auto* typeA = typeOf(synth, a);
        auto* typeB = typeOf(synth, b);
        if (typeA == nullptr || typeB == nullptr || ! typeA->choices.contains(db->getStringAttribute("type")) || ! typeB->choices.contains(da->getStringAttribute("type")))
        {
            said = "Swap: " + (typeB != nullptr && ! typeB->choices.contains(da->getStringAttribute("type")) ? b.label() + " takes no " + da->getStringAttribute("type")
                                                                                                                : a.label() + " takes no " + db->getStringAttribute("type"));
            return false;
        }
        const auto namedA = named(synth, a), namedB = named(synth, b);
        int dropped = 0;
        synth.performUndoableEdit("Swap " + a.label() + " and " + b.label(), [&]
        {
            apply(synth, *db, a);
            apply(synth, *da, b);
            // each slot's modulations follow it: taken out of their rows, then written where the slot is now
            const auto fromA = rowsEndingIn(synth, a), fromB = rowsEndingIn(synth, b);
            for (const auto& list : { fromA, fromB })
                for (const auto& [row, held] : list)
                    clearRow(synth, row);
            for (const auto& [row, held] : fromA)
                if (! place(synth, held, b))
                    ++dropped;
            for (const auto& [row, held] : fromB)
                if (! place(synth, held, a))
                    ++dropped;
        });
        synth.structureChanged();
        said = "Swapped " + namedA + " and " + namedB + leftOut(dropped);
        return true;
    }

    void reset(SynthAudioProcessor& synth, const Spot& s)
    {
        synth.performUndoableEdit("Reset " + s.label(), [&]
        {
            for (const auto& [id, p] : parametersUnder(synth, s.prefix() + "."))
                if (id != "type")
                    setNormalised(*p, startOf(*p));
            if (s.kind == Kind::source)
                synth.setUserFile(s.layer, s.index, {});
        });
        synth.structureChanged();
    }

    void clear(SynthAudioProcessor& synth, const Spot& s)
    {
        if (! s.slot())
            return;
        synth.performUndoableEdit("Clear " + s.label(), [&]
        {
            if (auto* type = typeOf(synth, s))
                setPlain(*type, 0.0f); // Off
            for (const auto& [id, p] : parametersUnder(synth, s.prefix() + "."))
                if (id != "type")
                    setNormalised(*p, startOf(*p));
            if (s.kind == Kind::source)
                synth.setUserFile(s.layer, s.index, {});
        });
        synth.structureChanged();
    }
}
