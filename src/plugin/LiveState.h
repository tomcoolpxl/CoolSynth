#pragma once

#include "synth/v3/EngineV3.h"
#include "synth/v3/LiveTap.h"

/*
    The live state (D375, interface package WP02): what the screen learns of what the engine is doing, and only this.
    Owns the engine's live tap (engine LiveTap.h) and counts the windows showing: the tap is wanted while one is, so
    with none the engine fills and publishes nothing. Owned by the processor, so it outlives every window.
*/
namespace coolsynth::plugin
{
    class LiveState final
    {
    public:
        /** Hands its tap to the engine; the engine must outlive this, which takes the tap back when it goes. */
        explicit LiveState(coolsynth::synth::v3::EngineV3& engine);
        ~LiveState();
        LiveState(const LiveState&) = delete;
        LiveState& operator=(const LiveState&) = delete;

        /** A window calls these as it shows and hides. Counted: the tap is wanted while the count is above zero.
            Message thread. */
        void windowShown() noexcept;
        void windowHidden() noexcept;
        /** The newest record, at most once per frame. False when there is none newer. Message thread. */
        [[nodiscard]] bool read(coolsynth::synth::v3::LiveFrame& into) noexcept;

        /** Whether the engine is asked to fill the record now. */
        [[nodiscard]] bool wanted() const noexcept { return tap.wanted(); }

    private:
        coolsynth::synth::v3::EngineV3& engine;
        coolsynth::synth::v3::LiveTap tap;
        int windowsShowing = 0;
    };
}
