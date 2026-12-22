#include "SlotClipboard.h"

#include <cmath>
#include <map>

#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/PatchState.h"
#include "presets/SampleKeys.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Part.h"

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
            // A copy from 0.9.0 on still pastes: what it does not name (a routing's bypass, WP16) is off
            const int version = x != nullptr ? x->getIntAttribute("version", -1) : -1;
            if (x == nullptr || ! x->hasTagName(copyTag) || version < coolsynth::presets::oldestLoadablePatchVersion
                || version > coolsynth::presets::patchFormatVersion)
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
            bool bypassed = false; // WP16
        };

        // the codes ("P2 Param 3"), which carry the slot's own code first; the choices read in the panel's words since 0.31.0
        const juce::StringArray& destinationNames(bool matrix) { return matrix ? pv::modDestinationCodes() : pv::effectDestinationCodes(); }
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
                                         juce::roundToInt(plain(synth, r.id("curve"))), plain(synth, r.id("amount")), dst.substring(start.length()), layer,
                                         plain(synth, r.id("bypass")) >= 0.5f } });
                }
            return out;
        }

        bool rowFree(SynthAudioProcessor& synth, const Row& r)
        {
            return juce::roundToInt(plain(synth, r.id("src"))) == 0 && juce::roundToInt(plain(synth, r.id("dst"))) == 0 && plain(synth, r.id("amount")) == 0.0f;
        }

        void clearRow(SynthAudioProcessor& synth, const Row& r)
        {
            for (const char* field : { "src", "dst", "amount", "via", "curve", "bypass" })
                setPlainId(synth, r.id(field), 0.0f);
        }

        /** Writes a held row into the slot, in a free row of the layer: false when it has none, the slot has no such
            destination, or the row would cross into a layer where its source or "scaled by" means another thing (WP15
            E5); a master effect's rows stay in their layer. A row the same as one there (source, destination and
            amount) is there already: true, nothing made; one with the same source and destination but another amount
            is not taken for it (WP15 E5: a B route equal to an A one was dropped unsaid), and is left out. */
        bool place(SynthAudioProcessor& synth, const Held& h, const Spot& to)
        {
            const bool matrix = reachedByMatrix(to);
            const int destination = destinationNames(matrix).indexOf(to.code() + " " + h.within);
            if (destination <= 0)
                return false;
            const int layer = to.kind == Kind::master ? h.layer : to.layer;
            if (! sourceTravels(synth, h.src, h.layer, layer) || ! sourceTravels(synth, h.via, h.layer, layer))
                return false;
            const int count = matrix ? sv3::matrixSlotCount : sv3::effectRouteCount;
            for (int i = 1; i <= count; ++i)
            {
                const Row r { matrix, layer, i };
                if (juce::roundToInt(plain(synth, r.id("src"))) == h.src && juce::roundToInt(plain(synth, r.id("dst"))) == destination)
                    return std::abs(plain(synth, r.id("amount")) - h.amount) < 1.0e-4f;
            }
            for (int i = 1; i <= count; ++i)
                if (const Row r { matrix, layer, i }; rowFree(synth, r))
                {
                    setPlainId(synth, r.id("src"), static_cast<float>(h.src));
                    setPlainId(synth, r.id("dst"), static_cast<float>(destination));
                    setPlainId(synth, r.id("amount"), h.amount);
                    setPlainId(synth, r.id("via"), static_cast<float>(h.via));
                    setPlainId(synth, r.id("curve"), static_cast<float>(h.curve));
                    setPlainId(synth, r.id("bypass"), h.bypassed ? 1.0f : 0.0f);
                    return true;
                }
            return false;
        }

        juce::String leftOut(int count)
        {
            if (count == 0)
                return {};
            return "; " + juce::String(count) + (count == 1 ? " modulation" : " modulations")
                   + " left out: no free row, or a source of the other layer's own";
        }

        /** "; 1 modulation removed; Env 2 no longer moves it", or nothing. */
        juce::String alsoSaid(int removed, const juce::String& fixed)
        {
            juce::String out;
            if (removed > 0)
                out << "; " << removedWords(removed);
            if (fixed.isNotEmpty())
                out << "; " << fixed;
            return out;
        }

        /** A source's link to the slot before it (G2's and G3's Combine and its Amount): the place's, not the slot's. */
        bool linkOfPlace(const Spot& s, const juce::String& id) { return s.kind == Kind::source && (id == "combine" || id == "amount"); }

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
            // its name as the notices say it, "A · Ladder" (0.11.0, WP34 bundle 3); "from" keeps the code
            x->setAttribute("fromName", s.slot() ? coolsynth::ui::names::placeOf(synth.getValueTreeState(), s.prefix()) : s.label());
            if (s.slot())
                x->setAttribute("type", typeNameOf(synth, s));
            for (const auto& [id, p] : parametersUnder(synth, s.prefix() + "."))
            {
                auto* e = x->createNewChildElement("PARAM");
                e->setAttribute("id", id);
                e->setAttribute("value", p->convertFrom0to1(p->getValue()));
            }
            // a Sample slot's instrument by name beside its fraction, as a saved sound keeps it (0.9.6, TODO 62): a later
            // list with an instrument added mid-list pastes the same instrument
            if (s.kind == Kind::source && typeNameOf(synth, s) == "Sample")
                if (auto* first = synth.getValueTreeState().getParameter(s.prefix() + ".p1"))
                    x->setAttribute("sample", coolsynth::presets::sampleKeys::nameAt(first->getValue()));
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
                    if (held.bypassed)
                        e->setAttribute("bypass", 1);
                }
            return x;
        }

        /** Sets the spot from a description: its type by name, each setting it names, the others to the type's start,
            a source's file. With `keepLink`, a source's Combine and Amount stay as the place has them (a swap). Inside
            performUndoableEdit. */
        void apply(SynthAudioProcessor& synth, const juce::XmlElement& x, const Spot& to, bool keepLink = false)
        {
            if (auto* type = typeOf(synth, to))
                if (const int index = type->choices.indexOf(x.getStringAttribute("type")); index >= 0)
                    setPlain(*type, static_cast<float>(index));
            std::map<juce::String, float> values;
            for (auto* e : x.getChildWithTagNameIterator("PARAM"))
                values[e->getStringAttribute("id")] = static_cast<float>(e->getDoubleAttribute("value"));
            for (const auto& [id, p] : parametersUnder(synth, to.prefix() + "."))
            {
                if (id == "type" || (keepLink && linkOfPlace(to, id)))
                    continue;
                if (const auto found = values.find(id); found != values.end())
                    setPlain(*p, found->second);
                else
                    setNormalised(*p, startOf(*p));
            }
            if (to.kind == Kind::source && typeNameOf(synth, to) == "Sample")
                if (const auto name = x.getStringAttribute("sample"); name.isNotEmpty())
                    if (auto* first = synth.getValueTreeState().getParameter(to.prefix() + ".p1"))
                        if (const auto fraction = coolsynth::presets::sampleKeys::fractionOf(name))
                            setNormalised(*first, *fraction); // by name; a name the list lacks keeps the fraction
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
                                juce::jlimit(0, 1, e->getIntAttribute("layer")), e->getIntAttribute("bypass", 0) != 0 });
            return out;
        }

        /** The spot as the notices and the undo history say it (0.11.0, WP34 bundle 3): a slot by its name, "A · Ladder",
            "B · Source 2" (empty), "Master · Reverb 2"; a modulator by its label, "B · LFO 1". */
        juce::String named(SynthAudioProcessor& synth, const Spot& s)
        {
            if (s.slot())
                return coolsynth::ui::names::placeOf(synth.getValueTreeState(), s.prefix());
            return s.label();
        }

        /** A stored type as the target slot shows it: "Drive" is "Saturator" in a filter slot, "Distortion" else. */
        juce::String shownTypeIn(const Spot& s, const juce::String& stored)
        {
            return coolsynth::ui::names::shownType(coolsynth::ui::names::sectionOf(s.prefix()), stored);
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
            case Kind::envelope:       return pv::envelopeName(index); // 0.34.0 (D664): "Amp Env" ("Env 1" before)
            case Kind::globalEnvelope: return pv::layerEnvelopeName;   // 0.16.1: the designer's name; "Layer Env" since 0.34.0
            case Kind::lfo:            return "Voice LFO " + juce::String(index); // 0.22.0 (D597)
            case Kind::globalLfo:      return "Layer LFO " + juce::String(index);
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
            case Kind::globalEnvelope: return "layer envelope";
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

    std::optional<Spot> Spot::ofPrefix(const juce::String& prefix)
    {
        if (prefix.length() == 2 && prefix[0] == 'f')
            return ofCard("F" + prefix.substring(1), 0);
        if (prefix.length() == 5 && (prefix.startsWith("pA.") || prefix.startsWith("pB.")) && juce::String("gpi").containsChar(prefix[3]))
            return ofCard(prefix.substring(3).toUpperCase(), prefix.startsWith("pB.") ? 1 : 0);
        return std::nullopt;
    }

    // ---- what a slot's routings become ----------------------------------------------------------------------------

    int removeRoutingsEndingIn(SynthAudioProcessor& synth, const Spot& s)
    {
        const auto rows = rowsEndingIn(synth, s);
        for (const auto& [row, held] : rows)
            clearRow(synth, row);
        return static_cast<int>(rows.size());
    }

    juce::String letFixedConnectionsGo(SynthAudioProcessor& synth, const Spot& s)
    {
        // Nothing to let go since 0.34.0 (D664): Env Amount (0.31.0) and Velocity to Cutoff move every filter of the
        // layer that has a cutoff (Ladder, SVF, Diode) and pass a slot without one by; Velocity reached slot 1's first
        // setting whatever its type before, and was set to 0 here when that slot became no filter.
        juce::ignoreUnused(synth, s);
        return {};
    }

    juce::String removedWords(int count)
    {
        if (count <= 0)
            return {};
        return juce::String(count) + (count == 1 ? " modulation removed" : " modulations removed");
    }

    bool sourceTravels(SynthAudioProcessor& synth, int source, int fromLayer, int toLayer)
    {
        if (fromLayer == toLayer || source == 0)
            return true;
        using S = sv3::ModSource;
        for (int m = 0; m < sv3::macroCount; ++m)
            if (source == static_cast<int>(sv3::macroSource(m)))
                return std::isnan(synth.heldMacro(toLayer, m)); // held at the layer's own value, the knob moves it not
        switch (static_cast<S>(source))
        {
            case S::velocity: case S::releaseVelocity: case S::key: case S::noteRandom: case S::aftertouch:
            case S::mpePressure: case S::mpeSlide: case S::drift: case S::wheel: case S::bend: case S::expression:
                return true; // the player's hands and the notes: the same in both layers
            default:
                return false; // a layer's own envelope, LFO, global LFO, global envelope, step sequencer or chaos
        }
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
        {
            const Spot spot { Kind::source, layer, slot };
            if (typeNameOf(synth, spot) == "Sample")
                if (auto* first = synth.getValueTreeState().getParameter(spot.prefix() + ".p1"))
                {
                    auto* e = x.createNewChildElement("SAMPLE"); // by name (0.9.6, TODO 62)
                    e->setAttribute("slot", slot);
                    e->setAttribute("name", coolsynth::presets::sampleKeys::nameAt(first->getValue()));
                }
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

    juce::String pasteRefusal(SynthAudioProcessor& synth, const juce::String& text, const Spot& to)
    {
        const auto x = parse(text);
        if (x == nullptr)
            return "nothing copied";
        if (fits(synth, text, to))
            return {};
        const auto what = x->getStringAttribute("what");
        if (what != to.family())
            return (what == "effect" || what == "LFO" ? "an " : "a ") + what + " copied";
        return "takes no " + shownTypeIn(to, x->getStringAttribute("type"));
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
                said = "Paste: " + named(synth, to) + " takes no " + shownTypeIn(to, x->getStringAttribute("type"));
            return false;
        }
        int dropped = 0, removed = 0;
        juce::String fixed;
        const auto into = named(synth, to); // as it was: "B · Filter 1" (0.11.0, WP34 bundle 3)
        synth.performUndoableEdit("Paste " + into, [&]
        {
            // another type in the slot: the routings that ended in it meant the old type's settings (WP15 E3)
            if (to.slot() && typeNameOf(synth, to) != x->getStringAttribute("type"))
                removed = removeRoutingsEndingIn(synth, to);
            apply(synth, *x, to);
            fixed = letFixedConnectionsGo(synth, to);
            if (to.slot())
                for (const auto& held : routesOf(*x))
                    if (! place(synth, held, to))
                        ++dropped;
        });
        synth.structureChanged();
        // "Pasted A · Ladder into B · Filter 1"; a copy made before 0.11.0 has no fromName: its code and its type
        const auto from = x->getStringAttribute("fromName").isNotEmpty()
                              ? x->getStringAttribute("fromName")
                              : x->getStringAttribute("from") + (x->getStringAttribute("type").isNotEmpty() ? " " + x->getStringAttribute("type") : juce::String());
        said = "Pasted " + from + " into " + into + alsoSaid(removed, fixed) + leftOut(dropped);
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
            for (auto* e : x->getChildWithTagNameIterator("SAMPLE"))
            {
                const Spot spot { Kind::source, layer, juce::jlimit(1, pv::partGeneratorSlots, e->getIntAttribute("slot", 1)) };
                if (typeNameOf(synth, spot) == "Sample")
                    if (auto* first = synth.getValueTreeState().getParameter(spot.prefix() + ".p1"))
                        if (const auto fraction = coolsynth::presets::sampleKeys::fractionOf(e->getStringAttribute("name")))
                            setNormalised(*first, *fraction);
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
            synth.layerCopied(layer, -1); // its rows follow the knobs; a name no row reads goes (WP15 E6)
        });
        synth.followMacroNames();
        synth.structureChanged();
        said = "Pasted " + (x->getStringAttribute("name").isNotEmpty() ? x->getStringAttribute("name") : juce::String("a layer")) + " into layer " + layerLetter(layer);
        return true;
    }

    Spot acrossOf(const Spot& from)
    {
        auto to = from;
        to.layer = from.layer == 1 ? 0 : 1;
        return to;
    }

    bool copyAcross(SynthAudioProcessor& synth, const Spot& from, juce::String& said)
    {
        if (! from.slot() || from.kind == Kind::master)
        {
            said = "Copy: only a layer's card copies to the other layer";
            return false;
        }
        const auto to = acrossOf(from);
        const auto x = describe(synth, from, false); // settings and on or off, as Copy: no routes, no pins
        const auto what = named(synth, from), into = named(synth, to);
        int removed = 0;
        juce::String fixed;
        synth.performUndoableEdit("Copy " + what + " to layer " + layerLetter(to.layer), [&]
        {
            // the same rule as Paste (WP15 E3): another type in the place, the routings that ended in it go
            if (typeNameOf(synth, to) != x->getStringAttribute("type"))
                removed = removeRoutingsEndingIn(synth, to);
            apply(synth, *x, to);
            fixed = letFixedConnectionsGo(synth, to);
        });
        synth.structureChanged();
        said = "Copied " + what + " into " + into + alsoSaid(removed, fixed);
        return true;
    }

    std::optional<Spot> duplicateSlot(SynthAudioProcessor& synth, const Spot& from)
    {
        if (! from.slot())
            return std::nullopt;
        const int count = from.kind == Kind::source ? pv::partGeneratorSlots
                        : from.kind == Kind::filter ? pv::partProcessorSlots
                        : from.kind == Kind::insert ? pv::partInsertSlots
                                                    : pv::masterEffectSlots;
        const auto empty = [&](int index)
        {
            auto* type = typeOf(synth, Spot { from.kind, from.layer, index });
            return type != nullptr && type->getIndex() == 0;
        };
        for (int i = from.index + 1; i <= count; ++i)
            if (empty(i))
                return Spot { from.kind, from.layer, i };
        for (int i = from.index - 1; i >= 1; --i)
            if (empty(i))
                return Spot { from.kind, from.layer, i };
        return std::nullopt;
    }

    bool duplicate(SynthAudioProcessor& synth, const Spot& from, const Spot& to, juce::String& said)
    {
        const auto text = copy(synth, from, false);
        if (from == to || ! paste(synth, text, to, said))
        {
            if (from == to)
                said = "Duplicate: no other place";
            return false;
        }
        if (said.startsWith("Pasted "))
            said = "Duplicated " + said.substring(7);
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
            said = "Swap: " + (a.slot() ? named(synth, a) : a.label()) + " and " + (b.slot() ? named(synth, b) : b.label()) + " do not swap";
            return false;
        }
        const auto da = describe(synth, a, false), db = describe(synth, b, false);
        auto* typeA = typeOf(synth, a);
        auto* typeB = typeOf(synth, b);
        if (typeA == nullptr || typeB == nullptr || ! typeA->choices.contains(db->getStringAttribute("type")) || ! typeB->choices.contains(da->getStringAttribute("type")))
        {
            said = "Swap: " + (typeB != nullptr && ! typeB->choices.contains(da->getStringAttribute("type")) ? named(synth, b) + " takes no " + shownTypeIn(b, da->getStringAttribute("type"))
                                                                                                                : named(synth, a) + " takes no " + shownTypeIn(a, db->getStringAttribute("type")));
            return false;
        }
        // 0.11.0 (WP34 bundle 3): the two by their names as they were, "Swap A · VA and B · Source 2"
        const auto namedA = named(synth, a), namedB = named(synth, b);
        int dropped = 0;
        juce::String fixed;
        synth.performUndoableEdit("Swap " + namedA + " and " + namedB, [&]
        {
            // each slot's modulations follow it: read before the types move, taken out of their rows, then written
            // where the slot is now
            const auto fromA = rowsEndingIn(synth, a), fromB = rowsEndingIn(synth, b);
            synth.swapPinnedSlots(a.prefix(), b.prefix()); // and so do the knobs pinned to them (WP31)
            apply(synth, *db, a, true);
            apply(synth, *da, b, true);
            for (const auto& s : { a, b })
                if (const auto went = letFixedConnectionsGo(synth, s); went.isNotEmpty())
                    fixed = named(synth, s) + ": " + went;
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
        said = "Swapped " + namedA + " and " + namedB + alsoSaid(0, fixed) + leftOut(dropped);
        return true;
    }

    bool move(SynthAudioProcessor& synth, const Spot& from, int toIndex, juce::String& said)
    {
        const int count = from.kind == Kind::source ? pv::partGeneratorSlots
                        : from.kind == Kind::filter ? pv::partProcessorSlots
                        : from.kind == Kind::insert ? pv::partInsertSlots
                        : from.kind == Kind::master ? pv::masterEffectSlots : 0;
        if (! from.slot() || toIndex < 1 || toIndex > count || toIndex == from.index)
        {
            said = "Nothing moved.";
            return false;
        }
        const auto spotAt = [&from](int index) { return Spot { from.kind, from.layer, index }; };
        const auto namedFrom = named(synth, from);
        const int low = juce::jmin(from.index, toIndex), high = juce::jmax(from.index, toIndex);
        // what each place in the run holds now, and where it goes: the moved slot to toIndex, the others one along
        std::vector<int> sourceOf(static_cast<std::size_t>(count + 1), 0);
        for (int i = low; i <= high; ++i)
            sourceOf[static_cast<std::size_t>(i)] = i;
        if (toIndex > from.index)
        {
            for (int i = from.index; i < toIndex; ++i)
                sourceOf[static_cast<std::size_t>(i)] = i + 1;
        }
        else
        {
            for (int i = from.index; i > toIndex; --i)
                sourceOf[static_cast<std::size_t>(i)] = i - 1;
        }
        sourceOf[static_cast<std::size_t>(toIndex)] = from.index;
        int dropped = 0;
        juce::String fixed;
        synth.performUndoableEdit("Move " + namedFrom, [&]
        {
            std::map<int, std::unique_ptr<juce::XmlElement>> held;
            std::map<int, std::vector<std::pair<Row, Held>>> routes;
            for (int i = low; i <= high; ++i)
            {
                held[i] = describe(synth, spotAt(i), false);
                routes[i] = rowsEndingIn(synth, spotAt(i));
            }
            // the pinned knobs as a run of neighbour swaps, which moves one slot along the run
            if (toIndex > from.index)
                for (int i = from.index; i < toIndex; ++i)
                    synth.swapPinnedSlots(spotAt(i).prefix(), spotAt(i + 1).prefix());
            else
                for (int i = from.index; i > toIndex; --i)
                    synth.swapPinnedSlots(spotAt(i).prefix(), spotAt(i - 1).prefix());
            // a source's Combine and Amount go with it (the link is the source's, drawn so)
            for (int i = low; i <= high; ++i)
                apply(synth, *held[sourceOf[static_cast<std::size_t>(i)]], spotAt(i), false);
            for (int i = low; i <= high; ++i)
                for (const auto& [row, h] : routes[i])
                    clearRow(synth, row);
            for (int i = low; i <= high; ++i)
                for (const auto& [row, h] : routes[sourceOf[static_cast<std::size_t>(i)]])
                    if (! place(synth, h, spotAt(i)))
                        ++dropped;
            // the first source has no slot before it to link with
            if (from.kind == Kind::source && low == 1)
                setPlainId(synth, spotAt(1).prefix() + ".combine", 0.0f);
            for (int i = low; i <= high; ++i)
                if (const auto went = letFixedConnectionsGo(synth, spotAt(i)); went.isNotEmpty())
                    fixed = named(synth, spotAt(i)) + ": " + went;
        });
        synth.structureChanged();
        said = "Moved " + namedFrom + " to place " + juce::String(toIndex) + alsoSaid(0, fixed) + leftOut(dropped);
        return true;
    }

    void reset(SynthAudioProcessor& synth, const Spot& s)
    {
        synth.performUndoableEdit("Reset " + named(synth, s), [&]
        {
            for (const auto& [id, p] : parametersUnder(synth, s.prefix() + "."))
                if (id != "type")
                    setNormalised(*p, startOf(*p));
            if (s.kind == Kind::source)
                synth.setUserFile(s.layer, s.index, {});
        });
        synth.structureChanged();
    }

    juce::String clear(SynthAudioProcessor& synth, const Spot& s)
    {
        if (! s.slot())
            return {};
        int removed = 0;
        juce::String fixed;
        synth.performUndoableEdit("Clear " + named(synth, s), [&]
        {
            if (auto* type = typeOf(synth, s))
                setPlain(*type, 0.0f); // Off
            for (const auto& [id, p] : parametersUnder(synth, s.prefix() + "."))
                if (id != "type")
                    setNormalised(*p, startOf(*p));
            if (s.kind == Kind::source)
                synth.setUserFile(s.layer, s.index, {});
            // its routings go with it, so no next type wakes them on its own settings (WP15 E3)
            removed = removeRoutingsEndingIn(synth, s);
            fixed = letFixedConnectionsGo(synth, s);
        });
        synth.structureChanged();
        return alsoSaid(removed, fixed).substring(2);
    }
}
