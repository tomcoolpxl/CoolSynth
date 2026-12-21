#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <clap/clap.h>
#include <clap-juce-extensions/clap-juce-extensions.h>

#include "parameters/HostModulatable.h"
#include "parameters/v3/SlotParameters.h"
#include "synth/v3/HostModulation.h"

namespace coolsynth::parameters::v3
{
    class MacroParameter;
}
namespace coolsynth::synth::v3
{
    class EngineV3;
}

/*
    A CLAP host's modulation (CoolSynth 0.30.0, docs/architecture.md "Host modulation"). CLAP lets a host add an offset
    to a setting without moving it (CLAP_EVENT_PARAM_MOD): for the whole plugin (monophonic), or for the voices one of
    its notes started (polyphonic, by the note's id, key, channel and port). The setting's value, its knob and its
    automation stay as they are; the offset goes when the host sends 0.

    Monophonic: the processor hands the engine each setting through a pointer; for a setting a host may modulate, the
    pointer is to a copy here, the setting's value with the offset added in its own 0..1, refreshed each block while any
    offset is set. With none set the processor reads the settings themselves, so nothing changes, bit for bit.

    Polyphonic: the settings a voice holds as a Matrix destination of its own (a slot's values, a source's level, pan,
    fine tune, mix amount and End, the envelopes' Times, the Voice LFOs' rates, Accent). Each host note gets a handle in
    the engine's table (synth/v3/HostModulation.h); the voices it starts add its offsets as one more Matrix row. When no
    voice holds a note any more and its key is up, the host is told the note ended (CLAP_EVENT_NOTE_END), and the place
    is free again.

    Audio thread, apart from build() and the bindings; nothing here allocates or locks once built.
*/
namespace coolsynth::plugin
{
    class ClapHostModulation final : public coolsynth::parameters::v3::RawValues
    {
    public:
        using Kind = coolsynth::parameters::HostModulatable::Kind;

        ClapHostModulation();
        ~ClapHostModulation() override;

        struct Counts
        {
            int poly = 0; // per note, and also for the whole layer
            int mono = 0; // for the whole layer or sound only
        };
        /** Message thread, once, after the tree exists: every parameter's kind, which the CLAP host reads as its flags. */
        Counts build(juce::AudioProcessor& processor, const juce::AudioProcessorValueTreeState& tree);
        [[nodiscard]] Counts counts() const noexcept { return built; }
        [[nodiscard]] Kind kindOf(int parameterIndex) const noexcept;

        /** The bindings' source: a setting a host may modulate reads its copy here, the rest the tree's own value. */
        [[nodiscard]] std::atomic<float>* getRawParameterValue(juce::StringRef parameterId) const override;

        [[nodiscard]] const coolsynth::synth::v3::HostModulation& table() const noexcept { return *notesTable; }

        // ----- the host's events, audio thread (or the host's flush while not processing) -----
        /** CLAP_EVENT_PARAM_MOD: all of note id, key, channel and port -1 is monophonic, anything else for the notes it
            names. `amount` in the setting's 0..1. */
        void modulate(int parameterIndex, std::int32_t noteId, std::int16_t port, std::int16_t channel, std::int16_t key,
                      double amount) noexcept;
        /** CLAP_EVENT_NOTE_ON, `time` in the next block. */
        void noteOn(std::int32_t noteId, std::int16_t port, std::int16_t channel, std::int16_t key, double velocity, int time) noexcept;
        /** CLAP_EVENT_NOTE_OFF and NOTE_CHOKE, wildcards (-1) as CLAP has them. */
        void noteOff(std::int32_t noteId, std::int16_t port, std::int16_t channel, std::int16_t key, double velocity, int time) noexcept;

