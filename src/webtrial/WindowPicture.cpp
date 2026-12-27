#include "webtrial/WindowPicture.h"

#if ! defined(_WIN32)

namespace coolsynth::webtrial
{
    juce::Image pictureOfWindow(juce::Component&, juce::Rectangle<int>, juce::String& error)
    {
        error = "A picture of the web view is not available here (Windows only).";
        return {};
    }
}

#else

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifndef PW_RENDERFULLCONTENT
 #define PW_RENDERFULLCONTENT 0x00000002 // Windows 8.1 and later; not in every SDK's headers
#endif

namespace coolsynth::webtrial
{
    juce::Image pictureOfWindow(juce::Component& component, juce::Rectangle<int> area, juce::String& error)
    {
        auto* peer = component.getPeer();
        if (peer == nullptr)
        {
            error = "The window is not on the screen.";
            return {};
        }
        const auto window = static_cast<HWND>(peer->getNativeHandle());
        RECT client {};
        if (window == nullptr || ! GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0)
        {
            error = "The window has no size.";
            return {};
        }
        const int wide = client.right, high = client.bottom;

        BITMAPINFO info {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = wide;
        info.bmiHeader.biHeight = -high; // top row first
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HDC screen = GetDC(window);
        HDC memory = CreateCompatibleDC(screen);
        HBITMAP bitmap = CreateDIBSection(memory, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        const auto before = SelectObject(memory, bitmap);
        const bool drawn = bitmap != nullptr && PrintWindow(window, memory, PW_CLIENTONLY | PW_RENDERFULLCONTENT) != 0;
        GdiFlush();

        juce::Image whole;
        if (drawn)
        {
            whole = juce::Image(juce::Image::RGB, wide, high, false);
            const juce::Image::BitmapData out(whole, juce::Image::BitmapData::writeOnly);
            const auto* in = static_cast<const juce::uint8*>(bits);
            for (int y = 0; y < high; ++y)
                for (int x = 0; x < wide; ++x)
                {
                    const auto* p = in + (static_cast<size_t>(y) * static_cast<size_t>(wide) + static_cast<size_t>(x)) * 4; // B, G, R, unused
                    out.setPixelColour(x, y, juce::Colour(p[2], p[1], p[0]));
                }
        }
        SelectObject(memory, before);
        if (bitmap != nullptr)
            DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(window, screen);
        if (! drawn)
        {
            error = "The window could not draw itself into a picture (PrintWindow failed).";
            return {};
        }

        // the area in the window's own coordinates, then in its pixels: the client's pixels over its logical size
        auto& top = peer->getComponent();
        const auto inTop = top.getLocalArea(&component, area);
        const double scale = top.getWidth() > 0 ? static_cast<double>(wide) / top.getWidth() : 1.0;
        const auto pixels = juce::Rectangle<int>(juce::roundToInt(inTop.getX() * scale), juce::roundToInt(inTop.getY() * scale),
                                                 juce::roundToInt(inTop.getWidth() * scale), juce::roundToInt(inTop.getHeight() * scale))
                                .getIntersection(whole.getBounds());
        if (pixels.isEmpty())
        {
            error = "That area is outside the window.";
            return {};
        }
        auto picture = whole.getClippedImage(pixels).createCopy();

        // all one colour: the web view's content did not reach the picture (a GPU that keeps it off PrintWindow)
        const auto first = picture.getPixelAt(0, 0);
        bool plain = true;
        for (int y = 0; y < picture.getHeight() && plain; y += 7)
            for (int x = 0; x < picture.getWidth() && plain; x += 7)
                plain = picture.getPixelAt(x, y) == first;
        if (plain)
        {
            error = "The picture came back one plain colour: the web view's drawing did not reach PrintWindow on this computer.";
            return {};
        }
        return picture;
    }
}

#endif
