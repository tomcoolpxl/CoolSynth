#pragma once

#include <cstdio>
#include <cstdlib>

#include <juce_core/juce_core.h>

#if JUCE_WINDOWS
 #include <crtdbg.h>
 // or windows.h's macros (min, max, small) break the JUCE headers included after this one
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

/*
    For the test program and the command-line tools, never for the app or the plugins: no window on the desktop when a
    run goes wrong. The debug library's assertion, an index out of range, abort and a crash each print to stderr and end
    the program with a failure, so nobody has to click a dialog away (2026-11-29: an agent's crashing test runs put
    dialogs on the user's screen). The engine's test program has had the same since its own start
    (external/coolsynth-engine/tests/EngineTestMain.cpp). Call it first in main.
*/
namespace coolsynth::diag
{
    inline void keepFailuresOffTheScreen()
    {
       #if JUCE_WINDOWS
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        for (const int kind : { _CRT_WARN, _CRT_ERROR, _CRT_ASSERT })
        {
            _CrtSetReportMode(kind, _CRTDBG_MODE_FILE);
            _CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);
        }
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        _set_invalid_parameter_handler([](const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t)
        {
            std::fputs("\nINVALID PARAMETER (an index out of range?)\n", stderr);
            std::fflush(stderr);
            std::_Exit(3);
        });
       #endif
        // The same for a JUCE assertion: with no debugger attached it only logs, it must not break into one.
        // A crash (a JUCE assertion's break included, with no debugger there) prints where it happened and ends the
        // program at once: nothing is handed to Windows' error report or to a just-in-time debugger's dialog.
        juce::SystemStats::setApplicationCrashHandler([](void*)
        {
            std::fputs(("\nCRASH\n" + juce::SystemStats::getStackBacktrace() + "\n").toRawUTF8(), stderr);
            std::fflush(stderr);
            std::_Exit(3);
        });
    }

    /** True when the settings above are in force, read back from the system: a program checks it right after the call
        and refuses to run without it, so a build that lost the call cannot put a dialog up. */
    [[nodiscard]] inline bool failuresAreOffTheScreen()
    {
       #if JUCE_WINDOWS
        if ((GetErrorMode() & SEM_NOGPFAULTERRORBOX) == 0)
            return false;
        // Only the debug library has report modes: without _DEBUG, crtdbg.h makes _CrtSetReportMode a plain 0, it
        // shows no report dialog to begin with, and reading the mode back would refuse every Release run.
       #if defined(_DEBUG)
        for (const int kind : { _CRT_WARN, _CRT_ERROR, _CRT_ASSERT })
            if (_CrtSetReportMode(kind, _CRTDBG_REPORT_MODE) != _CRTDBG_MODE_FILE)
                return false;
       #endif
       #endif
        return true;
    }
}
