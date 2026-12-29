#include "screen/NativeDrop.h"

// Kept in its own file so windows.h and the Objective-C runtime meet no JUCE header (as HostKeys.cpp).

#if defined(_WIN32)

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>

#include <atomic>
#include <cstdio>
#include <cstring>

#if defined(_MSC_VER)
 #pragma comment(lib, "ole32.lib")
 #pragma comment(lib, "shell32.lib")
#endif

namespace coolsynth::screen::nativedrop
{
    namespace
    {
        /** Our drop target on a web view window: the files' paths from the drag's CF_HDROP, the pointer, to the handler. */
        class Target final : public IDropTarget
        {
        public:
            explicit Target(Handler h) : handler(std::move(h)) {}

            HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
            {
                if (out == nullptr)
                    return E_POINTER;
                if (id == IID_IUnknown || id == IID_IDropTarget)
                {
                    *out = static_cast<IDropTarget*>(this);
                    AddRef();
                    return S_OK;
                }
                *out = nullptr;
                return E_NOINTERFACE;
            }
            ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
            ULONG STDMETHODCALLTYPE Release() override
            {
                const ULONG left = --refs;
                if (left == 0)
                    delete this;
                return left;
            }

            HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL at, DWORD* effect) override
            {
                files = pathsOf(data);
                if (! files.empty())
                    handler(Phase::enter, files, at.x, at.y);
                return answer(effect);
            }
            HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL at, DWORD* effect) override
            {
                if (! files.empty())
                    handler(Phase::move, files, at.x, at.y);
                return answer(effect);
            }
            HRESULT STDMETHODCALLTYPE DragLeave() override
            {
                if (! files.empty())
                    handler(Phase::leave, {}, 0, 0);
                files.clear();
                return S_OK;
            }
            HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL at, DWORD* effect) override
            {
                auto dropped = pathsOf(data);
                files.clear();
                if (! dropped.empty())
                    handler(Phase::drop, dropped, at.x, at.y);
                if (effect != nullptr)
                    *effect = dropped.empty() ? DROPEFFECT_NONE : DROPEFFECT_COPY;
                return S_OK;
            }

        private:
            HRESULT answer(DWORD* effect) const
            {
                if (effect != nullptr)
                    *effect = files.empty() ? DROPEFFECT_NONE : DROPEFFECT_COPY;
                return S_OK;
            }

            static std::vector<std::string> pathsOf(IDataObject* data)
            {
                std::vector<std::string> out;
                if (data == nullptr)
                    return out;
                FORMATETC format { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
                STGMEDIUM medium {};
                if (data->GetData(&format, &medium) != S_OK)
                    return out;
                if (auto* drop = static_cast<HDROP>(GlobalLock(medium.hGlobal)))
                {
                    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
                    for (UINT i = 0; i < count; ++i)
                    {
                        std::wstring wide(DragQueryFileW(drop, i, nullptr, 0), L'\0');
                        DragQueryFileW(drop, i, wide.data(), static_cast<UINT>(wide.size() + 1));
                        const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
                        std::string utf8(static_cast<std::size_t>(bytes), '\0');
                        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), utf8.data(), bytes, nullptr, nullptr);
                        out.push_back(std::move(utf8));
                    }
                    GlobalUnlock(medium.hGlobal);
                }
                ReleaseStgMedium(&medium);
                return out;
            }

            Handler handler;
            std::vector<std::string> files; // the drag's, from DragEnter: DragOver gets no data
            std::atomic<ULONG> refs { 1 };
        };

        std::string hex(HRESULT r)
        {
            char text[16] {};
            std::snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(r));
            return text;
        }

        std::string resultName(HRESULT r)
        {
            switch (r)
            {
                case S_OK: return "S_OK";
                case DRAGDROP_E_NOTREGISTERED: return "not registered";
                case DRAGDROP_E_INVALIDHWND: return "invalid window";
                case DRAGDROP_E_ALREADYREGISTERED: return "already registered";
                case E_OUTOFMEMORY: return "out of memory (OLE not initialised?)";
                case CO_E_NOTINITIALIZED: return "COM not initialised";
                default: return hex(r);
            }
        }

        struct Seen
        {
            IDropTarget* target = nullptr;
            int windows = 0, others = 0, ours = 0;
            std::string lines;
        };

        /** JUCE names its window classes "JUCE_" and a number (juce_Windowing_windows.cpp): a JUCE window keeps its own
            drop target. */
        std::string classOf(HWND hwnd)
        {
            char name[96] {};
            GetClassNameA(hwnd, name, static_cast<int>(sizeof(name)));
            return name;
        }

        BOOL CALLBACK takeOne(HWND hwnd, LPARAM seen)
        {
            auto& s = *reinterpret_cast<Seen*>(seen);
            const auto name = classOf(hwnd);
            if (name.rfind("JUCE_", 0) == 0)
                return TRUE;
            ++s.windows;
            DWORD process = 0;
            GetWindowThreadProcessId(hwnd, &process);
            if (process != GetCurrentProcessId())
            {
                // another process's (WebView2's browser): OLE lets no other process register on it
                ++s.others;
                s.lines += "\nfile drops:   window " + name + ": another process's, left";
                return TRUE;
            }
            const HRESULT revoked = RevokeDragDrop(hwnd);
            const HRESULT registered = RegisterDragDrop(hwnd, s.target);
            if (registered == S_OK)
                ++s.ours;
            s.lines += "\nfile drops:   window " + name + ": revoke " + resultName(revoked) + ", register ours " + resultName(registered);
            return TRUE;
        }
    }

    std::string takeFromWebView(void* window, Handler handler)
    {
        if (window == nullptr)
            return "file drops: no window yet";
        Seen seen;
        seen.target = new Target(std::move(handler));
        EnumChildWindows(static_cast<HWND>(window), takeOne, reinterpret_cast<LPARAM>(&seen));
        seen.target->Release(); // each registration holds its own reference
        return "file drops: our drop target on " + std::to_string(seen.ours) + " of the web view's " + std::to_string(seen.windows)
               + " windows (" + std::to_string(seen.others) + " another process's)" + seen.lines;
    }
}

