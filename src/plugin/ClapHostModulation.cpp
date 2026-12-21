#include "plugin/ClapHostModulation.h"

#include <algorithm>
#include <cmath>

#include "parameters/ParameterIDs.h"
#include "parameters/TextToValue.h"
#include "parameters/v3/PartParameters.h"
#include "synth/v3/EngineV3.h"
#include "synth/v3/ModMatrix.h"

namespace coolsynth::plugin
{
    namespace
    {
        namespace d = coolsynth::synth::v3::modDestination;

        struct PolyPlace
        {
            int layer = -1;
            int destination = 0;
            float factor = 0.0f;
        };

        /** The Matrix destination a voice holds the setting `id` as, and its units per 0..1 of the setting; layer -1 for
            a setting the voices do not hold each for themselves. */
        PolyPlace polyPlaceOf(const juce::String& id)
        {
            PolyPlace none;
            if (! (id.startsWith("pA.") || id.startsWith("pB.")))
                return none;
            const int layer = id[1] == 'A' ? 0 : 1;
            const auto rest = id.substring(3);           // "g1.p3", "env2.times", "voice.accent"
            const auto head = rest.upToFirstOccurrenceOf(".", false, false);
            const auto field = rest.fromFirstOccurrenceOf(".", false, false);
            const auto numberAfter = [](const juce::String& s, int from) { return s.substring(from).getIntValue(); };
            const auto slotOf = [&](const juce::String& prefix) -> int
            {
                if (! head.startsWith(prefix) || head.length() != prefix.length() + 1)
                    return -1;
                const int n = numberAfter(head, prefix.length());
                return n >= 1 && n <= 3 ? n - 1 : -1;
            };
            const auto parameterOf = [&]() -> int
            {
                if (! field.startsWith("p") || ! field.substring(1).containsOnly("0123456789"))
                    return -1;
                const int k = numberAfter(field, 1);
                return k >= 1 && k <= coolsynth::parameters::v3::genericParameterCount ? k - 1 : -1;
            };

            // a source slot: its values, level, pan, fine tune, mix amount and End
            if (const int slot = slotOf("g"); slot >= 0)
            {
                if (const int k = parameterOf(); k >= 0)
                    return { layer, d::generatorParameter(slot, k), 1.0f };
                if (field == "level")
                    return { layer, d::generator(slot, d::generatorField::level), 1.0f };
                if (field == "pan") // -1 .. 1, the Matrix's pan 1 a half
                    return { layer, d::generator(slot, d::generatorField::pan), 2.0f };
                if (field == "fine") // -50 .. 50 cents, one semitone over the range; the Matrix's pitch 1 is 48
                    return { layer, d::generator(slot, d::generatorField::pitch), 1.0f / coolsynth::synth::v3::matrixPitchSemitones };
                if (field == "amount")
                    return { layer, d::generator(slot, d::generatorField::amount), 1.0f };
                if (field == "end")
                    return { layer, d::generatorEnd(slot), 1.0f };
                return none;
            }
            // a filter or shaper slot's values
            if (const int slot = slotOf("p"); slot >= 0)
            {
                if (const int k = parameterOf(); k >= 0)
                    return { layer, d::processorParameter(slot, k), 1.0f };
                return none;
            }
            // an envelope's Times: 8 octaves over 0..1, the Matrix's 1 four
            if (const int e = slotOf("env"); e >= 0 && field == "times")
                return { layer, d::envelopeTimeBase + e, 2.0f };
            // a Voice LFO's rate: 0.01 to 50 Hz, log2(5000) octaves over 0..1, the Matrix's 1 four
            if ((head == "lfo1" || head == "lfo2") && field == "rate")
                return { layer, head == "lfo1" ? d::lfo1Rate : d::lfo2Rate,
                         static_cast<float>(std::log2(50.0 / 0.01) / coolsynth::synth::v3::matrixRateOctaves) };
            if (head == "voice" && field == "accent")
                return { layer, d::accent, 1.0f };
            return none;
        }

        /** A setting no host may modulate though it is continuous: the tempo, which the arps and synced LFOs follow
            as a clock, not a sound. */
        bool keptFromHost(const juce::String& id)
        {
            return id == juce::String(coolsynth::parameters::ids::arpInternalTempoBpm);
        }
    }

    ClapHostModulation::ClapHostModulation()
        : notesTable(std::make_unique<coolsynth::synth::v3::HostModulation>())
    {
        macroIndex.fill(-1);
    }

    ClapHostModulation::~ClapHostModulation() = default;

