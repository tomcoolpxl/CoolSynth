#include "plugin/OwnFiles.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include "plugin/SynthAudioProcessor.h"
#include "plugin/UserFileLevel.h"
#include "synth/v3/UserLibrary.h"

namespace coolsynth::samples::own
{
    namespace
    {
        namespace sv3 = coolsynth::synth::v3;

        constexpr int mostFiles = 64; // a folder's files, as a kit is read (UserLibrary::kitFiles)
        const juce::String wrongKind = "Not a sound file CoolSynth reads: WAV, AIFF or FLAC";

        /** The sound files `paths` names, a folder's own files in their place (at most 64, no subfolders). */
        juce::Array<juce::File> soundFilesIn(const juce::StringArray& paths)
        {
            juce::Array<juce::File> out;
            for (const auto& path : paths)
            {
                const juce::File f(path);
                if (f.isDirectory())
                    out.addArray(sv3::UserLibrary::kitFiles(f));
                else if (isSoundFile(f) && f.existsAsFile())
                    out.add(f);
            }
            return out;
        }

        /** The name `f` has inside one of your files' folders, or empty when it is in none. */
        juce::String nameInsideYourFiles(const juce::File& f)
        {
            for (const auto& place : sv3::UserLibrary::instance().folders())
                if (f.isAChildOf(place))
                    return f.getRelativePathFrom(place).replaceCharacter('\\', '/');
            return {};
        }

        /** Why the file cannot be taken, in the loader's words; empty when it can. */
        juce::String unreadable(const juce::File& f)
        {
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            const std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(f));
            if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
                return "Cannot read " + f.getFileName();
            if (static_cast<double>(reader->lengthInSamples) > coolsynth::samples::longestSampleSeconds * reader->sampleRate)
                return "Longer than five minutes: " + f.getFileName();
            return {};
        }

        /** "Voice.wav", else "Voice (2).wav", "Voice (3).wav" ... in `into`: the first name free, or one holding the same
            bytes as `from` (then `same` is set). */
        juce::File placeFor(const juce::File& into, const juce::String& stem, const juce::String& extension,
                            const std::function<bool(const juce::File&)>& alike, bool& same)
        {
            same = false;
            for (int n = 1; n < 1000; ++n)
            {
                const auto name = n == 1 ? stem + extension : stem + " (" + juce::String(n) + ")" + extension;
                const auto there = into.getChildFile(name);
                if (! there.exists())
                    return there;
                if (alike(there))
                {
                    same = true;
                    return there;
                }
            }
            return {};
        }

        /** One file copied into `into` by the naming rules: the file it is there and what the hint says of it. */
        juce::File copyOne(const juce::File& from, const juce::File& into, juce::String& said)
        {
            bool same = false;
            const auto there = placeFor(into, from.getFileNameWithoutExtension(), from.getFileExtension(),
                                        [&from](const juce::File& f) { return f.existsAsFile() && f.hasIdenticalContentTo(from); }, same);
            if (there == juce::File())
            {
                said = "Cannot save " + from.getFileName();
                return {};
            }
            if (same)
            {
                said = "Already in your files";
                return there;
            }
            if (! into.createDirectory() || ! from.copyFileTo(there))
            {
                said = "Cannot save " + from.getFileName();
                return {};
            }
            said = there.getFileName() == from.getFileName() ? juce::String() : "Saved as " + there.getFileName();
            return there;
        }

        /** Files copied as one new folder of your files, named `stem` or "stem (2)"; a folder there holding the same
            files is the one taken. */
        juce::File copyFolder(const juce::Array<juce::File>& files, const juce::String& stem, juce::String& said)
        {
            const auto root = sv3::UserLibrary::instance().folder();
            const auto alike = [&files](const juce::File& folder)
            {
                if (! folder.isDirectory())
                    return false;
                const auto there = sv3::UserLibrary::kitFiles(folder);
                if (there.size() != files.size())
                    return false;
                for (const auto& f : files)
                    if (const auto other = folder.getChildFile(f.getFileName()); ! other.existsAsFile() || ! other.hasIdenticalContentTo(f))
                        return false;
                return true;
            };
            bool same = false;
            const auto folder = placeFor(root, stem, {}, alike, same);
            if (folder == juce::File())
            {
                said = "Cannot save the folder " + stem;
                return {};
            }
            if (same)
            {
                said = "Already in your files";
                return folder;
            }
            if (! folder.createDirectory())
            {
                said = "Cannot save the folder " + stem;
                return {};
            }
            for (const auto& f : files)
                if (! f.copyFileTo(folder.getChildFile(f.getFileName())))
                {
                    said = "Cannot save " + f.getFileName();
                    return {};
                }
            said = folder.getFileName() == stem ? juce::String() : "Saved as " + folder.getFileName();
            return folder;
        }

