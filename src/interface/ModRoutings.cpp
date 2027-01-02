#include "ModRoutings.h"

#include "interface/InterfaceModel.h"
#include "interface/Modulators.h"
#include "interface/Notices.h"
#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Voice.h"

#include <cmath>

namespace coolsynth::ui
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        namespace md = sv3::modDestination;
        namespace ed = sv3::effectDestination;
        using Kind = RoutingRow::Kind;
        using State = juce::AudioProcessorValueTreeState;

        struct Target
        {
            juce::String id, name;
            bool stale = false;
            juce::String tag {}, type {}, setting {}; // the name apart, for the Matrix (WP05)
            bool slotEmpty = false;                   // stale because its slot is Off (D404's "idle: slot empty")
        };

        pv::Part partOf(int layer) { return layer == 1 ? pv::Part::b : pv::Part::a; }
        juce::String layerLetter(int layer) { return layer == 1 ? "B" : "A"; }
        const juce::String& dot()
        {
            static const juce::String text { juce::CharPointer_UTF8(" \xc2\xb7 ") }; // " · "
            return text;
        }
        int sourceIndex(sv3::ModSource source) { return static_cast<int>(source); }

        int choiceOf(const State& state, const juce::String& id)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(id));
            return choice != nullptr ? choice->getIndex() : 0;
        }

        float plainOf(const State& state, const juce::String& id)
        {
            auto* p = state.getParameter(id);
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
        }

        /** A choice or a value, set as a plain value; inside performUndoableEdit, no gesture of its own. */
        void setPlain(const State& state, const juce::String& id, float value)
        {
            if (auto* p = state.getParameter(id))
                if (const float normalised = p->convertTo0to1(value); p->getValue() != normalised)
                    p->setValueNotifyingHost(normalised);
        }

        /** "A · Ladder", "Master · Reverb 2": who the slot belongs to and its name by the one rule (0.11.0, WP34 bundle
            3, names::placeOf). The code and the stored type still go to the target's tag and type (the MCP's
            matrix.cell names are built from them). */
        juce::String slotLabel(const State& state, const pv::SlotPath& path, int& typeIndex, Target& t)
        {
            const char* letter = path.kind == pv::SlotKind::generator ? "G"
                               : path.kind == pv::SlotKind::processor ? "P"
                               : path.kind == pv::SlotKind::insert    ? "I" : "F";
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(pv::typeParameterId(path)));
            typeIndex = type != nullptr ? type->getIndex() : 0;
            t.tag = letter + juce::String(path.index);
            t.type = type != nullptr ? type->getCurrentChoiceName() : juce::String();
            return coolsynth::ui::names::placeOf(state, pv::slotPrefix(path));
        }

        /** One of a slot's twelve values; stale when its type is Off, has no such value or does not let it move. */
        Target genericTarget(const State& state, const pv::SlotPath& path, int index)
        {
            Target t;
            int type = 0;
            const auto label = slotLabel(state, path, type, t);
            t.id = pv::genericParameterId(path, index + 1);
            auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(t.id));
            t.setting = p != nullptr ? pv::settingNameOf(*p) : "P" + juce::String(index + 1);
            t.name = label + dot() + t.setting;
            t.stale = p == nullptr || type == 0 || ! p->isUsedByCurrentType()
                      || ! p->currentDescriptor().params[static_cast<std::size_t>(index)].modulatable;
            t.slotEmpty = type == 0;
            return t;
        }

        /** A generator's pitch, level, pan or combine amount; stale when it is Off, and G1's amount (G1 combines
            with nothing). Its pitch is octave, semitone and fine together: no one parameter. */
        Target generatorFieldTarget(const State& state, const pv::SlotPath& path, int field)
        {
            Target t;
            int type = 0;
            const auto label = slotLabel(state, path, type, t);
            const char* suffix = field == md::generatorField::level ? "level"
                               : field == md::generatorField::pan   ? "pan"
                               : field == md::generatorField::amount ? "amount" : nullptr;
            if (suffix != nullptr)
            {
                t.id = pv::fixedParameterId(path, suffix);
                auto* p = state.getParameter(t.id);
                t.setting = p != nullptr ? pv::settingNameOf(*p) : juce::String(suffix);
            }
            else
                t.setting = "Pitch";
            t.name = label + dot() + t.setting;
            t.stale = type == 0 || (field == md::generatorField::amount && path.index == 1);
            t.slotEmpty = type == 0;
            return t;
        }

        /** The knob a matrix row on a pitch stands on, by its swing: the layer's or the source's Fine while the swing fits
            its range, else the Transpose or the Semitone. `reach` gets the share of its travel an amount of 1 is. */
        juce::String pitchKnob(const State& state, int layer, int destination, float amount, float& reach)
        {
            const auto part = partOf(layer);
            const bool whole = destination == md::pitch;
            const pv::SlotPath path { part, pv::SlotKind::generator, whole ? 1 : (destination - md::generatorBase) / md::generatorFields + 1 };
            const auto coarse = whole ? pv::mixParameterId(part, "transpose") : pv::fixedParameterId(path, "semi");
            const auto fine = whole ? pv::mixParameterId(part, "fine") : pv::fixedParameterId(path, "fine");
            const auto* inSemitones = state.getParameter(coarse);
            const auto* inCents = state.getParameter(fine);
            if (inSemitones == nullptr || inCents == nullptr)
                return {};
            const auto cents = inCents->getNormalisableRange(), semitones = inSemitones->getNormalisableRange();
            const bool onFine = std::abs(amount) * sv3::matrixPitchSemitones * 100.0f <= cents.end + 0.01f;
            reach = onFine ? 100.0f * sv3::matrixPitchSemitones / (cents.end - cents.start) : sv3::matrixPitchSemitones / (semitones.end - semitones.start);
            return onFine ? fine : coarse;
        }

        /** A row on a whole layer's pitch, loudness or pan, or on LFO 1's depth: the Amp card's own knobs, in D393's
            place grammar ("A · Voice · Level" since 0.43.0; "A · Amp · Level", D401, before). */
        Target wholeLayerTarget(int layer, int destination)
        {
            const juce::String what = destination == md::pitch ? "Pitch" : destination == md::vca ? "Level" : "Pan";
            // the Amp card's Level and Pan take a modulation of the layer's loudness or pan (D427, WP09): those rows
            // name the knob; a pitch's is known only with the row's amount (pitchKnob)
            const juce::String id = destination == md::vca ? pv::mixParameterId(partOf(layer), "level")
                                  : destination == md::pan ? pv::mixParameterId(partOf(layer), "pan") : juce::String();
            // 0.43.0: the voice's own, "A · Voice · Pitch", as the Matrix's "Voice Pitch" ("AMP Pitch" before)
            return { id, layerLetter(layer) + dot() + "Voice" + dot() + what, false, "Voice", {}, what };
        }

        Target lfoDepthTarget(int layer) { return { {}, layerLetter(layer) + dot() + "Voice LFO 1" + dot() + "Depth", false, "LFO", "Voice LFO 1", "Depth" }; }
        /** 0.19.0 (D582): Layer LFO 1's depth, which the wheel opens (the engine's Global LFO 1). */
        Target layerLfoDepthTarget(int layer) { return { {}, layerLetter(layer) + dot() + "Layer LFO 1" + dot() + "Depth", false, "LFO", "Layer LFO 1", "Depth" }; }

        Target matrixTarget(const State& state, int layer, int d)
        {
            const auto part = partOf(layer);
            if (d <= md::none || d >= md::count)
                return { {}, {}, true }; // no destination: nothing is moved
            if (d == md::pitch || d == md::vca || d == md::pan)
                return wholeLayerTarget(layer, d);
            if (d == md::lfo1Rate || d == md::lfo2Rate)
            {
                const int lfo = d == md::lfo1Rate ? 1 : 2;
                return { pv::lfoParameterId(part, "lfo" + juce::String(lfo), "rate"),
                         layerLetter(layer) + dot() + "Voice LFO " + juce::String(lfo) + dot() + "Rate", false, "LFO", "Voice LFO " + juce::String(lfo), "Rate" };
            }
            if (d == md::accent || d == md::slide) // 0.23.0: the Voices card's Accent and Slide
            {
                const juce::String what = d == md::accent ? "Accent" : "Slide";
                return { pv::voiceParameterId(part, d == md::accent ? "accent" : "slide"),
                         layerLetter(layer) + dot() + "Voices" + dot() + what, false, "Voices", "Voices", what };
            }
            if (md::isGeneratorEnd(d)) // 0.28.0: a source slot's End, the Sample card's; stale on any other type
            {
                Target t;
                int type = 0;
                const pv::SlotPath path { part, pv::SlotKind::generator, d - md::generatorEndBase + 1 };
                const auto label = slotLabel(state, path, type, t);
                t.id = pv::endParameterId(path);
                t.setting = "End";
                t.name = label + dot() + t.setting;
                t.stale = type != sv3::generatorType::sample;
                t.slotEmpty = type == 0;
                return t;
            }
            if (md::isEnvelopeTime(d)) // all of an envelope's times together: no one parameter
            {
                const auto envelope = pv::envelopeName(d - md::envelopeTimeBase + 1); // "Amp Env" (0.34.0; "Env 1" before)
                return { {}, layerLetter(layer) + dot() + envelope + dot() + "Times", false, "ENV", envelope, "Times" };
            }
            if (d >= md::extraProcessorBase)
            {
                const int i = d - md::extraProcessorBase;
                return genericTarget(state, { part, pv::SlotKind::processor, i / md::extraSlotParameters + 1 },
                                     md::firstSlotParameters + i % md::extraSlotParameters);
            }
            if (d >= md::extraGeneratorBase)
            {
                const int i = d - md::extraGeneratorBase;
                return genericTarget(state, { part, pv::SlotKind::generator, i / md::extraSlotParameters + 1 },
                                     md::firstSlotParameters + i % md::extraSlotParameters);
            }
            if (d >= md::processorBase)
            {
                const int i = d - md::processorBase;
                return genericTarget(state, { part, pv::SlotKind::processor, i / md::firstSlotParameters + 1 },
                                     i % md::firstSlotParameters);
            }
            const int i = d - md::generatorBase;
            const pv::SlotPath path { part, pv::SlotKind::generator, i / md::generatorFields + 1 };
            const int field = i % md::generatorFields;
            if (field < md::generatorField::firstParameter)
                return generatorFieldTarget(state, path, field);
            return genericTarget(state, path, field - md::generatorField::firstParameter);
        }

        Target effectTarget(const State& state, int layer, int d)
        {
            if (! ed::isInsert(d) && ! ed::isMaster(d))
                return { {}, {}, true };
            const pv::SlotPath path { ed::isInsert(d) ? partOf(layer) : pv::Part::a,
                                      ed::isInsert(d) ? pv::SlotKind::insert : pv::SlotKind::master, ed::slotOf(d) + 1 };
            return genericTarget(state, path, ed::parameterOf(d));
        }

        /** "p3" to 3, or 0. */
        int valueNumber(const juce::String& field)
        {
            if (! field.startsWith("p") || field.length() < 2 || ! field.substring(1).containsOnly("0123456789"))
                return 0;
            return field.substring(1).getIntValue();
        }
    }

    ModRoutings::ModRoutings(SynthAudioProcessor& processor) : synth(processor) {}

    juce::StringArray ModRoutings::sourceNames() const { return pv::modSourceNames(); }

    juce::String ModRoutings::sourceName(int, int source) const
    {
        // A macro by the sound's name for it (D380: the 8 are the sound's, the same in both layers).
        for (int k = 0; k < sv3::macroCount; ++k)
            if (source == sourceIndex(sv3::macroSource(k)))
                if (const auto& named = synth.macroNames()[static_cast<std::size_t>(k)]; named.isNotEmpty())
                    return named;
        // The source strip's name (D405: one name for one thing), where it differs from the engine's; the host's
        // parameter names keep the engine's
        using S = sv3::ModSource;
        switch (static_cast<S>(source))
        {
            case S::lfo1: return "Voice LFO 1"; // 0.22.0 (D597): each note's own LFO beside the layer's
            case S::lfo2: return "Voice LFO 2";
            case S::glfo1: return "Layer LFO 1";
            case S::glfo2: return "Layer LFO 2";
            case S::genv: return pv::layerEnvelopeName; // 0.16.1: the designer's "Layer env"; "Layer Env" since 0.34.0
            case S::step: return "Step Seq";
            case S::releaseVelocity: return "Rel Velocity";
            case S::noteRandom: return "Random";
            default: break;
        }
        const auto& names = pv::modSourceNames();
        return juce::isPositiveAndBelow(source, names.size()) ? names[source] : juce::String();
    }

    bool ModRoutings::destinationOf(int layer, const juce::String& parameterId, Destination& found) const
    {
        const auto& state = synth.getValueTreeState();
        const auto part = partOf(layer);
        const auto slotDigit = [](const juce::String& text, int at, int count)
        {
            const int digit = text[at] - '0';
            return text.length() > at + 1 && text[at + 1] == '.' && digit >= 1 && digit <= count ? digit : 0;
        };

        // A master effect's value: any layer's effect routes reach it.
        if (parameterId.startsWith("f"))
        {
            const int slot = slotDigit(parameterId, 1, ed::masterSlots);
            const int k = valueNumber(parameterId.substring(3));
            if (slot == 0 || k < 1 || k > ed::perSlot)
                return false;
            found = { Kind::effectRoute, ed::master(slot - 1, k - 1) };
            return effectTarget(state, layer, found.number).id == parameterId;
        }

        const juce::String mine = pv::partPrefix(part) + ".";
        if (! parameterId.startsWith(mine))
            return false;
        const auto rest = parameterId.substring(mine.length());
        if (rest == "lfo1.rate" || rest == "lfo2.rate")
        {
            found = { Kind::matrix, rest == "lfo1.rate" ? md::lfo1Rate : md::lfo2Rate };
            return true;
        }
        if (rest == "voice.accent" || rest == "voice.slide") // 0.23.0
        {
            found = { Kind::matrix, rest == "voice.accent" ? md::accent : md::slide };
            return true;
        }
        if (rest == "mix.level" || rest == "mix.pan") // the Amp card's Level and Pan (D427)
        {
            found = { Kind::matrix, rest == "mix.level" ? md::vca : md::pan };
            return true;
        }
        if (rest == "mix.transpose" || rest == "mix.fine") // the layer's pitch, one target with two knobs
        {
            found = { Kind::matrix, md::pitch };
            return true;
        }
        const auto kind = rest[0];
        const int slots = kind == 'g' ? md::generatorSlots : kind == 'p' ? md::processorSlots : kind == 'i' ? ed::insertSlots : 0;
        const int slot = slots > 0 ? slotDigit(rest, 1, slots) : 0;
        if (slot == 0)
            return false;
        const auto field = rest.substring(3);
        const int k = valueNumber(field);
        if (k > sv3::maxSlotParameters)
            return false;
        if (kind == 'i')
        {
            if (k < 1)
                return false;
            found = { Kind::effectRoute, ed::insert(slot - 1, k - 1) };
            return effectTarget(state, layer, found.number).id == parameterId;
        }
        if (kind == 'g' && (field == "semi" || field == "fine")) // the source's pitch, as the layer's
        {
            found = { Kind::matrix, md::generator(slot - 1, md::generatorField::pitch) };
            return true;
        }
        if (kind == 'g' && field == "end") // 0.28.0: a Sample's End
            found = { Kind::matrix, md::generatorEnd(slot - 1) };
        else if (k >= 1)
            found = { Kind::matrix, kind == 'g' ? md::generatorParameter(slot - 1, k - 1) : md::processorParameter(slot - 1, k - 1) };
        else if (kind == 'g' && (field == "level" || field == "pan" || field == "amount"))
            found = { Kind::matrix, md::generator(slot - 1, field == "level" ? md::generatorField::level
                                                             : field == "pan" ? md::generatorField::pan : md::generatorField::amount) };
        else
            return false;
        return matrixTarget(state, layer, found.number).id == parameterId;
    }

    void ModRoutings::rebuild()
    {
        const auto& state = synth.getValueTreeState();
        cache.clear();
        auto addRows = [&](int layer, Kind kind)
        {
            const auto part = partOf(layer);
            const int count = kind == Kind::matrix ? sv3::matrixSlotCount : sv3::effectRouteCount;
            for (int i = 0; i < count; ++i)
            {
                auto id = [&](const char* field)
                {
                    return kind == Kind::matrix ? pv::matrixParameterId(part, i + 1, field) : pv::effectRouteParameterId(part, i + 1, field);
                };
                const int source = choiceOf(state, id("src")), destination = choiceOf(state, id("dst"));
                const float amount = plainOf(state, id("amount"));
                if (source == 0 && destination == 0 && amount == 0.0f)
                    continue; // a free row
                auto target = kind == Kind::matrix ? matrixTarget(state, layer, destination) : effectTarget(state, layer, destination);
                const bool pitch = kind == Kind::matrix && sv3::isPitchDestination(destination);
                float reach = 1.0f;
                if (pitch)
                    target.id = pitchKnob(state, layer, destination, amount, reach);
                cache.push_back({ kind, layer, i, source, choiceOf(state, id("via")), amount, choiceOf(state, id("curve")),
                                  target.id, target.name, target.stale, target.tag, target.type, target.setting,
                                  plainOf(state, id("bypass")) >= 0.5f, target.slotEmpty, destination, pitch, reach });
            }
        };
        auto addBuiltIn = [&](int layer)
        {
            // The connections the engine always makes (Voice.cpp): envelope 1 to loudness, envelope 2 to the cutoff of
            // every filter with one, velocity to both, the wheel to LFO 1's depth, bend to pitch.
            // An empty layer makes no sound, so nothing is "always made" in it (seen in Live and FL, WP05's trial:
            // Reese's empty layer B listed four).
            if (synth.getInterfaceModel().layerEmpty(layer))
                return;
            const auto part = partOf(layer);
            const auto p1 = genericTarget(state, { part, pv::SlotKind::processor, 1 }, 0);
            // Env 1 and Velocity to the layer's loudness have no knob to ring (D425's correction): not the Amp's Level
            auto loudness = wholeLayerTarget(layer, md::vca);
            loudness.id.clear();
            const auto pitch = wholeLayerTarget(layer, md::pitch); // no knob to ring either
            const auto depth = lfoDepthTarget(layer);
            auto row = [&](sv3::ModSource source, float amount, const Target& target)
            {
                // A connection to a slot that is Off moves nothing: it is not a routing of this sound (WP05's check:
                // a layer without a P1 listed "Env 2 -> Off · P1" as always made by the engine).
                if (target.stale)
                    return;
                cache.push_back({ Kind::builtIn, layer, -1, sourceIndex(source), 0, amount, 0, target.id, target.name, target.stale,
                                  target.tag, target.type, target.setting });
            };
            // Envelope 1 and bend hold no amount: a fixed row shows none (D425); 1 stands for "fully".
            row(sv3::ModSource::env1, 1.0f, loudness);
            // Env 2 by EG int to what the EG card's Target names (D582; 0.31.0's three): the cutoff of every filter of the
            // layer (Ladder, SVF, Diode), a row each, every source's pitch, or both, rows of the one amount
            const int target = choiceOf(state, pv::voiceParameterId(part, "env2Target"));
            const float egInt = plainOf(state, pv::voiceParameterId(part, "env2ToP1"));
            // the cutoff of every filter of the layer (Ladder, SVF, Diode), Filter 1's first
            std::vector<Target> cutoffs;
            for (int slot = 1; slot <= sv3::processorSlotCount; ++slot)
            {
                const pv::SlotPath path { part, pv::SlotKind::processor, slot };
                const int type = choiceOf(state, pv::typeParameterId(path));
                if (type == sv3::processorType::ladder || type == sv3::processorType::svf || type == sv3::processorType::diode)
                    cutoffs.push_back(slot == 1 ? p1 : genericTarget(state, path, 0));
            }
            if (target != sv3::env2Target::pitch)
                for (const auto& cutoff : cutoffs)
                    row(sv3::ModSource::env2, egInt, cutoff);
            if (target != sv3::env2Target::cutoff)
                row(sv3::ModSource::env2, egInt, pitch);
            row(sv3::ModSource::velocity, plainOf(state, pv::envelopeParameterId(part, 1, "velocity")), loudness);
            // Velocity to Cutoff to every one of those cutoffs, as Env Amount (0.34.0, D664; Filter 1's first setting
            // whatever its type before)
            for (const auto& cutoff : cutoffs)
                row(sv3::ModSource::velocity, plainOf(state, pv::voiceParameterId(part, "velToP1")), cutoff);
            row(sv3::ModSource::wheel, plainOf(state, pv::voiceParameterId(part, "wheelToLfo1")), depth);
            // the wheel on Layer LFO 1 (D582); 0.22.0: listed at 0 too, as the wheel on LFO 1 is, so it can be found in
            // the fixed rows (and on the Mod wheel's card) before it is set
            row(sv3::ModSource::wheel, plainOf(state, pv::voiceParameterId(part, "wheelToGlfo1")), layerLfoDepthTarget(layer));
            row(sv3::ModSource::bend, 1.0f, pitch);
        };
        for (int layer = 0; layer < 2; ++layer)
        {
            addRows(layer, Kind::matrix);
            addBuiltIn(layer);
        }
        for (int layer = 0; layer < 2; ++layer)
            addRows(layer, Kind::effectRoute);
    }

    const std::vector<RoutingRow>& ModRoutings::rows()
    {
        const auto parameters = synth.parameterEpoch(), structure = synth.structureEpoch();
        if (! built || parameters != seenParameterEpoch || structure != seenStructureEpoch)
        {
            rebuild();
            built = true;
            seenParameterEpoch = parameters;
            seenStructureEpoch = structure;
        }
        return cache;
    }

    std::vector<RoutingRow> ModRoutings::movers(const juce::String& parameterId)
    {
        std::vector<RoutingRow> found;
        if (parameterId.isEmpty())
            return found;
        for (const auto& row : rows())
            if (row.targetId == parameterId)
                found.push_back(row);
        return found;
    }

    bool ModRoutings::canBeMoved(const juce::String& parameterId) const
    {
        const auto& state = synth.getValueTreeState();
        for (int layer = 0; layer < 2; ++layer)
        {
            Destination d;
            if (! destinationOf(layer, parameterId, d))
                continue;
            const auto target = d.kind == Kind::matrix ? matrixTarget(state, layer, d.number) : effectTarget(state, layer, d.number);
            return ! target.stale;
        }
        return false;
    }

    int ModRoutings::freeRows(int layer, RoutingRow::Kind kind) const
    {
        if (kind == Kind::builtIn)
            return 0;
        const auto& state = synth.getValueTreeState();
        const auto part = partOf(layer);
        const int count = kind == Kind::matrix ? sv3::matrixSlotCount : sv3::effectRouteCount;
        int free = 0;
        for (int i = 1; i <= count; ++i)
        {
            auto id = [&](const char* field)
            {
                return kind == Kind::matrix ? pv::matrixParameterId(part, i, field) : pv::effectRouteParameterId(part, i, field);
            };
            if (choiceOf(state, id("src")) == 0 && choiceOf(state, id("dst")) == 0 && plainOf(state, id("amount")) == 0.0f)
                ++free;
        }
        return free;
    }

    bool ModRoutings::rowKindFor(int layer, const juce::String& parameterId, RoutingRow::Kind& kind) const
    {
        Destination d;
        if (! destinationOf(juce::jlimit(0, 1, layer), parameterId, d))
            return false;
        kind = d.kind;
        return true;
    }

    int ModRoutings::pinnedKnobOfSource(int source) const
    {
        for (int k = 0; k < sv3::macroCount; ++k)
            if (source == static_cast<int>(sv3::macroSource(k)) && ! synth.pinOf(k).empty())
                return k + 1;
        return 0;
    }

    bool ModRoutings::refusePinnedKnob(int source)
    {
        // a routing from a pinned knob (WP31): refused, the hint line says why
        if (const int knob = pinnedKnobOfSource(source); knob > 0)
        {
            synth.getInterfaceModel().refuse("Knob " + juce::String(knob) + " is a pin: unpin it first");
            return true;
        }
        return false;
    }

    ModRoutings::Reach ModRoutings::reach(int layer, int source, const juce::String& parameterId)
    {
        layer = juce::jlimit(0, 1, layer);
        Destination d;
        if (! sources::offered(source) || ! destinationOf(layer, parameterId, d))
            return Reach::cannot;
        if (pinnedKnobOfSource(source) > 0)
            return Reach::cannot; // a pinned knob is one setting, no macro (WP31): Modulate with leaves it out
        const auto& state = synth.getValueTreeState();
        if ((d.kind == Kind::matrix ? matrixTarget(state, layer, d.number) : effectTarget(state, layer, d.number)).stale)
            return Reach::cannot;
        // an effect route moves its setting only with a part-wide source (EffectRoutes.h): a voice's would be ignored
        if (d.kind == Kind::effectRoute && ! sv3::isPartWideSource(static_cast<sv3::ModSource>(source)))
            return Reach::cannot;
        // one row a source and target
        if (rowOn(layer, source, parameterId, d) != nullptr)
            return Reach::already;
        return freeRows(layer, d.kind) == 0 ? Reach::full : Reach::yes;
    }

    const RoutingRow* ModRoutings::rowOn(int layer, int source, const juce::String& parameterId, const Destination& d)
    {
        // a master effect's routes are in both layers. A built-in row by the knob it names, the rest by what they move: a
        // pitch has two knobs, and its row names the one its swing fits
        const bool master = parameterId.startsWith("f");
        for (const auto& row : rows())
            if (row.source == source && (row.layer == layer || master)
                && (row.targetId == parameterId || (row.kind == d.kind && row.destination == d.number)))
                return &row;
        return nullptr;
    }

    std::optional<RoutingRow> ModRoutings::routed(int layer, int source, const juce::String& parameterId)
    {
        Destination d;
        if (reach(layer, source, parameterId) != Reach::already || ! destinationOf(juce::jlimit(0, 1, layer), parameterId, d))
            return std::nullopt;
        const auto* row = rowOn(juce::jlimit(0, 1, layer), source, parameterId, d);
        return row != nullptr && row->kind != Kind::builtIn ? std::optional<RoutingRow>(*row) : std::nullopt;
    }

    juce::String ModRoutings::refusal(int layer, int source, const juce::String& parameterId)
    {
        layer = juce::jlimit(0, 1, layer);
        // a source's Octave is a part of its pitch, which the Semitone beside it stands for
        if (parameterId.startsWith(pv::partPrefix(partOf(layer)) + ".g") && parameterId.endsWith(".oct"))
            return "drop it on Semitone";
        Destination d;
        if (! sources::offered(source) || ! destinationOf(layer, parameterId, d))
            return {};
        if (reach(layer, source, parameterId) == Reach::full)
            return d.kind == Kind::effectRoute ? "all effect mod slots are in use" : "all 24 mod slots are in use";
        if (d.kind == Kind::effectRoute && ! sv3::isPartWideSource(static_cast<sv3::ModSource>(source)))
            return "an effect plays all notes at once, take a Layer LFO, Step Seq or a macro";
        return {};
    }

    ModRoutings::Start ModRoutings::startOf(int layer, int source, const juce::String& parameterId, float value) const
    {
        Destination d;
        if (destinationOf(juce::jlimit(0, 1, layer), parameterId, d) && d.kind == Kind::matrix && sv3::isPitchDestination(d.number))
        {
            if (parameterId.endsWith(".fine"))
                return { 0.2f / sv3::matrixPitchSemitones, static_cast<int>(sv3::ModCurve::linear) };
            return { 12.0f / sv3::matrixPitchSemitones,
                     static_cast<int>(source == sourceIndex(sv3::ModSource::step) ? sv3::ModCurve::quantized : sv3::ModCurve::linear) };
        }
        return { sources::dropAmount(value, source), static_cast<int>(sv3::ModCurve::linear) };
    }

    juce::String ModRoutings::stepNoteWords(const juce::String& parameterId)
    {
        const int layer = parameterId.startsWith("pB.") ? 1 : 0;
        const auto steps = pv::partPrefix(partOf(layer)) + ".step.s";
        const auto number = parameterId.substring(steps.length());
        if (! parameterId.startsWith(steps) || number.isEmpty() || ! number.containsOnly("0123456789"))
            return {};
        const auto& state = synth.getValueTreeState();
        for (const auto& row : rows())
        {
            if (row.layer != layer || ! row.pitch || row.stale || row.bypassed || row.source != sourceIndex(sv3::ModSource::step)
                || row.curve != static_cast<int>(sv3::ModCurve::quantized))
                continue;
            // what the engine makes of the step: the amount, then Scaled by, then the rounding. A macro's value is set;
            // another Scaled by is known only as a note plays, so the most it lets through stands
            float via = 1.0f;
            bool known = true;
            if (row.via > 0)
            {
                known = false;
                for (int k = 0; k < sv3::macroCount; ++k)
                    if (row.via == sourceIndex(sv3::macroSource(k)))
                    {
                        known = true;
                        via = plainOf(state, pv::macroParameterId(k + 1));
                    }
            }
            const sv3::MatrixSlot slot { sv3::ModSource::step, row.destination, row.amount, static_cast<sv3::ModSource>(row.via), sv3::ModCurve::quantized };
            const float value = plainOf(state, parameterId), note = sv3::slotContribution(slot, value, via);
            return amountWords(value) + dot() + (known || note == 0.0f ? "" : "up to ") + amountWords(note, true);
        }
        return {};
    }

    bool ModRoutings::quantizedStill(const juce::String& parameterId)
    {
        if (! parameterId.contains(".mod") || ! parameterId.endsWith(".amount"))
            return false;
        for (const auto& row : rows())
            if (row.pitch && row.curve == static_cast<int>(sv3::ModCurve::quantized) && rowParameterId(row, "amount") == parameterId)
                return std::round(row.amount * sv3::matrixPitchSemitones) == 0.0f;
        return false;
    }

    juce::String ModRoutings::targetName(int layer, const juce::String& parameterId) const
    {
        layer = juce::jlimit(0, 1, layer);
        Destination d;
        if (! destinationOf(layer, parameterId, d))
            return {};
        const auto& state = synth.getValueTreeState();
        return (d.kind == Kind::matrix ? matrixTarget(state, layer, d.number) : effectTarget(state, layer, d.number)).name;
    }

    int ModRoutings::add(int layer, int source, const juce::String& parameterId, float amount, int curve)
    {
        layer = juce::jlimit(0, 1, layer);
        if (reach(layer, source, parameterId) != Reach::yes)
            return -1;
        Destination d;
        if (! destinationOf(layer, parameterId, d))
            return -1;
        const auto& state = synth.getValueTreeState();
        const auto part = partOf(layer);
        const int count = d.kind == Kind::matrix ? sv3::matrixSlotCount : sv3::effectRouteCount;
        auto id = [&](int row, const char* field)
        {
            return d.kind == Kind::matrix ? pv::matrixParameterId(part, row + 1, field) : pv::effectRouteParameterId(part, row + 1, field);
        };
        int row = -1;
        for (int i = 0; i < count && row < 0; ++i)
            if (choiceOf(state, id(i, "src")) == 0 && choiceOf(state, id(i, "dst")) == 0 && plainOf(state, id(i, "amount")) == 0.0f)
                row = i;
        if (row < 0)
            return -1;
        // All six in one edit, so the audio sees the row whole (D157).
        synth.performUndoableEdit("Add modulation", [&]
        {
            setPlain(state, id(row, "src"), static_cast<float>(juce::jlimit(0, sv3::ModSources::count - 1, source)));
            setPlain(state, id(row, "dst"), static_cast<float>(d.number));
            setPlain(state, id(row, "amount"), juce::jlimit(-1.0f, 1.0f, amount));
            setPlain(state, id(row, "via"), 0.0f);
            setPlain(state, id(row, "curve"), static_cast<float>(juce::jlimit(0, sv3::modCurveCount - 1, curve)));
            setPlain(state, id(row, "bypass"), 0.0f);
        });
        return row;
    }

    int ModRoutings::addHeld(int layer, int source, const juce::String& parameterId, juce::RangedAudioParameter*& held)
    {
        held = nullptr;
        layer = juce::jlimit(0, 1, layer);
        if (reach(layer, source, parameterId) != Reach::yes)
            return -1;
        Destination d;
        if (! destinationOf(layer, parameterId, d))
            return -1;
        const auto& state = synth.getValueTreeState();
        const auto part = partOf(layer);
        const int count = d.kind == Kind::matrix ? sv3::matrixSlotCount : sv3::effectRouteCount;
        auto id = [&](int row, const char* field)
        {
            return d.kind == Kind::matrix ? pv::matrixParameterId(part, row + 1, field) : pv::effectRouteParameterId(part, row + 1, field);
        };
        int row = -1;
        for (int i = 0; i < count && row < 0; ++i)
            if (choiceOf(state, id(i, "src")) == 0 && choiceOf(state, id(i, "dst")) == 0 && plainOf(state, id(i, "amount")) == 0.0f)
                row = i;
        auto* amount = row >= 0 ? state.getParameter(id(row, "amount")) : nullptr;
        if (amount == nullptr)
            return -1;
        // the drag's gesture first, so its one step holds the row's writing too; the amount stays 0 until the drag moves
        // it, so the audio never hears half a row
        amount->beginChangeGesture();
        setPlain(state, id(row, "via"), 0.0f);
        setPlain(state, id(row, "curve"), 0.0f);
        setPlain(state, id(row, "bypass"), 0.0f);
        setPlain(state, id(row, "src"), static_cast<float>(juce::jlimit(0, sv3::ModSources::count - 1, source)));
        setPlain(state, id(row, "dst"), static_cast<float>(d.number));
        held = amount;
        return row;
    }

    juce::String ModRoutings::rowParameterId(const RoutingRow& row, const char* field) const
    {
        const auto part = partOf(row.layer);
        if (row.kind == Kind::matrix)
            return pv::matrixParameterId(part, row.index + 1, field);
        if (row.kind == Kind::effectRoute)
            return pv::effectRouteParameterId(part, row.index + 1, field);
        return {};
    }

    juce::String ModRoutings::builtInAmountId(const RoutingRow& row) const
    {
        const auto part = partOf(row.layer);
        if (row.source == sourceIndex(sv3::ModSource::env2))
            return pv::voiceParameterId(part, "env2ToP1");
        if (row.source == sourceIndex(sv3::ModSource::velocity))
            return row.targetId.isNotEmpty() ? pv::voiceParameterId(part, "velToP1") : pv::envelopeParameterId(part, 1, "velocity");
        if (row.source == sourceIndex(sv3::ModSource::wheel))
            return pv::voiceParameterId(part, row.targetType == "Layer LFO 1" ? "wheelToGlfo1" : "wheelToLfo1"); // D582
        return {}; // envelope 1 to loudness, bend to pitch: no parameter holds an amount
    }

    void ModRoutings::setAmount(const RoutingRow& row, float amount)
    {
        const auto id = row.kind == Kind::builtIn ? builtInAmountId(row) : rowParameterId(row, "amount");
        auto* p = synth.getValueTreeState().getParameter(id);
        if (p == nullptr)
            return;
        // A gesture of its own: one undo step. Inside a drag that holds the amount's gesture open (a ring, a box bar,
        // the Matrix's bar), none: the host sees one gesture for the drag, never one inside another (WP15).
        const float normalised = p->convertTo0to1(juce::jlimit(-1.0f, 1.0f, amount));
        if (synth.gestureOpenOn(*p))
        {
            p->setValueNotifyingHost(normalised);
            return;
        }
        p->beginChangeGesture();
        p->setValueNotifyingHost(normalised);
        p->endChangeGesture();
    }

    void ModRoutings::setSource(const RoutingRow& row, int source)
    {
        if (row.kind == Kind::builtIn)
            return;
        if (refusePinnedKnob(source))
            return;
        synth.performUndoableEdit("Modulation source", [&]
        {
            setPlain(synth.getValueTreeState(), rowParameterId(row, "src"), static_cast<float>(juce::jlimit(0, sv3::ModSources::count - 1, source)));
        });
    }

    void ModRoutings::setVia(const RoutingRow& row, int via)
    {
        if (row.kind == Kind::builtIn)
            return;
        if (refusePinnedKnob(via))
            return;
        synth.performUndoableEdit("Modulation via", [&]
        {
            setPlain(synth.getValueTreeState(), rowParameterId(row, "via"), static_cast<float>(juce::jlimit(0, sv3::ModSources::count - 1, via)));
        });
    }

    void ModRoutings::setCurve(const RoutingRow& row, int curve)
    {
        if (row.kind == Kind::builtIn)
            return;
        synth.performUndoableEdit("Modulation curve", [&]
        {
            setPlain(synth.getValueTreeState(), rowParameterId(row, "curve"), static_cast<float>(juce::jlimit(0, sv3::modCurveCount - 1, curve)));
        });
    }

    void ModRoutings::setBypass(const RoutingRow& row, bool bypassed)
    {
        if (row.kind == Kind::builtIn)
            return;
        synth.performUndoableEdit(bypassed ? "Bypass modulation" : "Turn modulation on", [&]
        {
            setPlain(synth.getValueTreeState(), rowParameterId(row, "bypass"), bypassed ? 1.0f : 0.0f);
        });
    }

    void ModRoutings::remove(const RoutingRow& row) { remove(std::vector<RoutingRow> { row }, "Remove modulation"); }

    int ModRoutings::clearSource(int source, int& scalings)
    {
        scalings = 0;
        if (source <= 0)
            return 0;
        const auto all = rows(); // read before any is changed
        int removed = 0;
        for (const auto& row : all)
        {
            if (row.kind == Kind::builtIn)
                continue;
            if (row.source == source)
            {
                for (const char* field : { "src", "dst", "amount", "via", "curve", "bypass" })
                    setPlain(synth.getValueTreeState(), rowParameterId(row, field), 0.0f);
                ++removed;
            }
            else if (row.via == source)
            {
                setPlain(synth.getValueTreeState(), rowParameterId(row, "via"), 0.0f);
                ++scalings;
            }
        }
        return removed;
    }

    void ModRoutings::remove(const std::vector<RoutingRow>& rowsGone, const juce::String& label)
    {
        if (std::none_of(rowsGone.begin(), rowsGone.end(), [](const RoutingRow& r) { return r.kind != Kind::builtIn; }))
            return;
        synth.performUndoableEdit(label, [&]
        {
            for (const auto& row : rowsGone)
                if (row.kind != Kind::builtIn)
                    for (const char* field : { "src", "dst", "amount", "via", "curve", "bypass" })
                        setPlain(synth.getValueTreeState(), rowParameterId(row, field), 0.0f);
        });
    }

    std::optional<float> ModRoutings::inUse(const juce::RangedAudioParameter& p, const sv3::LiveFrame& frame)
    {
        const auto id = p.getParameterID();
        const auto& state = synth.getValueTreeState();
        const bool fine = id.endsWith(".fine"), coarse = id.endsWith(".mix.transpose"), semitone = id.endsWith(".semi");
        if (! (fine || coarse || semitone) || ! id.startsWith("p"))
            return valueInUse(p, frame, state);
        const auto at = static_cast<std::size_t>(id[1] == 'B' ? 1 : 0);
        const auto& live = frame.layers[at];
        if (live.voices <= 0)
            return std::nullopt;
        const auto valueOf = [&](int source)
        {
            if (source == sourceIndex(sv3::ModSource::follower))
                return frame.followers[at]; // apart from the rest (LiveTap.h)
            return juce::isPositiveAndBelow(source, static_cast<int>(live.sources.size())) ? live.sources[static_cast<std::size_t>(source)] : 0.0f;
        };
        const auto semitonesOn = [&](const juce::String& knob)
        {
            float sum = 0.0f;
            for (const auto& row : rows())
                if (row.pitch && ! row.bypassed && ! row.stale && row.targetId == knob)
                    sum += sv3::matrixPitchSemitones
                           * sv3::slotContribution({ static_cast<sv3::ModSource>(row.source), row.destination, row.amount,
                                                     static_cast<sv3::ModSource>(row.via), static_cast<sv3::ModCurve>(row.curve) },
                                                   valueOf(row.source), valueOf(row.via));
            return sum;
        };
        const auto range = p.getNormalisableRange();
        const auto place = [&range](float plain) { return range.convertTo0to1(juce::jlimit(range.start, range.end, plain)); };
        const float set = p.convertFrom0to1(p.getValue());
        if (semitone)
        {
            // what its source plays (D444) but the part its Fine shows
            const auto all = valueInUse(p, frame, state);
            const float onFine = semitonesOn(id.upToLastOccurrenceOf(".", true, false) + "fine");
            return all.has_value() && onFine != 0.0f ? std::optional<float>(juce::jlimit(0.0f, 1.0f, *all - onFine / (range.end - range.start))) : all;
        }
        return place(set + semitonesOn(id) * (fine ? 100.0f : 1.0f));
    }

    std::optional<float> valueInUse(const juce::RangedAudioParameter& p, const sv3::LiveFrame& frame, const State& state)
    {
        // v0.35.1 Rack::liveValueOf, unchanged in what it reads
        const auto id = p.getParameterID();
        const auto field = id.fromLastOccurrenceOf(".", false, false);
        const auto at = [&p](float plain)
        {
            const auto range = p.getNormalisableRange();
            return range.convertTo0to1(juce::jlimit(range.start, range.end, plain));
        };
        const auto plainOf = [&state](const juce::String& other)
        {
            auto* q = state.getParameter(other);
            return q != nullptr ? q->convertFrom0to1(q->getValue()) : 0.0f;
        };
        const bool layered = id.startsWith("pA.") || id.startsWith("pB.");
        if (layered)
        {
            const auto& layer = frame.layers[id[1] == 'B' ? 1u : 0u];
            const auto rest = id.substring(3);
            if (rest == "mix.level" || rest == "mix.pan") // the Amp's (D423)
                return layer.voices > 0 ? std::optional<float>(at(rest == "mix.level" ? layer.ampLevelDb : layer.ampPan)) : std::nullopt;
            if (rest == "lfo1.rate" || rest == "lfo2.rate")
            {
                if (layer.voices <= 0 || plainOf(id.upToLastOccurrenceOf(".", true, false) + "sync") >= 0.5f)
                    return std::nullopt;
                const float octaves = juce::jlimit(-8.0f, 8.0f, layer.lfoRateOctaves[rest == "lfo1.rate" ? 0u : 1u]);
                return at(p.convertFrom0to1(p.getValue()) * std::exp2(octaves));
            }
            if (rest.startsWith("g") && rest.length() > 3 && rest[2] == '.' && (field == "level" || field == "pan" || field == "amount" || field == "semi"))
            {
                const int n = rest[1] - '0';
                if (n < 1 || n > 3 || layer.voices <= 0)
                    return std::nullopt;
                const auto& live = layer.slots[static_cast<std::size_t>(n - 1)];
                if (field == "semi") // D444: the pitch in use on the Semitone knob
                {
                    const auto slot = id.upToLastOccurrenceOf(".", true, false);
                    const float set = plainOf(slot + "oct") * 12.0f + plainOf(slot + "semi") + plainOf(slot + "fine") / 100.0f;
                    return at(plainOf(slot + "semi") + live.pitch - set);
                }
                return at(field == "level" ? live.level : field == "pan" ? live.pan : live.amount);
            }
        }
        if (! field.startsWith("p") || field.length() < 2 || ! field.substring(1).containsOnly("0123456789"))
            return std::nullopt;
        const int k = field.substring(1).getIntValue();
        if (k < 1 || k > 12)
            return std::nullopt;
        if (id.startsWith("f")) // a master effect: "f3.p2"
        {
            const int s = id.substring(1).upToFirstOccurrenceOf(".", false, false).getIntValue();
            if (s < 1 || s > 6)
                return std::nullopt;
            return frame.master[static_cast<std::size_t>(s - 1)][static_cast<std::size_t>(k - 1)];
        }
        if (! layered)
            return std::nullopt;
        const auto& layer = frame.layers[id[1] == 'B' ? 1u : 0u];
        const auto slot = id.fromFirstOccurrenceOf(".", false, false).upToFirstOccurrenceOf(".", false, false); // "g1", "p2", "i3"
        const int n = slot.substring(1).getIntValue();
        if (slot.startsWith("i") && n >= 1 && n <= 6)
            return layer.inserts[static_cast<std::size_t>(n - 1)][static_cast<std::size_t>(k - 1)];
        if ((slot.startsWith("g") || slot.startsWith("p")) && n >= 1 && n <= 3 && layer.voices > 0)
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
            {
                const auto& d = generic->currentDescriptor();
                if (k > d.usedParams)
                    return std::nullopt;
                const auto& live = layer.slots[static_cast<std::size_t>(slot.startsWith("g") ? n - 1 : 2 + n)];
                return sv3::unitsToNormalised(d.params[static_cast<std::size_t>(k - 1)], live.value[static_cast<std::size_t>(k - 1)]);
            }
        return std::nullopt;
    }
}