    ClapHostModulation::Counts ClapHostModulation::build(juce::AudioProcessor& processor, const juce::AudioProcessorValueTreeState& state)
    {
        tree = &state;
        const auto& all = processor.getParameters();
        entryCount = all.size();
        entries = std::make_unique<Entry[]>(static_cast<std::size_t>(entryCount));
        modulatable.clear();
        built = {};
        for (int i = 0; i < entryCount; ++i)
        {
            auto& e = entries[static_cast<std::size_t>(i)];
            auto* withId = dynamic_cast<juce::RangedAudioParameter*>(all[i]);
            auto* capable = dynamic_cast<coolsynth::parameters::HostModulatable*>(all[i]);
            if (withId == nullptr || capable == nullptr)
                continue;
            const auto& id = withId->paramID;
            indexOfId.emplace(id, i);
            e.parameter = withId;
            e.raw = state.getRawParameterValue(id);
            e.generic = dynamic_cast<const coolsynth::parameters::v3::GenericSlotParameter*>(all[i]);
            e.macro = dynamic_cast<const coolsynth::parameters::v3::MacroParameter*>(all[i]);
            // continuous only: a whole number (a step of 1 or more) is a choice in all but name
            const bool whole = withId->getNormalisableRange().interval >= 1.0f;
            if (e.raw == nullptr || whole || keptFromHost(id))
            {
                capable->setHostModulationKind(Kind::none);
                continue;
            }
            const auto poly = polyPlaceOf(id);
            e.kind = poly.layer >= 0 ? Kind::poly : Kind::mono;
            e.layer = poly.layer;
            e.destination = poly.destination;
            e.factor = poly.factor;
            e.effective.store(e.raw->load());
            capable->setHostModulationKind(e.kind);
            modulatable.push_back(i);
            if (e.macro != nullptr)
            {
                const int m = id.getTrailingIntValue() - 1; // "macro1" .. "macro8"
                if (m >= 0 && m < static_cast<int>(macroIndex.size()))
                    macroIndex[static_cast<std::size_t>(m)] = i;
            }
            ++(e.kind == Kind::poly ? built.poly : built.mono);
        }
        active.clear();
        active.reserve(modulatable.size());
        touched.clear();
        touched.reserve(modulatable.size());
        return built;
    }

    ClapHostModulation::Kind ClapHostModulation::kindOf(int parameterIndex) const noexcept
    {
        return parameterIndex >= 0 && parameterIndex < entryCount ? entries[static_cast<std::size_t>(parameterIndex)].kind : Kind::none;
    }

    std::atomic<float>* ClapHostModulation::getRawParameterValue(juce::StringRef parameterId) const
    {
        if (const auto found = indexOfId.find(juce::String(parameterId)); found != indexOfId.end())
        {
            auto& e = entries[static_cast<std::size_t>(found->second)];
            if (e.kind != Kind::none)
                return &e.effective;
        }
        return tree != nullptr ? tree->getRawParameterValue(parameterId) : nullptr;
    }

    // ----- monophonic -----

    void ClapHostModulation::setMonophonic(int index, float amount) noexcept
    {
        auto& e = entries[static_cast<std::size_t>(index)];
        e.offset = amount;
        if (amount != 0.0f && e.activePlace < 0)
        {
            e.activePlace = static_cast<int>(active.size());
            active.push_back(index); // reserved for every entry: never grows past it
        }
        else if (amount == 0.0f && e.activePlace >= 0)
        {
            const int last = active.back();
            active[static_cast<std::size_t>(e.activePlace)] = last;
            entries[static_cast<std::size_t>(last)].activePlace = e.activePlace;
            active.pop_back();
            e.activePlace = -1;
        }
    }

    bool ClapHostModulation::refresh() noexcept
    {
        const bool any = ! active.empty();
        if (! any && ! wasActive)
            return false;
        wasActive = any;
        if (! any)
            return false; // the settings themselves again, as they are
        for (const int i : modulatable)
        {
            auto& e = entries[static_cast<std::size_t>(i)];
            e.effective.store(e.raw->load(std::memory_order_relaxed), std::memory_order_relaxed);
        }
        // each offset onto its setting; a pin's onto the setting it is (WP31), a macro's own to the engine's macros
        for (const int i : active)
        {
            const auto& e = entries[static_cast<std::size_t>(i)];
            int to = i;
            if (e.macro != nullptr)
            {
                auto* target = e.macro->target();
                if (target == nullptr)
                    continue; // macroOffset() hands it on
                to = target->getParameterIndex();
                if (to < 0 || to >= entryCount || entries[static_cast<std::size_t>(to)].kind == Kind::none)
                    continue;
            }
            auto& t = entries[static_cast<std::size_t>(to)];
            if (t.summed == 0.0f)
                touched.push_back(to);
            t.summed += e.offset;
        }
        for (const int i : touched)
        {
            auto& e = entries[static_cast<std::size_t>(i)];
            const float offset = e.summed;
            e.summed = 0.0f;
            if (offset == 0.0f || (e.generic != nullptr && ! e.generic->takesHostOffset()))
                continue;
            const auto& range = e.parameter->getNormalisableRange();
            const float raw = e.raw->load(std::memory_order_relaxed);
            const float at = juce::jlimit(0.0f, 1.0f, range.convertTo0to1(raw) + offset);
            e.effective.store(range.convertFrom0to1(at), std::memory_order_relaxed);
        }
        touched.clear();
        return true;
    }

