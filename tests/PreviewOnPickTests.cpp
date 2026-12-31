// Preview, the sound browser's switch (D716): on, a sound the player picks plays its kind's phrase once it is ready; off,
// and after every load that is no pick, nothing plays. The player's own keys, an arp that would hold the notes and every
// way of stopping come before the phrase.

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

#include "diagnostics/AudioThreadAlarm.h"
#include "interface/InterfaceModel.h"
#include "interface/SoundCatalog.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "plugin/PreviewPhrases.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "screen/LinkBridge.h"
#include "synth/v3/SampleLibrary.h"

namespace
{
namespace pickpreview
{
    constexpr double rate = 48000.0;
    constexpr float silentLevel = 1.0e-4f; // -80 dBFS, as ArpCarryTests

    std::size_t samplesFor(double seconds) { return static_cast<std::size_t>(std::lround(seconds * rate)); }

    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    juce::var with(std::initializer_list<std::pair<const char*, juce::var>> properties)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [key, value] : properties)
            o->setProperty(key, value);
        return juce::var(o);
    }

    struct Head final : juce::AudioPlayHead
    {
        double bpm = 240.0, ppq = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo position;
            position.setBpm(bpm);
            position.setIsPlaying(true);
            position.setPpqPosition(ppq);
            return position;
        }
    };

    /** The processor and the page's link, which lives as long as the page: closing it ends a phrase. */
    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<coolsynth::screen::LinkBridge> page;
        Head head;
        int blockSize;
        juce::AudioBuffer<float> buffer;
        juce::MidiBuffer midi;
        std::vector<float> left;

        explicit Rig(bool preview = true, const juce::String& sound = "Basic Pulse", int block = 256) : blockSize(block), buffer(2, block)
        {
            synth->ignoreLoadForTesting(true);
            synth->setPlayConfigDetails(0, 2, rate, block);
            synth->prepareToPlay(rate, block);
            synth->loadSound(presetNamed(sound));
            synth->loadSampledInstrumentsNow();
            page = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [](const char*, const juce::var&) {});
            if (preview)
                synth->choosePreviewOnPick(true);
            play(0.05);
        }
        ~Rig()
        {
            page.reset();
            synth->setPlayHead(nullptr);
        }

        juce::var act(const char* name, std::initializer_list<std::pair<const char*, juce::var>> properties = {}) { return page->act(name, with(properties)); }
        void pick(const juce::String& name) { (void) act("sound.load", { { "id", presetNamed(name) } }); }
        void block(bool bypassed = false)
        {
            buffer.clear();
            if (bypassed)
                synth->processBlockBypassed(buffer, midi);
            else
                synth->processBlock(buffer, midi);
            midi.clear();
            head.ppq += blockSize / rate * head.bpm / 60.0;
            left.insert(left.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
        }
        void play(double seconds)
        {
            for (const auto end = left.size() + samplesFor(seconds); left.size() < end;)
                block();
        }
        void key(int note, bool down)
        {
            midi.addEvent(down ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, note), 100);
        }
        void set(const juce::String& id, float plain)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(plain));
        }
        /** Seconds until the phrase says it is over, `most` at the longest. */
        double untilOver(double most = 10.0)
        {
            const auto from = left.size();
            while (synth->phrasePlaying() && left.size() - from < samplesFor(most))
                block();
            return static_cast<double>(left.size() - from) / rate;
        }
        [[nodiscard]] float peak(std::size_t from, std::size_t to = SIZE_MAX) const
        {
            float p = 0.0f;
            for (std::size_t i = from; i < std::min(to, left.size()); ++i)
                p = std::max(p, std::abs(left[i]));
            return p;
        }
        [[nodiscard]] float roughness(std::size_t from, std::size_t to = SIZE_MAX) const
        {
            float worst = 0.0f;
            for (std::size_t i = std::max<std::size_t>(from, 2); i < std::min(to, left.size()); ++i)
                worst = std::max(worst, std::abs(left[i] - 2.0f * left[i - 1] + left[i - 2]));
            return worst;
        }
    };

    struct Route
    {
        juce::String name;
        std::function<void(Rig&)> load;
        std::function<void(Rig&)> prepare = [](Rig&) {};
    };

    std::vector<Route> picks(const juce::File& mine)
    {
        namespace catalog = coolsynth::ui::catalog;
        const int fm = presetNamed("Basic FM");
        const auto fromMenu = [fm](Rig& r, const char* row)
        {
            catalog::Browsing browsing(*r.synth);
            const auto menu = catalog::rowMenu(r.synth->getInterfaceModel(), fm, "Basic FM");
            for (const auto& item : menu.columns.front().items)
                if (item.text == row)
                    (void) catalog::doRowPick(browsing, r.synth->getInterfaceModel(), fm, item.id);
        };
        return {
            { "the next arrow", [](Rig& r) { (void) r.act("sound.next"); } },
            { "the previous arrow", [](Rig& r) { (void) r.act("sound.previous"); } },
            { "a click on a browser row", [](Rig& r) { r.pick("Basic FM"); } },
            { "an arrow key in the browser", [](Rig& r) { (void) r.act("browser.step", { { "step", 1 } }); } },
            { "typing to jump in the browser", [](Rig& r) { (void) r.act("browser.type", { { "key", "w" } }); } },
            { "a saved sound's row", [mine](Rig& r)
                {
                    catalog::Browsing browsing(*r.synth);
                    (void) browsing.readMine();
                    for (const auto& s : browsing.mine())
                        if (s.file == mine)
                            (void) browsing.load(s.id);
                } },
            { "Load into layer A from a row's menu", [fromMenu](Rig& r) { fromMenu(r, "Load into layer A"); } },
            { "Load into layer B from a row's menu", [fromMenu](Rig& r) { fromMenu(r, "Load into layer B"); } },
            { "a click on a row after its audition", [fm](Rig& r)
                {
                    (void) r.act("sound.audition", { { "id", fm } });
                    r.play(0.1);
                    r.pick("Basic FM");
                } },
        };
    }

    std::vector<Route> others()
    {
        const int fm = presetNamed("Basic FM");
        const auto loaded = [fm](Rig& r) { r.synth->loadSound(fm); r.play(0.05); };
        return {
            { "a load by the program itself", [=](Rig& r) { r.synth->loadSound(fm); } },
            { "the host's program", [=](Rig& r) { r.synth->setCurrentProgram(fm); } },
            { "the host's state", [=](Rig& r)
                {
                    auto other = std::make_unique<Rig>(false, "Basic FM");
                    juce::MemoryBlock state;
                    other->synth->getStateInformation(state);
                    r.synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                } },
            { "the MCP server's load_preset", [=](Rig& r)
                {
                    coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*r.synth, nullptr, nullptr), nullptr);
                    (void) server.handleMessage(juce::JSON::parse(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"load_preset","arguments":{"index":)"
                                                                  + juce::String(fm) + "}}}"));
                } },
            { "a program change at the app's input", [=](Rig& r)
                {
                    r.synth->actAsAppForTesting(true);
                    r.synth->hearProgramChange(fm);
                    (void) r.synth->followProgramChange();
                    r.synth->actAsAppForTesting(false);
                } },
            { "Revert", [](Rig& r) { r.set("pA.g1.level", 0.3f); r.play(0.1); (void) r.synth->revertToLoaded(); } },
            { "Undo", [](Rig& r) { (void) r.synth->undo(); }, loaded },
            { "Redo", [](Rig& r) { (void) r.synth->redo(); }, [=](Rig& r) { loaded(r); (void) r.synth->undo(); r.play(0.05); } },
            { "Init", [](Rig& r) { r.synth->loadInit(); } },
            { "the browser's Cancel", [](Rig& r) { (void) r.synth->putBackKeptSound(); }, [=](Rig& r) { r.synth->keepSoundForCancel(); loaded(r); } },
        };
    }
}
}

