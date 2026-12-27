/*
    The web UI trial's own test host (docs/design/web-ui-trial.md, "The test host"): checks the plugin's web editor
    without a DAW. Target CoolSynthWebTrialHost, not part of ALL, Windows only.

        CoolSynthWebTrialHost.exe [path to CoolSynth.vst3]

    It loads the VST3 (default: this build's own) twice through JUCE's VST3 hosting, runs both on a thread of its own
    (blocks of 512 at 48 kHz paced by the clock; no audio device is opened), opens each one's editor in its own window
    and runs a fixed sequence by itself:
    - waits for both pages (the plugin's log, %TEMP%/CoolSynth-webeditor/CoolSynthWebTrialHost-<pid>.txt, says
      "page ready" for each);
    - closes and opens each editor 10 times, waiting for its page each time;
    - resizes the first editor to half and to twice its size and back;
    - with that window in front and its page clicked once (at the foot of the page, its background), types A, Space and
      Ctrl+Z into it with SendInput, as a keyboard would, and records which key messages come back to its own windows
      (the plugin's HostKeys posts the keys the page leaves to the editor window's parent).
    Its log: %TEMP%/CoolSynth-webeditor/host-<pid>.txt, each step with its time, every failure, a summary line at the end;
    failures go to stderr too. Exit code 0 when every check passed, 1 when one failed, 2 when the plugin did not load,
    3 when the whole run took too long. No dialog and no message box: QuietFailures.h.
*/

#include "diagnostics/QuietFailures.h" // windows.h, NOMINMAX first

#include <cstdio>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#ifndef COOLSYNTH_WEB_TRIAL_HOST_VST3
 #define COOLSYNTH_WEB_TRIAL_HOST_VST3 ""
#endif

namespace
{
    constexpr double hostRate = 48000.0;
    constexpr int blockSize = 512;
    constexpr int reopenings = 10;
    constexpr double wholeRunLimitMs = 300000.0;

    juce::File logFolder()
    {
        return juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webeditor");
    }

    // ---- the log -------------------------------------------------------------------------------------------------
    class Log
    {
    public:
        Log() : file(logFolder().getChildFile("host-" + juce::String(static_cast<juce::int64>(GetCurrentProcessId())) + ".txt"))
        {
            (void) logFolder().createDirectory();
            (void) file.replaceWithText({});
        }
        void line(const juce::String& text)
        {
            const auto now = juce::Time::getCurrentTime();
            const auto stamp = now.formatted("%H:%M:%S.") + juce::String(now.getMilliseconds()).paddedLeft('0', 3) + " +"
                             + juce::String((juce::Time::getMillisecondCounterHiRes() - started) / 1000.0, 2) + " s ";
            (void) file.appendText(stamp + text + "\n", false, false, "\n");
            std::fputs((text + "\n").toRawUTF8(), stdout);
            std::fflush(stdout);
        }
        void fail(const juce::String& text)
        {
            ++failures;
            line("FAILED: " + text);
            std::fputs(("FAILED: " + text + "\n").toRawUTF8(), stderr);
            std::fflush(stderr);
        }
        juce::File file;
        int failures = 0, checks = 0;
        double started = juce::Time::getMillisecondCounterHiRes();
    };

    // ---- the key messages that reach this thread's windows (a WH_GETMESSAGE hook on the message thread) -----------
    struct KeySeen
    {
        HWND window;
        UINT message;
        WPARAM key;
        double at;
    };
    std::vector<KeySeen> keysSeen;
    HHOOK keyHook = nullptr;

    LRESULT CALLBACK onMessage(int code, WPARAM removing, LPARAM lParam)
    {
        if (code == HC_ACTION && removing == PM_REMOVE)
        {
            const auto& m = *reinterpret_cast<const MSG*>(lParam);
            if (m.message == WM_KEYDOWN || m.message == WM_KEYUP || m.message == WM_SYSKEYDOWN || m.message == WM_SYSKEYUP)
                keysSeen.push_back({ m.hwnd, m.message, m.wParam, juce::Time::getMillisecondCounterHiRes() });
        }
        return CallNextHookEx(keyHook, code, removing, lParam);
    }