    float ClapHostModulation::macroOffset(int macro) const noexcept
    {
        if (macro < 0 || macro >= static_cast<int>(macroIndex.size()))
            return 0.0f;
        const int i = macroIndex[static_cast<std::size_t>(macro)];
        if (i < 0)
            return 0.0f;
        const auto& e = entries[static_cast<std::size_t>(i)];
        return e.macro != nullptr && e.macro->target() == nullptr ? e.offset : 0.0f;
    }

    float ClapHostModulation::monophonicOffset(int parameterIndex) const noexcept
    {
        return parameterIndex >= 0 && parameterIndex < entryCount ? entries[static_cast<std::size_t>(parameterIndex)].offset : 0.0f;
    }

    // ----- the host's events -----

    void ClapHostModulation::modulate(int parameterIndex, std::int32_t noteId, std::int16_t port, std::int16_t channel,
                                      std::int16_t key, double amount) noexcept
    {
        if (parameterIndex < 0 || parameterIndex >= entryCount)
            return;
        const auto& e = entries[static_cast<std::size_t>(parameterIndex)];
        if (e.kind == Kind::none || ! std::isfinite(amount))
            return;
        const float value = static_cast<float>(juce::jlimit(-1.0, 1.0, amount));
        if (noteId < 0 && port < 0 && channel < 0 && key < 0)
        {
            setMonophonic(parameterIndex, value);
            return;
        }
        if (e.kind != Kind::poly)
            return; // a host should not: the flags say monophonic only
        for (int place = 0; place < coolsynth::synth::v3::hostNoteCapacity; ++place)
        {
            const auto& n = notes[static_cast<std::size_t>(place)];
            if (n.live && matches(n, noteId, port, channel, key))
                notesTable->notes[static_cast<std::size_t>(place)].layers[static_cast<std::size_t>(e.layer)].set(e.destination, value * e.factor);
        }
    }

    bool ClapHostModulation::matches(const NoteMeta& n, std::int32_t noteId, std::int16_t port, std::int16_t channel,
                                     std::int16_t key) const noexcept
    {
        return (noteId < 0 || n.noteId == noteId) && (port < 0 || n.port == port) && (channel < 0 || n.channel == channel)
            && (key < 0 || n.key == key);
    }

    void ClapHostModulation::queueNote(const QueuedNote& note) noexcept
    {
        if (queueCount < queueCapacity)
        {
            queue[static_cast<std::size_t>(queueCount++)] = note;
            return;
        }
        // a flood past the queue (512 notes in one block): the note is lost, and with it its handle
        if (note.on && note.handle != 0)
            endNote(coolsynth::synth::v3::HostModulation::placeOf(note.handle));
    }

    void ClapHostModulation::noteOn(std::int32_t noteId, std::int16_t port, std::int16_t channel, std::int16_t key, double velocity,
                                    int time) noexcept
    {
        if (key < 0 || key > 127)
            return; // a note-on names its key
        const auto ch = static_cast<std::int16_t>(juce::jlimit<int>(0, 15, channel));
        // the same key struck again before its note-off: the earlier note's key counts as up (its voice is taken again)
        for (auto& n : notes)
            if (n.live && ! n.released && n.key == key && n.channel == ch && n.port == port)
                n.released = true;
        // a free place; else the oldest-used place whose key is up, told ended now
        int place = -1;
        for (int p = 0; p < coolsynth::synth::v3::hostNoteCapacity && place < 0; ++p)
            if (! notes[static_cast<std::size_t>(p)].live)
                place = p;
        if (place < 0)
            for (int p = 0; p < coolsynth::synth::v3::hostNoteCapacity && place < 0; ++p)
                if (notes[static_cast<std::size_t>(p)].released)
                {
                    endNote(p);
                    place = p;
                }
        std::uint32_t handle = 0;
        if (place >= 0)
        {
            ++uses;
            handle = static_cast<std::uint32_t>(place) + static_cast<std::uint32_t>(coolsynth::synth::v3::hostNoteCapacity) * uses;
            if (handle == 0 || coolsynth::synth::v3::HostModulation::placeOf(handle) != place)
            {
                uses = 1;
                handle = static_cast<std::uint32_t>(place) + static_cast<std::uint32_t>(coolsynth::synth::v3::hostNoteCapacity);
            }
            auto& slot = notesTable->notes[static_cast<std::size_t>(place)];
            slot.handle = handle;
            for (auto& l : slot.layers)
                l.clear();
            notes[static_cast<std::size_t>(place)] = { true, false, noteId, port, ch, key };
            ++liveCount;
        }
        queueNote({ std::max(0, time), true, static_cast<std::uint8_t>(ch), static_cast<std::uint8_t>(key),
                    static_cast<float>(juce::jlimit(0.0, 1.0, velocity)), handle });
    }

