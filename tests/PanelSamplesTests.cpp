// The browser's Samples tab without a window (WP10 chunk 11; D235, D390, D415, D425, D442): a user file's levelling,
// BS.1770's K-weighting at 44.1, 48 and 96 kHz (a 997 Hz sine at 0.1 on both sides is -20 LUFS, so 8.5 dB up to D445's -11.5), a mono file
// heard on both sides, a sound shorter than 400 ms measured with the silence after it, a Grain slot's mono minute, a
// kit by its loudest file, silence and unreadable files at 0 dB, the 48 dB limit, the file never changed, a measure kept
// until the file changes; the lists a Sample and a Grain card show, in the drawing's family order, the player's files in
// natural order with a kit before its files; Recent, newest first, 20 at most, read back from its file; the slot a
// click goes to (the layer's first Sample or Grain slot, else its first empty one, else none); a choice into a slot as
// one undo step, a file let go for a built-in sample, Grain refusing an instrument and a kit.
// Group "Interface". The User folder and the ratings and recent files are the test's own; nothing opens a window.

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include "parameters/v3/SlotParameters.h"
#include "interface/PartNames.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/UserFileLevel.h"
#include "presets/Ratings.h"
#include "synth/v3/InstrumentCatalogue.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/UserLibrary.h"

#if JUCE_MSVC
 #define SAMPLES_TEST_APART __declspec(noinline)
#else
 #define SAMPLES_TEST_APART
#endif

namespace
{
    constexpr double testPi = 3.14159265358979323846;
    /** The test tone (997 Hz at 0.1 on both sides) is -20 LUFS; the target sits this far above it (D445). */
    constexpr float lift = static_cast<float>(coolsynth::samples::targetLufs + 20.0);

    /** A sine of `amplitude` at `hz`, `seconds` long, starting after `silence` seconds of nothing. */
    std::vector<float> sine(double rate, double seconds, double hz = 997.0, double amplitude = 0.1, double silence = 0.0)
    {
        const int quiet = static_cast<int>(std::lround(silence * rate));
        const int n = static_cast<int>(std::lround(seconds * rate));
        std::vector<float> out(static_cast<std::size_t>(quiet + n), 0.0f);
        for (int i = 0; i < n; ++i)
            out[static_cast<std::size_t>(quiet + i)] = static_cast<float>(amplitude * std::sin(2.0 * testPi * hz * i / rate));
        return out;
    }

    /** Writes one channel, or two, as a 24-bit WAV. */
    void writeWav(const juce::File& file, double rate, const std::vector<float>& left, const std::vector<float>* right = nullptr)
    {
        file.deleteFile();
        file.getParentDirectory().createDirectory();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        const int channels = right != nullptr ? 2 : 1;
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(rate).withNumChannels(channels)
                                                                                    .withBitsPerSample(24));
        juce::AudioBuffer<float> buffer(channels, static_cast<int>(left.size()));
        std::copy(left.begin(), left.end(), buffer.getWritePointer(0));
        if (right != nullptr)
            std::copy(right->begin(), right->end(), buffer.getWritePointer(1));
        writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    }

    std::vector<float> negated(std::vector<float> v)
    {
        for (auto& x : v)
            x = -x;
        return v;
    }
}

class PanelSamplesTests final : public juce::UnitTest
{
public:
    PanelSamplesTests() : juce::UnitTest("Panel: the Samples tab's lists and a user file's levelling", "Interface") {}