using pickpreview::Rig;
using pickpreview::samplesFor;

class PreviewPhraseGateTests final : public juce::UnitTest
{
public:
    PreviewPhraseGateTests() : juce::UnitTest("Preview on a pick: the phrase's wait", "Audio") {}

    void runTest() override
    {
        using coolsynth::preview::PhrasePlayer;
        using coolsynth::preview::PickGate;
        juce::MidiBuffer midi;
        const auto block = [&midi](PhrasePlayer& player, const PickGate& gate)
        {
            midi.clear();
            return player.render(midi, 480, 48000.0, 120.0, gate); // 10 ms
        };
        const auto blocksToStart = [&](PhrasePlayer& player, const PickGate& gate, int most)
        {
            for (int i = 0; i < most; ++i)
            {
                (void) block(player, gate);
                if (! midi.isEmpty())
                    return i;
            }
            return -1;
        };
        PickGate ready;
        ready.sound = 7;
        ready.taken = true;
        ready.milliseconds = 1000;

        beginTest("It starts when the engine has the sound and its instrument is in memory, and says it plays from the ask on");
        {
            PhrasePlayer player;
            player.playAfterPick(0, 7, 1000);
            expect(player.pickPlaying() && player.playing());
            auto gate = ready;
            gate.sound = 6;
            expectEquals(blocksToStart(player, gate, 5), -1, "the sound before");
            gate.sound = 7;
            gate.taken = false;
            expectEquals(blocksToStart(player, gate, 5), -1, "not taken up");
            gate.taken = true;
            gate.loading = true;
            expectEquals(blocksToStart(player, gate, 300), -1, "its instrument is read in");
            expect(player.playing());
            expectEquals(blocksToStart(player, ready, 5), 0, "ready");
        }

        beginTest("An instrument that never comes: given up after 20 s; the player's own file not there: played after 2 s");
        {
            PhrasePlayer player;
            player.playAfterPick(0, 7, 1000);
            auto gate = ready;
            gate.loading = true;
            expectEquals(blocksToStart(player, gate, 2002), -1);
            expect(! player.playing(), "given up");
            expectEquals(blocksToStart(player, ready, 10), -1, "for good");

            player.playAfterPick(0, 7, 1000);
            gate = ready;
            gate.filesLoading = true;
            const int after = blocksToStart(player, gate, 300);
            expect(after >= 199 && after <= 201, juce::String(after));
        }

        beginTest("Given up for good: refused, a later sound, a request heard too late; a count that wraps is no later one");
        for (const int which : { 0, 1, 2, 3 })
        {
            PhrasePlayer player;
            player.playAfterPick(0, 7, 1000);
            auto gate = ready;
            if (which == 0)
                gate.refused = true;
            else if (which == 3)
                gate.arpHolds = true;
            else if (which == 1)
                gate.sound = 8;
            else
                gate.milliseconds = 4000;
            expect(! block(player, gate), "nothing sounded, nothing to release");
            expect(! player.playing());
            expectEquals(blocksToStart(player, ready, 10), -1);
        }
        {
            PhrasePlayer player;
            player.playAfterPick(0, 0, 1000);
            auto gate = ready;
            gate.sound = 0xffffffffu;
            expectEquals(blocksToStart(player, gate, 5), -1);
            gate.sound = 0;
            expectEquals(blocksToStart(player, gate, 5), 0);
        }

        beginTest("Asked for while a block is under way: neither its clock, read before, nor the arp of the sound before refuses it");
        {
            PhrasePlayer player;
            player.playAfterPick(0, 7, 1001);
            auto gate = ready;
            gate.sound = 6;
            gate.arpHolds = true;
            expectEquals(blocksToStart(player, gate, 3), -1);
            expect(player.playing(), "it waits");
            expectEquals(blocksToStart(player, ready, 3), 0);
        }

        beginTest("Giving way while it sounds: its releases alone, at the block's start; the audition's phrase gives way to nothing");
        {
            PhrasePlayer player;
            player.playAfterPick(2, 7, 1000); // the Pad's five held notes
            (void) block(player, ready);
            auto gate = ready;
            gate.refused = true;
            expect(block(player, gate));
            int releases = 0;
            for (const auto metadata : midi)
            {
                expect(metadata.getMessage().isNoteOff() && metadata.samplePosition == 0);
                ++releases;
            }
            expectEquals(releases, 5);
            expect(! player.playing());

            player.play(2);
            expect(! player.pickPlaying() && player.playing());
            gate.sound = 9;
            gate.loading = true;
            expectEquals(blocksToStart(player, gate, 5), 0);
            expect(! block(player, gate) && midi.isEmpty() && player.playing());
        }
    }
};

