#include "MySounds.h"

#include "FactoryPresets.h"
#include "PatchState.h"

namespace coolsynth::presets
{
    namespace
    {
        juce::File& testFolder()
        {
            static juce::File folder;
            return folder;
        }

        std::function<bool(const juce::File&)>& testBin()
        {
            static std::function<bool(const juce::File&)> bin;
            return bin;
        }
    }

    juce::File MySounds::folder()
    {
        if (testFolder() != juce::File())
            return testFolder();
        return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("CoolSynth").getChildFile("My Sounds");
    }

    void MySounds::setFolderForTesting(const juce::File& folder)
    {
        testFolder() = folder;
    }

    juce::Array<juce::File> MySounds::list()
    {
        auto files = folder().findChildFiles(juce::File::findFiles, false, juce::String("*") + defaultPatchExtension);
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
        {
            return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
        });
        return files;
    }

    juce::String MySounds::cleanName(const juce::String& name)
    {
        return juce::File::createLegalFileName(name.trim()).trim().substring(0, 60).trim();
    }

    juce::File MySounds::fileFor(const juce::String& name)
    {
        return folder().getChildFile(cleanName(name) + defaultPatchExtension);
    }

    juce::String MySounds::proposedName(const juce::String& name)
    {
        const auto factory = [](const juce::String& n)
        {
            for (int i = 0; i < getFactoryPresetCount(); ++i)
                if (getFactoryPreset(i).name.equalsIgnoreCase(n))
                    return true;
            return false;
        };
        if (! factory(name))
            return name;
        for (int n = 2; n < 1000; ++n)
            if (const auto candidate = name + " " + juce::String(n); ! factory(candidate) && ! fileFor(candidate).existsAsFile())
                return candidate;
        return name + " 2";
    }

    bool MySounds::rename(const juce::File& from, const juce::File& to, const juce::String& name)
    {
        auto root = juce::parseXML(from);
        if (root == nullptr)
            return false;
        // the name inside it first, in place, then the file's name: the sound is never in two files or none
        root->setAttribute("name", name);
        if (! writePatchFile(from, *root).succeeded())
            return false;
        return from.moveFileTo(to);
    }

    bool MySounds::moveToBin(const juce::File& file)
    {
        if (! file.existsAsFile())
            return false;
        if (testBin())
            return testBin()(file);
        return file.moveToTrash();
    }

    void MySounds::setBinForTesting(std::function<bool(const juce::File&)> bin)
    {
        testBin() = std::move(bin);
    }
}