    void runTest() override
    {
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth samples test");
        (void) root.deleteRecursively();
        const auto user = root.getChildFile("User");
        user.createDirectory();
        coolsynth::presets::Ratings::setFileForTesting(root.getChildFile("ratings.json"));
        coolsynth::synth::v3::UserLibrary::instance().setFolder(user);
        coolsynth::samples::Leveller::forgetKeptForTesting();

        kWeighting();
        files(user);
        kept(user);
        lists(user);
        recent();
        slots();
        levelling(user);
        note();
        libraryLoudness();

        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        coolsynth::presets::Ratings::setFileForTesting(juce::File());
        coolsynth::samples::Leveller::forgetKeptForTesting();
        (void) root.deleteRecursively();
    }

private:
    SAMPLES_TEST_APART void kWeighting()
    {
        beginTest("BS.1770: a 997 Hz sine at 0.1 on both sides is -20 LUFS at any rate");
        for (const double rate : { 44100.0, 48000.0, 96000.0 })
        {
            const auto s = sine(rate, 2.0);
            juce::AudioBuffer<float> both(2, static_cast<int>(s.size()));
            both.copyFrom(0, 0, s.data(), static_cast<int>(s.size()));
            both.copyFrom(1, 0, s.data(), static_cast<int>(s.size()));
            const double lufs = coolsynth::samples::loudestLufs(both, rate);
            expectWithinAbsoluteError(lufs, -20.0, 0.05, "at " + juce::String(rate) + " Hz");
            expectWithinAbsoluteError(coolsynth::samples::gainForLoudness(lufs), lift, 0.05f, "so the lift to the target");

            juce::AudioBuffer<float> one(1, static_cast<int>(s.size()));
            one.copyFrom(0, 0, s.data(), static_cast<int>(s.size()));
            expectWithinAbsoluteError(coolsynth::samples::loudestLufs(one, rate), -23.01, 0.05, "one side alone: 3 dB less");
        }

        beginTest("The gain: to the target (D445, the library's median note), within 48 dB, 0 for silence");
        expectEquals(coolsynth::samples::targetLufs, -11.5, "D445: the median of the library's 76 styles, -11.52 LUFS");
        expectWithinAbsoluteError(coolsynth::samples::gainForLoudness(-30.0), 18.5f, 1.0e-4f);
        expectWithinAbsoluteError(coolsynth::samples::gainForLoudness(-8.5), -3.0f, 1.0e-4f);
        expectEquals(coolsynth::samples::gainForLoudness(-69.0), 48.0f, "a very quiet sound: the limit");
        expectEquals(coolsynth::samples::gainForLoudness(40.0), -48.0f, "the limit the other way");
        expectEquals(coolsynth::samples::gainForLoudness(-71.0), 0.0f, "below -70 LUFS: silence");
        expectEquals(coolsynth::samples::gainForLoudness(-200.0), 0.0f);
        juce::AudioBuffer<float> silence(2, 48000);
        silence.clear();
        expectEquals(coolsynth::samples::loudestLufs(silence, 48000.0), -200.0, "silence has no loudness");
    }

    SAMPLES_TEST_APART void files(const juce::File& user)
    {
        using coolsynth::samples::Form;
        using coolsynth::samples::measure;

        beginTest("A file: a mono file on both sides, one side alone, the file unchanged");
        const auto mono = user.getChildFile("Mono.wav");
        writeWav(mono, 48000.0, sine(48000.0, 2.0));
        juce::MemoryBlock before;
        mono.loadFileAsData(before);
        auto m = measure(mono, Form::sample);
        expect(m.read, m.problem);
        expectWithinAbsoluteError(m.lufs, -20.0, 0.05, "a mono file plays on both sides");
        expectWithinAbsoluteError(m.gainDb, lift, 0.05f);
        juce::MemoryBlock after;
        mono.loadFileAsData(after);
        expect(before == after, "the file is never changed");

        const auto left = user.getChildFile("Left.wav");
        const std::vector<float> nothing(96000, 0.0f);
        const auto s = sine(48000.0, 2.0);
        writeWav(left, 48000.0, s, &nothing);
        m = measure(left, Form::sample);
        expectWithinAbsoluteError(m.gainDb, lift + 3.01f, 0.05f, "the left side alone: 3 dB up");

        beginTest("A Grain slot hears half of left plus right, the first minute");
        const auto opposite = user.getChildFile("Opposite.wav");
        const auto minus = negated(s);
        writeWav(opposite, 48000.0, s, &minus);
        m = measure(opposite, Form::sample);
        expectWithinAbsoluteError(m.lufs, -20.0, 0.05, "as recorded, both sides sound");
        m = measure(opposite, Form::grain);
        expect(m.read);
        expectEquals(m.gainDb, 0.0f, "in mono they cancel: silence, 0 dB");
        expectWithinAbsoluteError(measure(mono, Form::grain).gainDb, lift, 0.05f, "a mono file's grains as its sample");

        const auto late = user.getChildFile("Late.wav"); // 8 kHz keeps a minute small
        writeWav(late, 8000.0, sine(8000.0, 1.0, 997.0, 0.1, 61.0));
        m = measure(late, Form::sample);
        expectWithinAbsoluteError(m.lufs, -20.0, 0.1, "the whole file: the sine after a minute counts");
        m = measure(late, Form::grain);
        expect(m.read);
        expectEquals(m.gainDb, 0.0f, "the grains' first minute is silent");

        beginTest("A sound shorter than 400 ms, silence, a missing and an unreadable file");
        const auto shortOne = user.getChildFile("Short.wav");
        writeWav(shortOne, 48000.0, sine(48000.0, 0.2));
        expectWithinAbsoluteError(measure(shortOne, Form::sample).gainDb, lift + 3.01f, 0.1f, "200 ms and the silence after it");

        const auto quiet = user.getChildFile("Quiet.wav");
        writeWav(quiet, 48000.0, std::vector<float>(48000, 0.0f));
        m = measure(quiet, Form::sample);
        expect(m.read);
        expectEquals(m.gainDb, 0.0f, "silence: 0 dB");

        m = measure(user.getChildFile("Nowhere.wav"), Form::sample);
        expect(! m.read);
        expectEquals(m.gainDb, 0.0f);
        const auto text = user.getChildFile("Not audio.wav");
        text.replaceWithText("not a sound");
        m = measure(text, Form::sample);
        expect(! m.read);
        expectEquals(m.gainDb, 0.0f, "unreadable: 0 dB");
        text.deleteFile();

        beginTest("A kit by its loudest file; a kit has no grains");
        const auto kit = user.getChildFile("Kit");
        writeWav(kit.getChildFile("1 soft.wav"), 48000.0, sine(48000.0, 1.0, 997.0, 0.01));
        writeWav(kit.getChildFile("2 loud.wav"), 48000.0, sine(48000.0, 1.0, 997.0, 0.2));
        m = measure(kit, Form::sample);
        expect(m.read);
        expectWithinAbsoluteError(m.gainDb, lift - 6.02f, 0.1f, "the loudest file, 6 dB over the test tone");
        m = measure(kit, Form::grain);
        expect(! m.read);
        expectEquals(m.gainDb, 0.0f);
    }

