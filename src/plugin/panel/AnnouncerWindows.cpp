#include "plugin/panel/AnnouncerWindows.h"

#if defined(_WIN32)

 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <ole2.h>
 #include <UIAutomationCore.h>
 #include <UIAutomationCoreApi.h>

/*
    As Microsoft's own example for a desktop app with no provider of its framework's to hand ("Can your desktop app
    leverage the new UIA Notification event...", the WinForms NotificationLabel, learn.microsoft.com, 2017): a provider of
    its own, a text element that takes no focus, its host the child window's; the event raised even while the window is
    hidden. The window answers WM_GETOBJECT with the provider and gives it up on WM_DESTROY.
*/
namespace coolsynth::panel::uia
{
    namespace
    {
        using RaiseNotification = HRESULT(WINAPI*)(IRawElementProviderSimple*, NotificationKind, NotificationProcessing, BSTR, BSTR);
        using ClientsListening = BOOL(WINAPI*)();
        using HostFromHwnd = HRESULT(WINAPI*)(HWND, IRawElementProviderSimple**);
        using ReturnProvider = LRESULT(WINAPI*)(HWND, WPARAM, LPARAM, IRawElementProviderSimple*);

        struct Calls
        {
            RaiseNotification raise = nullptr;
            ClientsListening listening = nullptr;
            HostFromHwnd host = nullptr;
            ReturnProvider returnProvider = nullptr;
        };

        const Calls& calls()
        {
            static const Calls found = []
            {
                Calls c;
                if (auto* dll = LoadLibraryW(L"UIAutomationCore.dll"))
                {
                    c.raise = reinterpret_cast<RaiseNotification>(reinterpret_cast<void*>(GetProcAddress(dll, "UiaRaiseNotificationEvent")));
                    c.listening = reinterpret_cast<ClientsListening>(reinterpret_cast<void*>(GetProcAddress(dll, "UiaClientsAreListening")));
                    c.host = reinterpret_cast<HostFromHwnd>(reinterpret_cast<void*>(GetProcAddress(dll, "UiaHostProviderFromHwnd")));
                    c.returnProvider = reinterpret_cast<ReturnProvider>(reinterpret_cast<void*>(GetProcAddress(dll, "UiaReturnRawElementProvider")));
                }
                return c;
            }();
            return found;
        }

