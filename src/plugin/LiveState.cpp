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
        return tap.read(into);
    }
}