static PreviewPhraseGateTests previewPhraseGateTests;

class PreviewOnPickRouteTests final : public juce::UnitTest
{
public:
    PreviewOnPickRouteTests() : juce::UnitTest("Preview on a pick: every route", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth preview on pick tests");
        (void) folder.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(folder);
        beginTest("A saved sound to pick");
        {
            auto r = std::make_unique<Rig>(false, "Basic FM");
            r->synth->setSoundKind("Bass");
            expect(r->synth->saveMySound("Preview test", false) == SynthAudioProcessor::SaveResult::saved);
        }
        const auto mine = coolsynth::presets::MySounds::fileFor("Preview test");

        for (const auto& route : pickpreview::picks(mine))
        {
            beginTest(route.name + ": the phrase once, then silence; off, nothing");
            pick(route);
        }
        for (const auto& route : pickpreview::others())
        {
            beginTest(route.name + ": nothing plays, and a phrase that plays ends");
            other(route);
        }

        beginTest("A click on the sound loaded loads nothing and plays nothing");
        {
            auto r = std::make_unique<Rig>();
            r->pick("Basic Pulse");
            silent(*r, "the loaded row");
        }

        beginTest("The kind is the picked sound's, a saved sound's from its file, and in a layer too");
        {
            auto r = std::make_unique<Rig>();
            const auto loads = r->synth->soundLoads();
            const int id = coolsynth::ui::InterfaceModel::mySoundBase;
            (void) r->act("browser.open");
            (void) r->act("browser.tab", { { "tab", "mine" } });
            (void) r->page->subscribe(juce::var("browser")); // the page lists them
            (void) r->act("sound.loadInto", { { "layer", 1 } });
            (void) r->act("sound.load", { { "id", id } });
            expect(r->synth->soundLoads() != loads, "it loads");
            expectEquals(r->synth->previewedPick(), id);
            expect(r->synth->soundKind() != "Bass", "the whole sound's kind stays");
            r->play(0.6); // the Bass phrase strikes C2 again on each eighth; the Keys phrase holds its chord a half note
            auto twin = std::make_unique<Rig>(false);
            twin->synth->getInterfaceModel().refreshMySounds();
            twin->synth->getInterfaceModel().loadSoundInto(id, 1);
            twin->block();
            twin->synth->playPhrase("Bass");
            twin->play(0.6);
            const auto same = std::min(r->left.size(), twin->left.size());
            expect(std::equal(r->left.begin(), r->left.begin() + static_cast<std::ptrdiff_t>(same), twin->left.begin()), "the Bass phrase");
        }

        coolsynth::presets::MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }

private:
    void silent(Rig& r, const juce::String& what)
    {
        expect(! r.synth->phrasePlaying(), what + ": no phrase");
        r.play(0.4);
        const auto at = r.left.size();
        r.play(0.4);
        expect(! r.synth->phrasePlaying(), what);
        expectLessThan(r.peak(at), pickpreview::silentLevel, what + ": silence");
    }

