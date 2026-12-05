#include "presets/Ratings.h"

#include <map>

#include "presets/MySounds.h"

namespace coolsynth::presets
{
    namespace
    {
        struct Kept
        {
            juce::File testFile;
            std::map<juce::String, int> stars;
            juce::File readFrom;        // the file `stars` was read from
            juce::Time readAt;          // its modification time then
            juce::int64 readSize = -1;  // and its size: two changes in the same second still differ
            bool read = false;
        };

        Kept& kept()
        {
            static Kept k;
            return k;
        }

        /** The file as it is now: read again when another CoolSynth wrote it since. */
        void readIfChanged()
        {
            auto& k = kept();
            const auto f = Ratings::file();
            const bool exists = f.existsAsFile();
            const auto time = exists ? f.getLastModificationTime() : juce::Time();
            const auto size = exists ? f.getSize() : juce::int64 { -1 };
            if (k.read && k.readFrom == f && k.readAt == time && k.readSize == size)
                return;
            k.stars.clear();
            k.read = true;
            k.readFrom = f;
            k.readAt = time;
            k.readSize = size;
            if (! exists)
                return;
            const auto root = juce::JSON::parse(f);
            if (const auto* ratings = root.getProperty("ratings", {}).getDynamicObject())
                for (const auto& p : ratings->getProperties())
                    if (const int n = static_cast<int>(p.value); n >= 1 && n <= Ratings::maxStars)
                        k.stars[p.name.toString()] = n;
        }

        bool write()
        {
            auto& k = kept();
            const auto f = Ratings::file();
            auto ratings = std::make_unique<juce::DynamicObject>();
            for (const auto& [key, n] : k.stars)
                ratings->setProperty(key, n);
            auto root = std::make_unique<juce::DynamicObject>();
            root->setProperty("ratings", juce::var(ratings.release()));
            const auto text = juce::JSON::toString(juce::var(root.release()), false);
            if (! f.getParentDirectory().createDirectory())
                return false;
            // beside it first, then over it: another CoolSynth reading it never finds half a file
            juce::TemporaryFile temp(f);
            if (! temp.getFile().replaceWithText(text) || ! temp.overwriteTargetFileWithTemporary())
                return false;
            k.readFrom = f;
            k.readAt = f.getLastModificationTime();
            k.readSize = f.getSize();
            return true;
        }
    }

    juce::File Ratings::file()
    {
        if (kept().testFile != juce::File())
            return kept().testFile;
        // beside My Sounds: Documents\CoolSynth\ratings.json (D415)
        return MySounds::folder().getParentDirectory().getChildFile("ratings.json");
    }

    void Ratings::setFileForTesting(const juce::File& f)
    {
        kept().testFile = f;
        forgetForTesting();
    }

    void Ratings::forgetForTesting()
    {
        kept().read = false;
        kept().stars.clear();
    }

    juce::String Ratings::factoryKey(const juce::String& room, const juce::String& name) { return "factory/" + room + "/" + name; }

    juce::String Ratings::mineKey(const juce::String& name) { return "mine/" + name; }

    int Ratings::stars(const juce::String& key)
    {
        readIfChanged();
        const auto found = kept().stars.find(key);
        return found != kept().stars.end() ? found->second : 0;
    }

    bool Ratings::setStars(const juce::String& key, int n)
    {
        readIfChanged(); // another CoolSynth's ratings kept: read again before changing one
        auto& k = kept();
        if (n >= 1 && n <= maxStars)
            k.stars[key] = n;
        else
            k.stars.erase(key);
        return write();
    }

    bool Ratings::renamed(const juce::String& fromKey, const juce::String& toKey)
    {
        if (fromKey == toKey)
            return true;
        readIfChanged();
        auto& k = kept();
        const auto found = k.stars.find(fromKey);
        const int n = found != k.stars.end() ? found->second : 0;
        const bool hadTo = k.stars.count(toKey) > 0;
        if (n == 0 && ! hadTo)
            return true; // nothing to move: the file stays as it is
        k.stars.erase(fromKey);
        if (n > 0)
            k.stars[toKey] = n;
        else
            k.stars.erase(toKey);
        return write();
    }
}