        juce::String plural(int n, const juce::String& word) { return juce::String(n) + " " + word + (n == 1 ? "" : "s"); }
    }

    bool isSoundFile(const juce::File& f)
    {
        return f.hasFileExtension("wav;aif;aiff;flac");
    }

    bool holdsSound(const juce::StringArray& paths)
    {
        return ! soundFilesIn(paths).isEmpty();
    }

    juce::String hoverWords(const juce::StringArray& paths, std::optional<Card> card, const juce::String& place)
    {
        const auto sounds = soundFilesIn(paths);
        if (sounds.isEmpty())
            return wrongKind;
        if (! card.has_value())
            return "A Sample or Grain card takes a file";
        const juce::File first(paths[0]);
        if (*card == Card::sample && first.isDirectory())
            return "Drop to load the folder " + first.getFileName() + ", " + plural(sounds.size(), "file") + ", into " + place;
        if (*card == Card::sample && sounds.size() > 1)
            return "Drop to load " + plural(std::min(sounds.size(), mostFiles), "file") + " as the folder "
                   + sounds.getFirst().getFileNameWithoutExtension() + " into " + place;
        return "Drop to load " + sounds.getFirst().getFileName() + " into " + place;
    }

    Taken take(const juce::StringArray& paths, Card card)
    {
        Taken out;
        auto sounds = soundFilesIn(paths);
        if (sounds.isEmpty())
        {
            out.said = wrongKind;
            return out;
        }
        const juce::File first(paths[0]);
        const bool asFolder = card == Card::sample && (first.isDirectory() || sounds.size() > 1);
        if (! asFolder)
        {
            const auto file = sounds.getFirst();
            if (const auto problem = unreadable(file); problem.isNotEmpty())
            {
                out.said = problem;
                return out;
            }
            if (const auto inside = nameInsideYourFiles(file); inside.isNotEmpty())
            {
                out = { true, inside, false, {} };
                return out;
            }
            juce::String said;
            const auto there = copyOne(file, sv3::UserLibrary::instance().folder(), said);
            if (there == juce::File())
            {
                out.said = said;
                return out;
            }
            out = { true, nameInsideYourFiles(there), false, said };
            return out;
        }

        // a folder, or loose files made one: its readable files, at most 64
        if (sounds.size() > mostFiles)
            sounds.removeRange(mostFiles, sounds.size());
        juce::Array<juce::File> readable;
        juce::String firstProblem;
        for (const auto& f : sounds)
        {
            if (const auto problem = unreadable(f); problem.isEmpty())
                readable.add(f);
            else if (firstProblem.isEmpty())
                firstProblem = problem;
        }
        const auto stem = first.isDirectory() ? first.getFileName() : sounds.getFirst().getFileNameWithoutExtension();
        if (readable.isEmpty())
        {
            out.said = firstProblem.isNotEmpty() ? firstProblem : "Cannot read " + stem;
            return out;
        }
        if (first.isDirectory() && readable.size() == sounds.size())
            if (const auto inside = nameInsideYourFiles(first); inside.isNotEmpty())
            {
                out = { true, inside, true, {} };
                return out;
            }
        juce::String said;
        const auto folder = copyFolder(readable, stem, said);
        if (folder == juce::File())
        {
            out.said = said;
            return out;
        }
        if (firstProblem.isNotEmpty())
            said = (said.isNotEmpty() ? said + "; " : juce::String()) + "left out: " + firstProblem;
        out = { true, nameInsideYourFiles(folder), true, said };
        return out;
    }

    juce::StringArray add(const juce::StringArray& paths, juce::String& said)
    {
        juce::StringArray names;
        juce::StringArray words;
        int skipped = 0;
        for (const auto& path : paths)
        {
            const juce::File f(path);
            if (! f.existsAsFile() || ! isSoundFile(f))
            {
                ++skipped;
                continue;
            }
            if (const auto problem = unreadable(f); problem.isNotEmpty())
            {
                words.add(problem);
                continue;
            }
            if (const auto inside = nameInsideYourFiles(f); inside.isNotEmpty())
            {
                names.add(inside);
                words.add("Already in your files");
                continue;
            }
            juce::String one;
            const auto there = copyOne(f, sv3::UserLibrary::instance().folder(), one);
            if (there != juce::File())
                names.add(nameInsideYourFiles(there));
            if (one.isNotEmpty())
                words.add(one);
        }
        if (skipped > 0)
            words.add(wrongKind);
        words.removeDuplicates(false);
        if (names.isEmpty() && words.isEmpty())
            said = "Nothing added";
        else if (words.isEmpty())
            said = "Added " + plural(names.size(), "file") + " to your files";
        else
            said = (names.isEmpty() ? juce::String() : "Added " + plural(names.size(), "file") + ": ") + words.joinIntoString("; ");
        return names;
    }

    juce::String load(SynthAudioProcessor& synth, SlotRef slot, const Taken& taken)
    {
        if (! taken.ok)
            return taken.said;
        const auto target = targetOfCard(synth, slot);
        if (! target.has_value())
            return "A Sample or Grain card takes a file";
        Choice choice;
        choice.kind = taken.folder ? Choice::Kind::kit : Choice::Kind::file;
        choice.file = taken.name;
        const auto own = taken.name.fromLastOccurrenceOf("/", false, false);
        choice.name = ! taken.folder && own.containsChar('.') ? own.upToLastOccurrenceOf(".", false, false) : own;
        choice.source = sources[1];
        const bool loaded = apply(synth, *target, choice, false);
        const auto what = taken.folder ? "the folder " + choice.name : own;
        if (taken.said.isNotEmpty())
            return taken.said + (loaded ? ", loaded " + what : juce::String());
        return loaded ? "Loaded " + what + " into " + slot.code() : what + " is already on " + slot.code();
    }
}
