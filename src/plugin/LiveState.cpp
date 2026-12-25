#include "LiveState.h"

namespace coolsynth::plugin
{
    LiveState::LiveState(coolsynth::synth::v3::EngineV3& e) : engine(e)
    {
        engine.setLiveTap(&tap);
    }

    LiveState::~LiveState()
    {
        engine.setLiveTap(nullptr);
    }

    void LiveState::windowShown() noexcept
    {
        ++windowsShowing;
        tap.setWanted(windowsShowing > 0);
    }

    void LiveState::windowHidden() noexcept
    {
        windowsShowing = windowsShowing > 0 ? windowsShowing - 1 : 0;
        tap.setWanted(windowsShowing > 0);
    }

    bool LiveState::read(coolsynth::synth::v3::LiveFrame& into) noexcept
    {
#if COOLSYNTH_WEB_TRIAL
        return readFor(0, into);
#else
        return tap.read(into);
#endif
    }

#if COOLSYNTH_WEB_TRIAL
    bool LiveState::readFor(int reader, coolsynth::synth::v3::LiveFrame& into) noexcept
    {
        if (tap.read(kept))
            ++keptCount;
        auto& mine = seen[reader == 1 ? 1 : 0];
        if (mine == keptCount)
            return false;
        mine = keptCount;
        into = kept;
        return true;
    }
#endif

    namespace
    {
        void raise(std::atomic<float>& held, float value) noexcept
        {
            float now = held.load(std::memory_order_relaxed);
            while (value > now && ! held.compare_exchange_weak(now, value, std::memory_order_relaxed))
            {
            }
        }
    }

    void LiveState::holdOutput(float left, float right, bool clipped) noexcept
    {
        raise(heldLeft, left);
        raise(heldRight, right);
        if (clipped)
            heldClip.store(true, std::memory_order_relaxed);
    }

    LiveState::HeldOutput LiveState::takeOutput() noexcept
    {
        return { heldLeft.exchange(0.0f, std::memory_order_relaxed), heldRight.exchange(0.0f, std::memory_order_relaxed),
                 heldClip.exchange(false, std::memory_order_relaxed) };
    }
}