    void pick(const pickpreview::Route& route)
    {
        auto r = std::make_unique<Rig>();
        auto off = std::make_unique<Rig>(false);
        for (auto* rig : { r.get(), off.get() })
        {
            route.prepare(*rig);
            const auto loads = rig->synth->soundLoads();
            route.load(*rig);
            expect(rig->synth->soundLoads() != loads, "it loads");
            rig->synth->loadSampledInstrumentsNow();
        }
        const auto at = off->left.size();
        expect(! off->synth->phrasePlaying(), "off: no phrase");
        expect(r->synth->previewedPick() >= 0, "asked for");

        // the same samples as the audition's phrase asked for by hand once the engine has the sound
        const int id = r->synth->previewedPick();
        const auto kind = id < coolsynth::ui::InterfaceModel::mySoundBase ? coolsynth::presets::getFactoryPreset(id).kind
                                                                          : r->synth->getInterfaceModel().kindOfSound(id);
        auto byHand = std::make_unique<Rig>(false);
        route.prepare(*byHand);
        route.load(*byHand);
        byHand->synth->loadSampledInstrumentsNow();
        byHand->block();
        byHand->synth->playPhrase(kind);
        r->block();
        const double lasted = r->untilOver();
        expectWithinAbsoluteError(lasted, 4.0, 0.05, "two bars at 120");
        expect(r->peak(at) > 1.0e-3f, "it sounds");
        while (byHand->left.size() < r->left.size())
            byHand->block();
        expect(std::equal(r->left.begin() + static_cast<std::ptrdiff_t>(at), r->left.end(), byHand->left.begin() + static_cast<std::ptrdiff_t>(at)),
               "the kind's phrase, once: " + kind);

        for (int i = 0; i < 40 && r->synth->voicesPlaying() > 0; ++i)
            r->play(0.5);
        expectEquals(r->synth->voicesPlaying(), 0, "no voice held");
        r->play(2.0);
        const auto end = r->left.size();
        r->play(0.5);
        expectLessThan(r->peak(end), pickpreview::silentLevel, "silence after it");

        off->play(1.0);
        expect(! off->synth->phrasePlaying());
        expectLessThan(off->peak(at + samplesFor(0.4)), pickpreview::silentLevel, "off: silence");
    }

    void other(const pickpreview::Route& route)
    {
        {
            auto r = std::make_unique<Rig>();
            route.prepare(*r);
            const auto loads = r->synth->soundLoads();
            route.load(*r);
            expect(r->synth->soundLoads() != loads, "it loads");
            r->block();
            silent(*r, route.name);
        }
        auto r = std::make_unique<Rig>();
        route.prepare(*r);
        r->pick("Basic Saw");
        r->play(0.3);
        expect(r->synth->phrasePlaying(), "Basic Saw's phrase");
        const auto loads = r->synth->soundLoads();
        route.load(*r);
        if (r->synth->soundLoads() == loads)
            return; // the pick cleared what Redo would bring
        r->block();
        r->block();
        silent(*r, route.name + " under a phrase");
    }
};

static PreviewOnPickRouteTests previewOnPickRouteTests;

class PreviewOnPickEndTests final : public juce::UnitTest
{
public:
    PreviewOnPickEndTests() : juce::UnitTest("Preview on a pick: what comes before it", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        endings();
        keys();
        arp();
        stepping();
        instruments();
        host();
        page();
    }

private:
    void silent(Rig& r, const juce::String& what)
    {
        r.block();
        expect(! r.synth->phrasePlaying(), what + ": over");
        r.play(0.5);
        const auto at = r.left.size();
        r.play(0.5);
        expectEquals(r.synth->voicesPlaying(), 0, what + ": no voice held");
        expectLessThan(r.peak(at), pickpreview::silentLevel, what + ": silence");
    }