    SAMPLES_TEST_APART void kept(const juce::File& user)
    {
        using coolsynth::samples::Form;
        using coolsynth::samples::Leveller;

        beginTest("A measure kept until the file changes, and kept per form");
        Leveller::forgetKeptForTesting();
        const auto file = user.getChildFile("Kept.wav");
        writeWav(file, 48000.0, sine(48000.0, 1.0));
        const int start = Leveller::filesMeasured();
        auto m = Leveller::measureKept(file, Form::sample);
        expectEquals(Leveller::filesMeasured(), start + 1);
        expectWithinAbsoluteError(m.gainDb, lift, 0.05f);
        m = Leveller::measureKept(file, Form::sample);
        expectEquals(Leveller::filesMeasured(), start + 1, "the second time: the kept measure");
        (void) Leveller::measureKept(file, Form::grain);
        expectEquals(Leveller::filesMeasured(), start + 2, "a Grain slot measures again (D442's answers)");

        writeWav(file, 48000.0, sine(48000.0, 1.5, 997.0, 0.05)); // another size
        m = Leveller::measureKept(file, Form::sample);
        expectEquals(Leveller::filesMeasured(), start + 3, "a changed file is measured again");
        expectWithinAbsoluteError(m.gainDb, lift + 6.02f, 0.1f);
        file.deleteFile();
    }

