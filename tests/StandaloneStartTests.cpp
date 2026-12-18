// 0.21.0: the standalone app's start saves nothing of its own accord (the faders' save-on-move check took the values
// it started with as moved, and saved the whole state a second after every start), and a test instance can have its
// own settings file (COOLSYNTH_SETTINGS_FILE), so it neither reads nor writes the player's.

#include <array>
#include <cstdlib>

#include <juce_core/juce_core.h>

#include "standalone/SettingsStore.h"

class StandaloneStartTests final : public juce::UnitTest
{
public:
    StandaloneStartTests() : juce::UnitTest("Standalone (0.21.0): a start saves nothing, a test's own settings file", "Interface") {}

    void runTest() override
    {
        beginTest("The faders' check: the values the app starts with are taken as saved; a move after them is one save");
        {
            coolsynth::standalone::SaveOnMove<5> check;
            const std::array<float, 5> loaded { 0.75f, 0.6f, 0.5f, 0.8f, 0.0f };
            expect(! check.moved(loaded), "the first look, at the loaded values: no save");
            expect(! check.moved(loaded), "unmoved: no save");
            auto moved = loaded;
            moved[1] = 0.65f;
            expect(check.moved(moved), "Volume B moved: saved");
            expect(! check.moved(moved), "once");
            expect(check.moved(loaded), "moved back: saved again");
            coolsynth::standalone::SaveOnMove<5> fresh;
            expect(! fresh.moved({}), "a start at all zeros saves nothing either");
        }

        beginTest("COOLSYNTH_SETTINGS_FILE: a full path gives the test's own file; unset or not a full path, the usual one");
        {
           #if JUCE_WINDOWS
            const auto own = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth test settings").getChildFile("own.settings");
            _putenv_s("COOLSYNTH_SETTINGS_FILE", own.getFullPathName().toRawUTF8());
            expectEquals(coolsynth::standalone::settingsFileFromEnvironment().getFullPathName(), own.getFullPathName());
            _putenv_s("COOLSYNTH_SETTINGS_FILE", "own.settings");
            expect(coolsynth::standalone::settingsFileFromEnvironment() == juce::File(), "a bare name: the usual file");
            _putenv_s("COOLSYNTH_SETTINGS_FILE", "");
            expect(coolsynth::standalone::settingsFileFromEnvironment() == juce::File(), "unset: the usual file");
           #else
            logMessage("set and read on Windows only");
           #endif
        }
    }
};

static StandaloneStartTests standaloneStartTests;