    void endings()
    {
        struct Case
        {
            juce::String name;
            std::function<void(Rig&)> act;
        };
        const std::vector<Case> cases {
            { "Stop", [](Rig& r) { r.synth->requestPanic(); } },
            { "a host's bypass", [](Rig& r) { for (int i = 0; i < 20; ++i) r.block(true); } },
            { "prepareToPlay", [](Rig& r) { r.synth->releaseResources(); r.synth->prepareToPlay(pickpreview::rate, r.blockSize); } },
            { "the host's reset", [](Rig& r) { r.synth->reset(); } },
            { "the page closed", [](Rig& r) { r.page.reset(); } },
            { "the browser closed", [](Rig& r) { (void) r.act("browser.close"); } },
            { "Preview switched off", [](Rig& r) { (void) r.act("browser.preview", { { "on", false } }); } },
            { "the row's stop button", [](Rig& r) { (void) r.act("sound.audition", { { "id", pickpreview::presetNamed("Basic Wavetable") } }); } },
            { "Arp and Hold switched on", [](Rig& r) { r.set("arpEnabled", 1.0f); r.set("arpLatch", 1.0f); } },
        };
        for (const auto& c : cases)
            for (const double after : { 0.0, 0.3 })
            {
                beginTest(c.name + (after > 0.0 ? " ends a phrase that sounds" : " ends one still waiting"));
                auto r = std::make_unique<Rig>();
                (void) r->act("browser.open");
                r->pick("Basic Wavetable"); // the Pad's phrase: held notes
                r->play(after);
                expect(r->synth->phrasePlaying());
                if (after > 0.0)
                    expect(r->synth->voicesPlaying() > 0, "it sounds");
                c.act(*r);
                silent(*r, c.name);
            }

        beginTest("Hold switched on under the phrase of a sound whose arp plays: the arp holds none of its notes");
        {
            auto r = std::make_unique<Rig>();
            r->pick("Basic Arp");
            r->play(0.6);
            expect(r->synth->phrasePlaying() && r->synth->voicesPlaying() > 0);
            r->set("arpLatch", 1.0f);
            silent(*r, "Hold");
            expectEquals(r->synth->getPartForTesting().arpLatchedNoteCountForTesting(), 0);
        }
    }

    void keys()
    {
        beginTest("A key held at the pick: no phrase, also after it is let go");
        {
            auto r = std::make_unique<Rig>();
            r->key(60, true);
            r->play(0.1);
            r->pick("Basic Wavetable");
            r->play(0.1);
            expect(! r->synth->phrasePlaying());
            r->key(60, false);
            silent(*r, "a held key");
        }

        beginTest("A key played under the phrase: the phrase stops, the key plays, the phrase's own note too");
        for (const int note : { 48, 61 }) // C3 is the Pad phrase's
        {
            auto r = std::make_unique<Rig>();
            r->pick("Basic Wavetable");
            r->play(0.5);
            r->key(note, true);
            r->block();
            expect(! r->synth->phrasePlaying());
            r->play(4.0);
            expectEquals(r->synth->getPartForTesting().activeVoiceCountForTesting(), 1, "the player's note alone");
            const auto at = r->left.size();
            r->play(0.2);
            expect(r->peak(at) > 1.0e-3f, "it sounds on");
            r->key(note, false);
            r->play(1.5);
            silent(*r, "the key let go");
        }

        beginTest("A tap within one block ends it; a clicked key and a sustain pedal do too, and the pedal holds no note of it");
        {
            auto r = std::make_unique<Rig>();
            r->pick("Basic Wavetable");
            r->play(0.3);
            r->midi.addEvent(juce::MidiMessage::noteOn(1, 72, static_cast<juce::uint8>(90)), 10);
            r->midi.addEvent(juce::MidiMessage::noteOff(1, 72), 60);
            r->block();
            expect(! r->synth->phrasePlaying(), "a tap");

            r->pick("Basic Pulse");
            r->play(0.3);
            expect(r->synth->phrasePlaying());
            r->synth->getKeyboardState().noteOn(1, 60, 0.8f);
            r->block();
            expect(! r->synth->phrasePlaying(), "a clicked key");
            r->synth->getKeyboardState().noteOff(1, 60, 0.0f);
            r->play(0.1);

            r->pick("Basic Wavetable");
            r->play(0.3);
            expect(r->synth->phrasePlaying());
            r->midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
            r->play(1.5);
            silent(*r, "the pedal down");
            r->pick("Basic Pulse");
            r->block();
            silent(*r, "a pick under the pedal");
            r->midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
            r->pick("Basic Wavetable");
            r->play(0.3);
            expect(r->synth->phrasePlaying(), "the pedal up again");
        }
    }

    void arp()
    {
        for (const bool line : { true, false })
        {
            beginTest(line ? "A latched line that crosses is the preview: no phrase" : "Arp and Hold on with no key held: no phrase, nothing latched");
            auto r = std::make_unique<Rig>();
            r->set("arpEnabled", 1.0f);
            r->set("arpLatch", 1.0f);
            r->synth->setLocked("arpEnabled", true);
            r->synth->setLocked("arpLatch", true);
            r->play(0.05);
            if (line)
            {
                r->key(48, true);
                r->key(55, true);
                r->play(0.1);
                r->key(48, false);
                r->key(55, false);
                r->play(0.4);
            }
            for (const auto* sound : { "Basic Wavetable", "Basic FM" })
            {
                r->pick(sound);
                r->play(0.5);
                expect(! r->synth->phrasePlaying(), sound);
                expect(r->synth->arpLineGoesOn() == std::optional<bool>(line), sound);
                expectEquals(r->synth->getPartForTesting().arpLatchedNoteCountForTesting(), line ? 2 : 0, sound);
            }
            if (! line)
                silent(*r, "nothing latched");
        }

        beginTest("A sound with an arp and no Hold plays its phrase through the arp and ends");
        {
            auto r = std::make_unique<Rig>();
            r->pick("Basic Arp");
            r->play(0.5);
            expect(r->synth->phrasePlaying());
            expect(r->peak(samplesFor(0.1)) > 1.0e-3f);
            (void) r->untilOver();
            r->play(3.0);
            silent(*r, "Basic Arp");
        }
    }