        struct QueuedNote
        {
            int time = 0;
            bool on = false;
            std::uint8_t channel = 0; // 0..15
            std::uint8_t key = 0;
            float velocity = 0.0f;
            std::uint32_t handle = 0;
        };
        /** The host's notes for the next block, in the order they came (CLAP's are in time order). */
        [[nodiscard]] int queuedCount() const noexcept { return queueCount; }
        [[nodiscard]] const QueuedNote& queued(int i) const noexcept { return queue[static_cast<std::size_t>(i)]; }
        void clearQueue() noexcept { queueCount = 0; }

        /** Before the engine reads the settings: the monophonic offsets onto the copies. True while any is set, when the
            settings are read from the copies. */
        bool refresh() noexcept;
        /** A macro knob's monophonic offset, 0..1 units, while it is not a pin (a pin's goes to its setting). */
        [[nodiscard]] float macroOffset(int macro) const noexcept;

        /** After a render: every note whose key is up and that no voice holds has ended. */
        void endFinishedNotes(const coolsynth::synth::v3::EngineV3& engine) noexcept;
        /** Stop: every note's key counts as up (the engine fades them all out). */
        void releaseAll() noexcept;
        /** The host's notes and offsets forgotten, nothing told: the plugin was stopped or started again. */
        void forgetAll() noexcept;

        /** The ended notes since the last call, as CLAP_EVENT_NOTE_END events at `time`. */
        void pushEnded(const clap_output_events* out, std::uint32_t time) noexcept;

        // for the tests
        [[nodiscard]] int liveNoteCount() const noexcept;
        [[nodiscard]] int endedCount() const noexcept { return endCount; }
        [[nodiscard]] float monophonicOffset(int parameterIndex) const noexcept;

    private:
        struct Entry
        {
            Kind kind = Kind::none;
            int layer = -1;      // poly: 0 A, 1 B
            int destination = 0; // poly: the Matrix destination
            float factor = 0.0f; // poly: Matrix units per 0..1 of the setting
            juce::RangedAudioParameter* parameter = nullptr;
            const coolsynth::parameters::v3::GenericSlotParameter* generic = nullptr;
            const coolsynth::parameters::v3::MacroParameter* macro = nullptr;
            std::atomic<float>* raw = nullptr;
            std::atomic<float> effective { 0.0f };
            float offset = 0.0f;  // monophonic, in the setting's 0..1
            float summed = 0.0f;  // a refresh's own and its pinning knobs' offsets
            int activePlace = -1; // in `active`
        };
        struct NoteMeta
        {
            bool live = false;
            bool released = false;
            std::int32_t noteId = -1;
            std::int16_t port = 0, channel = 0, key = 0;
        };
        struct Ended
        {
            std::int32_t noteId = -1;
            std::int16_t port = 0, channel = 0, key = 0;
        };

        void setMonophonic(int index, float amount) noexcept;
        [[nodiscard]] bool matches(const NoteMeta& n, std::int32_t noteId, std::int16_t port, std::int16_t channel, std::int16_t key) const noexcept;
        void endNote(int place) noexcept;
        void queueNote(const QueuedNote& note) noexcept;

        std::unique_ptr<Entry[]> entries;
        int entryCount = 0;
        std::vector<int> modulatable; // every entry with a kind, in index order
        std::vector<int> active;      // the entries with a monophonic offset
        std::vector<int> touched;     // a refresh's scratch
        std::map<juce::String, int> indexOfId;
        const juce::AudioProcessorValueTreeState* tree = nullptr;
        bool wasActive = false;
        std::array<int, 8> macroIndex {};
        Counts built;

        std::unique_ptr<coolsynth::synth::v3::HostModulation> notesTable;
        std::array<NoteMeta, coolsynth::synth::v3::hostNoteCapacity> notes {};
        std::uint32_t uses = 0;
        int liveCount = 0;

        static constexpr int queueCapacity = 512;
        std::array<QueuedNote, queueCapacity> queue {};
        int queueCount = 0;
        std::array<Ended, coolsynth::synth::v3::hostNoteCapacity * 2> ended {};
        int endCount = 0;
    };
}