    SAMPLES_TEST_APART void lists(const juce::File& user)
    {
        using coolsynth::samples::Card;
        using coolsynth::samples::Choice;
        namespace sv3 = coolsynth::synth::v3;

        // the files of this test only
        for (const auto& f : user.findChildFiles(juce::File::findFilesAndDirectories, false))
            (void) f.deleteRecursively();
        writeWav(user.getChildFile("b.wav"), 48000.0, sine(48000.0, 0.1));
        writeWav(user.getChildFile("A10.wav"), 48000.0, sine(48000.0, 0.1));
        writeWav(user.getChildFile("A9.wav"), 48000.0, sine(48000.0, 0.1));
        writeWav(user.getChildFile("Drums").getChildFile("Kick.wav"), 48000.0, sine(48000.0, 0.1));
        writeWav(user.getChildFile("Drums").getChildFile("Snare.wav"), 48000.0, sine(48000.0, 0.1));

        beginTest("A Sample card: the made samples, the instruments by family, the player's files and kits");
        const auto& catalogue = sv3::InstrumentCatalogue::instance();
        auto& library = sv3::SampleLibrary::instance();
        int styles = 0, everyStyle = 0;
        for (int i = 0; i < catalogue.count(); ++i)
            for (int s = 0; s < static_cast<int>(catalogue.at(i).styles.size()); ++s)
            {
                ++everyStyle;
                styles += library.installed(i, s) ? 1 : 0;
            }
        logMessage(juce::String(styles) + " of the catalogue's " + juce::String(everyStyle) + " styles installed");
        const auto all = coolsynth::samples::choicesFor(Card::sample);
        expectEquals(static_cast<int>(all.size()), 5 + styles + 6, "5 made, every installed style, 5 files and a kit");
        const juce::StringArray made { "Glass", "Choir", "Strings", "Air", "Harp" };
        for (int i = 0; i < 5; ++i)
        {
            const auto& c = all[static_cast<std::size_t>(i)];
            expect(c.kind == Choice::Kind::made);
            expectEquals(c.name, made[i]);
            expectEquals(c.source, juce::String("Instruments"));
            expect(c.family.isEmpty() && c.styleName.isEmpty(), "a made sample has no family or style");
        }
        int rank = 0;
        for (int i = 5; i < 5 + styles; ++i)
        {
            const auto& c = all[static_cast<std::size_t>(i)];
            expect(c.kind == Choice::Kind::instrument);
            expectEquals(c.source, juce::String("Instruments"));
            const int at = coolsynth::samples::familyOrder.indexOf(c.family);
            expect(at >= 0, c.family + " is one of the drawing's families");
            expect(at >= rank, "the drawing's family order: " + c.family);
            rank = std::max(rank, at);
        }
        const auto files = coolsynth::samples::userFiles(Card::sample);
        juce::StringArray order;
        for (const auto& c : files)
            order.add(c.file);
        expectEquals(order.joinIntoString(" "), juce::String("A9.wav A10.wav b.wav Drums Drums/Kick.wav Drums/Snare.wav"),
                     "natural order, a kit before its files");
        expectEquals(static_cast<int>(files.size()), 6);
        if (files.size() != 6)
            return;
        expect(files[3].kind == Choice::Kind::kit);
        expectEquals(files[3].name, juce::String("Drums"));
        expectEquals(files[4].name, juce::String("Kick"), "a file's name without its extension");
        expectEquals(files[4].source, juce::String("Your files"));

        beginTest("D446: a style not installed is not listed; a family with none installed is not offered");
        if (catalogue.count() > 1)
        {
            // a library of one style: the catalogue's first instrument's first, its folder with a manifest alone
            const auto shown = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynthOneStyle");
            (void) shown.deleteRecursively();
            const auto folder = shown.getChildFile(catalogue.at(0).styles.front().folder);
            expect(folder.createDirectory() && folder.getChildFile("manifest.txt").replaceWithText("x"));
            const auto before = library.root();
            library.setRoot(shown);
            int instruments = 0;
            for (const auto& c : coolsynth::samples::choicesFor(Card::sample))
                if (c.kind == Choice::Kind::instrument)
                {
                    ++instruments;
                    expect(c.instrument == 0 && c.style == 0, "only the installed one: " + c.title());
                }
            expectEquals(instruments, 1, "one style listed");
            expectEquals(coolsynth::samples::installedFamilies().joinIntoString(","), juce::String(catalogue.at(0).family), "its family alone");
            library.setRoot(before);
            (void) shown.deleteRecursively();
            expect(coolsynth::samples::installedFamilies().size() >= 1, "the real library's families back");
        }

        beginTest("A Grain card: the made samples and the player's files, no instruments, no kits");
        const auto grain = coolsynth::samples::choicesFor(Card::grain);
        expectEquals(static_cast<int>(grain.size()), 5 + 5);
        for (const auto& c : grain)
            expect(c.kind == Choice::Kind::made || c.kind == Choice::Kind::file);

        beginTest("Names and keys");
        const auto steinway = std::find_if(all.begin(), all.end(), [](const Choice& c) { return c.name == "Steinway Grand"; });
        expect(steinway != all.end());
        if (steinway != all.end())
        {
            expectEquals(steinway->title(), juce::String("Steinway Grand, Grand"));
            expectEquals(steinway->key(), juce::String("sample/Steinway Grand/Grand"));
            expectEquals(steinway->family, juce::String("Keys"));
        }
        expectEquals(all[0].key(), juce::String("sample/Glass"));
        expectEquals(files[4].key(), juce::String("file/Drums/Kick.wav"));
        expectEquals(files[3].key(), juce::String("file/Drums"));
        expect(coolsynth::samples::findChoice(Card::sample, "file/Drums").has_value());
        expect(! coolsynth::samples::findChoice(Card::grain, "file/Drums").has_value(), "Grain takes no kit");
        expect(! coolsynth::samples::findChoice(Card::grain, "sample/Steinway Grand/Grand").has_value(), "nor an instrument");
    }

    SAMPLES_TEST_APART void recent()
    {
        using coolsynth::samples::Card;
        using coolsynth::samples::Recent;

        beginTest("Recent: newest first, 20 at most, beside the ratings");
        expect(Recent::file() == coolsynth::presets::Ratings::file().getSiblingFile("recent.json"), "recent.json beside ratings.json");
        Recent::file().deleteFile();
        expect(Recent::keys().isEmpty());
        for (int i = 0; i < 25; ++i)
            expect(Recent::chosen("file/x" + juce::String(i) + ".wav"));
        auto keys = Recent::keys();
        expectEquals(keys.size(), 20);
        expectEquals(keys[0], juce::String("file/x24.wav"), "the newest first");
        expectEquals(keys[19], juce::String("file/x5.wav"), "the oldest beyond 20 let go");
        expect(Recent::chosen("file/x10.wav"));
        keys = Recent::keys();
        expectEquals(keys.size(), 20, "chosen again: moved, not added");
        expectEquals(keys[0], juce::String("file/x10.wav"));

        beginTest("Recent's rows: what the card takes, gone files left out");
        expect(Recent::chosen("sample/Steinway Grand/Grand"));
        expect(Recent::chosen("file/b.wav"));
        expect(Recent::chosen("sample/Air"));
        const auto forSample = coolsynth::samples::recentFor(Card::sample);
        expectEquals(static_cast<int>(forSample.size()), 3, "x0 to x24 are not in the User folder");
        if (forSample.size() == 3)
        {
            expectEquals(forSample[0].name, juce::String("Air"));
            expectEquals(forSample[1].name, juce::String("b"));
            expectEquals(forSample[2].title(), juce::String("Steinway Grand, Grand"));
        }
        expectEquals(static_cast<int>(coolsynth::samples::recentFor(Card::grain).size()), 2, "Grain: no instrument");
    }