    juce::String classOf(HWND w)
    {
        wchar_t name[256] = {};
        GetClassNameW(w, name, 256);
        DWORD process = 0;
        GetWindowThreadProcessId(w, &process);
        return "\"" + juce::String(name) + "\" " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(w))
             + (process == GetCurrentProcessId() ? juce::String(" (this program)") : " (process " + juce::String(static_cast<int>(process)) + ")");
    }

    juce::String keyName(WPARAM vk)
    {
        if (vk == VK_SPACE)
            return "Space";
        if (vk == VK_CONTROL)
            return "Ctrl";
        if (vk == VK_SHIFT)
            return "Shift";
        if (vk == VK_MENU)
            return "Alt";
        if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z'))
            return juce::String::charToString(static_cast<juce::juce_wchar>(vk));
        return "key code " + juce::String(static_cast<int>(vk));
    }

    juce::String messageName(UINT m)
    {
        return m == WM_KEYDOWN ? "WM_KEYDOWN" : m == WM_KEYUP ? "WM_KEYUP" : m == WM_SYSKEYDOWN ? "WM_SYSKEYDOWN" : "WM_SYSKEYUP";
    }

    // ---- audio: both instances on one thread, paced by the clock -----------------------------------------------------
    class Audio final : public juce::Thread
    {
    public:
        explicit Audio(std::vector<juce::AudioPluginInstance*> p) : juce::Thread("CoolSynthWebTrialHost audio"), plugins(std::move(p)) {}
        ~Audio() override { stopThread(2000); }
        std::atomic<juce::int64> blocks { 0 };

    private:
        void run() override
        {
            juce::AudioBuffer<float> buffer;
            juce::MidiBuffer midi;
            double next = juce::Time::getMillisecondCounterHiRes();
            while (! threadShouldExit())
            {
                for (auto* p : plugins)
                {
                    buffer.setSize(std::max(2, std::max(p->getTotalNumInputChannels(), p->getTotalNumOutputChannels())), blockSize, false, false, true);
                    buffer.clear();
                    midi.clear();
                    p->processBlock(buffer, midi);
                }
                ++blocks;
                next += 1000.0 * blockSize / hostRate;
                const double left = next - juce::Time::getMillisecondCounterHiRes();
                if (left > 1.0)
                    (void) wait(left);
                else if (left < -100.0)
                    next = juce::Time::getMillisecondCounterHiRes(); // behind: start again from now
            }
        }
        std::vector<juce::AudioPluginInstance*> plugins;
    };

    // ---- an editor's window ------------------------------------------------------------------------------------------
    class EditorWindow final : public juce::DocumentWindow
    {
    public:
        EditorWindow(const juce::String& name, juce::AudioProcessorEditor* editor, juce::Point<int> where)
            : juce::DocumentWindow(name, juce::Colours::black, juce::DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(editor, true); // the window follows the editor's size
            setResizable(true, false);
            setTopLeftPosition(where);
            setVisible(true);
        }
        void closeButtonPressed() override {} // the sequence closes it
        HWND top() const { return getPeer() != nullptr ? static_cast<HWND>(getPeer()->getNativeHandle()) : nullptr; }
    };

    // ---- the run -----------------------------------------------------------------------------------------------------
    class Run final : private juce::Timer
    {
    public:
        Run(Log& l, juce::File plugin, std::function<void(int)> finished) : log(l), pluginFile(std::move(plugin)), done(std::move(finished))
        {
            const auto program = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFileNameWithoutExtension();
            pluginLog = logFolder().getChildFile(program + "-" + juce::String(static_cast<juce::int64>(GetCurrentProcessId())) + ".txt");
            plan();
            startTimer(50);
        }

        ~Run() override
        {
            stopTimer();
            cleanUp();
        }

    private:
        struct Step
        {
            juce::String name;
            std::function<bool()> poll; // true: done; called every 50 ms until then
            double limitMs;             // a step not done by then fails
            bool quiet = false;
        };

        // ---- the sequence ----
        void plan()
        {
            act("load the plugin twice", [this] { return load(); });
            act("open editor 1", [this] { markPages(); return open(0); });
            act("open editor 2", [this] { return open(1); });
            waitForPages("both pages ready", 2, 30000.0);
            act("make both windows small (60 %) at the top left", [this] { return shrinkBoth(); });
            pause(1500);
            for (int i = 0; i < 2; ++i)
                for (int k = 1; k <= reopenings; ++k)
                {
                    const auto which = "editor " + juce::String(i + 1) + ", closing and opening " + juce::String(k) + " of " + juce::String(reopenings);
                    act(which + ": close", [this, i] { return close(i); });
                    pause(300);
                    act(which + ": open", [this, i] { markPages(); return open(i); });
                    waitForPages(which + ": its page ready", 1, 20000.0);
                    act(which + ": small again", [this, i] { return shrink(i, 0.6); });
                    pause(300);
                }
            act("editor 1 to half the page's own size", [this] { return resizeTo(0, 0.5); });
            pause(1500);
            act("editor 1: the size it took at half", [this] { return checkSize(0, 0.5); });
            act("editor 1 to twice the page's own size", [this] { return resizeTo(0, 2.0); });
            pause(1500);
            act("editor 1: the size it took at twice", [this] { return checkSize(0, 2.0); });
            act("editor 1 back to 60 %", [this] { return shrink(0, 0.6); });
            pause(1000);
            act("keys: watch this program's key messages", [this] { return hook(); });
            act("keys: editor 1's window in front", [this] { return front(0); });
            pause(500);
            act("keys: click the foot of editor 1's page", [this] { return clickPage(0); });
            pause(600);
            act("keys: the focus is in editor 1's window", [this] { return focused(0, true); });
            keyStep("A", 'A', false);
            keyStep("Space", VK_SPACE, false);
            keyStep("Ctrl+Z", 'Z', true);
            act("keys: what came back", [this] { return keysBack(0); });
            act("close both editors", [this] { return close(0) && close(1); });
            pause(500);
            act("stop and let the plugins go", [this] { cleanUp(); return true; });
        }

        void act(const juce::String& name, std::function<bool()> f)
        {
            steps.push_back({ name, [this, name, f]
            {
                ++log.checks;
                if (! f())
                    log.fail(name);
                return true;
            }, 60000.0 });
        }
        void pause(double ms)
        {
            auto until = std::make_shared<double>(0.0);
            steps.push_back({ {}, [until, ms]
            {
                const double now = juce::Time::getMillisecondCounterHiRes();
                if (*until == 0.0)
                    *until = now + ms;
                return now >= *until;
            }, ms + 5000.0, true });
        }
        void waitForPages(const juce::String& name, int more, double limitMs)
        {
            auto from = std::make_shared<int>(-1);
            auto since = std::make_shared<double>(0.0);
            steps.push_back({ name, [this, name, more, from, since]
            {
                const int now = pagesReady();
                if (*from < 0)
                {
                    *from = readyBefore; // counted when the editors were opened
                    *since = openedAt;
                }
                if (now - *from < more)
                    return false;
                log.line(name + " after " + juce::String(juce::Time::getMillisecondCounterHiRes() - *since, 0) + " ms (page ready lines in the plugin's log: " + juce::String(now) + ")");
                return true;
            }, limitMs });
        }
        void keyStep(const juce::String& name, int key, bool ctrl)
        {
            act("keys: type " + name, [this, name, key, ctrl] { return type(0, name, key, ctrl); });
            pause(800);
        }

        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (now - log.started > wholeRunLimitMs)
            {
                log.fail("the whole run took longer than " + juce::String(wholeRunLimitMs / 1000.0, 0) + " s");
                return finish(3);
            }
            if (steps.empty())
                return finish(log.failures == 0 ? 0 : 1);
            auto& step = steps.front();
            if (stepStarted == 0.0)
            {
                stepStarted = now;
                if (! step.quiet)
                    log.line(step.name);
            }
            if (step.poll())
            {
                steps.pop_front();
                stepStarted = 0.0;
                if (fatal)
                    return finish(2);
                return;
            }
            if (now - stepStarted > step.limitMs)
            {
                ++log.checks;
                log.fail(step.name + ": not done within " + juce::String(step.limitMs / 1000.0, 0) + " s");
                steps.pop_front();
                stepStarted = 0.0;
            }
        }

        void finish(int code)
        {
            stopTimer();
            cleanUp();
            log.line("SUMMARY: " + juce::String(code == 0 ? "PASSED" : "FAILED") + ", " + juce::String(log.checks) + " steps, "
                     + juce::String(log.failures) + " failed, " + juce::String((juce::Time::getMillisecondCounterHiRes() - log.started) / 1000.0, 1)
                     + " s, " + juce::String(audioBlocks) + " audio blocks per instance, exit code " + juce::String(code)
                     + "; the plugin's own log: " + pluginLog.getFullPathName());
            if (done)
            {
                auto d = std::move(done);
                done = nullptr;
                d(code);
            }
        }

        // ---- the plugin ----
        bool load()
        {
            if (! pluginFile.exists())
            {
                log.line("no plugin at " + pluginFile.getFullPathName());
                fatal = true;
                return false;
            }
            juce::VST3PluginFormat format;
            juce::OwnedArray<juce::PluginDescription> types;
            format.findAllTypesForFile(types, pluginFile.getFullPathName());
            if (types.isEmpty())
            {
                log.line("no plugin type found in " + pluginFile.getFullPathName());
                fatal = true;
                return false;
            }
            log.line("plugin " + types[0]->name + " " + types[0]->version + " from " + pluginFile.getFullPathName());
            for (int i = 0; i < 2; ++i)
            {
                juce::String error;
                const double t = juce::Time::getMillisecondCounterHiRes();
                auto instance = format.createInstanceFromDescription(*types[0], hostRate, blockSize, error);
                if (instance == nullptr)
                {
                    log.line("instance " + juce::String(i + 1) + " not made: " + error);
                    fatal = true;
                    return false;
                }
                instance->enableAllBuses();
                instance->prepareToPlay(hostRate, blockSize);
                log.line("instance " + juce::String(i + 1) + " made and prepared in " + juce::String(juce::Time::getMillisecondCounterHiRes() - t, 0)
                         + " ms, " + juce::String(instance->getTotalNumOutputChannels()) + " outputs");
                plugins.push_back(std::move(instance));
            }
            std::vector<juce::AudioPluginInstance*> raw;
            for (auto& p : plugins)
                raw.push_back(p.get());
            audio = std::make_unique<Audio>(raw);
            audio->startThread(juce::Thread::Priority::high);
            windows.resize(plugins.size());
            return true;
        }

        juce::Point<int> placeOf(int i) const { return { i == 0 ? 0 : 790, 0 }; }

        bool open(int i)
        {
            if (static_cast<std::size_t>(i) >= plugins.size())
                return false;
            if (windows[static_cast<std::size_t>(i)] == nullptr)
            {
                const double t = juce::Time::getMillisecondCounterHiRes();
                auto* editor = plugins[static_cast<std::size_t>(i)]->createEditorAndMakeActive();
                if (editor == nullptr)
                {
                    log.line("instance " + juce::String(i + 1) + " gave no editor");
                    return false;
                }
                windows[static_cast<std::size_t>(i)] = std::make_unique<EditorWindow>("CoolSynth web editor " + juce::String(i + 1), editor, placeOf(i));
                log.line("editor " + juce::String(i + 1) + " opened in " + juce::String(juce::Time::getMillisecondCounterHiRes() - t, 0) + " ms at "
                         + juce::String(editor->getWidth()) + " x " + juce::String(editor->getHeight()));
            }
            return true;
        }

        /** The page ready lines so far, before editors open: their pages are the lines after. */
        void markPages()
        {
            readyBefore = pagesReady();
            openedAt = juce::Time::getMillisecondCounterHiRes();
        }

        bool close(int i)
        {
            if (static_cast<std::size_t>(i) >= windows.size() || windows[static_cast<std::size_t>(i)] == nullptr)
                return true;
            const double t = juce::Time::getMillisecondCounterHiRes();
            windows[static_cast<std::size_t>(i)] = nullptr; // the editor goes with its window
            log.line("editor " + juce::String(i + 1) + " closed in " + juce::String(juce::Time::getMillisecondCounterHiRes() - t, 0) + " ms");
            return true;
        }

        juce::Component* editorOf(int i) const
        {
            if (static_cast<std::size_t>(i) >= windows.size() || windows[static_cast<std::size_t>(i)] == nullptr)
                return nullptr;
            return windows[static_cast<std::size_t>(i)]->getContentComponent();
        }

        bool shrinkBoth() { return shrink(0, 0.6) && shrink(1, 0.6); }

        /** The editor at a share of the page's own size (1280 wide, the height of its shape now). */
        bool shrink(int i, double share)
        {
            auto* e = editorOf(i);
            if (e == nullptr)
                return false;
            // the page's height at 1280 wide, from the editor's shape now (the plugin keeps its shape)
            const double natural = e->getHeight() * 1280.0 / std::max(1, e->getWidth());
            e->setSize(juce::roundToInt(1280 * share), juce::roundToInt(natural * share));
            windows[static_cast<std::size_t>(i)]->setTopLeftPosition(placeOf(i));
            return true;
        }

        bool resizeTo(int i, double factor)
        {
            auto* e = editorOf(i);
            if (e == nullptr)
                return false;
            // half and twice the page's own size (1280 wide), the plugin's limits: twice is wider than a 1920 screen
            // for the second and a half it is held
            const double natural = e->getHeight() * 1280.0 / std::max(1, e->getWidth());
            asked = { juce::roundToInt(1280 * factor), juce::roundToInt(natural * factor) };
            log.line("asked " + juce::String(asked.x) + " x " + juce::String(asked.y) + " (from " + juce::String(e->getWidth()) + " x " + juce::String(e->getHeight()) + ")");
            e->setSize(asked.x, asked.y);
            windows[static_cast<std::size_t>(i)]->setTopLeftPosition(placeOf(i));
            return true;
        }

        bool checkSize(int i, double)
        {
            auto* e = editorOf(i);
            if (e == nullptr)
                return false;
            log.line("editor " + juce::String(i + 1) + " is " + juce::String(e->getWidth()) + " x " + juce::String(e->getHeight())
                     + " (asked " + juce::String(asked.x) + " x " + juce::String(asked.y) + "; the plugin keeps its shape and its limits, half to twice of its own size)");
            return e->getWidth() > 0 && std::abs(e->getWidth() - asked.x) <= asked.x / 10;
        }

        // ---- the keys ----
        bool hook()
        {
            if (keyHook == nullptr)
                keyHook = SetWindowsHookExW(WH_GETMESSAGE, onMessage, nullptr, GetCurrentThreadId());
            keysSeen.clear();
            return keyHook != nullptr;
        }

        HWND topOf(int i) const
        {
            if (static_cast<std::size_t>(i) >= windows.size() || windows[static_cast<std::size_t>(i)] == nullptr)
                return nullptr;
            return windows[static_cast<std::size_t>(i)]->top();
        }

        bool front(int i)
        {
            const HWND top = topOf(i);
            if (top == nullptr)
                return false;
            windows[static_cast<std::size_t>(i)]->toFront(true);
            SetForegroundWindow(top);
            // the windows under it, once: where the plugin's window and the web view's sit
            juce::StringArray tree;
            EnumChildWindows(top, [](HWND w, LPARAM out) -> BOOL
            {
                reinterpret_cast<juce::StringArray*>(out)->add(classOf(w) + " in " + classOf(GetParent(w)));
                return TRUE;
            }, reinterpret_cast<LPARAM>(&tree));
            log.line("editor 1's top window " + classOf(top) + "; its windows: " + tree.joinIntoString("; "));
            return true;
        }

        /** Our window in front and the keyboard's focus in one of its windows (the web view's own is another
            process's). */
        bool focused(int i, bool say)
        {
            const HWND top = topOf(i);
            GUITHREADINFO info {};
            info.cbSize = sizeof(info);
            const bool got = GetGUIThreadInfo(0, &info) != 0;
            const HWND fg = GetForegroundWindow();
            const bool inFront = top != nullptr && fg == top;
            const bool hasFocus = got && info.hwndFocus != nullptr && (info.hwndFocus == top || IsChild(top, info.hwndFocus));
            if (say || ! inFront || ! hasFocus)
                log.line(juce::String("in front: ") + (fg != nullptr ? classOf(fg) : juce::String("none")) + "; focus: "
                         + (got && info.hwndFocus != nullptr ? classOf(info.hwndFocus) : juce::String("none")));
            return inFront && hasFocus;
        }

        bool clickPage(int i)
        {
            const HWND top = topOf(i);
            if (top == nullptr || GetForegroundWindow() != top)
            {
                log.line("editor 1's window is not in front (another program holds the foreground): no click, no keys");
                return false;
            }
            RECT client {};
            GetClientRect(top, &client);
            POINT at { (client.right - client.left) / 2, client.bottom - 3 }; // the page's foot: its background
            ClientToScreen(top, &at);
            const HWND under = WindowFromPoint(at);
            if (under == nullptr || GetAncestor(under, GA_ROOT) != top)
            {
                log.line("something else covers the foot of editor 1's page: no click");
                return false;
            }
            POINT was {};
            GetCursorPos(&was);
            SetCursorPos(at.x, at.y);
            INPUT clicks[2] {};
            clicks[0].type = clicks[1].type = INPUT_MOUSE;
            clicks[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            clicks[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
            const UINT sent = SendInput(2, clicks, sizeof(INPUT));
            juce::Thread::sleep(30);
            SetCursorPos(was.x, was.y);
            log.line("clicked at " + juce::String(at.x) + ", " + juce::String(at.y) + " over " + classOf(under) + "; the pointer put back");
            return sent == 2;
        }

        bool type(int i, const juce::String& name, int key, bool ctrl)
        {
            if (! focused(i, false))
            {
                log.line("not typed: editor 1's window is not in front or has no focus");
                return false;
            }
            std::vector<INPUT> in;
            const auto add = [&in](int vk, bool up)
            {
                INPUT k {};
                k.type = INPUT_KEYBOARD;
                k.ki.wVk = static_cast<WORD>(vk);
                k.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
                k.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
                in.push_back(k);
            };
            if (ctrl)
                add(VK_CONTROL, false);
            add(key, false);
            const UINT first = SendInput(static_cast<UINT>(in.size()), in.data(), sizeof(INPUT));
            juce::Thread::sleep(60); // a quick tap's length
            in.clear();
            add(key, true);
            if (ctrl)
                add(VK_CONTROL, true);
            const UINT second = SendInput(static_cast<UINT>(in.size()), in.data(), sizeof(INPUT));
            typedKeys.push_back({ name, key, ctrl, juce::Time::getMillisecondCounterHiRes() });
            log.line("typed " + name + " (SendInput: " + juce::String(static_cast<int>(first + second)) + " events)");
            return first + second == static_cast<UINT>(ctrl ? 4 : 2);
        }

        bool keysBack(int i)
        {
            const HWND top = topOf(i);
            if (top == nullptr)
                return false;
            log.line(juce::String(static_cast<int>(keysSeen.size())) + " key messages reached this program's windows:");
            for (const auto& k : keysSeen)
            {
                const auto where = k.window == top ? juce::String("the top window")
                                 : IsChild(top, k.window) ? (GetParent(k.window) == top ? juce::String("the embedded view's window (the plugin window's parent)") : juce::String("a window inside"))
                                                          : juce::String("another window");
                log.line("  " + messageName(k.message) + " " + keyName(k.key) + " at " + where + " " + classOf(k.window));
            }
            // A and Space must come back down and up; Ctrl+Z's Ctrl too. Z itself comes back only when the synth had
            // nothing to undo (the panel's rule): logged, not checked.
            bool all = true;
            const auto back = [&](const juce::String& name, int vk, bool needed)
            {
                bool down = false, up = false;
                double typedAt = 0.0, firstAt = 0.0;
                for (const auto& t : typedKeys)
                    if (t.key == vk || (vk == VK_CONTROL && t.ctrl))
                        typedAt = t.at;
                for (const auto& k : keysSeen)
                    if (static_cast<int>(k.key) == vk && (k.window == top || IsChild(top, k.window)))
                    {
                        down = down || k.message == WM_KEYDOWN || k.message == WM_SYSKEYDOWN;
                        up = up || k.message == WM_KEYUP || k.message == WM_SYSKEYUP;
                        if (firstAt == 0.0)
                            firstAt = k.at;
                    }
                // typedAt is when its key went up (after the 60 ms tap): the first message back is its down, so this
                // is the round trip less the tap, a rough figure
                log.line("  " + name + ": " + (down ? "down" : "no down") + ", " + (up ? "up" : "no up") + " came back"
                         + (firstAt > 0.0 && typedAt > 0.0 ? ", the first " + juce::String(firstAt - typedAt + 60.0, 0) + " ms after its key went down" : juce::String())
                         + (needed ? "" : " (not checked)"));
                if (needed && ! (down && up))
                    all = false;
            };
            back("A", 'A', true);
            back("Space", VK_SPACE, true);
            back("Ctrl", VK_CONTROL, true);
            back("Z", 'Z', false);
            if (! all)
                log.line("  a key that did not come back: see the plugin's log for what became of it (key ... posted to the host's window, or not sent)");
            return all;
        }

        // ---- the plugin's log ----
        int pagesReady() const
        {
            const auto text = pluginLog.loadFileAsString();
            int count = 0;
            for (int at = text.indexOf("page ready"); at >= 0; at = text.indexOf(at + 1, "page ready"))
                ++count;
            return count;
        }

        void cleanUp()
        {
            if (keyHook != nullptr)
            {
                UnhookWindowsHookEx(keyHook);
                keyHook = nullptr;
            }
            for (auto& w : windows)
                w = nullptr;
            if (audio != nullptr)
            {
                audioBlocks = audio->blocks.load();
                audio = nullptr;
            }
            for (auto& p : plugins)
                if (p != nullptr)
                    p->releaseResources();
            plugins.clear();
        }

        struct Typed
        {
            juce::String name;
            int key;
            bool ctrl;
            double at;
        };

        Log& log;
        juce::File pluginFile, pluginLog;
        std::function<void(int)> done;
        std::deque<Step> steps;
        double stepStarted = 0.0, openedAt = 0.0;
        int readyBefore = 0;
        bool fatal = false;
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> plugins;
        std::vector<std::unique_ptr<EditorWindow>> windows;
        std::unique_ptr<Audio> audio;
        juce::int64 audioBlocks = 0;
        juce::Point<int> asked;
        std::vector<Typed> typedKeys;
    };

    class HostApp final : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override { return "CoolSynthWebTrialHost"; }
        const juce::String getApplicationVersion() override { return "1"; }
        bool moreThanOneInstanceAllowed() override { return true; }

        void initialise(const juce::String& commandLine) override
        {
            coolsynth::diag::keepFailuresOffTheScreen();
            log = std::make_unique<Log>();
            if (! coolsynth::diag::failuresAreOffTheScreen())
            {
                log->fail("could not keep failures off the screen: not run");
                setApplicationReturnValue(1);
                quit();
                return;
            }
            // the plugin's web editor writing its log (the pages' ready lines this host waits for), and a test host's
            // quiet (no MiniLab, no flight log), for this program alone
            SetEnvironmentVariableW(L"COOLSYNTH_WEB_LOG", L"1");
            SetEnvironmentVariableW(L"COOLSYNTH_TEST_HOST", L"1");
            _putenv_s("COOLSYNTH_WEB_LOG", "1");
            _putenv_s("COOLSYNTH_TEST_HOST", "1");
            auto path = commandLine.trim().unquoted();
            juce::File plugin = path.isNotEmpty() && juce::File::isAbsolutePath(path) ? juce::File(path)
                              : path.isNotEmpty() ? juce::File::getCurrentWorkingDirectory().getChildFile(path)
                                                  : juce::File(COOLSYNTH_WEB_TRIAL_HOST_VST3);
            log->line("CoolSynthWebTrialHost, process " + juce::String(static_cast<juce::int64>(GetCurrentProcessId())) + ", log " + log->file.getFullPathName());
            run = std::make_unique<Run>(*log, plugin, [this](int code)
            {
                setApplicationReturnValue(code);
                juce::MessageManager::callAsync([this] { quit(); });
            });
        }

        void shutdown() override
        {
            run = nullptr;
            log = nullptr;
        }

        void systemRequestedQuit() override { quit(); }

    private:
        std::unique_ptr<Log> log;
        std::unique_ptr<Run> run;
    };
}

START_JUCE_APPLICATION(HostApp)
