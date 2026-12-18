// Tests (D580): see GraphicsDeviceLoss.h. JUCE's own Direct2D classes, reached as juce_gui_basics.cpp reaches them.
#if defined(_WIN32)
 #define JUCE_CORE_INCLUDE_COM_SMART_PTR 1
 #define JUCE_CORE_INCLUDE_NATIVE_HEADERS 1
#endif
#include <juce_gui_basics/juce_gui_basics.h>

#if JUCE_WINDOWS
 #include <d2d1_3.h>
 #include <d3d11_2.h>
 #include <dxgi1_3.h>
 #include <dwrite_3.h>
 #include <dcomp.h>
 #include <juce_graphics/native/juce_EventTracing.h>
 #include <juce_core/detail/juce_FunctionPointerDestructor.h>
 #include <juce_graphics/native/juce_Direct2DMetrics_windows.h>
 #include <juce_graphics/native/juce_Direct2DGraphicsContext_windows.h>
 #include <juce_graphics/native/juce_DirectX_windows.h>
#endif

#include "GraphicsDeviceLoss.h"

namespace coolsynth::testing
{
    int loseGraphicsDevices()
    {
#if JUCE_WINDOWS
        juce::SharedResourcePointer<juce::DirectX> directX;
        auto& adapters = directX->adapters;
        const int released = adapters.getAdapterArray().size();
        // what updateAdapters does when the DXGI factory is no longer current (an adapter added, removed or reset):
        // every adapter released, its listeners told (each image drops its pages on it, each context its device), then
        // the adapters enumerated and made anew. Only the factory itself is kept, being still current.
        adapters.releaseAdapters();
        adapters.updateAdapters();
        return released;
#else
        return -1;
#endif
    }
}