        /** The text element the notices come from. */
        class Provider final : public IRawElementProviderSimple
        {
        public:
            explicit Provider(HWND w) : hwnd(w) {}

            ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&refs)); }
            ULONG STDMETHODCALLTYPE Release() override
            {
                const auto left = InterlockedDecrement(&refs);
                if (left == 0)
                    delete this;
                return static_cast<ULONG>(left);
            }
            HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
            {
                if (out == nullptr)
                    return E_POINTER;
                if (id == __uuidof(IUnknown) || id == __uuidof(IRawElementProviderSimple))
                {
                    *out = static_cast<IRawElementProviderSimple*>(this);
                    AddRef();
                    return S_OK;
                }
                *out = nullptr;
                return E_NOINTERFACE;
            }

            HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* out) override
            {
                if (out == nullptr)
                    return E_POINTER;
                *out = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
                return S_OK;
            }
            HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown** out) override
            {
                if (out == nullptr)
                    return E_POINTER;
                *out = nullptr;
                return S_OK;
            }
            HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT* out) override
            {
                if (out == nullptr)
                    return E_POINTER;
                VariantInit(out);
                switch (id)
                {
                    case 30003: out->vt = VT_I4; out->lVal = 50020; break; // UIA_ControlTypePropertyId: UIA_TextControlTypeId
                    case 30009: // UIA_IsKeyboardFocusablePropertyId, IsControlElement, IsContentElement (UIAutomationClient.h)
                    case 30016:
                    case 30017: out->vt = VT_BOOL; out->boolVal = VARIANT_FALSE; break;
                    case 30005: // UIA_NamePropertyId
                        out->vt = VT_BSTR; out->bstrVal = SysAllocString(L"CoolSynth notices"); break;
                    default: break;
                }
                return S_OK;
            }
            HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out) override
            {
                if (out == nullptr)
                    return E_POINTER;
                *out = nullptr;
                return calls().host != nullptr && hwnd != nullptr ? calls().host(hwnd, out) : S_OK;
            }

            HWND hwnd;

        private:
            LONG refs = 1;
        };

        constexpr const wchar_t* className = L"CoolSynthNotices";
        int windowsOpen = 0;

        HMODULE thisModule()
        {
            HMODULE m = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&thisModule), &m);
            return m;
        }

        LRESULT CALLBACK noticeProc(HWND hwnd, UINT message, WPARAM w, LPARAM l)
        {
            auto* provider = reinterpret_cast<Provider*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (message == WM_GETOBJECT && static_cast<long>(l) == UiaRootObjectId && provider != nullptr && calls().returnProvider != nullptr)
                return calls().returnProvider(hwnd, w, l, provider);
            if (message == WM_DESTROY && calls().returnProvider != nullptr)
                calls().returnProvider(hwnd, 0, 0, nullptr); // UI Automation lets go of the provider
            return DefWindowProcW(hwnd, message, w, l);
        }
    }

    struct NoticeWindow
    {
        HWND hwnd = nullptr;
        HWND parent = nullptr;
        Provider* provider = nullptr;
    };

    NoticeWindow* openNoticeWindow(void* parentHwnd)
    {
        if (parentHwnd == nullptr || calls().raise == nullptr)
            return nullptr;
        const auto module = thisModule();
        if (windowsOpen == 0)
        {
            WNDCLASSEXW wc {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = noticeProc;
            wc.hInstance = module;
            wc.lpszClassName = className;
            RegisterClassExW(&wc); // fails harmlessly when this module registered it already
        }
        // hidden (no WS_VISIBLE), 1 by 1, under the editor's window
        auto* hwnd = CreateWindowExW(0, className, L"", WS_CHILD, 0, 0, 1, 1, static_cast<HWND>(parentHwnd), nullptr, module, nullptr);
        if (hwnd == nullptr)
            return nullptr;
        ++windowsOpen;
        auto* w = new NoticeWindow();
        w->hwnd = hwnd;
        w->parent = static_cast<HWND>(parentHwnd);
        w->provider = new Provider(hwnd);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(w->provider));
        return w;
    }

    void closeNoticeWindow(NoticeWindow* w)
    {
        if (w == nullptr)
            return;
        if (w->hwnd != nullptr && IsWindow(w->hwnd))
        {
            DestroyWindow(w->hwnd);
            SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, 0);
        }
        w->provider->hwnd = nullptr;
        w->provider->Release();
        // the class goes with the last window: a plug-in's module may be unloaded, its window procedure with it
        if (--windowsOpen == 0)
            UnregisterClassW(className, thisModule());
        delete w;
    }

    void* parentOf(const NoticeWindow* w) { return w != nullptr ? w->parent : nullptr; }

    bool raiseNotice(NoticeWindow* w, const wchar_t* text, bool important)
    {
        const auto& c = calls();
        if (w == nullptr || c.raise == nullptr || (c.listening != nullptr && ! c.listening()))
            return false;
        auto words = SysAllocString(text);
        auto activity = SysAllocString(L"panel.notice");
        const auto hr = c.raise(w->provider, NotificationKind_Other,
                                important ? NotificationProcessing_ImportantMostRecent : NotificationProcessing_MostRecent, words, activity);
        SysFreeString(words);
        SysFreeString(activity);
        return SUCCEEDED(hr);
    }
}

#else

namespace coolsynth::panel::uia
{
    struct NoticeWindow {};
    NoticeWindow* openNoticeWindow(void*) { return nullptr; }
    void closeNoticeWindow(NoticeWindow*) {}
    void* parentOf(const NoticeWindow*) { return nullptr; }
    bool raiseNotice(NoticeWindow*, const wchar_t*, bool) { return false; }
}

#endif