    /** The slot's type by name. */
    static void setType(SynthAudioProcessor& synth, coolsynth::samples::SlotRef s, const juce::String& nameText)
    {
        namespace pv3 = coolsynth::parameters::v3;
        const pv3::SlotPath path { s.layer == 1 ? pv3::Part::b : pv3::Part::a, pv3::SlotKind::generator, s.slot };
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(pv3::typeParameterId(path))))
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf(nameText))));
    }

    static juce::String otherType(SynthAudioProcessor& synth)
    {
        namespace pv3 = coolsynth::parameters::v3;
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(
                pv3::typeParameterId({ pv3::Part::a, pv3::SlotKind::generator, 1 }))))
            for (const auto& nameText : type->choices)
                if (nameText != "Off" && nameText != "Sample" && nameText != "Grain")
                    return nameText;
        return {};
    }

    SAMPLES_TEST_APART void slots()
    {
        using coolsynth::samples::Card;
        using coolsynth::samples::Choice;
        using coolsynth::samples::SlotRef;
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto other = otherType(*synth);
        expect(other.isNotEmpty());

        beginTest("Where a click goes from the sound's name (D442)");
        for (int slot = 1; slot <= 3; ++slot)
            setType(*synth, { 0, slot }, other);
        expect(! coolsynth::samples::targetFor(*synth, 0).has_value(), "no Sample, no Grain, no empty slot: nowhere");
        setType(*synth, { 0, 3 }, "Off");
        auto target = coolsynth::samples::targetFor(*synth, 0);
        expect(target.has_value() && target->slot == SlotRef { 0, 3 } && target->becomesSample, "the first empty slot");
        setType(*synth, { 0, 2 }, "Grain");
        target = coolsynth::samples::targetFor(*synth, 0);
        expect(target.has_value() && target->slot == SlotRef { 0, 2 } && target->card == Card::grain && ! target->becomesSample,
               "a Grain slot before an empty one");
        setType(*synth, { 0, 3 }, "Sample");
        target = coolsynth::samples::targetFor(*synth, 0);
        expect(target.has_value() && target->slot == SlotRef { 0, 2 }, "the first of the Sample and Grain slots");
        expect(! coolsynth::samples::targetOfCard(*synth, { 0, 1 }).has_value(), "another card is no target");

        beginTest("An empty slot becomes a Sample slot playing the choice, one undo step");
        setType(*synth, { 1, 1 }, other);
        setType(*synth, { 1, 2 }, "Off");
        setType(*synth, { 1, 3 }, other);
        target = coolsynth::samples::targetFor(*synth, 1);
        expect(target.has_value() && target->becomesSample);
        const auto steinway = coolsynth::samples::findChoice(Card::sample, "sample/Steinway Grand/Grand");
        expect(steinway.has_value());
        if (target && steinway)
        {
            expect(coolsynth::samples::apply(*synth, *target, *steinway));
            expect(coolsynth::samples::cardOf(*synth, { 1, 2 }) == Card::sample);
            const auto now = coolsynth::samples::playing(*synth, { 1, 2 });
            expect(now.has_value() && now->sameAs(*steinway), "it plays the Steinway's Grand style");
            // 0.11.0 repair: the place by the names rule, as it stood (was "Sample B G2")
            expectEquals(synth->getUndoLabel(), juce::String(juce::CharPointer_UTF8("Sample into B \xc2\xb7 Source 2")));
            expectEquals(coolsynth::samples::Recent::keys()[0], steinway->key(), "first in Recent");
            expect(! coolsynth::samples::apply(*synth, *coolsynth::samples::targetFor(*synth, 1), *steinway), "again: nothing to do");
            expect(synth->undo());
            expect(coolsynth::samples::isEmptySlot(*synth, { 1, 2 }), "undone: empty again");
        }

        beginTest("A file, then a built-in sample: the file let go");
        setType(*synth, { 1, 2 }, "Sample");
        const auto sampleTarget = coolsynth::samples::targetOfCard(*synth, { 1, 2 });
        const auto kick = coolsynth::samples::findChoice(Card::sample, "file/Drums/Kick.wav");
        const auto kit = coolsynth::samples::findChoice(Card::sample, "file/Drums");
        const auto choir = coolsynth::samples::findChoice(Card::sample, "sample/Choir");
        expect(sampleTarget && kick && kit && choir);
        if (sampleTarget && kick && kit && choir)
        {
            expect(coolsynth::samples::apply(*synth, *sampleTarget, *kick));
            expectEquals(synth->getUserFile(1, 2), juce::String("Drums/Kick.wav"));
            expect(coolsynth::samples::playing(*synth, { 1, 2 })->kind == Choice::Kind::file);
            expect(coolsynth::samples::apply(*synth, *sampleTarget, *kit));
            expect(coolsynth::samples::playing(*synth, { 1, 2 })->kind == Choice::Kind::kit, "a folder: a kit");
            expect(coolsynth::samples::apply(*synth, *sampleTarget, *choir));
            expect(synth->getUserFile(1, 2).isEmpty(), "a made sample: the file let go");
            expectEquals(coolsynth::samples::playing(*synth, { 1, 2 })->name, juce::String("Choir"));
        }

        beginTest("A Grain slot takes a made sample and a file, never an instrument or a kit");
        setType(*synth, { 1, 3 }, "Grain");
        const auto grainTarget = coolsynth::samples::targetOfCard(*synth, { 1, 3 });
        expect(grainTarget.has_value() && grainTarget->card == Card::grain);
        if (grainTarget && steinway && kit && kick && choir)
        {
            expect(! coolsynth::samples::apply(*synth, *grainTarget, *steinway));
            expect(! coolsynth::samples::apply(*synth, *grainTarget, *kit));
            expect(coolsynth::samples::apply(*synth, *grainTarget, *choir));
            expectEquals(coolsynth::samples::playing(*synth, { 1, 3 })->name, juce::String("Choir"));
            expect(coolsynth::samples::apply(*synth, *grainTarget, *kick));
            expectEquals(synth->getUserFile(1, 3), juce::String("Drums/Kick.wav"));

            const auto glass = coolsynth::samples::findChoice(Card::grain, "sample/Glass");
            expect(glass && coolsynth::samples::apply(*synth, *grainTarget, *glass, false));
            expectEquals(coolsynth::samples::Recent::keys()[0], kick->key(), "a preview's choice stays out of Recent");
        }
    }

    /** The slot's file and its gain, as the state keeps them. */
    static juce::String fileAndGain(SynthAudioProcessor& synth, coolsynth::samples::SlotRef s)
    {
        return synth.getUserFile(s.layer, s.slot) + " " + juce::String(synth.getUserFileGain(s.layer, s.slot), 2);
    }

    SAMPLES_TEST_APART void levelling(const juce::File& user)
    {
        using coolsynth::samples::Card;
        using coolsynth::samples::Form;
        using coolsynth::samples::Leveller;
        using coolsynth::samples::SlotRef;
        auto synth = std::make_unique<SynthAudioProcessor>();
        const SlotRef slot { 0, 2 };
        const auto other = otherType(*synth);

        // the left side alone: as recorded -23 LUFS (+3 dB); in a Grain slot's mono, half of it on both sides (+6 dB)
        const std::vector<float> nothing(48000, 0.0f);
        writeWav(user.getChildFile("Lefty.wav"), 48000.0, sine(48000.0, 1.0), &nothing);
        writeWav(user.getChildFile("Loud.wav"), 48000.0, sine(48000.0, 1.0, 997.0, 0.4)); // 12 dB over the test tone
        const auto sampleGain = Leveller::measureKept(user.getChildFile("Lefty.wav"), Form::sample).gainDb;
        const auto grainGain = Leveller::measureKept(user.getChildFile("Lefty.wav"), Form::grain).gainDb;
        const auto loudGain = Leveller::measureKept(user.getChildFile("Loud.wav"), Form::sample).gainDb;
        expectWithinAbsoluteError(sampleGain, lift + 3.01f, 0.1f);
        expectWithinAbsoluteError(grainGain, lift + 6.02f, 0.1f);
        expectWithinAbsoluteError(loudGain, lift - 12.04f, 0.1f);
        logMessage("Lefty.wav: " + juce::String(sampleGain, 2) + " dB as a sample, " + juce::String(grainGain, 2) + " dB as grains; Loud.wav "
                   + juce::String(loudGain, 2) + " dB");

        beginTest("A file chosen into a Sample slot is levelled; its choice alone, the values the same, is one undo step");
        for (int s = 1; s <= 3; ++s)
            setType(*synth, { 0, s }, s == slot.slot ? juce::String("Sample") : other);
        const auto target = coolsynth::samples::targetOfCard(*synth, slot);
        const auto lefty = coolsynth::samples::findChoice(Card::sample, "file/Lefty.wav");
        const auto loud = coolsynth::samples::findChoice(Card::sample, "file/Loud.wav");
        expect(target && lefty && loud);
        if (! (target && lefty && loud))
            return;
        const auto steps = synth->getUndoLabel();
        expect(coolsynth::samples::apply(*synth, *target, *lefty));
        expectEquals(synth->getUndoLabel(), "Sample into " + coolsynth::ui::names::placeOf(synth->getValueTreeState(), "pA.g2"),
                     "a step, though no value moved (0.11.0 repair: was \"Sample A G2\")");
        expectEquals(synth->getUserFileGain(0, 2), 0.0f, "measured in the background: no gain yet");
        synth->levelUserFilesNow();
        expectWithinAbsoluteError(synth->getUserFileGain(0, 2), sampleGain, 0.01f, "the sample form's gain");

        beginTest("Its slot turned Grain: measured again as grains; turned back: as a sample");
        setType(*synth, slot, "Grain");
        synth->followUserFileForms();
        synth->levelUserFilesNow();
        expectWithinAbsoluteError(synth->getUserFileGain(0, 2), grainGain, 0.01f, "the grains' gain");
        setType(*synth, slot, "Sample");
        synth->followUserFileForms();
        synth->levelUserFilesNow();
        expectWithinAbsoluteError(synth->getUserFileGain(0, 2), sampleGain, 0.01f, "the sample's gain again");

        beginTest("Undo takes the file and its gain back; redo gives both again");
        const auto withFile = fileAndGain(*synth, slot);
        expect(synth->undo());
        expectEquals(fileAndGain(*synth, slot), juce::String(" 0.00"), "no file, no gain");
        expect(synth->redo());
        expectEquals(fileAndGain(*synth, slot), withFile, "the file with its gain");
        while (synth->getUndoLabel() != steps && synth->undo()) {}
        expect(coolsynth::samples::apply(*synth, *target, *lefty));
        synth->levelUserFilesNow();

        beginTest("A preview gives the file back with its gain, and the previewed file's late gain never lands");
        synth->keepSoundForPreview();
        expect(coolsynth::samples::apply(*synth, *target, *loud, false));
        expectEquals(synth->getUserFile(0, 2), juce::String("Loud.wav"));
        expect(synth->endPreview());
        expectEquals(fileAndGain(*synth, slot), withFile, "the sound in work back: its file and its gain");
        synth->levelUserFilesNow(); // the preview's measure, had it been kept, would land here
        expectEquals(fileAndGain(*synth, slot), withFile, "no late gain");

        beginTest("A file still being measured when a preview begins is measured after it");
        expect(coolsynth::samples::apply(*synth, *target, *loud));
        expectEquals(synth->getUserFileGain(0, 2), 0.0f, "not measured yet");
        synth->keepSoundForPreview();
        expect(coolsynth::samples::apply(*synth, *target, *lefty, false));
        expect(synth->endPreview());
        expectEquals(synth->getUserFile(0, 2), juce::String("Loud.wav"));
        synth->levelUserFilesNow();
        expectWithinAbsoluteError(synth->getUserFileGain(0, 2), loudGain, 0.01f, "measured after the preview");

        beginTest("A whole state loaded keeps the gains it came with; nothing measured for it");
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        synth->setUserFileGain(0, 2, 1.5f); // as a sound saved with another gain
        juce::MemoryBlock saved;
        synth->getStateInformation(saved);
        synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        synth->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        synth->levelUserFilesNow();
        synth->followUserFileForms();
        synth->levelUserFilesNow();
        expectWithinAbsoluteError(synth->getUserFileGain(0, 2), 1.5f, 0.01f, "its own gain kept");

        beginTest("Normalize (D446): on, the engine plays the file at its gain; off, at its own level, the gain kept");
        auto playedGain = [&] { return synth->engineSettingsForTesting().parts[0].voice.generators[1].userGainDb; };
        auto* normalize = synth->getValueTreeState().getParameter("pA.g2.norm");
        expect(normalize != nullptr && normalize->getValue() > 0.5f, "on by default");
        expectWithinAbsoluteError(playedGain(), 1.5f, 0.01f, "on: levelled");
        normalize->setValueNotifyingHost(0.0f);
        expectEquals(playedGain(), 0.0f, "off: the file as recorded");
        expectWithinAbsoluteError(synth->getUserFileGain(0, 2), 1.5f, 0.01f, "the gain kept for when it is on again");
        normalize->setValueNotifyingHost(1.0f);
        expectWithinAbsoluteError(playedGain(), 1.5f, 0.01f, "on again");
        const auto settings = coolsynth::panel::mainKnobs::settingsOf(synth->getValueTreeState(), coolsynth::panel::mainKnobs::Kind::source,
                                                                      "pA.g2", "Sample");
        juce::StringArray names;
        for (const auto& s : settings.rest)
            names.add(s.name);
        logMessage("the Sample card's other settings: " + names.joinIntoString(", "));
        expectEquals(names.indexOf("Normalize"), names.indexOf("Key Track") + 1, "Normalize after Key Track");
        int shown = names.size();
        for (const auto& s : settings.main)
            shown += s.id.isNotEmpty() ? 1 : 0;
        // G2 has Combine and Amount beside G1's 19, three pages of 8 either way (D448); 0.26.0 (D621): Tune and Files;
        // 0.28.0 (D630): End
        expectEquals(shown, 24, "the G2 Sample card's settings with End, Normalize, Tune, Files, Combine and Amount");
        expectEquals(names.indexOf("Tune"), names.indexOf("Normalize") + 1, "Tune after Normalize");
        expectEquals(names.indexOf("Files"), names.indexOf("Tune") + 1, "Files after Tune");
    }

    /** D445, on request only (COOLSYNTH_MEASURE_LIBRARY=1): the loudness one loud note of every installed library
        style leaves the slot with, by the measure a user file is levelled with (the loudest 400 ms, BS.1770): middle C
        at full velocity, three seconds held, a looped recording going round its loop. Logs each style and the median. */
    SAMPLES_TEST_APART void libraryLoudness()
    {
        if (juce::SystemStats::getEnvironmentVariable("COOLSYNTH_MEASURE_LIBRARY", {}).isEmpty())
            return;
        namespace sv3 = coolsynth::synth::v3;
        beginTest("D445: one loud note of every library style, by the user file's measure");
        const auto& catalogue = sv3::InstrumentCatalogue::instance();
        const auto root = sv3::SampleLibrary::defaultRoot();
        std::vector<double> all;
        for (int i = 0; i < catalogue.count(); ++i)
            for (const auto& style : catalogue.at(i).styles)
            {
                const auto styleName = juce::String(catalogue.at(i).name) + " / " + juce::String(style.name);
                const auto loaded = sv3::SampleLibrary::readStyle(root.getChildFile(juce::String(style.folder)));
                const sv3::SampleZone* z = loaded != nullptr ? loaded->pick(60.0f, 1.0f, 0) : nullptr;
                if (z == nullptr || z->frames <= 0)
                {
                    logMessage("LIBRARY " + styleName + ": not installed");
                    continue;
                }
                const int length = static_cast<int>(std::lround(3.0 * z->rate));
                juce::AudioBuffer<float> out(2, length);
                out.clear();
                const float gain = loaded->velocityGain(1.0f);
                const bool loops = z->loopEnd > z->loopStart && z->loopEnd <= z->frames;
                int at = 0;
                for (int n = 0; n < length; ++n)
                {
                    if (at >= z->frames)
                    {
                        if (!loops)
                            break;
                        at = z->loopStart;
                    }
                    for (int ch = 0; ch < 2; ++ch)
                        out.setSample(ch, n, gain * z->at(at, ch));
                    ++at;
                    if (loops && at >= z->loopEnd)
                        at = z->loopStart;
                }
                const double lufs = coolsynth::samples::loudestLufs(out, z->rate);
                all.push_back(lufs);
                logMessage("LIBRARY " + styleName + ": " + juce::String(lufs, 2) + " LUFS"
                           + (loops ? " (looped)" : ""));
            }
        expect(!all.empty(), "the library is installed");
        if (all.empty())
            return;
        std::sort(all.begin(), all.end());
        const std::size_t n = all.size();
        const double median = n % 2 == 1 ? all[n / 2] : 0.5 * (all[n / 2 - 1] + all[n / 2]);
        logMessage("LIBRARY styles " + juce::String(static_cast<int>(n)) + ", quietest " + juce::String(all.front(), 2)
                   + ", loudest " + juce::String(all.back(), 2) + ", median " + juce::String(median, 2) + " LUFS");
    }

    SAMPLES_TEST_APART void note()
    {
        beginTest("A sample's preview note: C3 at velocity 100 for a second, then released, whatever the tempo");
        coolsynth::preview::PhrasePlayer player;
        player.playNote(48, 1.0);
        expect(player.playing());
        int on = -1, off = -1, velocity = 0, at = 0;
        juce::MidiBuffer midi;
        for (int block = 0; block < 400 && (off < 0 || player.playing()); ++block)
        {
            midi.clear();
            player.render(midi, 256, 48000.0, 174.0);
            for (const auto m : midi)
            {
                const auto message = m.getMessage();
                if (message.isNoteOn() && message.getNoteNumber() == 48)
                {
                    on = at + m.samplePosition;
                    velocity = message.getVelocity();
                }
                if (message.isNoteOff() && message.getNoteNumber() == 48 && off < 0)
                    off = at + m.samplePosition;
            }
            at += 256;
        }
        expectEquals(on, 0, "at once");
        expectEquals(velocity, 100);
        expect(std::abs(off - 48000) <= 1, "released after a second at 48 kHz: " + juce::String(off));
        expect(! player.playing(), "then over");
        player.playNote(48, 1.0);
        player.stop();
        midi.clear();
        player.render(midi, 256, 48000.0, 120.0);
        expect(midi.isEmpty(), "stopped before it sounded: nothing");
    }
};

static PanelSamplesTests panelSamplesTests;