    void stepping()
    {
        beginTest("Fast stepping: only the last sound's phrase plays, as if it alone were picked, and no voice is held");
        for (const int blocksBetween : { 0, 1, 3, 40 })
        {
            auto r = std::make_unique<Rig>();
            for (const auto* sound : { "Basic FM", "Basic Wavetable", "Basic Arp", "Basic Sine", "Basic Saw", "Basic Wavetable" })
            {
                r->pick(sound);
                for (int i = 0; i < blocksBetween; ++i)
                    r->block();
            }
            const auto what = juce::String(blocksBetween) + " blocks between";
            expectEquals(r->synth->previewedPick(), pickpreview::presetNamed("Basic Wavetable"), what);
            r->play(0.5);
            expectEquals(r->synth->getPartForTesting().activeVoiceCountForTesting(), 5, what + ": the Pad phrase's chord alone");
            expectWithinAbsoluteError(r->untilOver(), 3.5, 0.6, what);
            r->play(1.5);
            silent(*r, what);
        }

        beginTest("The click detector's rule across picks under a phrase");
        const juce::StringArray sounds { "Basic Pulse", "Basic FM", "Basic Wavetable", "Basic Arp", "Basic Layers", "Basic Sample", "Basic String", "Basic Grain", "Basic Pulse" };
        for (const int size : { 64, 512 })
        {
            auto r = std::make_unique<Rig>(true, "Basic Saw", size);
            r->pick(sounds[0]);
            r->play(0.5);
            for (int i = 1; i < sounds.size(); ++i)
            {
                // the new sound's phrase from silence: its own roughness, the first note's included
                auto alone = std::make_unique<Rig>(false, sounds[i], size);
                alone->synth->playPhrase(coolsynth::presets::getFactoryPreset(pickpreview::presetNamed(sounds[i])).kind);
                const auto start = alone->left.size();
                alone->play(0.7);

                r->play(0.037 * i); // another place in the phrase each time
                const auto at = r->left.size();
                r->pick(sounds[i]);
                r->synth->loadSampledInstrumentsNow();
                r->play(0.7);
                const float during = r->roughness(at, at + samplesFor(0.05));
                const float own = std::max({ r->roughness(at - samplesFor(0.4), at), alone->roughness(start), 1.0e-4f });
                const auto what = sounds[i - 1] + " to " + sounds[i] + ", a block of " + juce::String(size);
                logMessage("  " + what + ": the change " + juce::String(during, 5) + ", the sounds' own " + juce::String(own, 5));
                expect(during <= 1.0e-3f || during <= 1.5f * own, what + " clicks");
                expect(r->synth->phrasePlaying(), what);
            }
        }
    }

    void instruments()
    {
        auto& library = coolsynth::synth::v3::SampleLibrary::instance();
        const auto root = library.root();

        beginTest("An instrument read in after the pick: the phrase waits and plays whole");
        {
            library.setRoot(root); // nothing in memory
            auto r = std::make_unique<Rig>();
            r->pick("Basic Sample");
            int loading = 0, blocks = 0;
            std::size_t start = 0;
            for (; blocks < 6000 && start == 0; ++blocks)
            {
                r->block();
                juce::Thread::sleep(1);
                if (r->synth->isLoadingInstrument())
                {
                    ++loading;
                    expect(r->synth->phrasePlaying(), "it waits");
                    expectEquals(r->synth->voicesPlaying(), 0);
                }
                else if (r->synth->voicesPlaying() > 0)
                    start = r->left.size();
            }
            logMessage("  read in over " + juce::String(loading) + " blocks");
            expect(start > 0, "it plays");
            expectWithinAbsoluteError(r->untilOver(), 4.0, 0.05, "whole");
        }

        beginTest("An instrument that is not installed does not hold it up");
        {
            const auto nowhere = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no library here");
            library.setRoot(nowhere);
            {
                auto r = std::make_unique<Rig>();
                r->pick("Basic Sample");
                r->block();
                for (int i = 0; i < 2000 && r->synth->isLoadingInstrument(); ++i) // the loader looks for it, in its own time
                {
                    r->block();
                    juce::Thread::sleep(1);
                }
                expect(! r->synth->isLoadingInstrument(), "known to be missing");
                expectWithinAbsoluteError(r->untilOver(), 4.0, 0.1);
                expect(! r->synth->phrasePlaying());
            }
            library.setRoot(root);
        }
    }

