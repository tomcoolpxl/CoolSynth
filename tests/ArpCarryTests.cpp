// With Arp and Hold locked through sound changes, a latched arp's keys go on in the next sound the player picks (‹ ›, a
// row of the sound browser) and over the layers swapped, and in nothing else: every other load, and every pick without
// both locks, ends the sound before as LoadWithoutPanicTests asks. Played through the whole processor; the engine's own cases are in
// V3ArpCarryTests.cpp.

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
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "screen/LinkBridge.h"

namespace
{
namespace arpcarry
{
    constexpr double rate = 48000.0;
    constexpr float silentLevel = 1.0e-4f; // -80 dBFS, as LoadWithoutPanicTests

    std::size_t samplesFor(double seconds) { return static_cast<std::size_t>(std::lround(seconds * rate)); }

    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    struct Head final : juce::AudioPlayHead
    {
        bool playing = true;
        double ppq = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo position;
            position.setBpm(120.0);
            position.setIsPlaying(playing);
            position.setPpqPosition(ppq);
            return position;
        }
    };

    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        Head head;
        int blockSize;
        juce::AudioBuffer<float> buffer;
        juce::MidiBuffer midi;
        std::vector<float> left;
        long long clockAt = -1; // samples to the next MIDI clock pulse at 120 BPM, -1 for no clock

        explicit Rig(int block = 256) : blockSize(block), buffer(2, block)
        {
            synth->ignoreLoadForTesting(true);
            synth->setPlayConfigDetails(0, 2, rate, block);
            synth->prepareToPlay(rate, block);
        }

        void block(bool bypassed = false)
        {
            if (clockAt >= 0)
            {
                for (; clockAt < blockSize; clockAt += 1000)
                    midi.addEvent(juce::MidiMessage::midiClock(), static_cast<int>(clockAt));
                clockAt -= blockSize;
            }
            buffer.clear();
            if (bypassed)
                synth->processBlockBypassed(buffer, midi);
            else
                synth->processBlock(buffer, midi);
            midi.clear();
            head.ppq += blockSize / rate * 2.0;
            left.insert(left.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
        }
        void play(double seconds)
        {
            for (const auto end = left.size() + samplesFor(seconds); left.size() < end;)
                block();
        }
        void keys(std::initializer_list<int> notes, bool down)
        {
            for (const int note : notes)
                midi.addEvent(down ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, note), 0);
        }
        void set(const juce::String& id, float plain)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(plain));
        }
        [[nodiscard]] float value(const juce::String& id) { return synth->getValueTreeState().getRawParameterValue(id)->load(); }

        /** `sound` with the arp and Hold on, the locks asked for, and a line of two keys latched and playing. */
        void latch(const juce::String& sound = "Basic Pulse", bool lockArp = true, bool lockHold = true)
        {
            synth->loadSound(presetNamed(sound));
            synth->loadSampledInstrumentsNow();
            line(lockArp, lockHold);
        }
        void line(bool lockArp = true, bool lockHold = true)
        {
            set("arpEnabled", 1.0f);
            set("arpLatch", 1.0f);
            synth->setLocked("arpEnabled", lockArp);
            synth->setLocked("arpLatch", lockHold);
            play(0.05);
            keys({ 48, 55 }, true);
            play(0.1);
            keys({ 48, 55 }, false);
            play(0.4);
        }

        [[nodiscard]] int latched() { return synth->getPartForTesting().arpLatchedNoteCountForTesting(); }
        [[nodiscard]] std::vector<float> values() const
        {
            std::vector<float> all;
            for (const auto* p : synth->getParameters())
                all.push_back(p->getValue());
            return all;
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
        std::function<bool(Rig&)> load;
        std::function<void(Rig&)> prepare = [](Rig&) {}; // before the line is latched
        std::function<void(Rig&)> then = {};             // after it; the line is latched again
    };

    void sendProgramChange(Rig& r, int program)
    {
        r.synth->actAsAppForTesting(true);
        r.synth->hearProgramChange(program);
        (void) r.synth->followProgramChange();
        r.synth->actAsAppForTesting(false);
    }
    void loadPresetByMcp(Rig& r, int program)
    {
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*r.synth, nullptr, nullptr), nullptr);
        (void) server.handleMessage(juce::JSON::parse(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"load_preset","arguments":{"index":)"
                                                      + juce::String(program) + "}}}"));
    }

    /** The player's picks. `mine`: a saved sound without an arp. */
    std::vector<Route> picks(const juce::File& mine)
    {
        namespace catalog = coolsynth::ui::catalog;
        const int fm = presetNamed("Basic FM");
        const auto changed = [](Rig& r, const std::function<void()>& load)
        {
            const auto before = r.synth->soundLoads();
            load();
            return r.synth->soundLoads() != before;
        };
        const auto act = [changed](Rig& r, const char* name, std::initializer_list<std::pair<const char*, juce::var>> properties)
        {
            auto* o = new juce::DynamicObject();
            for (const auto& [key, value] : properties)
                o->setProperty(key, value);
            const juce::var arguments(o);
            return changed(r, [&]
            {
                coolsynth::screen::LinkBridge bridge(*r.synth, [](const char*, const juce::var&) {});
                (void) bridge.act(name, arguments);
            });
        };
        return {
            { "the next arrow", [=](Rig& r) { return act(r, "sound.next", {}); } },
            { "the previous arrow", [=](Rig& r) { return act(r, "sound.previous", {}); } },
            { "a click on a browser row", [=](Rig& r) { return act(r, "sound.load", { { "id", fm } }); } },
            { "an arrow key in the browser", [=](Rig& r) { return act(r, "browser.step", { { "step", 1 } }); } },
            { "typing to jump in the browser", [=](Rig& r) { return act(r, "browser.type", { { "key", "w" } }); } },
            { "a saved sound's row", [=](Rig& r) { return changed(r, [&]
                {
                    catalog::Browsing browsing(*r.synth);
                    (void) browsing.readMine();
                    for (const auto& s : browsing.mine())
                        if (s.file == mine)
                            (void) browsing.load(s.id);
                }); } },
            { "Load into layer A from a row's menu", [=](Rig& r) { return changed(r, [&]
                {
                    catalog::Browsing browsing(*r.synth);
                    const auto menu = catalog::rowMenu(r.synth->getInterfaceModel(), fm, "Basic FM");
                    for (const auto& item : menu.columns.front().items)
                        if (item.text == "Load into layer A")
                            (void) catalog::doRowPick(browsing, r.synth->getInterfaceModel(), fm, item.id);
                }); } },
        };
    }

    /** Every other way a sound comes in. */
    std::vector<Route> others()
    {
        namespace catalog = coolsynth::ui::catalog;
        const int fm = presetNamed("Basic FM");
        return {
            { "a load by the program itself", [=](Rig& r) { r.synth->loadSound(fm); return true; } },
            { "the host's program", [=](Rig& r) { r.synth->setCurrentProgram(fm); return true; } },
            { "the host's state", [=](Rig& r)
                {
                    auto other = std::make_unique<Rig>();
                    other->synth->setCurrentProgram(fm);
                    other->set("arpEnabled", 1.0f);
                    other->set("arpLatch", 1.0f);
                    juce::MemoryBlock state;
                    other->synth->getStateInformation(state);
                    r.synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                    return true;
                } },
            { "the MCP server's load_preset", [=](Rig& r)
                {
                    loadPresetByMcp(r, fm);
                    return r.synth->getCurrentProgram() == fm;
                } },
            { "a program change at the app's input", [=](Rig& r) { sendProgramChange(r, fm); return r.synth->getCurrentProgram() == fm; } },
            { "Revert", [](Rig& r) { r.set("pA.g1.level", 0.3f); r.play(0.1); return r.synth->revertToLoaded(); } },
            { "Undo", [](Rig& r) { return r.synth->undo(); }, [=](Rig& r) { r.synth->loadSound(fm); r.synth->loadSound(presetNamed("Basic Pulse")); } },
            { "Redo", [](Rig& r) { return r.synth->redo(); }, [](Rig&) {},
              [=](Rig& r) { r.synth->loadSound(fm); r.play(0.05); (void) r.synth->undo(); } },
            { "the controllers' list of sounds", [](Rig& r)
                {
                    auto& model = r.synth->getInterfaceModel();
                    model.openHomeFor(0);
                    const auto before = r.synth->soundLoads();
                    model.cursorBrowser(1);
                    return r.synth->soundLoads() != before;
                } },
            { "a press in the controllers' list of sounds", [](Rig& r)
                {
                    auto& model = r.synth->getInterfaceModel();
                    model.openHomeFor(0);
                    const auto before = r.synth->soundLoads();
                    model.clickBrowserRow(model.browserList().used > 1 ? 1 : 2);
                    return r.synth->soundLoads() != before;
                } },
            { "Init", [](Rig& r) { r.synth->loadInit(); return true; } },
            { "the browser's Cancel", [](Rig& r) { return r.synth->putBackKeptSound(); },
              [=](Rig& r) { r.synth->loadSound(fm); r.synth->keepSoundForCancel(); } },
            { "a browser audition, kept by a click on its row", [=](Rig& r)
                {
                    catalog::Browsing browsing(*r.synth);
                    const auto* s = browsing.soundById(fm);
                    if (s == nullptr)
                        return false;
                    browsing.hooks.preview = [&r](int id, const juce::String&) { r.synth->keepSoundForPreview(); r.synth->getInterfaceModel().loadSoundTargeted(id); };
                    browsing.hooks.endPreview = [&r] { (void) r.synth->endPreview(); };
                    browsing.audition(*s, -1);
                    r.play(0.1);
                    return browsing.load(fm);
                } },
        };
    }
}
}

