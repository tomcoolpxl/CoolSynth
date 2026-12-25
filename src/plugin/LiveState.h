#pragma once

#include <atomic>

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
#if COOLSYNTH_WEB_TRIAL
        /** The web UI trial (src/webtrial) reads the tap beside the panel, and the tap has one reader: every record
            read goes through one kept copy, and each reader (0 the panel, 1 the trial) gets each kept record once.
            Message thread. */
        [[nodiscard]] bool readFor(int reader, coolsynth::synth::v3::LiveFrame& into) noexcept;
#endif

        /** Whether the engine is asked to fill the record now. */
        [[nodiscard]] bool wanted() const noexcept { return tap.wanted(); }

        /** The stage the scope shows (WP32, LiveScope's codes), -1 the newest voice after its Amp, and the layer in
            view. The engine takes it at its next block. */
        void askScope(int code, int layerInView) noexcept { tap.askScope(code, layerInView); }

        /** The level past which the engine's soft clip bends the main output (EngineV3::softClip's knee, -1.94 dBFS). */
        static constexpr float clipKnee = 0.8f;

        /** The OUT meter's peaks and clip since the window last took them (0.9.7, WP23): every block's, so a short
            peak between two frames is seen. The audio thread holds a block's; the message thread takes them. */
        struct HeldOutput
        {
            float left = 0.0f, right = 0.0f;
            bool clipped = false;
        };
        void holdOutput(float left, float right, bool clipped) noexcept;
        [[nodiscard]] HeldOutput takeOutput() noexcept;

    private:
        coolsynth::synth::v3::EngineV3& engine;
        coolsynth::synth::v3::LiveTap tap;
        int windowsShowing = 0;
        std::atomic<float> heldLeft { 0.0f }, heldRight { 0.0f };
        std::atomic<bool> heldClip { false };
#if COOLSYNTH_WEB_TRIAL
        coolsynth::synth::v3::LiveFrame kept {};
        std::uint64_t keptCount = 0;
        std::uint64_t seen[2] {};
#endif
    };
}