    void ClapHostModulation::noteOff(std::int32_t noteId, std::int16_t port, std::int16_t channel, std::int16_t key, double velocity,
                                     int time) noexcept
    {
        const float v = static_cast<float>(juce::jlimit(0.0, 1.0, velocity));
        bool any = false;
        for (int place = 0; place < coolsynth::synth::v3::hostNoteCapacity; ++place)
        {
            auto& n = notes[static_cast<std::size_t>(place)];
            if (! n.live || n.released || ! matches(n, noteId, port, channel, key))
                continue;
            n.released = true;
            any = true;
            queueNote({ std::max(0, time), false, static_cast<std::uint8_t>(n.channel), static_cast<std::uint8_t>(n.key), v, 0 });
        }
        // a key the table had no place for, by its key and channel
        if (! any && key >= 0 && key <= 127)
            queueNote({ std::max(0, time), false, static_cast<std::uint8_t>(juce::jlimit<int>(0, 15, channel)),
                        static_cast<std::uint8_t>(key), v, 0 });
    }

    // ----- notes ending -----

    void ClapHostModulation::endNote(int place) noexcept
    {
        auto& n = notes[static_cast<std::size_t>(place)];
        if (! n.live)
            return;
        if (endCount < static_cast<int>(ended.size()))
            ended[static_cast<std::size_t>(endCount++)] = { n.noteId, n.port, n.channel, n.key };
        auto& slot = notesTable->notes[static_cast<std::size_t>(place)];
        slot.handle = 0;
        for (auto& l : slot.layers)
            l.clear();
        n = {};
        --liveCount;
    }

    void ClapHostModulation::endFinishedNotes(const coolsynth::synth::v3::EngineV3& engine) noexcept
    {
        if (liveCount == 0)
            return;
        std::array<bool, coolsynth::synth::v3::hostNoteCapacity> held {};
        engine.markHostNotes([&](std::uint32_t handle)
        {
            const int place = coolsynth::synth::v3::HostModulation::placeOf(handle);
            if (notesTable->notes[static_cast<std::size_t>(place)].handle == handle)
                held[static_cast<std::size_t>(place)] = true;
        });
        for (int place = 0; place < coolsynth::synth::v3::hostNoteCapacity; ++place)
        {
            const auto& n = notes[static_cast<std::size_t>(place)];
            if (n.live && n.released && ! held[static_cast<std::size_t>(place)])
                endNote(place);
        }
    }

    void ClapHostModulation::releaseAll() noexcept
    {
        for (auto& n : notes)
            if (n.live)
                n.released = true;
        // the notes waiting for the next block go with the rest
        queueCount = 0;
    }

    void ClapHostModulation::forgetAll() noexcept
    {
        for (int place = 0; place < coolsynth::synth::v3::hostNoteCapacity; ++place)
        {
            auto& slot = notesTable->notes[static_cast<std::size_t>(place)];
            slot.handle = 0;
            for (auto& l : slot.layers)
                l.clear();
            notes[static_cast<std::size_t>(place)] = {};
        }
        liveCount = 0;
        queueCount = 0;
        endCount = 0;
        while (! active.empty())
            setMonophonic(active.back(), 0.0f);
    }

    int ClapHostModulation::liveNoteCount() const noexcept
    {
        return liveCount;
    }

    void ClapHostModulation::pushEnded(const clap_output_events* out, std::uint32_t time) noexcept
    {
        if (out != nullptr)
            for (int i = 0; i < endCount; ++i)
            {
                const auto& n = ended[static_cast<std::size_t>(i)];
                clap_event_note event {};
                event.header.size = sizeof(clap_event_note);
                event.header.time = time;
                event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                event.header.type = CLAP_EVENT_NOTE_END;
                event.header.flags = 0;
                event.note_id = n.noteId;
                event.port_index = n.port;
                event.channel = n.channel;
                event.key = n.key;
                event.velocity = 0.0;
                out->try_push(out, &event.header);
            }
        endCount = 0;
    }
}