    void host()
    {
        beginTest("A host that plays: the phrase plays at its tempo, as the audition's does; its notes for the synth end it");
        {
            auto r = std::make_unique<Rig>();
            r->synth->setPlayHead(&r->head); // 240 BPM
            r->play(0.1);
            r->pick("Basic Wavetable");
            expectWithinAbsoluteError(r->untilOver(), 2.0, 0.05);
            r->pick("Basic Pulse");
            r->play(0.2);
            r->key(60, true);
            r->block();
            expect(! r->synth->phrasePlaying());
        }

        beginTest("A bounce plays none");
        {
            auto r = std::make_unique<Rig>();
            r->synth->setNonRealtime(true);
            r->pick("Basic Wavetable");
            r->block();
            silent(*r, "a bounce");
        }
    }

    void page()
    {
        beginTest("The page's switch: off at first, on and off, a wrong value refused; the picked row shows its phrase");
        {
            auto r = std::make_unique<Rig>(false);
            juce::var b;
            const auto read = [&] { b = r->page->subscribe(juce::var("browser"))["browser"]; };
            (void) r->act("browser.open");
            read();
            expect(b["preview"].isBool() && ! static_cast<bool>(b["preview"]), "off by default");
            expect(! static_cast<bool>(r->act("browser.preview", { { "on", 1 } })["ok"]));
            expect(static_cast<bool>(r->act("browser.preview", { { "on", true } })["ok"]));
            read();
            expect(static_cast<bool>(b["preview"]));
            const int saw = pickpreview::presetNamed("Basic Saw"), fm = pickpreview::presetNamed("Basic FM");
            (void) r->act("sound.audition", { { "id", saw } });
            r->play(0.1);
            r->pick("Basic FM");
            read();
            expectEquals(static_cast<int>(b["playing"]), fm, "the row picked, not the one auditioned before");
            r->play(0.1);
            (void) r->act("sound.next"); // ‹ › under the open browser
            read();
            expectEquals(static_cast<int>(b["playing"]), r->synth->previewedPick());
            expect(static_cast<int>(b["playing"]) != fm);
            (void) r->act("browser.preview", { { "on", false } });
            read();
            expectEquals(static_cast<int>(b["playing"]), -1);
        }

        beginTest("Switched off, the phrase of a row's play button goes on");
        {
            auto r = std::make_unique<Rig>();
            (void) r->act("browser.open");
            (void) r->act("sound.audition", { { "id", pickpreview::presetNamed("Basic FM") } });
            r->play(0.2);
            (void) r->act("browser.preview", { { "on", false } });
            r->play(0.2);
            expect(r->synth->phrasePlaying());
            expectEquals(r->synth->previewedPick(), -1);
        }
    }
};

static PreviewOnPickEndTests previewOnPickEndTests;

class PreviewOnPickRealTimeTests final : public juce::UnitTest
{
public:
    PreviewOnPickRealTimeTests() : juce::UnitTest("Preview on a pick: real time", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("No allocation and no blocking call on the audio thread; the same run twice is the same");
        std::vector<float> runs[2];
        for (auto& run : runs)
        {
            auto r = std::make_unique<Rig>(true, "Basic Pulse", 128);
            coolsynth::diag::resetAudioAllocations();
            for (int i = 0; i < 10; ++i)
            {
                (void) r->act(i % 4 == 3 ? "sound.previous" : "sound.next");
                r->play(i % 3 == 0 ? 0.003 : 0.3);
                if (i % 5 == 4)
                {
                    r->key(52, true);
                    r->play(0.05);
                    r->key(52, false);
                    r->play(0.05);
                }
            }
            r->play(4.5);
            expectEquals(coolsynth::diag::audioAllocations.count.load(), 0, "allocations");
            expectEquals(coolsynth::diag::audioBlockingCalls.count.load(), 0, "blocking calls");
            run = r->left;
        }
        expect(runs[0] == runs[1], "bit for bit");
    }
};

static PreviewOnPickRealTimeTests previewOnPickRealTimeTests;

/** ▶ with Arp and Hold on and locked (D719): the arp plays the phrase and keeps none of it. */
class AuditionUnderHoldTests final : public juce::UnitTest
{
public:
    AuditionUnderHoldTests() : juce::UnitTest("The browser's audition under Arp and Hold", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        ownRow();
        sameAsWithoutHold();
        keyUnderIt();
        otherRow();
        switchedUnderIt();
        aSamplesNote();
    }

private:
    static int latched(Rig& r) { return r.synth->getPartForTesting().arpLatchedNoteCountForTesting(); }
    static std::vector<int> notes(Rig& r)
    {
        const auto view = r.synth->getPartForTesting().arpViewForTesting();
        return { view.notes.begin(), view.notes.begin() + view.noteCount };
    }
    static void hold(Rig& r, bool line)
    {
        for (const auto* id : { "arpEnabled", "arpLatch" })
        {
            r.set(id, 1.0f);
            r.synth->setLocked(id, true);
        }
        r.play(0.05);
        if (! line)
            return;
        for (const bool down : { true, false })
        {
            r.key(48, down);
            r.key(55, down);
            r.play(0.2);
        }
    }
    static void audition(Rig& r, const juce::String& sound) { (void) r.act("sound.audition", { { "id", pickpreview::presetNamed(sound) } }); }