#elif defined(__APPLE__)

#include <objc/message.h>
#include <objc/runtime.h>

namespace coolsynth::screen::nativedrop
{
    namespace
    {
        /** The WKWebViews in `view` and its subviews, each told to stop asking for drags; how many. */
        int unregisterIn(id view, Class webView)
        {
            if (view == nullptr)
                return 0;
            if (reinterpret_cast<BOOL (*)(id, SEL, Class)>(objc_msgSend)(view, sel_registerName("isKindOfClass:"), webView))
            {
                reinterpret_cast<void (*)(id, SEL)>(objc_msgSend)(view, sel_registerName("unregisterDraggedTypes"));
                return 1;
            }
            int n = 0;
            const id subviews = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(view, sel_registerName("subviews"));
            const auto count = reinterpret_cast<unsigned long (*)(id, SEL)>(objc_msgSend)(subviews, sel_registerName("count"));
            for (unsigned long i = 0; i < count; ++i)
                n += unregisterIn(reinterpret_cast<id (*)(id, SEL, unsigned long)>(objc_msgSend)(subviews, sel_registerName("objectAtIndex:"), i), webView);
            return n;
        }
    }

    std::string takeFromWebView(void* window, Handler)
    {
        const Class webView = objc_getClass("WKWebView");
        if (window == nullptr || webView == nullptr)
            return "file drops: no window or no WKWebView yet";
        const int n = unregisterIn(static_cast<id>(window), webView);
        return "file drops: " + std::to_string(n) + " web view(s) stopped taking drags";
    }
}

#else

namespace coolsynth::screen::nativedrop
{
    std::string takeFromWebView(void*, Handler)
    {
        return "file drops: not on this system (WebKitGTK runs in a process of its own; the drop stays the web view's)";
    }
}

#endif
