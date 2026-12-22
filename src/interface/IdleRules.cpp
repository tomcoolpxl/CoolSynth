// Why a knob does nothing now, and what wakes it (D201, D404; WP26 "knobs that do nothing" and its picks, D489).
//
// A knob is idle wherever a switch or a mode elsewhere makes it do nothing (WP26 pick 6 A: Detune at Unison 1, Time
// with Sync on, Voices under Legato, Strum with Chord Off and the rest), and where it belongs to an LFO, an envelope
// or a named macro that nothing reads ("not routed", as the free macro's "not assigned"). Not for an amount at zero
// elsewhere (pick 6 C, not taken). Each condition below is held by a render through the engine, offline, in
// "Idle knobs (0.9.8)" (tests/IdleKnobsTests.cpp): the knob at two far-apart values gives the same output while the
// condition holds, and different output once it is lifted. A condition the engine did not bear out is not here.
//
// Each reason comes with the step a player takes, in the panel's own control names ("turn on Arp", "set Mode to
// Poly"), and, where one action does it, the knob menu's first line and what it sets.

#include "InterfaceModel.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "interface/CombineModes.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "synth/v3/ChordMemory.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Part.h"
#include "synth/v3/Samples.h"
#include "synth/v3/UserLibrary.h"

namespace coolsynth::ui
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using Source = sv3::ModSource;

        constexpr std::uint32_t bit(Source s) noexcept { return 1u << static_cast<unsigned>(s); }

        /** True for a routing the engine plays now: a source, a destination, an amount, not bypassed, a target the
            engine moves; an effect route only from a source the same for every voice (EffectRoutes.h). */
        bool live(const RoutingRow& r)
        {
            if (r.source <= 0 || r.amount == 0.0f || r.bypassed || r.stale)
                return false;
            if (r.kind == RoutingRow::Kind::effectRoute)
                return sv3::isPartWideSource(static_cast<Source>(r.source))
                       && (r.via == 0 || sv3::isPartWideSource(static_cast<Source>(r.via)));
            return r.kind == RoutingRow::Kind::builtIn || r.targetTag.isNotEmpty();
        }

        /** "pA.g2.p4": "g", 2 and "p4"; false for anything that is not a slot's own setting. */
        bool splitSlot(const juce::String& local, juce::juce_wchar& kind, int& index, juce::String& field)
        {
            const auto slot = local.upToFirstOccurrenceOf(".", false, false);
            if (slot.length() < 2 || ! juce::String("gpif").containsChar(slot[0]) || ! slot.substring(1).containsOnly("0123456789"))
                return false;
            kind = slot[0];
            index = slot.substring(1).getIntValue();
            field = local.fromFirstOccurrenceOf(".", false, false);
            return field.isNotEmpty();
        }

        /** "p4": 4; 0 for any other field. */
        int valueNumber(const juce::String& field)
        {
            return field.length() >= 2 && field[0] == 'p' && field.substring(1).containsOnly("0123456789") ? field.substring(1).getIntValue() : 0;
        }
    }

    std::uint32_t InterfaceModel::sourcesRead(int layer) const
    {
        layer = juce::jlimit(0, 1, layer);
        if (const auto parameters = synth.parameterEpoch(), structure = synth.structureEpoch();
            parameters != readParameterEpoch || structure != readStructureEpoch)
        {
            readParameterEpoch = parameters;
            readStructureEpoch = structure;
            const auto& rows = synth.getModRoutings().rows();
            for (int l = 0; l < 2; ++l)
            {
                const juce::String prefix = l == 1 ? "pB." : "pA.";
                const auto slotPlays = [&](const juce::String& targetId)
                {
                    // a row to a slot switched off moves nothing (its type Off is already stale)
                    juce::juce_wchar kind = 0;
                    int index = 0;
                    juce::String field;
                    if (! targetId.startsWith(prefix) || ! splitSlot(targetId.substring(3), kind, index, field))
                        return true;
                    auto* on = parameter(targetId.upToLastOccurrenceOf(".", false, false) + ".on");
                    return on == nullptr || on->getValue() >= 0.5f;
                };
                // A row to another modulator (its rate, its times, LFO 1's depth) counts only once that one is read:
                // read in rounds until nothing more joins.
                std::uint32_t read = bit(Source::env1); // the amplifier
                for (int round = 0; round < 4; ++round)
                {
                    auto more = read;
                    for (const auto& r : rows)
                    {
                        if (r.layer != l || ! live(r) || ! slotPlays(r.targetId))
                            continue;
                        // what the row moves, when that is a modulator of the layer
                        Source moved = Source::none;
                        if (r.targetId == prefix + "lfo1.rate" || (r.targetTag == "LFO" && r.targetType == "Voice LFO 1"))
                            moved = Source::lfo1;
                        else if (r.targetId == prefix + "lfo2.rate" || (r.targetTag == "LFO" && r.targetType == "Voice LFO 2"))
                            moved = Source::lfo2;
                        else if (r.targetTag == "LFO" && r.targetType == "Layer LFO 1") // the wheel on its depth (D582)
                            moved = Source::glfo1;
                        else if (r.targetTag == "ENV")
                            moved = r.targetType == "Env 2" ? Source::env2 : r.targetType == "Env 3" ? Source::env3 : Source::env1;
                        if (moved != Source::none && (read & bit(moved)) == 0)
                            continue;
                        more |= bit(static_cast<Source>(r.source));
                        if (r.via > 0)
                            more |= bit(static_cast<Source>(r.via));
                    }
                    if (more == read)
                        break;
                    read = more;
                }
                readSources[static_cast<std::size_t>(l)] = layerEmpty(l) ? 0u : read;
            }
        }
        return readSources[static_cast<std::size_t>(layer)];
    }

    Idle InterfaceModel::idleOf(const juce::String& id) const
    {
        namespace ids = coolsynth::parameters::ids;
        const auto make = [](juce::String reason, juce::String step, juce::String action = {}, std::vector<std::pair<juce::String, float>> sets = {})
        {
            Idle i;
            i.reason = std::move(reason);
            i.step = std::move(step);
            i.action = std::move(action);
            i.sets = std::move(sets);
            return i;
        };
        const auto value = [this](const juce::String& pid) { auto* p = parameter(pid); return p != nullptr ? p->getValue() : 0.0f; };
        const auto isOn = [&value](const juce::String& pid) { return value(pid) >= 0.5f; };
        const auto plain = [this](const juce::String& pid) { auto* p = parameter(pid); return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f; };
        const auto choiceOf = [this](const juce::String& pid)
        {
            auto* c = dynamic_cast<juce::AudioParameterChoice*>(parameter(pid));
            return c != nullptr ? c->getIndex() : 0;
        };
        const auto choiceName = [this](const juce::String& pid)
        {
            auto* c = dynamic_cast<juce::AudioParameterChoice*>(parameter(pid));
            return c != nullptr ? c->getCurrentChoiceName() : juce::String();
        };
        const auto letter = [](int layer) { return juce::String(layer == 1 ? "B" : "A"); };
        const auto emptyLayer = [&](int layer)
        {
            auto i = make("layer " + letter(layer) + " empty", "choose a sound for " + letter(layer), "Choose a sound for " + letter(layer) + juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")));
            i.chooseSoundFor = layer;
            return i;
        };
        const auto soloed = [&](int soloLayer)
        {
            auto i = make("solo", "unsolo " + letter(soloLayer), "Unsolo " + letter(soloLayer));
            i.unsolo = soloLayer;
            return i;
        };

        // ---- The layer, its slot, the free macro, what lies between the layers, the arp: as before (D404), each
        // now with its step
        const int layer = id.startsWith("pA.") ? 0 : id.startsWith("pB.") ? 1 : -1;
        const juce::String prefix = layer == 1 ? "pB." : "pA.";
        const auto local = layer >= 0 ? id.substring(3) : id;
        if (layer >= 0)
        {
            if (layerEmpty(layer))
            {
                auto i = emptyLayer(layer);
                i.reason = "layer empty";
                return i;
            }
            if (synth.soloLayer() == 1 - layer)
                return soloed(1 - layer);
        }
        // the faders of a layer (WP26 N7): as its own settings
        if (id == ids::volumeA || id == ids::volumeB)
        {
            const int of = id == ids::volumeB ? 1 : 0;
            if (layerEmpty(of))
            {
                auto i = emptyLayer(of);
                i.reason = "layer empty";
                return i;
            }
            if (synth.soloLayer() == 1 - of)
                return soloed(1 - of);
        }

        juce::juce_wchar kind = 0;
        int slotIndex = 0;
        juce::String field;
        const bool slotLike = splitSlot(local, kind, slotIndex, field);
        const juce::String slotPrefix = slotLike ? id.substring(0, id.length() - field.length() - 1) : juce::String();
        if (slotLike && field != "on" && field != "type")
        {
            // a slot's own setting while its switch is off (WP15 E11); its type and its switch stay lit
            if (parameter(slotPrefix + ".on") != nullptr && ! isOn(slotPrefix + ".on"))
                return make("slot off", "turn on the slot", "Turn on the slot", { { slotPrefix + ".on", 1.0f } });
            // a source slot's Normalize (D446) levels only the player's own file (WP15 bundle 7)
            if (layer >= 0 && kind == 'g' && field == "norm" && synth.getUserFile(layer, slotIndex).isEmpty())
                return make("built-in instrument", "load your own file");
            // 0.26.0: Tune tunes one file of the player's; Files plays a folder of them
            if (layer >= 0 && kind == 'g' && (field == "tune" || field == "files"))
            {
                const auto file = synth.getUserFile(layer, slotIndex);
                if (file.isEmpty())
                    return make("built-in instrument", "load your own file");
                const bool folder = coolsynth::synth::v3::UserLibrary::instance().fileFor(file).isDirectory();
                if (field == "tune" && folder)
                    return make("a folder: each file plays from its own note", "load one file");
                if (field == "files" && ! folder)
                    return make("one file", "load a folder");
            }
            // 0.28.0: End is the Sample's; a slice or a kit's file plays to its own end (D207), as the loop settings
            // rest with Loop off
            if (layer >= 0 && kind == 'g' && field == "end")
            {
                auto* first = dynamic_cast<pv::GenericSlotParameter*>(parameter(slotPrefix + ".p1"));
                if (first == nullptr || juce::String(first->currentDescriptor().name) != "Sample")
                    return make("not a Sample", "choose the Sample source");
                if (const auto file = synth.getUserFile(layer, slotIndex); file.isNotEmpty())
                {
                    const auto& d = first->currentDescriptor();
                    const bool folder = coolsynth::synth::v3::UserLibrary::instance().fileFor(file).isDirectory();
                    constexpr std::size_t slicesAt = 8; // Slices, the ninth: Off, Equal, Attacks (SampleGenerator::slices)
                    const int slices = static_cast<int>(std::lround(sv3::descriptorToUnits(d.params[slicesAt], value(slotPrefix + ".p9"))));
                    auto* files = dynamic_cast<juce::AudioParameterChoice*>(parameter(slotPrefix + ".files"));
                    if (! folder && slices > 0)
                        return make(juce::String("Slices ") + (slices == 1 ? "Equal" : "Attacks"), "set Slices to Off", "Set Slices to Off",
                                    { { slotPrefix + ".p9", sv3::unitsToNormalised(d.params[slicesAt], 0.0f) } });
                    if (folder && files != nullptr && files->getIndex() == 0)
                        return make("Files Kit", "set Files to Round Robin", "Set Files to Round Robin",
                                    { { slotPrefix + ".files", files->convertTo0to1(2.0f) } });
                }
            }
        }
        // a Free macro (D401, WP15 E16): no name and no routing reads it; a named one nothing reads (WP26 E25). A pin or
        // a default is its setting's own (WP31)
        if (id.startsWith("macro") && id.length() == 6)
        {
            const int m = id.getLastCharacter() - '1';
            if (auto* target = synth.knobTarget(m))
                return idleOf(target->getParameterID());
            if (macroIsFree(m))
                return make("not assigned", "right-click a setting, Pin to knob " + juce::String(juce::CharPointer_UTF8("\xe2\x80\xba ")) + juce::String(m + 1));
            if (juce::isPositiveAndBelow(m, sv3::macroCount))
            {
                const auto source = bit(sv3::macroSource(m));
                if ((sourcesRead(0) & source) == 0 && (sourcesRead(1) & source) == 0)
                    return make("not routed", "drag it onto a knob");
            }
        }
        // what lies between the layers: nothing while one plays alone, or one is empty
        if (id == pv::layerBalanceParameterId || id == pv::layerDetuneParameterId || id == pv::layerSpreadParameterId)
        {
            if (synth.soloLayer() >= 0)
                return soloed(synth.soloLayer());
            if (layerEmpty(1))
                return emptyLayer(1);
            if (layerEmpty(0))
                return emptyLayer(0);
        }

        // ---- The Layer page (WP26 E18)
        if (id == pv::partModeParameterId || id == pv::velocitySplitParameterId || id == pv::velocityFadeParameterId)
        {
            if (layerEmpty(1))
                return emptyLayer(1);
            if (layerEmpty(0))
                return emptyLayer(0);
            if (id != pv::partModeParameterId && choiceOf(pv::partModeParameterId) != 2)
                return make("Layer Mode " + choiceName(pv::partModeParameterId), "set Layer Mode to Velocity", "Set Layer Mode to Velocity",
                            { { pv::partModeParameterId, 1.0f } });
        }
        if (layer >= 0 && (local == "mix.keyLow" || local == "mix.keyHigh" || local == "mix.velLow" || local == "mix.velHigh"))
        {
            if (layerEmpty(1 - layer))
                return emptyLayer(1 - layer);
            if (local.startsWith("mix.key") && choiceOf(pv::partModeParameterId) != 1)
                return make("Layer Mode " + choiceName(pv::partModeParameterId), "set Layer Mode to Split", "Set Layer Mode to Split",
                            { { pv::partModeParameterId, 0.5f } });
        }
        // the FX fader: the share through the master effects, nothing with none on (WP26 N7)
        if (id == ids::volumeFx)
        {
            bool any = false;
            for (int f = 1; f <= pv::masterEffectSlots && ! any; ++f)
                any = choiceOf("f" + juce::String(f) + ".type") != 0 && isOn("f" + juce::String(f) + ".on");
            if (! any)
                return make("no master effects", "add one"); // 0.11.0 (WP34 bundle 3): no slot code
        }
        // Brightness and Space (WP26 E15): every filter, every delay, reverb and room of the sound
        if (id == ids::brightness || id == ids::space)
        {
            const bool bright = id == ids::brightness;
            bool any = false;
            for (int l = 0; l < 2 && ! any; ++l)
            {
                if (layerEmpty(l) || synth.soloLayer() == 1 - l)
                    continue;
                const juce::String p = l == 1 ? "pB." : "pA.";
                for (int s = 1; s <= (bright ? pv::partProcessorSlots : pv::partInsertSlots) && ! any; ++s)
                {
                    const auto slot = p + (bright ? "p" : "i") + juce::String(s);
                    const auto type = choiceName(slot + ".type");
                    any = isOn(slot + ".on") && (bright ? (type == "Ladder" || type == "SVF" || type == "Diode") : (type == "Delay" || type == "Reverb" || type == "Room"));
                }
            }
            for (int f = 1; f <= pv::masterEffectSlots && ! bright && ! any; ++f)
            {
                const auto type = choiceName("f" + juce::String(f) + ".type");
                any = isOn("f" + juce::String(f) + ".on") && (type == "Delay" || type == "Reverb" || type == "Room");
            }
            if (! any)
                return bright ? make("no filter", "add a Ladder or SVF") : make("no delay or reverb", "add a Delay, Reverb or Room");
        }

        // ---- The arp and the chord (WP26 E19, E20; 0.29.0: one arp and one chord for the sound, a switch per layer)
        const bool arpSetting = local.startsWith("arp") && local != ids::arpInternalTempoBpm; // the tempo is the synced effects' too
        const bool chordSetting = local.startsWith("chord.");
        if (arpSetting && layer < 0)
        {
            const auto is = [&local](const char* arpId) { return local == arpId; };
            if (! is(ids::arpEnabled))
            {
                if (! isOn(ids::arpEnabled))
                    return make("arp off", "turn on Arp", "Turn on Arp", { { ids::arpEnabled, 1.0f } });
                // 0.31.0: the layer the arp plays is empty while the other has a sound: the arp plays nothing (not the
                // layer choice itself, which is the way out)
                const int layers = choiceOf(ids::arpLayers);
                if (! is(ids::arpLayers) && layers != ids::arpLayerChoice::both)
                {
                    const int chosen = layers == ids::arpLayerChoice::b ? 1 : 0;
                    if (layerEmpty(chosen) && ! layerEmpty(1 - chosen))
                        return make("layer " + letter(chosen) + " empty", "set the arp's layers to " + letter(1 - chosen),
                                    "Arp on layer " + letter(1 - chosen),
                                    { { ids::arpLayers, static_cast<float>(1 - chosen) / static_cast<float>(ids::arpLayerChoice::count - 1) } });
                }
                // Offset and both loops: nothing while Euclid is off (the designer's page)
                const bool loopSetting = is(ids::arpOffset) || is(ids::arpEuclideanSteps) || is(ids::arpEuclideanPulses)
                                      || is(ids::arpNoteSteps) || is(ids::arpNotePulses);
                if (loopSetting && ! isOn(ids::arpRhythm))
                    return make("Euclid off", "turn on Euclid", "Turn on Euclid", { { ids::arpRhythm, 1.0f } });
                // Offset while both loops trigger on every step: every step plays and moves
                if (is(ids::arpOffset) && plain(ids::arpEuclideanPulses) >= plain(ids::arpEuclideanSteps)
                    && plain(ids::arpNotePulses) >= plain(ids::arpNoteSteps))
                    return make("both loops full", "lower Triggers");
                // Gate in Kit, where a note's end does nothing (Part.cpp)
                if (is(ids::arpGate))
                {
                    bool allKit = true;
                    for (int l = 0; l < 2; ++l)
                        if (! layerEmpty(l) && ids::arpPlaysLayer(choiceOf(ids::arpLayers), l))
                            allKit = allKit && choiceOf(pv::playParameterId(l == 1 ? pv::Part::b : pv::Part::a, "mode")) == 4;
                    if (allKit)
                        return make("Mode Kit", "set Mode to Poly");
                }
            }
        }
        if (chordSetting && layer < 0)
        {
            const auto type = choiceOf("chord.type");
            const int lastChoice = pv::chordTypeNames().size() - 1;
            const auto field = local.fromFirstOccurrenceOf("chord.", false, false);
            // 0.31.0: the Chord switch alone turns the chord on and off (the knob has no Off): off, its settings do nothing
            if (field != "on" && ! isOn("chord.on"))
                return make("Chord off", "turn on Chord", "Turn on Chord", { { "chord.on", 1.0f } });
            // a custom chord's notes: Custom 1's n1 to n5, Custom 2's c2.n1, Custom 3's c3.n1
            const int custom = field.startsWith("c2.") ? 2 : field.startsWith("c3.") ? 3 : (field.length() == 2 && field[0] == 'n') ? 1 : 0;
            const int customType = sv3::chordType::custom1 + custom - 1;
            if (custom > 0 && type != customType)
                return make("Chord " + choiceName("chord.type"), "set Chord to Custom " + juce::String(custom),
                            "Set Chord to Custom " + juce::String(custom), { { "chord.type", static_cast<float>(customType) / static_cast<float>(lastChoice) } });
            if (field == "learn" && ! sv3::chordType::isCustom(type))
                return make("Chord " + choiceName("chord.type"), "choose Custom 1, 2 or 3");
        }

        // ---- A layer's play and voice settings (WP26 E1, E2, E14)
        if (layer >= 0)
        {
            const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
            const auto modeId = pv::playParameterId(part, "mode");
            const int mode = choiceOf(modeId); // Poly, Mono, Legato, Unison, Kit
            const auto modeWords = "Mode " + choiceName(modeId);
            const auto setMode = [&](int to, const char* name)
            {
                return make(modeWords, juce::String("set Mode to ") + name, juce::String("Set Mode to ") + name, { { modeId, static_cast<float>(to) / 4.0f } });
            };
            if ((local == "play.voices" || local == "play.voiceSpread") && mode != 0)
                return setMode(0, "Poly");
            if ((local == "play.unison" || local == "play.unisonDetune" || local == "play.unisonSpread") && mode != 3)
                return setMode(3, "Unison");
            if (local == "play.priority" && (mode == 0 || mode == 4))
                return setMode(1, "Mono");
            const bool glideSetting = local == "voice.glide" || local == "voice.glideMode" || local == "voice.glideDown" || local == "play.glideLegato";
            if (glideSetting && mode == 4)
                return setMode(0, "Poly");
            if (glideSetting && local != "voice.glide" && value(pv::voiceParameterId(part, "glide")) <= 0.0f)
                return make("Glide 0 ms", "raise Glide");
            // 0.20.0 (D588): Slide glides between overlapping notes, never in the Kit mode; the threshold with Accent at 0
            if (local == "voice.slide" && mode == 4)
                return setMode(0, "Poly");
            if (local == "voice.accentThreshold" && value(pv::voiceParameterId(part, "accent")) <= 0.0f)
                return make("Accent 0 %", "raise Accent");
            // Key Track off on every source of the layer: what tunes the notes tunes nothing (Voice.cpp). Not Glide: the
            // note it glides from reaches the sources as well (NoteContext::glideFromNote)
            if (local == "play.bendRange" || local == "mix.fine" || local == "voice.drift")
            {
                bool sources = false, tracking = false;
                std::vector<std::pair<juce::String, float>> turnOn;
                for (int g = 1; g <= pv::partGeneratorSlots; ++g)
                {
                    const auto slot = prefix + "g" + juce::String(g);
                    if (choiceOf(slot + ".type") == 0 || ! isOn(slot + ".on"))
                        continue;
                    sources = true;
                    tracking = tracking || isOn(slot + ".key");
                    turnOn.push_back({ slot + ".key", 1.0f });
                }
                for (int p = 1; p <= pv::partProcessorSlots && ! tracking; ++p)
                {
                    const auto slot = prefix + "p" + juce::String(p);
                    const auto type = choiceName(slot + ".type");
                    if ((type == "Ladder" || type == "SVF" || type == "Diode" || type == "Comb") && isOn(slot + ".on"))
                        for (int k = 1; k <= pv::genericParameterCount; ++k)
                            if (auto* q = dynamic_cast<pv::GenericSlotParameter*>(parameter(slot + ".p" + juce::String(k)));
                                q != nullptr && q->isUsedByCurrentType() && pv::settingNameOf(*q) == "Key Track" && static_cast<juce::RangedAudioParameter*>(q)->getValue() > 0.0f)
                                tracking = true;
                }
                if (sources && ! tracking)
                    return make("Key Track off", "turn on Key Track", "Turn on Key Track", turnOn);
            }
            // EG int on Cutoff moves every filter of the layer with a cutoff (0.31.0): nothing without one playing; on
            // Pitch or both, every source. Velocity to P1: nothing without a P1 playing; the slot by its name (0.11.0,
            // WP34 bundle 3)
            const int egTarget = choiceOf(prefix + "voice.env2Target");
            if (local == "voice.env2ToP1" && egTarget == sv3::env2Target::cutoff)
            {
                bool filter = false;
                juce::String firstOff; // a filter there but switched off: its name and "turn it on", as before 0.31.0
                for (int p = 1; p <= pv::partProcessorSlots; ++p)
                {
                    const auto slot = prefix + "p" + juce::String(p);
                    const auto type = choiceName(slot + ".type");
                    const bool cutoff = type == "Ladder" || type == "SVF" || type == "Diode";
                    filter = filter || (cutoff && isOn(slot + ".on"));
                    if (cutoff && firstOff.isEmpty() && ! isOn(slot + ".on"))
                        firstOff = slot;
                }
                if (! filter && firstOff.isNotEmpty())
                {
                    const auto name = names::nameOf(state, firstOff);
                    return make(name + " off", "turn it on", "Turn on " + name, { { firstOff + ".on", 1.0f } });
                }
                if (! filter)
                    return make("no filter", "add a Ladder, SVF or Diode");
            }
            if (local == "voice.velToP1")
            {
                const auto p1 = names::nameOf(state, prefix + "p1");
                if (choiceOf(prefix + "p1.type") == 0)
                    return make(p1 + " empty", "add a filter");
                if (! isOn(prefix + "p1.on"))
                    return make(p1 + " off", "turn it on", "Turn on " + p1, { { prefix + "p1.on", 1.0f } });
            }
        }

        // ---- The modulators: one nothing reads (WP26 E24), then its own modes (E21 to E23)
        if (layer >= 0)
        {
            Source source = Source::none;
            if (local.startsWith("env2.")) source = Source::env2;
            else if (local.startsWith("env3.")) source = Source::env3;
            else if (local.startsWith("lfo1.") || local == "voice.wheelToLfo1") source = Source::lfo1;
            else if (local.startsWith("lfo2.")) source = Source::lfo2;
            else if (local.startsWith("glfo1.") || local == "voice.wheelToGlfo1") source = Source::glfo1; // D582
            else if (local.startsWith("glfo2.")) source = Source::glfo2;
            else if (local.startsWith("genv.")) source = Source::genv;
            else if (local.startsWith("step.")) source = Source::step;
            else if (local.startsWith("chaos.")) source = Source::chaos;
            else if (local.startsWith("follow.")) source = Source::follower; // 0.27.0
            // Env 2 has no chip to drag since 0.11.0 (WP34): its step is the Env knob on Filter 1's card, or the menu
            if (source == Source::env2 && (sourcesRead(layer) & bit(source)) == 0)
                return make("not routed", choiceOf(prefix + "p1.type") != 0 ? "turn up Env on " + names::nameOf(state, prefix + "p1")
                                                                            : juce::String("add a filter"));
            if (source != Source::none && (sourcesRead(layer) & bit(source)) == 0)
                return make("not routed", "drag " + synth.getModRoutings().sourceName(layer, static_cast<int>(source)) + " onto a knob");

            // envelopes: at Sustain 100 % the decay goes nowhere; a velocity-shaped one decays to a new peak on a
            // softer restrike, so not then
            const bool envelope = local.startsWith("env") || local.startsWith("genv.");
            if (envelope)
            {
                const auto env = local.upToFirstOccurrenceOf(".", true, false); // "env2." or "genv."
                const auto what = local.fromFirstOccurrenceOf(".", false, false);
                const bool global = env == "genv.";
                const bool oneShot = ! global && isOn(prefix + env + "oneShot");
                const bool flat = value(prefix + env + "sustain") >= 1.0f && (global || value(prefix + env + "velocity") <= 0.0f);
                if (what == "loop" && oneShot)
                    return make("One Shot on", "turn off One Shot", "Turn off One Shot", { { prefix + env + "oneShot", 0.0f } });
                if ((what == "hold" || what == "decay" || what == "decayCurve" || what == "loop") && flat && ! oneShot)
                    return make("Sustain 100 %", "lower Sustain");
            }
            // LFOs: Rate or Division by Sync; Phase only with Retrigger or One Shot; Retrigger under One Shot
            const bool lfo = local.startsWith("lfo") || local.startsWith("glfo");
            if (lfo)
            {
                const auto lfoPrefix = prefix + local.upToFirstOccurrenceOf(".", true, false);
                const auto what = local.fromFirstOccurrenceOf(".", false, false);
                const bool sync = isOn(lfoPrefix + "sync"), retrigger = isOn(lfoPrefix + "retrigger"), oneShot = isOn(lfoPrefix + "oneShot");
                if (what == "rate" && sync)
                    return make("Sync on", "turn off Sync", "Turn off Sync", { { lfoPrefix + "sync", 0.0f } });
                if (what == "division" && ! sync)
                    return make("Sync off", "turn on Sync", "Turn on Sync", { { lfoPrefix + "sync", 1.0f } });
                if (what == "phase" && ! retrigger && ! oneShot && ! sync)
                    return make("Retrigger off", "turn on Retrigger", "Turn on Retrigger", { { lfoPrefix + "retrigger", 1.0f } });
                if (what == "retrigger" && oneShot)
                    return make("One Shot on", "turn off One Shot", "Turn off One Shot", { { lfoPrefix + "oneShot", 0.0f } });
            }
            // the step modulator: steps past its Length; Glide with no Slide on
            if (local.startsWith("step."))
            {
                const auto what = local.fromFirstOccurrenceOf(".", false, false);
                const int length = juce::roundToInt(plain(prefix + "step.length"));
                const int n = what.startsWith("slide") ? what.substring(5).getIntValue()
                            : what.startsWith("accent") ? what.substring(6).getIntValue()
                            : what.startsWith("s") ? what.substring(1).getIntValue() : 0;
                if (n > length && (what == "s" + juce::String(n) || what == "slide" + juce::String(n) || what == "accent" + juce::String(n)))
                    return make("past Length", "raise Length");
                if (what == "glide")
                {
                    bool slide = false;
                    for (int i = 1; i <= length && ! slide; ++i)
                        slide = isOn(prefix + "step.slide" + juce::String(i));
                    if (! slide)
                        return make("no Slide on", "turn on a Slide");
                }
            }
        }

        // ---- A slot's own settings, by its type (WP26 E3 to E16)
        if (slotLike && (valueNumber(field) > 0 || (kind == 'g' && (field == "oct" || field == "semi" || field == "fine" || field == "key"
                                                                   || field == "combine" || field == "amount"))))
        {
            auto* first = dynamic_cast<pv::GenericSlotParameter*>(parameter(slotPrefix + ".p1"));
            if (first == nullptr)
                return {};
            const auto& d = first->currentDescriptor();
            const juce::String type = d.name;
            const auto indexOf = [&d](const char* name)
            {
                for (int k = 0; k < d.usedParams; ++k)
                    if (juce::String(d.params[static_cast<std::size_t>(k)].name) == name)
                        return k;
                return -1;
            };
            const auto idOf = [&](const char* name) { return slotPrefix + ".p" + juce::String(indexOf(name) + 1); };
            const auto units = [&](const char* name)
            {
                const int k = indexOf(name);
                return k < 0 ? 0.0f : sv3::descriptorToUnits(d.params[static_cast<std::size_t>(k)], value(idOf(name)));
            };
            const auto option = [&](const char* name) { return static_cast<int>(std::lround(units(name))); };
            const auto optionWord = [&](const char* name)
            {
                const int k = indexOf(name);
                const char* options = k < 0 ? nullptr : d.params[static_cast<std::size_t>(k)].options;
                return options == nullptr ? juce::String(option(name)) : juce::StringArray::fromTokens(options, "|", {})[option(name)];
            };
            const auto toOption = [&](const char* name, int to) -> std::pair<juce::String, float>
            {
                const int k = std::max(0, indexOf(name));
                return { idOf(name), sv3::unitsToNormalised(d.params[static_cast<std::size_t>(k)], static_cast<float>(to)) };
            };
            // a setting a routing moves decides nothing alone: a condition on it holds only while no routing moves it
            const auto moved = [&](const char* name)
            {
                for (const auto& r : synth.getModRoutings().movers(idOf(name)))
                    if (live(r))
                        return true;
                return false;
            };
            auto* own = parameter(id);
            if (own == nullptr)
                return {};
            const auto setting = valueNumber(field) > 0 ? pv::settingNameOf(*own) : juce::String();
            const auto is = [&setting](std::initializer_list<const char*> names)
            {
                for (const auto* n : names)
                    if (setting == n)
                        return true;
                return false;
            };
            const auto otherSlot = [&](int g) { return prefix + "g" + juce::String(g); };
            const auto plays = [&](const juce::String& slot) { return choiceOf(slot + ".type") != 0 && isOn(slot + ".on"); };

            if (kind == 'g' && layer >= 0)
            {
                // Combine and its Amount (E8, E13): the link with the slot before
                const int combine = choiceOf(slotPrefix + ".combine"); // Off, Sync, Ring, FM, AM, Live
                const bool grainLive = type == "Grain" && combine == 5 && slotIndex >= 2 && [&]
                {
                    for (int g = 2; g < slotIndex; ++g)
                        if (choiceName(otherSlot(g) + ".type") == "Grain" && choiceOf(otherSlot(g) + ".combine") == 5)
                            return false;
                    return true;
                }();
                if ((field == "combine" || field == "amount") && slotIndex >= 2 && ! plays(otherSlot(slotIndex - 1))
                    && ! (field == "amount" && type == "VA" && (combine == 2 || combine == 4))) // a VA's Ring and AM Amount still scale its level
                {
                    // the source before by its name, "VA off", "Source 1 empty" (0.11.0, WP34 bundle 3)
                    const auto before = names::nameOf(state, otherSlot(slotIndex - 1));
                    if (choiceOf(otherSlot(slotIndex - 1) + ".type") == 0)
                        return make(before + " empty", "add a source");
                    return make(before + " off", "turn it on", "Turn on " + before, { { otherSlot(slotIndex - 1) + ".on", 1.0f } });
                }
                if (field == "amount" && slotIndex >= 2)
                {
                    // WP34's combine block: a mode the type does not use ("Noise has no Sync", a click on the word
                    // goes to its first), then Sync and Live, which take no amount (combine::modesOf, as the engine)
                    namespace modes_ = coolsynth::ui::combine;
                    const auto modes = modes_::modesOf(type);
                    const auto mode = modes_::modeNames()[juce::jlimit(0, modes_::modeNames().size() - 1, combine)];
                    if (combine == 0)
                        return make("Combine Off", "choose a Combine");
                    if (! modes.contains(mode))
                        return make(type + " has no " + mode, "click: " + modes[0]);
                    if (combine == 1 || combine == 5)
                    {
                        juce::StringArray others;
                        for (const auto& m : modes)
                            if (m != "Sync" && m != "Live")
                                others.add(m);
                        const auto choose = others.size() > 1 ? others.joinIntoString(", ", 0, others.size() - 1) + " or " + others[others.size() - 1] : others[0];
                        return make(mode + " takes no amount", "choose " + choose);
                    }
                }
                if (field == "combine" && slotIndex >= 2 && combine > 0)
                {
                    // 0.11.0 bundle 3: the mode does nothing with the source before it (combine::idleWhy, the rule the
                    // block and the chain read: Sync with no wrap track before it, FM at Amount 0, a second Grain on Live)
                    const auto link = coolsynth::ui::combine::linkOf(synth.getValueTreeState(), synth.getModRoutings(), prefix, slotIndex);
                    if (const auto why = coolsynth::ui::combine::idleWhy(link); why.isNotEmpty())
                        return make(why, coolsynth::ui::combine::stepFor(link));
                }
                // a live Grain plays the slot before it: its own sample and its Key Track do nothing
                if (grainLive && (setting == "Sample" || field == "key"))
                    return make("Combine Live", "set Combine to Off", "Set Combine to Off", { { slotPrefix + ".combine", 0.0f } });
                // a source with no pitch of its own: Noise but Band and Chip (E5)
                if (field == "oct" || field == "semi" || field == "fine" || field == "key")
                {
                    if (type == "Noise" && option("Type") != 2 && option("Type") != 3)
                        return make("Type " + optionWord("Type"), "set Type to Band or Chip");
                }
                if (type == "VA")
                {
                    if (setting == "Pulse Width" && units("Shape") <= 2.0f + 1.0e-4f && ! moved("Shape"))
                        return make("Shape not Pulse", "set Shape to Pulse", "Set Shape to Pulse", { toOption("Shape", 3) });
                    if (is({ "Detune", "Spread", "Mix" }) && option("Unison") <= 1)
                        return make("Unison 1", "raise Unison");
                    if (setting == "Mix" && option("Unison") == 2)
                        return make("Unison 2", "raise Unison");
                }
                if (type == "Wavetable" && is({ "Detune", "Spread" }) && option("Unison") <= 1)
                    return make("Unison 1", "raise Unison");
                if (type == "Noise")
                {
                    const int t = option("Type"); // White, Pink, Band, Chip, Brown
                    if (setting == "Resonance" && t != 2)
                        return make("Type " + optionWord("Type"), "set Type to Band", "Set Type to Band", { toOption("Type", 2) });
                    if (is({ "Chip Mode", "Clock" }) && t != 3)
                        return make("Type " + optionWord("Type"), "set Type to Chip", "Set Type to Chip", { toOption("Type", 3) });
                    if (setting == "Width" && t == 3)
                        return make("Type Chip", "set Type to White", "Set Type to White", { toOption("Type", 0) });
                }
                if (type == "FM2" && is({ "Index", "Carrier" }) && value(idOf("Mix")) >= 1.0f && ! moved("Mix"))
                {
                    // the carrier still drives a Sync in the slot after it
                    const auto next = otherSlot(slotIndex + 1);
                    const bool syncedAfter = slotIndex < pv::partGeneratorSlots && plays(next) && choiceOf(next + ".combine") == 1
                                             && (choiceName(next + ".type") == "VA" || choiceName(next + ".type") == "Chip");
                    if (! (setting == "Carrier" && syncedAfter))
                        return make("Mix 100 %", "lower Mix");
                }
                if (type == "Sample" && is({ "Loop Start", "Loop End", "Loop Fade" }) && synth.getUserFile(layer, slotIndex).isEmpty()
                    && option("Sample") < sv3::SampleBank::sampleCount && option("Loop") == 0)
                    return make("Loop Off", "turn on Loop", "Turn on Loop", { toOption("Loop", 1) });
                if (type == "Chip")
                {
                    const int chip = option("Chip"), wave = option("Wave");
                    const bool pulse = wave == 0 || wave == 6 || wave == 7 || wave == 8;
                    if (setting == "Duty" && ! pulse)
                        return make("Wave " + optionWord("Wave"), "set Wave to Pulse", "Set Wave to Pulse", { toOption("Wave", 0) });
                    if (setting == "Duty" && (chip == 4 || chip == 5))
                        return make("Chip " + optionWord("Chip"), "set Chip to NES", "Set Chip to NES", { toOption("Chip", 0) });
                    if (setting == "Table" && wave != 9)
                        return make("Wave " + optionWord("Wave"), "set Wave to Table", "Set Wave to Table", { toOption("Wave", 9) });
                    if (is({ "Speed", "Depth" }) && option("Sequence") == 0)
                        return make("Sequence Off", "choose a Sequence");
                    if (setting == "Output" && chip == 6)
                        return make("Chip SCC", "choose another Chip");
                }
            }
            if (kind == 'p' && layer >= 0)
            {
                if (type == "Ladder")
                {
                    if (setting == "Bass" && option("Mode") >= 2)
                        return make("Mode " + optionWord("Mode"), "set Mode to LP24", "Set Mode to LP24", { toOption("Mode", 0) });
                    if (setting == "G3 To Cutoff" && ! plays(otherSlot(3)))
                    {
                        const auto g3 = names::nameOf(state, otherSlot(3)); // "Source 3 empty", "Noise off" (0.11.0, WP34 bundle 3)
                        if (choiceOf(otherSlot(3) + ".type") == 0)
                            return make(g3 + " empty", "add a source");
                        return make(g3 + " off", "turn it on", "Turn on " + g3, { { otherSlot(3) + ".on", 1.0f } });
                    }
                }
                if (type == "SVF")
                {
                    if (setting == "Morph" && option("Mode") != 4)
                        return make("Mode " + optionWord("Mode"), "set Mode to LP>HP", "Set Mode to LP>HP", { toOption("Mode", 4) });
                    if (setting == "Curve" && option("Character") == 0)
                        return make("Character Clean", "set Character to SID 6581", "Set Character to SID 6581", { toOption("Character", 1) });
                }
            }
            if (kind == 'i' || kind == 'f')
            {
                if (type == "Delay" || type == "Pitch" || type == "Tremolo") // 0.33.0: the Tremolo's Rate as the Delay's Time
                {
                    const char* timeName = type == "Delay" ? "Time" : type == "Tremolo" ? "Rate" : "Delay";
                    const bool sync = option("Sync") == 1;
                    if (setting == timeName && sync)
                        return make("Sync on", "turn off Sync", "Turn off Sync", { toOption("Sync", 0) });
                    if (setting == "Division" && ! sync)
                        return make("Sync off", "turn on Sync", "Turn on Sync", { toOption("Sync", 1) });
                }
                if (type == "Stutter" && is({ "Interval", "Offset", "Chance", "Gate" }) && option("Hold") == 1 && ! moved("Hold"))
                    return make("Hold on", "turn off Hold", "Turn off Hold", { toOption("Hold", 0) });
            }
        }
        return {};
    }

    bool InterfaceModel::wake(const Idle& idle)
    {
        if (idle.action.isEmpty() || idle.chooseSoundFor >= 0)
            return false;
        if (idle.unsolo >= 0)
        {
            // as the lid's Solo switch: a way of listening, not an edit of the sound, so no undo step
            if (synth.soloLayer() == idle.unsolo)
                synth.setSoloLayer(-1);
            touched();
            return true;
        }
        synth.performUndoableEdit(idle.action, [this, &idle]
        {
            for (const auto& [pid, to] : idle.sets)
                if (auto* p = parameter(pid); p != nullptr && p->getValue() != to)
                    p->setValueNotifyingHost(to);
        });
        touched();
        return true;
    }
}