    void silent(Rig& r, const juce::String& what)
    {
        for (int i = 0; i < 20 && r.synth->voicesPlaying() > 0; ++i)
            r.play(0.25);
        const auto at = r.left.size();
        r.play(1.0);
        expectEquals(latched(r), 0, what + ": nothing latched");
        expectEquals(r.synth->voicesPlaying(), 0, what + ": no voice");
        expectLessThan(r.peak(at), pickpreview::silentLevel, what + ": silence");
    }

    void ownRow()
    {
        const std::vector<std::pair<juce::String, std::function<void(Rig&)>>> ends {
            { "the phrase over", [](Rig& r) { (void) r.untilOver(); } },
            { "the browser closed", [](Rig& r) { (void) r.act("browser.close"); } },
            { "a second press", [](Rig& r) { audition(r, "Basic Pulse"); } },
        };
        for (const auto& [way, end] : ends)
            for (const bool line : { false, true })
            {
                beginTest("On the loaded sound's own row, " + way + (line ? ": the player's line kept, and it goes on" : ": nothing is left of it"));
                auto r = std::make_unique<Rig>(false);
                hold(*r, line);
                (void) r->act("browser.open");
                const auto loads = r->synth->soundLoads();
                audition(*r, "Basic Pulse");
                const auto at = r->left.size();
                r->play(0.7);
                expect(r->synth->phrasePlaying() && r->synth->soundLoads() == loads, "it plays on the sound loaded");
                expect(r->peak(at) > 1.0e-3f, "it is heard");
                expectEquals(latched(*r), line ? 2 : 0, "during it");
                if (line)
                    expect(notes(*r) != std::vector<int> { 48, 55 }, "the phrase plays, the line waits");
                end(*r);
                r->play(0.1);
                expect(! r->synth->phrasePlaying());
                if (! line)
                {
                    silent(*r, way);
                    continue;
                }
                expect(notes(*r) == std::vector<int> { 48, 55 }, "the line's own two keys");
                const auto after = r->left.size();
                r->play(1.0);
                expect(r->peak(after) > 1.0e-3f, "the line plays");
                r->set("arpLatch", 0.0f);
                silent(*r, "Hold off");
            }
    }

    void sameAsWithoutHold()
    {
        beginTest("With Hold on it plays bit for bit as with Hold off");
        auto on = std::make_unique<Rig>(false), off = std::make_unique<Rig>(false);
        for (auto* r : { on.get(), off.get() })
        {
            r->set("arpEnabled", 1.0f);
            r->set("arpLatch", r == on.get() ? 1.0f : 0.0f);
            r->play(0.05);
            audition(*r, "Basic Pulse");
            (void) r->untilOver();
            r->play(1.0);
        }
        expect(on->left == off->left);
    }

    void keyUnderIt()
    {
        beginTest("A key pressed under it: a line of that key alone, during it and after");
        auto r = std::make_unique<Rig>(false);
        hold(*r, true);
        audition(*r, "Basic Pulse");
        r->play(0.5);
        r->key(41, true);
        r->play(0.1);
        r->key(41, false);
        r->play(0.5);
        expect(r->synth->phrasePlaying());
        expect(latched(*r) == 1 && notes(*r) == std::vector<int> { 41 });
        (void) r->untilOver();
        r->play(0.3);
        expect(latched(*r) == 1 && notes(*r) == std::vector<int> { 41 });
    }

    void otherRow()
    {
        beginTest("On another row: that sound's phrase, nothing latched, and nothing left when it ends or the browser closes");
        for (const bool close : { true, false })
        {
            auto r = std::make_unique<Rig>(false);
            hold(*r, true);
            (void) r->act("browser.open");
            audition(*r, "Basic FM");
            const auto at = r->left.size();
            r->play(0.7);
            expect(r->synth->phrasePlaying() && r->peak(at) > 1.0e-3f, "it plays");
            expectEquals(latched(*r), 0);
            if (close)
                (void) r->act("browser.close");
            else
                (void) r->untilOver();
            silent(*r, close ? "closed" : "over");
        }
    }

    void switchedUnderIt()
    {
        beginTest("Arp and Hold switched on under it, together or one after the other: the arp keeps none of it");
        for (const double between : { 0.0, 0.3 })
        {
            auto r = std::make_unique<Rig>(false);
            audition(*r, "Basic Pulse");
            r->play(0.4);
            r->set("arpEnabled", 1.0f);
            r->play(between);
            r->set("arpLatch", 1.0f);
            r->play(0.4);
            expect(r->synth->phrasePlaying(), "it goes on");
            expectEquals(latched(*r), 0);
            (void) r->untilOver();
            silent(*r, "over");
        }
    }

    void aSamplesNote()
    {
        beginTest("The Samples tab's one note is not kept either");
        auto r = std::make_unique<Rig>(false);
        hold(*r, false);
        r->synth->playSampleNote();
        r->play(0.5);
        expect(r->synth->voicesPlaying() > 0, "it plays");
        expectEquals(latched(*r), 0);
        r->play(0.7);
        silent(*r, "over");
    }
};

static AuditionUnderHoldTests auditionUnderHoldTests;