using arpcarry::Rig;

class ArpCarryRouteTests final : public juce::UnitTest
{
public:
    ArpCarryRouteTests() : juce::UnitTest("Arp over a sound change: every route", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth arp carry tests");
        (void) folder.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(folder);
        {
            Rig r;
            r.synth->loadSound(arpcarry::presetNamed("Basic FM"));
            (void) r.synth->saveMySound("Carry test", false);
        }
        {
            Rig r; // the sound latch() makes, under another name
            r.latch();
            (void) r.synth->saveMySound("Carry twin", false);
        }
        const auto mine = coolsynth::presets::MySounds::fileFor("Carry test");
        const auto twin = coolsynth::presets::MySounds::fileFor("Carry twin");
        beginTest("A saved sound to pick");
        expect(mine.existsAsFile());

        for (const auto& route : arpcarry::picks(mine))
        {
            beginTest(route.name + ": with Arp and Hold locked the line goes on");
            pick(route);
            beginTest(route.name + ": without both locks everything stops");
            for (const auto& [arp, hold] : { std::pair { false, false }, std::pair { true, false }, std::pair { false, true } })
                ends(route, arp, hold);
        }
        for (const auto& route : arpcarry::others())
        {
            beginTest(route.name + ": everything stops, locks or not");
            ends(route, true, true);
        }

        nothingChanged(twin);
        sameSoundPicked();

        beginTest("A whole saved sound takes the locked values before it is marked: it is not edited");
        {
            auto r = std::make_unique<Rig>();
            r->latch();
            expect(r->synth->loadMySound(mine));
            expectEquals(r->value("arpEnabled"), 1.0f);
            expectEquals(r->value("arpLatch"), 1.0f);
            expect(! r->synth->isPatchDirty(), "not edited");
        }

        coolsynth::presets::MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }

private:
    void pick(const arpcarry::Route& route)
    {
        auto r = std::make_unique<Rig>();
        r->latch();
        expect(r->peak(r->left.size() - arpcarry::samplesFor(0.3)) > 1.0e-3f, "the arp plays before");
        const auto before = r->synth->getPatchName();
        expect(route.load(*r), "it loads");
        r->synth->loadSampledInstrumentsNow();
        expect(! r->synth->arpLineGoesOn().has_value(), "not known before the audio has the sound");
        r->block();
        expect(r->synth->arpLineGoesOn() == std::optional<bool>(true), "the processor says a line crossed");
        r->play(1.0);
        const auto at = r->left.size();
        r->play(0.6);
        expectEquals(r->latched(), 2, "from " + before + " to " + r->synth->getPatchName());
        expect(r->peak(at) > 1.0e-4f, "it plays: " + juce::String(r->peak(at), 6));
        r->synth->requestPanic();
        r->play(0.3);
        const auto stopped = r->left.size();
        r->play(0.5);
        expectLessThan(r->peak(stopped), arpcarry::silentLevel, "Stop ends it");
        expect(r->synth->arpLineGoesOn() == std::optional<bool>(false));
    }

