#include "interface/Preferences.h"

#include <cmath>

#include "BuildInfo.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/AudioWorkers.h"

namespace coolsynth::ui::prefs
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
    }

    juce::String controllerWords(SynthAudioProcessor& synth)
    {
        const auto& setup = coolsynth::midi::ControllerSetup::instance();
        using Origin = coolsynth::midi::ControllerSetup::Origin;
        // the MiniLab on its driver is a controller too: "None" said otherwise while it drove the panel (0.9.2)
        const juce::String miniLab = synth.getInterfaceModel().hardwareConnected() ? "MiniLab 3 (driver)" : "";
        if (setup.origin() == Origin::none)
            return miniLab.isNotEmpty() ? miniLab : juce::String("None");
        return (setup.origin() == Origin::found ? setup.map().name + " (detected)" : juce::String("Custom mapping"))
             + (miniLab.isNotEmpty() ? ", " + miniLab : juce::String());
    }

    juce::String keyboardWords(SynthAudioProcessor& synth)
    {
        return synth.getInterfaceModel().hardwareConnected() ? juce::String("MiniLab 3 detected: 25 keys.")
                                                             : juce::String("Marks your keyboard's range on the on-screen keys.");
    }

    juce::String multicoreWords(SynthAudioProcessor& synth)
    {
        return synth.multiCore() ? juce::String("Auto: voices run on several CPU cores.") : juce::String("Off: everything on the audio thread.");
    }

    juce::String qualityWords(SynthAudioProcessor& synth)
    {
        return synth.highQuality() ? juce::String("High: cleaner highs, about twice the CPU.") : juce::String("Standard: the usual sound and CPU.");
    }

    juce::String curveWords(SynthAudioProcessor& synth)
    {
        const int c = synth.velocityCurve();
        return c == SynthAudioProcessor::softCurve ? juce::String("Full volume with light playing.")
             : c == SynthAudioProcessor::hardCurve ? juce::String("Needs harder playing for full volume.") : juce::String("Linear.");
    }

    juce::String clockWords(SynthAudioProcessor& synth)
    {
        if (const double bpm = synth.followedClockTempo(); bpm > 0.0)
            return "Following a MIDI clock: " + juce::String(bpm, 1) + " BPM.";
        const int mode = synth.midiClockIn();
        return mode == SynthAudioProcessor::clockOff ? juce::String("Off: the app's own tempo.")
             : mode == SynthAudioProcessor::clockTempo ? juce::String("Follows a clock's tempo; keeps it when the clock stops.")
                                                       : juce::String("Follows a clock's tempo, Start and Stop.");
    }

    juce::String versionWords() { return "Version " + coolsynth::build::getVersion(); }

    int windowSizeOf(double scale)
    {
        for (const int size : windowSizes)
            if (std::abs(scale * 100.0 - size) < 0.5)
                return size;
        return 0;
    }

    juce::String windowSizeWords(int pageHeight, int room)
    {
        juce::String words("In per cent. New windows open at it.");
        juce::StringArray large;
        for (const int size : windowSizesTooLarge(pageHeight, room))
            large.add(juce::String(size));
        return large.isEmpty() ? words : words + " Too large here: " + large.joinIntoString(", ") + ".";
    }

    juce::Array<int> windowSizesTooLarge(int pageHeight, int room)
    {
        juce::Array<int> large;
        if (pageHeight > 0 && room > 0)
            for (const int size : windowSizes)
                if (pageHeight * size > room * 100)
                    large.add(size);
        return large;
    }

    juce::String mcpWords(SynthAudioProcessor& synth) { return synth.mcpServerStatus ? synth.mcpServerStatus() : juce::String(); }

    juce::String cpuLoadWords(SynthAudioProcessor& synth)
    {
        const auto load = synth.cpuLoad();
        juce::String text = "Load " + juce::String(juce::roundToInt(load.percent[0])) + " %" + dot + "peak "
                            + juce::String(juce::roundToInt(100.0f * load.worstBlock)) + " %";
        if (load.threads > 1)
        {
            text << dot << "workers";
            for (int t = 1; t < load.threads; ++t)
                text << " " << juce::roundToInt(load.percent[static_cast<std::size_t>(t)]) << " %";
        }
        return text;
    }

    juce::String cpuCoresWords()
    {
        const auto& workers = coolsynth::synth::v3::AudioWorkers::instance();
        const auto cpu = workers.cpu();
        return juce::String(cpu.physical) + " cores" + dot + juce::String(cpu.logical) + " threads" + dot + juce::String(workers.workerCount())
               + (workers.workerCount() == 1 ? " worker thread" : " worker threads");
    }
}
