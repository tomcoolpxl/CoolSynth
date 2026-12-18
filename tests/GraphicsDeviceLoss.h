#pragma once

// Tests (D580): the graphics device lost in this process only, by the path JUCE itself takes on Windows when the
// display adapter goes or changes (VBlankDispatcher::reconfigureDisplays -> DxgiAdapters::updateAdapters, which
// releases every adapter, telling each Direct2D image and context that its device is gone, and makes them anew).
namespace coolsynth::testing
{
    /** Every Direct2D adapter released and made anew through JUCE's own DxgiAdapters, as after an adapter change. Returns
        the adapters released, or -1 where no Direct2D is (Mac, Linux). Nothing outside this process notices. */
    int loseGraphicsDevices();
}