    /** Loads that leave every setting as it is: the same sound again, or one with the same settings under another name. */
    void nothingChanged(const juce::File& twin)
    {
        namespace catalog = coolsynth::ui::catalog;
        const int pulse = arpcarry::presetNamed("Basic Pulse");
        // Once before the line is played too: the first rounds the settings to the state's figures, the next changes none.
        const auto sameState = [](Rig& r)
        {
            juce::MemoryBlock state;
            r.synth->getStateInformation(state);
            r.synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        };
        const std::vector<arpcarry::Route> routes {
            { "Revert", [](Rig& r) { return r.synth->revertToLoaded(); } },
            { "a load by the program itself", [=](Rig& r) { r.synth->loadSound(pulse); return true; } },
            { "a load into its layer", [=](Rig& r) { r.synth->loadSoundIntoLayer(pulse, 0); return true; } },
            { "the MCP server's load_preset", [=](Rig& r) { arpcarry::loadPresetByMcp(r, pulse); return true; } },
            { "a program change at the app's input", [=](Rig& r) { arpcarry::sendProgramChange(r, pulse); return true; } },
            { "the host's state", [=](Rig& r) { sameState(r); return true; }, [](Rig&) {}, sameState },
            { "the saved sound playing", [=](Rig& r) { return r.synth->loadMySound(twin); }, [](Rig&) {},
              [=](Rig& r) { (void) r.synth->loadMySound(twin); } },
            { "Undo", [](Rig& r) { return r.synth->undo(); }, [=](Rig& r) { (void) r.synth->loadMySound(twin); } },
            { "Redo", [](Rig& r) { return r.synth->redo(); }, [](Rig&) {},
              [=](Rig& r) { (void) r.synth->loadMySound(twin); r.play(0.05); (void) r.synth->undo(); } },
            { "the browser's Cancel", [](Rig& r) { return r.synth->putBackKeptSound(); },
              [=](Rig& r) { (void) r.synth->loadMySound(twin); r.synth->keepSoundForCancel(); } },
            { "an audition's end", [=](Rig& r)
                {
                    r.synth->keepSoundForPreview();
                    return r.synth->endPreview();
                }, [](Rig&) {}, sameState },
        };
        for (const auto& route : routes)
        {
            beginTest(route.name + " that changes nothing: everything stops, a latched arp and one with its keys down");
            for (const bool latched : { true, false })
            {
                const auto what = route.name + (latched ? ", latched" : ", keys down");
                auto r = std::make_unique<Rig>();
                route.prepare(*r);
                r->latch();
                if (route.then)
                {
                    route.then(*r);
                    r->line();
                }
                if (! latched)
                {
                    r->synth->requestPanic();
                    r->play(0.1);
                    r->keys({ 60, 64 }, true);
                    r->play(0.2);
                }
                const auto before = r->values();
                expect(route.load(*r), what + ": it loads");
                expect(r->values() == before, what + ": no setting changed");
                r->block();
                expect(r->synth->arpLineGoesOn() == std::optional<bool>(false), what + ": none crossed");
                r->play(0.3);
                const auto at = r->left.size();
                r->play(0.4);
                expectEquals(r->latched(), 0, what);
                expectLessThan(r->peak(at), arpcarry::silentLevel, what + ": silence");
            }
        }

        beginTest("Init loaded again: the key held ends");
        {
            auto r = std::make_unique<Rig>();
            r->synth->loadInit();
            r->play(0.05);
            r->keys({ 60 }, true);
            r->play(0.2);
            expect(r->peak(r->left.size() - 4800) > 1.0e-3f, "it sounds");
            const auto before = r->values();
            r->synth->loadInit();
            expect(r->values() == before, "no setting changed");
            r->play(0.3);
            const auto at = r->left.size();
            r->play(0.4);
            expectLessThan(r->peak(at), arpcarry::silentLevel);
        }

        beginTest("Nothing loaded: Revert with nothing edited, Cancel with nothing tried, a state refused; the arp plays on");
        {
            auto r = std::make_unique<Rig>();
            r->latch();
            r->synth->setPatchIdentity("Basic Pulse", false);
            const auto loads = r->synth->soundLoads();
            expect(! r->synth->revertToLoaded());
            r->synth->keepSoundForCancel();
            expect(! r->synth->putBackKeptSound());
            const char rubbish[] = "no state";
            r->synth->setStateInformation(rubbish, static_cast<int>(sizeof(rubbish)));
            expect(! r->synth->loadMySound(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no such sound.xml")));
            r->play(0.3);
            expect(r->synth->soundLoads() == loads, "no load counted");
            expectEquals(r->latched(), 2);
        }

        // V3EarlierSoundTests' "The same preset loaded again changes nothing": a host may send its program again at any time
        beginTest("The host's program sent again with nothing changed: the arp plays on");
        {
            auto r = std::make_unique<Rig>();
            r->latch();
            r->synth->setCurrentProgram(pulse);
            r->play(0.3);
            expectEquals(r->latched(), 2);
        }

        beginTest("A sound loaded into layer B again: layer A plays on, layer B's own ends");
        {
            auto r = std::make_unique<Rig>();
            r->synth->loadSound(pulse);
            r->synth->loadSoundIntoLayer(arpcarry::presetNamed("Basic FM"), 1);
            r->play(0.05);
            r->keys({ 60 }, true);
            r->play(0.2);
            auto& engine = r->synth->engineForTesting();
            const auto voices = [&](int part) { return engine.partForTesting(part).activeVoiceCountForTesting(); };
            expect(voices(0) == 1 && voices(1) == 1, "both layers play the key");
            const auto before = r->values();
            r->synth->loadSoundIntoLayer(arpcarry::presetNamed("Basic FM"), 1);
            expect(r->values() == before, "no setting changed");
            r->play(0.05);
            expectEquals(voices(0), 1, "layer A");
            expectEquals(voices(1), 0, "layer B");
        }

        beginTest("A Revert that gives back layer B alone ends layer A's arp too");
        {
            auto r = std::make_unique<Rig>();
            r->synth->loadSound(pulse);
            r->synth->loadSoundIntoLayer(arpcarry::presetNamed("Basic FM"), 1);
            r->line();
            expect(r->latched() > 0, "it plays");
            r->set("pB.g1.level", 0.3f);
            r->play(0.1);
            expect(r->synth->revertToLoaded());
            r->play(0.3);
            const auto at = r->left.size();
            r->play(0.4);
            expectLessThan(r->peak(at), arpcarry::silentLevel, "silence");
        }
    }

    /** The sound playing picked again. A click on its row loads nothing (an edit is never dropped), so nothing is cut;
        its menu's Load into really loads it, and the line goes on as at any pick. */
    void sameSoundPicked()
    {
        namespace catalog = coolsynth::ui::catalog;
        const int pulse = arpcarry::presetNamed("Basic Pulse");
        beginTest("A click on the row of the sound playing: nothing loads, the arp plays on uncut, locks or not");
        for (const bool locked : { true, false })
        {
            auto r = std::make_unique<Rig>();
            r->latch("Basic Pulse", locked, locked);
            const auto loads = r->synth->soundLoads();
            catalog::Browsing browsing(*r->synth);
            expect(! browsing.load(pulse));
            expect(r->synth->soundLoads() == loads, "no load");
            r->play(0.3);
            expectEquals(r->latched(), 2);
        }

        for (const bool locked : { true, false })
        {
            beginTest(juce::String("Its menu's Load into layer A: ") + (locked ? "the same settings, the line goes on" : "without the locks everything stops"));
            auto r = std::make_unique<Rig>();
            r->latch("Basic Pulse", locked, locked);
            const auto before = r->values();
            catalog::Browsing browsing(*r->synth);
            browsing.loadInto(pulse, 0);
            expect((r->values() == before) == locked, "the settings");
            r->block();
            expect(r->synth->arpLineGoesOn() == std::optional<bool>(locked));
            r->play(0.3);
            const auto at = r->left.size();
            r->play(0.4);
            expectEquals(r->latched(), locked ? 2 : 0);
            if (locked)
                expect(r->peak(at) > 1.0e-3f, "it plays");
            else
                expectLessThan(r->peak(at), arpcarry::silentLevel, "silence");
            r->synth->requestPanic();
            r->play(0.3);
            const auto stopped = r->left.size();
            r->play(0.3);
            expectLessThan(r->peak(stopped), arpcarry::silentLevel, "Stop ends it");
        }
    }

    void ends(const arpcarry::Route& route, bool lockArp, bool lockHold)
    {
        const auto what = route.name + (lockArp ? ", Arp locked" : "") + (lockHold ? ", Hold locked" : "");
        auto r = std::make_unique<Rig>();
        route.prepare(*r);
        r->latch("Basic Pulse", lockArp, lockHold);
        if (route.then)
        {
            route.then(*r);
            r->line(lockArp, lockHold);
            expectEquals(r->latched(), 2, what + ": the line latched again");
        }
        expect(route.load(*r), what + ": it loads");
        r->synth->loadSampledInstrumentsNow();
        r->block();
        expect(r->synth->arpLineGoesOn() == std::optional<bool>(false), what + ": none crossed");
        r->play(0.3);
        const auto at = r->left.size();
        r->play(0.7);
        expectEquals(r->latched(), 0, what);
        expectLessThan(r->peak(at), arpcarry::silentLevel, what + ": silence");
    }
};

static ArpCarryRouteTests arpCarryRouteTests;

class ArpCarryStopTests final : public juce::UnitTest
{
public:
    ArpCarryStopTests() : juce::UnitTest("Arp over a sound change: stops, transport, clicks, real time", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        refusals();
        midiClock();
        endings();
        locks();
        clicks();
        realTime();
    }

private:
    static void next(Rig& r)
    {
        r.synth->getInterfaceModel().stepSound(1);
        r.synth->loadSampledInstrumentsNow();
    }

    void silent(Rig& r, const juce::String& what)
    {
        r.play(0.3);
        const auto at = r.left.size();
        r.play(0.7);
        if (r.value("arpEnabled") >= 0.5f) // switched off, the arp keeps its notes and plays none
            expectEquals(r.latched(), 0, what);
        expectLessThan(r.peak(at), arpcarry::silentLevel, what + ": silence");
    }

    void refusals()
    {
        const auto cc = [](int number, int value) { return juce::MidiMessage::controllerEvent(1, number, value); };
        struct Case
        {
            juce::String name;
            std::function<void(Rig&)> act;
            bool playing = false;
        };
        const std::vector<Case> cases {
            { "Stop", [](Rig& r) { r.synth->requestPanic(); } },
            { "the host's stop", [](Rig& r) { r.head.playing = false; }, true },
            { "All Notes Off", [=](Rig& r) { r.midi.addEvent(cc(123, 0), 0); } },
            { "All Sound Off", [=](Rig& r) { r.midi.addEvent(cc(120, 0), 0); } },
            { "Reset All Controllers", [=](Rig& r) { r.midi.addEvent(cc(121, 0), 0); } },
            { "the sustain pedal down", [=](Rig& r) { r.midi.addEvent(cc(64, 127), 0); } },
        };
        for (const auto& c : cases)
            for (const bool before : { true, false })
            {
                const auto what = c.name + (before ? " before the pick" : " in the pick's own block");
                beginTest(what + ": nothing crosses");
                auto r = std::make_unique<Rig>();
                if (c.playing)
                    r->synth->setPlayHead(&r->head);
                r->latch();
                c.act(*r);
                if (before)
                    r->play(0.1);
                next(*r);
                silent(*r, what);
                r->synth->setPlayHead(nullptr);
            }

        beginTest("With the host playing on, it crosses");
        auto r = std::make_unique<Rig>();
        r->synth->setPlayHead(&r->head);
        r->latch();
        next(*r);
        r->play(0.5);
        expectEquals(r->latched(), 2);
        r->head.playing = false;
        r->play(0.5);
        const auto at = r->left.size();
        r->play(0.7);
        expectLessThan(r->peak(at), arpcarry::silentLevel, "and the host's stop quiets it");
        r->synth->setPlayHead(nullptr);
    }

    /** A MIDI clock's Stop leaves only its tempo: the arp itself plays on (as before), and no line crosses after it. */
    void midiClock()
    {
        for (const bool before : { true, false })
        {
            beginTest(juce::String("A MIDI clock stopped ") + (before ? "before the pick" : "in the pick's own block") + ": nothing crosses");
            auto r = std::make_unique<Rig>();
            r->synth->actAsAppForTesting(true);
            r->synth->chooseMidiClockIn(SynthAudioProcessor::clockTempoAndTransport);
            r->synth->loadSound(arpcarry::presetNamed("Basic Pulse"));
            r->midi.addEvent(juce::MidiMessage::midiStart(), 0);
            r->clockAt = 0;
            r->play(2.0);
            expectWithinAbsoluteError(r->synth->followedClockTempo(), 120.0, 0.5, "the clock is followed");
            r->line();
            expectEquals(r->latched(), 2);
            r->midi.addEvent(juce::MidiMessage::midiStop(), 0);
            if (before)
            {
                r->play(0.2);
                expectEquals(r->latched(), 2, "the clock's stop is no host stop to the arp");
            }
            next(*r);
            silent(*r, "a MIDI clock's stop");
        }
    }

    void endings()
    {
        struct Case
        {
            juce::String name;
            std::function<void(Rig&)> act;
        };
        const std::vector<Case> cases {
            { "Hold off", [](Rig& r) { r.set("arpLatch", 0.0f); } },
            { "Arp off", [](Rig& r) { r.set("arpEnabled", 0.0f); } },
            { "Stop", [](Rig& r) { r.synth->requestPanic(); } },
            { "a host's bypass", [](Rig& r) { for (int i = 0; i < 20; ++i) r.block(true); } },
            { "prepareToPlay", [](Rig& r) { r.synth->releaseResources(); r.synth->prepareToPlay(arpcarry::rate, r.blockSize); } },
            { "Init", [](Rig& r) { r.synth->loadInit(); } },
            { "a pick after the locks were let go", [](Rig& r) { r.synth->clearLocks(); r.synth->getInterfaceModel().loadSoundTargeted(arpcarry::presetNamed("Basic Pulse")); } },
        };
        for (const auto& c : cases)
        {
            beginTest(c.name + " ends a line that crossed");
            auto r = std::make_unique<Rig>();
            r->latch();
            next(*r);
            r->play(0.3);
            expectEquals(r->latched(), 2);
            c.act(*r);
            silent(*r, c.name);
        }
    }

    void locks()
    {
        beginTest("The locks of Arp and Hold come back with the state, and the line crosses then too");
        juce::MemoryBlock state;
        {
            auto r = std::make_unique<Rig>();
            r->latch();
            r->synth->getStateInformation(state);
        }
        auto r = std::make_unique<Rig>();
        r->synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        expect(r->synth->isLocked("arpEnabled") && r->synth->isLocked("arpLatch"));
        r->play(0.05);
        r->keys({ 48, 55 }, true);
        r->play(0.1);
        r->keys({ 48, 55 }, false);
        r->play(0.3);
        next(*r);
        r->play(0.3);
        expectEquals(r->latched(), 2);
    }

    void clicks()
    {
        beginTest("The click detector's rule across the change, from sound to sound");
        const juce::StringArray sounds { "Basic Pulse", "Basic FM", "Basic Arp", "Basic Layers", "Basic Sample", "Basic Grain", "Basic Pulse" };
        for (const int size : { 64, 512 })
        {
            auto r = std::make_unique<Rig>(size);
            r->latch(sounds[0]);
            r->play(0.5);
            for (int i = 1; i < sounds.size(); ++i)
            {
                const int program = arpcarry::presetNamed(sounds[i]);
                expect(program >= 0, sounds[i]);
                r->play(0.037 * i); // another place in the step each time
                const auto at = r->left.size();
                coolsynth::ui::catalog::Browsing browsing(*r->synth);
                expect(browsing.load(program));
                r->synth->loadSampledInstrumentsNow();
                r->play(1.2);
                const float during = r->roughness(at, at + arpcarry::samplesFor(0.03));
                const float own = std::max({ r->roughness(at - arpcarry::samplesFor(0.4), at), r->roughness(at + arpcarry::samplesFor(0.2)), 1.0e-4f });
                const auto what = sounds[i - 1] + " to " + sounds[i] + ", a block of " + juce::String(size);
                logMessage("  " + what + ": the change " + juce::String(during, 5) + ", the sounds' own " + juce::String(own, 5));
                expect(during <= 1.0e-3f || during <= 1.5f * own, what + " clicks");
                expect(r->synth->arpLineGoesOn() == std::optional<bool>(true), what);
            }
        }
    }

    void realTime()
    {
        beginTest("No allocation and no blocking call on the audio thread; the same run twice is the same");
        std::vector<float> runs[2];
        for (auto& run : runs)
        {
            auto r = std::make_unique<Rig>(128);
            r->latch();
            coolsynth::diag::resetAudioAllocations();
            for (int i = 0; i < 8; ++i)
            {
                next(*r);
                r->play(i % 3 == 0 ? 0.003 : 0.2);
            }
            expectEquals(coolsynth::diag::audioAllocations.count.load(), 0, "allocations");
            expectEquals(coolsynth::diag::audioBlockingCalls.count.load(), 0, "blocking calls");
            expectEquals(r->latched(), 2);
            run = r->left;
        }
        expect(runs[0] == runs[1], "bit for bit");
    }
};

static ArpCarryStopTests arpCarryStopTests;

/** The layers swapped, and an undo or redo of what loaded: sound changes, as a load is (D719). */
class ArpCarrySwapAndUndoTests final : public juce::UnitTest
{
public:
    ArpCarrySwapAndUndoTests() : juce::UnitTest("Arp over a sound change: the layers swapped, undo and redo", "Audio") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        swaps();
        steps();
        edits();
        random();
    }

private:
    static int latchedIn(Rig& r, int layer) { return r.synth->engineForTesting().partForTesting(layer).arpLatchedNoteCountForTesting(); }

    /** Basic Pulse, with Basic FM in layer B or alone, the arp for both layers. */
    static void sound(Rig& r, bool two)
    {
        r.synth->loadSound(arpcarry::presetNamed("Basic Pulse"));
        if (two)
            r.synth->loadSoundIntoLayer(arpcarry::presetNamed("Basic FM"), 1);
        r.set("arpLayers", 2.0f);
        r.play(0.05);
    }

    void silent(Rig& r, const juce::String& what)
    {
        r.play(0.3);
        const auto at = r.left.size();
        r.play(0.4);
        expectEquals(latchedIn(r, 0) + latchedIn(r, 1), 0, what + ": no key latched");
        expectEquals(r.synth->voicesPlaying(), 0, what + ": no voice");
        expectLessThan(r.peak(at), arpcarry::silentLevel, what + ": silence");
    }
    void goesOn(Rig& r, bool two, int layerAlone, const juce::String& what)
    {
        r.play(0.3);
        expect(r.synth->arpLineGoesOn() == std::optional<bool>(true), what + ": it crossed");
        const auto at = r.left.size();
        r.play(0.5);
        for (int layer = 0; layer < 2; ++layer)
            expectEquals(latchedIn(r, layer), two || layer == layerAlone ? 2 : 0, what + ", layer " + juce::String(layer));
        expect(r.peak(at) > 1.0e-3f, what + ": it plays");
    }

    void swaps()
    {
        for (const bool two : { true, false })
        {
            const juce::String which = two ? "two layers" : "one layer";
            beginTest("The layers swapped, " + which + ", Arp and Hold locked: the arp's keys go on, over a second swap too");
            {
                auto r = std::make_unique<Rig>();
                sound(*r, two);
                r->line();
                const auto loads = r->synth->soundLoads();
                r->synth->swapLayers();
                expect(r->synth->soundLoads() != loads, "a sound change");
                goesOn(*r, two, 1, "swapped");
                r->synth->swapLayers();
                goesOn(*r, two, 0, "swapped back");
                expect(r->synth->undo());
                silent(*r, "undone");
                r->line();
                expect(r->synth->redo());
                silent(*r, "redone");
            }
            beginTest("The layers swapped, " + which + ", without both locks: everything stops, and a second swap starts nothing");
            for (const auto& [arp, hold] : { std::pair { false, false }, std::pair { true, false }, std::pair { false, true } })
            {
                auto r = std::make_unique<Rig>();
                sound(*r, two);
                r->line(arp, hold);
                r->synth->swapLayers();
                silent(*r, "swapped");
                r->synth->swapLayers();
                silent(*r, "swapped back");
            }
            beginTest("The layers swapped, " + which + ", with keys held: they end, whatever the locks");
            for (const bool locked : { true, false })
            {
                auto r = std::make_unique<Rig>();
                sound(*r, two);
                r->synth->setLocked("arpEnabled", locked);
                r->synth->setLocked("arpLatch", locked);
                r->keys({ 60, 64 }, true);
                r->play(0.2);
                expect(r->synth->voicesPlaying() >= 2, "they sound");
                r->synth->swapLayers();
                silent(*r, "the keys still down");
                r->keys({ 60, 64 }, false);
                r->keys({ 62 }, true);
                r->play(0.2);
                expect(r->synth->voicesPlaying() > 0, "a new key plays");
                r->keys({ 62 }, false);
            }
        }
    }

    struct Change
    {
        juce::String name;
        std::function<void(Rig&)> does;
    };
    /** What loads with a step of its own, on Basic Pulse with an edit. */
    static std::vector<Change> changes()
    {
        const int pulse = arpcarry::presetNamed("Basic Pulse");
        return {
            { "a Revert", [](Rig& r) { (void) r.synth->revertToLoaded(); } },
            { "a reload of the same sound", [=](Rig& r) { r.synth->loadSound(pulse); } },
            { "a reload into its layer", [=](Rig& r) { r.synth->loadSoundIntoLayer(pulse, 0); } },
            { "a swap", [](Rig& r) { r.synth->swapLayers(); } },
        };
    }

    void ends(Rig& r, bool arp, const juce::String& what, const std::function<bool()>& act)
    {
        if (arp)
            r.line(false, false); // locked, it would go on over a swap
        else
        {
            r.keys({ 60 }, true);
            r.play(0.2);
            expect(r.synth->voicesPlaying() > 0, what + ": the key sounds");
        }
        const auto loads = r.synth->soundLoads();
        expect(act(), what);
        expect(r.synth->soundLoads() != loads, what + ": a sound change");
        silent(r, what);
        r.keys({ 60 }, false);
        r.play(0.05);
    }
    void playsOn(Rig& r, const juce::String& what, const std::function<bool()>& act)
    {
        r.keys({ 60 }, true);
        r.play(0.2);
        const auto loads = r.synth->soundLoads();
        expect(act(), what);
        r.play(0.2);
        expect(r.synth->soundLoads() == loads, what + ": an edit, no sound change");
        expect(r.synth->voicesPlaying() > 0, what + ": the key plays on");
        r.keys({ 60 }, false);
        r.play(0.3);
    }
    static void edit(Rig& r, float level) { r.synth->performUndoableEdit("An edit", [&] { r.set("pA.g1.level", level); }); }

    void steps()
    {
        for (const auto& change : changes())
            for (const bool arp : { true, false })
            {
                beginTest("Undo and redo of " + change.name + (arp ? ": a latched arp ends" : ": a held key ends")
                          + ", and the edit under it is still an edit");
                auto r = std::make_unique<Rig>();
                sound(*r, false);
                edit(*r, 0.3f);
                ends(*r, arp, change.name, [&] { change.does(*r); return true; });
                for (int twice = 0; twice < 2; ++twice)
                {
                    ends(*r, arp, "undo", [&] { return r->synth->undo(); });
                    if (! arp) // the arp's own switches are moved by hand above, with no step
                    {
                        playsOn(*r, "the edit undone", [&] { return r->synth->undo(); });
                        playsOn(*r, "the edit done again", [&] { return r->synth->redo(); });
                    }
                    ends(*r, arp, "redo", [&] { return r->synth->redo(); });
                }
            }

        beginTest("Several steps at once: over a Revert and back in one block, the notes end");
        {
            auto r = std::make_unique<Rig>();
            sound(*r, false);
            edit(*r, 0.3f);
            (void) r->synth->revertToLoaded();
            r->play(0.05);
            ends(*r, false, "undo and redo", [&] { return r->synth->undo() && r->synth->redo(); });
        }

        beginTest("A load into layer B again, undone and redone: layer A's key plays on");
        {
            auto r = std::make_unique<Rig>();
            sound(*r, true);
            r->synth->performUndoableEdit("An edit", [&] { r->set("pB.g1.level", 0.3f); });
            r->synth->loadSoundIntoLayer(arpcarry::presetNamed("Basic FM"), 1);
            r->play(0.05);
            auto& engine = r->synth->engineForTesting();
            const auto voices = [&](int part) { return engine.partForTesting(part).activeVoiceCountForTesting(); };
            for (const bool undo : { true, false })
            {
                r->keys({ 60 }, true);
                r->play(0.2);
                expect(voices(0) == 1 && voices(1) == 1, "both layers play the key");
                expect(undo ? r->synth->undo() : r->synth->redo());
                r->play(0.05);
                expectEquals(voices(0), 1, "layer A");
                expectEquals(voices(1), 0, "layer B");
                r->keys({ 60 }, false);
                r->play(0.5);
            }
        }
    }

    /** A step of an edit stays an edit whatever was loaded in between and left no step. */
    void edits()
    {
        const int pulse = arpcarry::presetNamed("Basic Pulse");
        const std::vector<Change> between {
            { "nothing", [](Rig&) {} },
            { "an audition of another sound", [](Rig& r)
                {
                    r.synth->keepSoundForPreview();
                    r.synth->getInterfaceModel().loadSoundTargeted(arpcarry::presetNamed("Basic FM"));
                    r.play(0.1);
                    (void) r.synth->endPreview();
                } },
            { "the state of the sound in work read back by an audition", [](Rig& r)
                {
                    r.synth->keepSoundForPreview();
                    (void) r.synth->endPreview();
                } },
        };
        for (const auto& b : between)
        {
            beginTest("An edit, then " + b.name + ": its undo and redo let the notes play on");
            auto r = std::make_unique<Rig>();
            sound(*r, false);
            edit(*r, 0.3f);
            b.does(*r);
            r->play(0.2);
            playsOn(*r, "undo", [&] { return r->synth->undo(); });
            playsOn(*r, "redo", [&] { return r->synth->redo(); });
        }

        beginTest("An edit undone, the same sound loaded with nothing to change: the edit's redo lets the notes play on");
        for (const bool intoLayer : { true, false })
        {
            auto r = std::make_unique<Rig>();
            r->synth->loadSound(pulse);
            r->play(0.05);
            edit(*r, 0.3f);
            (void) r->synth->undo();
            const auto label = r->synth->getRedoLabel();
            if (intoLayer)
                r->synth->loadSoundIntoLayer(pulse, 0);
            else
                r->synth->loadSound(pulse);
            r->play(0.05);
            expectEquals(r->synth->getRedoLabel(), label, "the load left no step");
            playsOn(*r, "redo", [&] { return r->synth->redo(); });
        }
    }

    /** Swaps, undos, redos, Reverts, picks, auditions and keys in any order: the line latched is the player's own keys,
        gone after every change it may not cross, and nothing is left when all is let go. */
    void random()
    {
        using coolsynth::screen::LinkBridge;
        beginTest("Seeded random runs, with and without the locks");
        const juce::StringArray sounds { "Basic Pulse", "Basic FM", "Basic Saw", "Basic Sine", "Basic Wavetable" };
        const auto with = [](std::initializer_list<std::pair<const char*, juce::var>> properties)
        {
            auto* o = new juce::DynamicObject();
            for (const auto& [key, value] : properties)
                o->setProperty(key, value);
            return juce::var(o);
        };
        int crossed = 0, ended = 0, underPhrase = 0;
        for (int seed = 1; seed <= 24; ++seed)
        {
            const bool locked = seed % 2 == 0;
            juce::Random random(seed);
            auto r = std::make_unique<Rig>();
            LinkBridge page(*r->synth, [](const char*, const juce::var&) {});
            sound(*r, random.nextBool());
            const auto arpOn = [&] { r->set("arpEnabled", 1.0f); r->set("arpLatch", 1.0f); r->set("arpLayers", 2.0f); };
            arpOn();
            r->synth->setLocked("arpEnabled", locked);
            r->synth->setLocked("arpLatch", locked);
            r->play(0.05);
            std::vector<int> line;    // the presses the line should hold
            std::vector<int> down;    // the player's keys, down
            std::vector<int> known;   // of those, the ones pressed since the last sound change
            juce::String story;
            for (int step = 0; step < 60; ++step)
            {
                const auto loads = r->synth->soundLoads();
                bool mayCross = false;
                switch (random.nextInt(12))
                {
                    case 0: case 1: case 2: case 3:
                    {
                        const int note = 30 + random.nextInt(8);
                        if (const auto it = std::find(down.begin(), down.end(), note); it != down.end())
                        {
                            r->keys({ note }, false);
                            down.erase(it);
                            std::erase(known, note);
                            break;
                        }
                        if (known.empty())
                            line.clear();
                        r->keys({ note }, true);
                        for (auto* list : { &down, &known, &line })
                            list->push_back(note);
                        underPhrase += r->synth->phrasePlaying() ? 1 : 0;
                        story << " key";
                        break;
                    }
                    case 4: case 5:
                        r->synth->swapLayers();
                        mayCross = locked;
                        story << " swap";
                        break;
                    case 6:
                        (void) r->synth->undo();
                        story << " undo";
                        break;
                    case 7:
                        (void) r->synth->redo();
                        story << " redo";
                        break;
                    case 8:
                        edit(*r, 0.2f + 0.1f * static_cast<float>(random.nextInt(6)));
                        if (random.nextBool())
                            (void) r->synth->revertToLoaded();
                        story << " edit";
                        break;
                    case 9: // play on the loaded sound's own row, or another's
                        (void) page.act("browser.open", with({}));
                        (void) page.act("sound.audition", with({ { "id", random.nextInt(3) != 0 ? r->synth->getCurrentProgram()
                                                                                                : arpcarry::presetNamed(sounds[random.nextInt(sounds.size())]) } }));
                        story << " audition";
                        break;
                    case 10:
                        (void) page.act("browser.close", with({}));
                        story << " close";
                        break;
                    default:
                        (void) page.act("browser.close", with({}));
                        mayCross = r->synth->soundLoads() == loads; // else an audition of another sound ended first
                        (void) page.act("sound.load", with({ { "id", arpcarry::presetNamed(sounds[random.nextInt(sounds.size())]) } }));
                        story << " pick";
                        break;
                }
                if (r->synth->soundLoads() != loads)
                {
                    arpOn();
                    if (! line.empty())
                        ++(mayCross ? crossed : ended);
                    if (! mayCross)
                        line.clear();
                    known.clear();
                }
                r->play(0.03 + 0.01 * random.nextInt(30));
                const auto where = "seed " + juce::String(seed) + " step " + juce::String(step) + (locked ? ", locked:" : ":") + story;
                expectEquals(std::max(latchedIn(*r, 0), latchedIn(*r, 1)), static_cast<int>(line.size()), where);
                if (! r->synth->phrasePlaying() && ! line.empty())
                {
                    const auto view = r->synth->engineForTesting().partForTesting(latchedIn(*r, 0) > 0 ? 0 : 1).arpViewForTesting();
                    std::vector<int> notes(view.notes.begin(), view.notes.begin() + view.noteCount);
                    const int shift = notes.empty() ? 0 : notes.front() - line.front(); // the layer's transpose
                    for (auto& n : notes)
                        n -= shift;
                    expect(notes == line, where + ": the line's notes");
                }
            }
            for (const int note : down)
                r->keys({ note }, false);
            (void) page.act("browser.close", with({}));
            r->synth->stopPhrase();
            r->play(0.1);
            r->set("arpLatch", 0.0f);
            for (int i = 0; i < 20 && r->synth->voicesPlaying() > 0; ++i)
                r->play(0.5);
            silent(*r, "seed " + juce::String(seed) + ", all let go:" + story);
        }
        logMessage("  changes with a line latched: " + juce::String(crossed) + " went on, " + juce::String(ended) + " ended; keys under a phrase "
                   + juce::String(underPhrase));
        expect(crossed > 20 && ended > 40 && underPhrase > 10, "the runs reach every case");
    }
};

static ArpCarrySwapAndUndoTests arpCarrySwapAndUndoTests;
