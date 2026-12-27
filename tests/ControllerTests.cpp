#include <cmath>
#include <memory>

#include <juce_core/juce_core.h>

#include "interface/ControllerInput.h"
#include "interface/ControllerSetupCard.h"
#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "midi/DuplicateNoteFilter.h"
#include "midi/MidiInputsOnStart.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/RemoteControlPages.h"
#include "interface/CardSettings.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

/*
    Any controller on the panel (D211): the map, the turn detection, value scaling, the ready profiles, and a
    controller's messages through the processor to the interface model and away from the sound. Heap processors in their own
    class: the test runner's stack frame is small in Debug.
*/
class ControllerTests final : public juce::UnitTest
{
public:
    ControllerTests() : juce::UnitTest("Controller", "CoolSynth") {}

    void runTest() override
    {
        using namespace coolsynth::midi;
        auto cc = [](int number, int channel = 1) { return ControlId { ControlId::Kind::cc, channel, number }; };

        beginTest("a_control_stands_for_one_thing_and_a_place_has_one_control");
        {
            ControllerMap map;
            map.link(Place::knob1, cc(21), Encoding::absolute);
            map.link(Place::knob2, cc(21), Encoding::absolute);
            expect(map.linkOf(Place::knob1) == nullptr, "CC 21 moved to knob 2");
            expect(map.linkOf(Place::knob2) != nullptr);
            map.link(Place::knob2, cc(22), Encoding::binaryOffset);
            expect(map.placeFor(cc(21)) == nullptr, "knob 2 let CC 21 go");
            map.link("brightness", cc(22), Encoding::absolute);
            // 0.9.3 (K5): the setting goes first, the place waits under it and has it back when the setting is removed
            expect(map.settingFor(cc(22)) != nullptr && map.linkOf(Place::knob2) != nullptr && ! map.placeHeld(Place::knob2),
                   "a setting took CC 22 from the place, which waits under it");
            map.link("cutoff", cc(22), Encoding::absolute);
            expect(map.linkOf("brightness") == nullptr, "another setting takes it from the first");
            map.forget("cutoff");
            expect(map.placeHeld(Place::knob2), "the place has it back");
            map.forget(Place::knob2);
            map.link("brightness", cc(22), Encoding::absolute);
            map.link(Place::shift, cc(64), Encoding::absolute);
            map.link(Place::back, cc(1), Encoding::absolute);
            expect(map.linkOf(Place::shift) == nullptr && map.linkOf(Place::back) == nullptr, "sustain and mod wheel stay the sound's");

            map.link(Place::pad1, { ControlId::Kind::note, 10, 36 }, Encoding::absolute);
            map.link(Place::mainTurn, cc(28), Encoding::twosComplement);
            const auto copy = ControllerMap::fromVar(juce::JSON::parse(juce::JSON::toString(map.toVar())));
            expectEquals(static_cast<int>(copy.places.size()), 2);
            expectEquals(static_cast<int>(copy.settings.size()), 1);
            expect(copy.linkOf(Place::mainTurn) != nullptr && copy.linkOf(Place::mainTurn)->encoding == Encoding::twosComplement);
            expect(copy.placeFor({ ControlId::Kind::note, 10, 36 }) != nullptr);
            expect(copy.placeFor({ ControlId::Kind::note, 1, 36 }) == nullptr, "another channel is another control");

            ControllerMap any;
            any.link(Place::knob1, cc(70, 0), Encoding::absolute);
            expect(any.placeFor(cc(70, 5)) != nullptr, "a ready profile's open channel takes any channel");
        }

        beginTest("turns_are_told_from_positions");
        {
            expect(guessEncoding({ 60, 61, 62, 63, 62, 61, 60 }) == Encoding::absolute);
            expect(guessEncoding({ 125, 126, 127, 127, 127, 126, 125 }) == Encoding::absolute, "an endless knob at its end");
            expect(guessEncoding({ 65, 65, 66, 65, 63, 63, 62 }) == Encoding::binaryOffset);
            expect(guessEncoding({ 1, 1, 2, 1, 127, 127, 126 }) == Encoding::twosComplement);
            expect(guessEncoding({ 1, 1, 2, 1, 65, 65, 66 }) == Encoding::signBit);
            expect(guessEncoding({ 1, 1, 1 }) == Encoding::twosComplement, "right only: the commoner");
            expectEquals(relativeSteps(Encoding::binaryOffset, 66), 2);
            expectEquals(relativeSteps(Encoding::binaryOffset, 0), 0);
            expectEquals(relativeSteps(Encoding::twosComplement, 126), -2);
            expectEquals(relativeSteps(Encoding::signBit, 67), -3);
            expectEquals(relativeSteps(Encoding::signBit, 3), 3);
        }

        beginTest("ready_profiles_are_found_by_their_ports");
        {
            const auto* mpk = readyProfileForPorts({ "Microsoft GS Wavetable Synth", "MPK mini 3" });
            expect(mpk != nullptr && mpk->id == "akai.mpkmini3");
            const auto* lk = readyProfileForPorts({ "Launchkey Mini MK3 MIDI" });
            expect(lk != nullptr && lk->id == "novation.launchkeymini3");
            expect(readyProfileForPorts({ "loopMIDI Port" }) == nullptr);
            for (const auto& p : readyProfiles())
            {
                expect(! p.map.empty(), p.name);
                for (const auto& link : p.map.places)
                    expect(! isReserved(link.control), p.name + ": " + link.control.describe());
            }
        }

        beginTest("learning_tells_a_knob_from_a_button");
        {
            auto& setup = ControllerSetup::instance();
            setup.useForTesting({});
            const int owner = 0; // stands for a CoolSynth's controller input
            std::optional<ControllerSetup::Heard> heard;
            auto keep = [&heard](const ControllerSetup::Heard& h) { heard = h; };
            setup.learn(&owner, ControllerSetup::Expect::turn, keep);
            for (int v : { 65, 65, 66, 63, 63 })
                setup.hear({ cc(30, 2), v, false }, &owner);
            setup.finishLearningNow();
            expect(heard.has_value() && heard->control == cc(30, 2) && ! heard->button && heard->encoding == Encoding::binaryOffset);
            expect(! setup.isLearning());

            heard.reset();
            setup.learn(&owner, ControllerSetup::Expect::turn, keep);
            setup.hear({ cc(40), 127, false }, &owner);
            setup.hear({ cc(40), 0, false }, &owner);
            setup.finishLearningNow();
            expect(heard.has_value() && heard->button, "127 then 0 on the main knob's turn: a button (left or right)");

            heard.reset();
            setup.learn(&owner, ControllerSetup::Expect::press, keep);
            setup.hear({ { ControlId::Kind::note, 10, 37 }, 90, true }, &owner);
            expect(heard.has_value() && heard->button && heard->control.kind == ControlId::Kind::note, "a pad, at once");
            setup.stopAllLearning();
        }

        beginTest("a_button_is_wanted_and_a_knob_touched_meanwhile_is_not_taken");
        {
            auto& setup = ControllerSetup::instance();
            setup.useForTesting({});
            const int owner = 0;
            std::optional<ControllerSetup::Heard> heard;
            juce::String said;
            setup.learn(&owner, ControllerSetup::Expect::press,
                        [&heard](const ControllerSetup::Heard& h) { heard = h; },
                        [&said](const juce::String& text) { said = text; });
            for (int v : { 10, 20, 30, 40 })
                setup.hear({ cc(74), v, false }, &owner);
            setup.finishLearningNow();
            expect(! heard.has_value(), "a knob is no button");
            expect(setup.isLearning(), "still listening for the button");
            expect(said.containsIgnoreCase("knob"), "and it says so: " + said);

            setup.hear({ cc(80), 127, false }, &owner);
            setup.hear({ cc(80), 0, false }, &owner);
            setup.finishLearningNow();
            expect(heard.has_value() && heard->button && heard->control == cc(80), "then the button");
            expect(! setup.isLearning());
        }

        beginTest("learning_belongs_to_the_coolsynth_that_asked");
        {
            // Two CoolSynths in one host, fed the same keyboard (review of D211); pads on channel 10, as a key is no button (K14).
            auto& setup = ControllerSetup::instance();
            setup.useForTesting({});
            const int first = 0, second = 0;
            int firstHeard = 0, secondHeard = 0;
            const int firstToken = setup.learn(&first, ControllerSetup::Expect::press,
                                               [&firstHeard](const ControllerSetup::Heard&) { ++firstHeard; });
            setup.hear({ { ControlId::Kind::note, 10, 60 }, 100, true }, &second);
            expectEquals(firstHeard, 0, "the other CoolSynth's copy of a move does not count");
            expect(setup.learningWith(firstToken));

            const int secondToken = setup.learn(&second, ControllerSetup::Expect::press,
                                                [&secondHeard](const ControllerSetup::Heard&) { ++secondHeard; });
            expect(! setup.learningWith(firstToken) && setup.learningWith(secondToken), "a later learning takes over");
            setup.stopLearning(firstToken);
            expect(setup.learningWith(secondToken), "the first one's window closing leaves the second listening");
            setup.hear({ { ControlId::Kind::note, 10, 61 }, 100, true }, &first);
            expectEquals(secondHeard, 0);
            setup.hear({ { ControlId::Kind::note, 10, 61 }, 100, true }, &second);
            expectEquals(secondHeard, 1);
            expectEquals(firstHeard, 0);
            expect(! setup.isLearning());

            const int third = setup.learn(&first, ControllerSetup::Expect::turn, [](const ControllerSetup::Heard&) {});
            setup.stopLearning(third);
            expect(! setup.isLearning(), "its own token stops it");
        }

        beginTest("the_setup_is_kept_in_its_file_with_the_driver_switch");
        {
            auto& setup = ControllerSetup::instance();
            const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getNonexistentChildFile("coolsynth-controller-test", ".json");
            setup.useFileForTesting(file);
            expect(setup.origin() == ControllerSetup::Origin::none && setup.miniLabDriverOn());

            ControllerMap map;
            map.link(Place::knob1, cc(21), Encoding::binaryOffset);
            map.link("brightness", cc(22, 3), Encoding::absolute);
            setup.setMap(map);
            setup.setMiniLabDriverOn(false);
            setup.setKeyboardKeys(49);
            expect(file.existsAsFile(), "saved");
            const auto saved = juce::JSON::parse(file);
            expect(saved.getDynamicObject() != nullptr && ! static_cast<bool>(saved.getProperty("miniLabDriver", true)));

            // Another program reads it: as a CoolSynth starting.
            setup.useForTesting({});
            expect(setup.map().empty() && setup.miniLabDriverOn());
            setup.useFileForTesting(file);
            expect(setup.origin() == ControllerSetup::Origin::saved);
            expect(! setup.miniLabDriverOn(), "the switch came back off");
            expectEquals(setup.keyboardKeys(), 49, "the keyboard's size came back");
            const auto* knob = setup.map().linkOf(Place::knob1);
            expect(knob != nullptr && knob->control == cc(21) && knob->encoding == Encoding::binaryOffset);
            const auto* setting = setup.map().settingFor(cc(22, 3));
            expect(setting != nullptr && setting->parameterId == "brightness");

            // Removed elsewhere (Forget in another program): back to nothing, the switch on.
            file.deleteFile();
            setup.useFileForTesting(file);
            expect(setup.map().empty() && setup.origin() == ControllerSetup::Origin::none && setup.miniLabDriverOn());
            expectEquals(setup.keyboardKeys(), 0);

            // Only a keyboard size of the player's own: the file is kept for it.
            setup.setKeyboardKeys(61);
            expect(file.existsAsFile(), "kept for the keyboard's size alone");
            setup.useFileForTesting(file);
            expectEquals(setup.keyboardKeys(), 61);
            setup.setKeyboardKeys(0);
            expect(! file.existsAsFile(), "nothing of the player's own left");

            setup.useForTesting({});
            file.deleteFile();
        }

        beginTest("an_old_unchanged_copy_of_a_ready_setup_becomes_todays_and_a_changed_one_stays");
        {
            // 0.3.0 saved the MiniLab's setup with its Arturia program only (the user's test pass, D225): with the
            // driver off and the MiniLab in its DAW program, the knobs did nothing.
            auto& setup = ControllerSetup::instance();
            const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getNonexistentChildFile("coolsynth-controller-old", ".json");
            const auto* ready = readyProfile("arturia.minilab3");
            expect(ready != nullptr);
            ControllerMap old;
            old.name = "Arturia MiniLab 3 (Arturia program)";
            old.profileId = "arturia.minilab3";
            int knob = 1;
            const auto any = [](int number) { return ControlId { ControlId::Kind::cc, 0, number }; }; // any channel, as 0.3.0 saved it
            for (const int n : { 74, 71, 76, 77, 93, 18, 19, 16 })
                old.link(knobPlace(knob++), any(n), Encoding::absolute);
            file.replaceWithText(juce::JSON::toString(old.toVar()));
            setup.useFileForTesting(file);
            const auto* knob7 = setup.map().placeFor(any(116));
            expect(knob7 != nullptr && knob7->place == Place::knob7, "the DAW program's knob 7 (CC 116) works now");
            expect(setup.map().placeFor(any(19)) != nullptr, "and the Arturia program's still");

            // The player's own change (knob 1 on CC 21, channel 1) is the player's: kept as it is.
            ControllerMap changed = old;
            changed.link(Place::knob1, cc(21), Encoding::absolute);
            file.replaceWithText(juce::JSON::toString(changed.toVar()));
            setup.useFileForTesting(file);
            expect(setup.map().placeFor(cc(21)) != nullptr, "the player's own link stays");
            expect(setup.map().placeFor(any(116)) == nullptr, "and nothing is added to a setup the player changed");
            setup.useForTesting({});
            file.deleteFile();
        }

        beginTest("value_scaling_moves_the_way_the_knob_does_and_meets_at_the_ends");
        {
            // the lid closed: a controller's knobs hold the sound's 8 macros (WP11 bundle 4)
            auto processor = std::make_unique<SynthAudioProcessor>();
            auto& model = processor->getInterfaceModel();
            auto* seventh = processor->getInterfaceModel().controllerKnobParameter(7); // what knob 7 holds: Space on a free macro 7 (K10)
            expect(seventh != nullptr);
            seventh->setValueNotifyingHost(0.2f);
            model.moveKnobFromController(7, 100, 101); // the knob far above the value
            const float after = seventh->getValue();
            expect(after > 0.2f && after < 0.25f, "a small move, no jump: " + juce::String(after));
            model.moveKnobFromController(7, 101, 127);
            expectWithinAbsoluteError(seventh->getValue(), 1.0f, 1.0e-4f);
            model.moveKnobFromController(7, 127, 0);
            expectWithinAbsoluteError(seventh->getValue(), 0.0f, 1.0e-4f);
            model.moveKnobFromController(7, 0, 64);
            expectWithinAbsoluteError(seventh->getValue(), 64.0f / 127.0f, 1.0e-3f);
        }

        beginTest("a_linked_controller_plays_the_panel_and_not_the_sound");
        {
            ControllerMap map;
            map.link(Place::knob6, cc(23), Encoding::absolute);
            map.link(Place::knob7, cc(21), Encoding::absolute);
            map.link(Place::knob8, cc(22), Encoding::absolute);
            map.link(Place::pad1, { ControlId::Kind::note, 10, 36 }, Encoding::absolute);
            ControllerSetup::instance().useForTesting(map);

            auto processor = std::make_unique<SynthAudioProcessor>();
            processor->prepareToPlay(48000.0, 128);
            auto* seventh = processor->getInterfaceModel().controllerKnobParameter(7); // what knob 7 holds: Space on a free macro 7 (K10)
            juce::AudioBuffer<float> buffer(2, 128);
            auto play = [&](const juce::MidiMessage& m)
            {
                juce::MidiBuffer midi;
                midi.addEvent(m, 0);
                buffer.clear();
                processor->processBlock(buffer, midi);
                processor->flushMappedControllerEventsSync();
                return buffer.getMagnitude(0, buffer.getNumSamples());
            };

            play(juce::MidiMessage::controllerEvent(1, 21, 0));
            play(juce::MidiMessage::controllerEvent(1, 21, 127));
            expectWithinAbsoluteError(seventh->getValue(), 1.0f, 1.0e-4f);

            // An endless knob a ready profile took for one with end stops: the same step value three times turns it.
            auto* eighth = processor->getInterfaceModel().controllerKnobParameter(8); // Volume on a free macro 8 (K10)
            expect(eighth != nullptr);
            eighth->setValueNotifyingHost(0.5f);
            play(juce::MidiMessage::controllerEvent(1, 22, 65)); // first: a position as far as anyone knows
            play(juce::MidiMessage::controllerEvent(1, 22, 65)); // again: could be a resend
            expectWithinAbsoluteError(eighth->getValue(), 0.5f, 1.0e-4f, "not yet taken for a turn");
            play(juce::MidiMessage::controllerEvent(1, 22, 65)); // a third time: a turn, one step right
            expect(eighth->getValue() > 0.5f && eighth->getValue() < 0.55f, "turned a step: " + juce::String(eighth->getValue()));

            // A knob with end stops that sends the same value again (a resend, a fader's coarse half): no turn.
            auto& model = processor->getInterfaceModel();
            auto* sixth = model.controllerKnobParameter(6);
            expect(sixth != nullptr);
            if (sixth != nullptr)
            {
                sixth->setValueNotifyingHost(0.5f);
                for (int i = 0; i < 3; ++i)
                    play(juce::MidiMessage::controllerEvent(1, 23, 40));
                play(juce::MidiMessage::controllerEvent(1, 23, 41));
                const float moved = sixth->getValue();
                expect(moved > 0.5f && moved < 0.52f, "a count up moves it a little, as a knob: " + juce::String(moved));
            }
            // a pad does nothing in CoolSynth (D404): no Home, no section, no other layer; its note stays off the sound
            model.openSlot(0, 1, 0);
            const auto revision = model.revision();
            const float pad = play(juce::MidiMessage::noteOn(10, 36, static_cast<juce::uint8>(100)));
            expectWithinAbsoluteError(pad, 0.0f, 1.0e-6f, "the pad plays no note");
            expect(model.view() == coolsynth::ui::InterfaceModel::View::section && model.section() == 1 && model.part() == 0, "pad 1 opened nothing");
            expectEquals(model.revision(), revision, "the model untouched");
            play(juce::MidiMessage::noteOff(10, 36));

            const float key = play(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)));
            expect(key > 1.0e-4f, "a key still plays");

            expect(! ControllerSetup::takesFromSound(juce::MidiMessage::controllerEvent(1, 1, 90)), "the mod wheel stays the sound's");
            ControllerSetup::instance().useForTesting({});
        }

        beginTest("a plain controller's pads do nothing: no Home, no section, no layer, no Panic, no note (D404)");
        {
            // a ready profile's pads (the Akai MPK mini mk3's: notes 36 to 43 on channel 10) are still linked, so their
            // notes stay off the sound, and they do nothing
            const auto* mpk = coolsynth::midi::readyProfile("akai.mpkmini3");
            expect(mpk != nullptr, "the MPK mini mk3's ready setup");
            if (mpk == nullptr)
                return;
            ControllerSetup::instance().useForTesting(mpk->map);
            auto processor = std::make_unique<SynthAudioProcessor>();
            processor->prepareToPlay(48000.0, 128);
            auto& model = processor->getInterfaceModel();
            juce::AudioBuffer<float> buffer(2, 128);
            auto play = [&](const juce::MidiMessage& m)
            {
                juce::MidiBuffer midi;
                if (m.getRawDataSize() > 0)
                    midi.addEvent(m, 0);
                buffer.clear();
                processor->processBlock(buffer, midi);
                processor->flushMappedControllerEventsSync();
            };
            play(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100))); // a key held: Panic from pad 5 would end it
            for (int i = 0; i < 4; ++i)
                play({});
            const int voices = processor->engineForTesting().activeVoiceCount();
            expect(voices > 0, "the key plays");
            for (const bool inSection : { false, true })
            {
                if (inSection)
                    model.openSlot(0, 1, 0); // a card clicked: the model in a section
                const auto view = model.view();
                const int section = model.section(), part = model.part(), revision = model.revision();
                for (int pad = 0; pad < 8; ++pad)
                {
                    play(juce::MidiMessage::noteOn(10, 36 + pad, static_cast<juce::uint8>(100)));
                    play(juce::MidiMessage::noteOff(10, 36 + pad));
                    expect(model.view() == view && model.section() == section && model.part() == part, "pad " + juce::String(pad + 1) + " moved nothing");
                }
                expectEquals(model.revision(), revision, "the model untouched");
                expectEquals(processor->engineForTesting().activeVoiceCount(), voices, "no note from a pad, and no Panic");
            }
            ControllerSetup::instance().useForTesting({});
        }

        beginTest("a_block_full_of_controller_moves_reaches_the_panel_and_an_overflow_is_counted");
        {
            ControllerMap map;
            map.link(Place::knob7, cc(21), Encoding::absolute);
            ControllerSetup::instance().useForTesting(map);

            auto processor = std::make_unique<SynthAudioProcessor>();
            processor->prepareToPlay(48000.0, 512);
            auto* seventh = processor->getInterfaceModel().controllerKnobParameter(7); // what knob 7 holds: Space on a free macro 7 (K10)
            seventh->setValueNotifyingHost(0.0f);
            juce::AudioBuffer<float> buffer(2, 512);

            // 200 moves in one block, up to the end stop: every one is there in order, so the knob ends at the top.
            juce::MidiBuffer sweep;
            for (int i = 0; i < 200; ++i)
                sweep.addEvent(juce::MidiMessage::controllerEvent(1, 21, juce::jmin(127, i)), i * 2);
            const auto droppedBefore = processor->getDroppedControllerEventCount();
            buffer.clear();
            processor->processBlock(buffer, sweep);
            processor->flushMappedControllerEventsSync();
            expectWithinAbsoluteError(seventh->getValue(), 1.0f, 1.0e-4f);
            expect(processor->getDroppedControllerEventCount() == droppedBefore, "nothing lost");

            // More than the queue holds (255) before the panel looks: the rest are counted, nothing breaks.
            juce::MidiBuffer flood;
            for (int i = 0; i < 300; ++i)
                flood.addEvent(juce::MidiMessage::controllerEvent(1, 21, i % 2 == 0 ? 100 : 101), i);
            buffer.clear();
            processor->processBlock(buffer, flood);
            expect(processor->getDroppedControllerEventCount() - droppedBefore == 45,
                   "dropped: " + juce::String(static_cast<juce::int64>(processor->getDroppedControllerEventCount() - droppedBefore)));
            processor->flushMappedControllerEventsSync();
            juce::MidiBuffer next;
            next.addEvent(juce::MidiMessage::controllerEvent(1, 21, 0), 0);
            buffer.clear();
            processor->processBlock(buffer, next);
            processor->flushMappedControllerEventsSync();
            expectWithinAbsoluteError(seventh->getValue(), 0.0f, 1.0e-4f, "the queue works on after an overflow");
            ControllerSetup::instance().useForTesting({});
        }
    }
};

static ControllerTests controllerTests;

/*
    D216: one note by two routes plays once (FL Studio's doubled delivery), and the MiniLab 3's ready setup in both its
    programs. Its own class: the test runner's stack frame is small in Debug.
*/
class ControllerRouteTests final : public juce::UnitTest
{
public:
    ControllerRouteTests() : juce::UnitTest("Controller routes", "CoolSynth") {}

    void runTest() override
    {
        using namespace coolsynth::midi;
        auto cc = [](int number, int channel = 1) { return ControlId { ControlId::Kind::cc, channel, number }; };

        beginTest("a second copy of a note within 3 ms is dropped, with one of its releases");
        {
            DuplicateNoteFilter filter;
            filter.prepare(48000.0); // 3 ms = 144 samples
            const auto on = juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100));
            const auto off = juce::MidiMessage::noteOff(1, 60);
            expect(! filter.isDuplicate(on, 1000), "the first copy plays");
            expect(filter.isDuplicate(juce::MidiMessage::noteOn(10, 60, static_cast<juce::uint8>(100)), 1000),
                   "the second, at the same moment and on another channel, does not");
            expect(filter.isDuplicate(off, 1200), "one release is the copy's");
            expect(! filter.isDuplicate(off, 1200), "the other is the key's own");
            expect(! filter.isDuplicate(on, 1000 + 144 + 1), "a new strike after the window plays");
            expect(! filter.isDuplicate(juce::MidiMessage::noteOn(1, 62, static_cast<juce::uint8>(90)), 1000),
                   "another note at the same moment is a chord");
            filter.noteTaken(36, 5000);
            expect(filter.isDuplicate(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(90)), 5010),
                   "a pad the panel took does not sound by the other route");
        }

        beginTest("a pad's copy by FL Studio's second route plays no note");
        {
            // FL with a MIDI port set delivers the pad twice: on its own channel (10, linked: the panel takes it) and
            // again through its routing to the selected channel, here on channel 1.
            ControllerMap map;
            map.link(Place::pad1, { ControlId::Kind::note, 10, 36 }, Encoding::absolute);
            ControllerSetup::instance().useForTesting(map);
            auto processor = std::make_unique<SynthAudioProcessor>();
            processor->prepareToPlay(48000.0, 256);
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == "Basic Saw")
                    processor->loadSoundIntoLayer(i, 0);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer both;
            both.addEvent(juce::MidiMessage::noteOn(10, 36, static_cast<juce::uint8>(100)), 10);
            both.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 10);
            processor->processBlock(buffer, both);
            processor->flushMappedControllerEventsSync();
            expectEquals(processor->engineForTesting().activeVoiceCount(), 0, "the pad plays no note by either route");
            expect(processor->getInterfaceModel().part() == 0, "and pad 1 switched no layer (D404)");

            // A key of that pitch a moment later is a key.
            juce::MidiBuffer key;
            key.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 200);
            processor->processBlock(buffer, key);
            expectEquals(processor->engineForTesting().activeVoiceCount(), 1, "the key plays");
            ControllerSetup::instance().useForTesting({});
        }

        beginTest("the first parameters a DAW sees are the sound's 8 macros, then Glide, Brightness, Space, Volume");
        {
            // DAWs that give a controller a plugin's first eight controls (Cubase's Quick Controls, Ableton's banks,
            // generic scripts) start here (D216): the sound's 8 macros (D380), then Glide, Brightness, Space, the master
            // volume.
            auto processor = std::make_unique<SynthAudioProcessor>();
            const auto& all = processor->getParameters();
            const juce::StringArray wanted { "macro1", "macro2", "macro3", "macro4", "macro5", "macro6", "macro7", "macro8",
                                             "pA.voice.glide", coolsynth::parameters::ids::brightness, coolsynth::parameters::ids::space,
                                             coolsynth::parameters::ids::volumeMaster };
            expect(all.size() > wanted.size());
            for (int i = 0; i < wanted.size() && i < all.size(); ++i)
            {
                auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(all[i]);
                expect(ranged != nullptr && ranged->getParameterID() == wanted[i],
                       "parameter " + juce::String(i + 1) + ": " + (ranged != nullptr ? ranged->getParameterID() : juce::String("?")));
            }
            expectEquals(all[0]->getName(32), juce::String("Macro 1"));
            expectEquals(all[7]->getName(32), juce::String("Macro 8"), "a free knob 5 to 8 is free: no default (WP40, D566)");
        }

        beginTest("a host sees the playing sound's macro names (D248, D380)");
        {
            auto processor = std::make_unique<SynthAudioProcessor>();
            auto* macro1 = processor->getParameters()[0];
            auto* macro6 = processor->getParameters()[5];
            int named = -1;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && named < 0; ++i)
                if (const auto& p = coolsynth::presets::getFactoryPreset(i); p.macroNames[0].isNotEmpty() && p.macroNames[1].isNotEmpty()
                                                                             && ! SynthAudioProcessor::isCombination(i))
                    named = i;
            expect(named >= 0, "a single-layer sound that names its macros");
            if (named >= 0)
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(named);
                processor->loadSoundIntoLayer(named, 0);
                processor->followMacroNames();
                expectEquals(macro1->getName(64), "1 " + preset.macroNames[0], preset.name);
                expect(processor->hostToHearOfNewNames(), "the host is told");
                expectEquals(macro6->getName(64), juce::String("Macro 6"), "a knob the sound does not name: a free 5 to 8 is free, no default (WP40, D566)");
                expectEquals(macro1->getName(6), ("1 " + preset.macroNames[0]).substring(0, 6), "cut to the host's length");

                processor->loadSoundIntoLayer(named, 1);
                processor->followMacroNames();
                expectEquals(macro6->getName(64), "6 " + preset.macroNames[1], "a sound in layer B names knobs 5 to 8");
                expectEquals(macro1->getName(64), "1 " + preset.macroNames[0], "and layer A keeps 1 to 4");
                // A project reopened: the names come back with the state, and a VST3 host hears of them after the load
                // (from the timer), not inside it, where Ableton Live ignores them.
                processor->emptyLayer(1);
                juce::MemoryBlock state;
                processor->getStateInformation(state);
                auto reopened = std::make_unique<SynthAudioProcessor>();
                reopened->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                expectEquals(reopened->getParameters()[0]->getName(64), "1 " + preset.macroNames[0], "the reopened project's names");
                expectEquals(reopened->getParameters()[5]->getName(64), juce::String("Macro 6"), "layer B emptied gave 5 to 8 back, free (WP40, D566)");
                expect(reopened->hostToHearOfNewNames(), "a VST3 host is told after the load");

                processor->emptyLayer(0);
                processor->followMacroNames();
                expectEquals(macro1->getName(64), juce::String("Macro 1"), "an emptied layer gives its knobs' names back");
            }
        }

        beginTest("the MiniLab 3's ready setup answers in its Arturia and its DAW program");
        {
            const auto* ml = readyProfile("arturia.minilab3");
            expect(ml != nullptr);
            if (ml != nullptr)
            {
                const auto& map = ml->map;
                for (int number : { 19, 116 })
                {
                    const auto* link = map.placeFor(cc(number));
                    expect(link != nullptr && link->place == Place::knob7, "knob 7 as CC " + juce::String(number));
                }
                for (int number : { 17, 31 })
                {
                    const auto* link = map.placeFor(cc(number));
                    expect(link != nullptr && link->place == Place::fader4, "fader 4 as CC " + juce::String(number));
                }
                const auto* turn = map.placeFor(cc(28));
                expect(turn != nullptr && turn->place == Place::mainTurn && turn->encoding == Encoding::offsetGap);
                expect(map.placeFor(cc(118)) != nullptr && map.placeFor(cc(118))->place == Place::mainPress);
                expect(map.placeFor(cc(27)) != nullptr && map.placeFor(cc(27))->place == Place::shift);
                expect(map.linkOf(Place::knob7) != nullptr && map.linkOf(Place::knob7)->control == cc(19, 0),
                       "the panel names the Arturia program's control first");

                // Kept whole when saved and read back (a place with two controls).
                const auto copy = ControllerMap::fromVar(juce::JSON::parse(juce::JSON::toString(map.toVar())));
                expectEquals(static_cast<int>(copy.places.size()), static_cast<int>(map.places.size()));
                expect(copy.placeFor(cc(116)) != nullptr && copy.placeFor(cc(19)) != nullptr);
            }
            // The DAW program's main knob: 65 one click right, 62 one click left (63 never comes).
            expectEquals(relativeSteps(Encoding::offsetGap, 65), 1);
            expectEquals(relativeSteps(Encoding::offsetGap, 66), 2);
            expectEquals(relativeSteps(Encoding::offsetGap, 62), -1);
            expectEquals(relativeSteps(Encoding::offsetGap, 61), -2);

            // Learning a place still gives it one control.
            ControllerMap learned = ml != nullptr ? ml->map : ControllerMap {};
            learned.link(Place::knob7, cc(50), Encoding::absolute);
            expect(learned.placeFor(cc(19)) == nullptr && learned.placeFor(cc(116)) == nullptr, "both old controls let go");
        }
    }
};

static ControllerRouteTests controllerRouteTests;

/*
    D216, D447 (WP11 bundle 4): the cards' pages of 8 as CLAP remote control pages, which a CLAP host puts on a
    controller's eight knobs: the Macros page, every filled card of both layers, the master's effects.
*/
class RemoteControlPageTests final : public juce::UnitTest
{
public:
    RemoteControlPageTests() : juce::UnitTest("CLAP remote control pages", "CoolSynth") {}

    void runTest() override
    {
        using coolsynth::ui::InterfaceModel;
        auto processor = std::make_unique<SynthAudioProcessor>();
        auto& model = processor->getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        beginTest("the Macros page first, then each filled card of both layers in the rack's order, then the master's effects; 8 a page");
        {
            // layer B with a source, so both layers have cards
            auto* bSource = dynamic_cast<juce::AudioParameterChoice*>(processor->getValueTreeState().getParameter("pB.g1.type"));
            expect(bSource != nullptr);
            if (bSource == nullptr)
                return;
            bSource->setValueNotifyingHost(bSource->convertTo0to1(1.0f));
            const auto pages = coolsynth::plugin::remotePages(model);
            expect(! pages.empty());
            if (pages.empty())
                return;
            expectEquals(pages[0].section, juce::String("Macros"));
            expectEquals(pages[0].name, juce::String("Macros"));
            for (std::size_t knob = 0; knob < 8; ++knob)
                expectEquals(pages[0].parameterIds[knob], "macro" + juce::String(static_cast<int>(knob) + 1));
            // the expected list, card by card, from the model's own pages
            juce::StringArray expected { "Macros/Macros" };
            for (int layer = 0; layer < 2; ++layer)
                for (const auto& card : model.cardsOf(layer))
                    for (const auto& page : model.knobPagesOf(card))
                        expected.add(model.cardWhere(card) + "/" + page.name);
            for (const auto& card : model.masterCards())
                for (const auto& page : model.knobPagesOf(card))
                    expected.add(model.cardWhere(card) + "/" + page.name);
            juce::StringArray got;
            juce::Array<std::uint32_t> ids;
            bool blank = false, bothLayers[2] { false, false }, numbered = true;
            for (const auto& page : pages)
            {
                got.add(page.section + "/" + page.name);
                for (const auto& id : page.parameterIds)
                {
                    expect(id.isEmpty() || processor->getValueTreeState().getParameter(id) != nullptr, page.section + " / " + page.name + ": " + id);
                    blank = blank || id.isEmpty();
                }
                expect(! ids.contains(page.id), "a page id once: " + page.section + " / " + page.name);
                ids.add(page.id);
                bothLayers[0] = bothLayers[0] || page.section.startsWith("A" + dot);
                bothLayers[1] = bothLayers[1] || page.section.startsWith("B" + dot);
                if (page.section != "Macros")
                    numbered = numbered && page.name.getTrailingIntValue() >= 1;
            }
            expectEquals(got.joinIntoString(" | "), expected.joinIntoString(" | "));
            expect(bothLayers[0] && bothLayers[1], "both layers' cards, whichever is in view");
            expect(numbered, "each card's pages by its type and number: Ladder 1, Ladder 2");
            // 0.11.0 (WP34, D522, bundle 2): the Amp card is Amp EG, the Notes card's place EG, then Voices with the
            // Notes page's settings; 0.34.0 (D664): Amp Env and Filter Env
            expect(got.contains("A" + dot + "Amp Env/Amp Env 1") && got.contains("B" + dot + "Filter Env/Filter Env 1") && got.contains("A" + dot + "Voices/Voices 1")
                       && got.contains("B" + dot + "Voices/Voices 1"),
                   got.joinIntoString(" | "));
            expect(blank, "a knob a page leaves blank is empty");
            logMessage(juce::String(static_cast<int>(pages.size())) + " pages: " + got.joinIntoString(" | ").substring(0, 400));
        }

        beginTest("the page of the card the knobs follow is the one the host is told; the Macros page with the lid closed");
        {
            auto pages = coolsynth::plugin::remotePages(model);
            processor->getViewState().lidOpen = false;
            expectEquals(coolsynth::plugin::openRemotePage(model, pages), 0, "the lid closed: Macros");
            processor->getViewState().lidOpen = true;
            // a card of more than one page
            InterfaceModel::KnobsCard longCard;
            for (const auto& card : model.cardsOf(0))
                if (longCard.none() && model.knobPagesOf(card).size() > 1 && ! card.amp && ! card.notes && ! card.voices) // 0.11.0 (WP34 bundle 2): a slot
                    longCard = card;
            expect(! longCard.none(), "a card of two pages in the sound");
            if (! longCard.none())
            {
                model.openSlot(longCard.layer, longCard.section, longCard.slot);
                int open = coolsynth::plugin::openRemotePage(model, pages);
                expect(open >= 0 && pages[static_cast<std::size_t>(open)].section == model.cardWhere(longCard)
                           && pages[static_cast<std::size_t>(open)].parameterIds == model.controllerPage().ids,
                       "its first page");
                model.stepControllerPage(1, true);
                const int second = coolsynth::plugin::openRemotePage(model, pages);
                expect(second == open + 1 && pages[static_cast<std::size_t>(second)].name.endsWith(" 2"), "its second page");
            }
            processor->getViewState().lidOpen = false;
        }

        beginTest("the host's fill gives the parameters themselves, and nullptr in a blank");
        {
            juce::String section, nameText;
            std::uint32_t id = 0;
            std::array<juce::AudioProcessorParameter*, CLAP_REMOTE_CONTROLS_COUNT> knobs {};
            const auto count = processor->remoteControlsPageCount();
            expect(count > 1);
            expect(processor->remoteControlsPageFill(0, section, id, nameText, knobs));
            expect(section == "Macros" && nameText == "Macros");
            auto* macro1 = dynamic_cast<juce::RangedAudioParameter*>(knobs[0]);
            expect(macro1 != nullptr && macro1->getParameterID() == "macro1");
            bool sawBlank = false;
            for (std::uint32_t page = 0; page < count && ! sawBlank; ++page)
                if (processor->remoteControlsPageFill(page, section, id, nameText, knobs))
                    for (auto* knob : knobs)
                        sawBlank = sawBlank || knob == nullptr;
            expect(sawBlank, "a blank is nullptr");
            expect(! processor->remoteControlsPageFill(100000, section, id, nameText, knobs), "no such page");
            expect(! processor->madeByHostOrApp(), "a test is a test, not a CLAP plugin");
        }
    }
};

static RemoteControlPageTests remoteControlPageTests;

/*
    WP11 bundle 4 (D447, D448): a controller's eight knobs hold the open card's settings eight a page, or the macros with
    the lid closed; the Page button and Shift with the browse knob page; the ready profiles and the guided setup's steps.
*/
class ControllerPagesTests final : public juce::UnitTest
{
public:
    ControllerPagesTests() : juce::UnitTest("Controller pages of 8", "CoolSynth") {}

    void runTest() override
    {
        using coolsynth::midi::ControllerMap;
        using coolsynth::midi::ControllerSetup;
        using coolsynth::midi::ControlId;
        using coolsynth::midi::Encoding;
        using coolsynth::midi::Place;
        using coolsynth::ui::InterfaceModel;
        namespace mk = coolsynth::ui::mainKnobs;
        auto processor = std::make_unique<SynthAudioProcessor>();
        auto& model = processor->getInterfaceModel();
        auto& state = processor->getValueTreeState();

        beginTest("Pages of 8 for every type: the four main knobs on knobs 1-4, the rest after, blanks past the last");
        {
            struct Slot { const char* prefix; mk::Kind kind; InterfaceModel::KnobsCard card; };
            const Slot slots[] { { "pA.g1", mk::Kind::source, { 0, 0, 0, false, false } },
                                 { "pA.p1", mk::Kind::filter, { 0, 1, 0, false, false } },
                                 { "pA.i1", mk::Kind::effect, { 0, 3, 0, false, false } },
                                 { "f1", mk::Kind::effect, { 0, 3, 6, false, false } } };
            int types = 0, twoPages = 0;
            for (const auto& slot : slots)
            {
                auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(juce::String(slot.prefix) + ".type"));
                expect(type != nullptr, slot.prefix);
                if (type == nullptr)
                    continue;
                for (int t = 1; t < type->choices.size(); ++t)
                {
                    if (! coolsynth::parameters::v3::offersType(*type, t)) // 0.21.0 (D590): the retired sources have no card
                        continue;
                    type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(t)));
                    auto settings = mk::settingsOf(state, slot.kind, slot.prefix, type->getCurrentChoiceName());
                    // 0.34.0 (D664): P1's pages as its card, without the Env knob (Env Amount is the Filter Env card's
                    // alone; WP34 bundle 2 had it second)
                    std::vector<mk::Setting> order(settings.main.begin(), settings.main.end());
                    order.insert(order.end(), settings.rest.begin(), settings.rest.end());
                    const auto pages = model.knobPagesOf(slot.card);
                    const auto where = juce::String(slot.prefix) + " " + type->getCurrentChoiceName();
                    expect(! pages.empty(), where);
                    expectEquals(static_cast<int>(pages.size()), static_cast<int>((order.size() + 7) / 8), where + ": pages");
                    for (std::size_t i = 0; i < pages.size() * 8; ++i)
                    {
                        const auto& id = pages[i / 8].ids[i % 8];
                        expectEquals(id, i < order.size() ? order[i].id : juce::String(), where + " knob " + juce::String(static_cast<int>(i % 8) + 1)
                                                                                            + " of page " + juce::String(static_cast<int>(i / 8) + 1));
                    }
                    for (std::size_t n = 0; n < pages.size(); ++n)
                        expectEquals(pages[n].name, type->getCurrentChoiceName() + " " + juce::String(static_cast<int>(n) + 1));
                    ++types;
                    twoPages += pages.size() > 1 ? 1 : 0;
                }
                type->setValueNotifyingHost(static_cast<juce::RangedAudioParameter*>(type)->getDefaultValue());
            }
            logMessage(juce::String(types) + " types paged, " + juce::String(twoPages) + " of them on more than one page");
            expect(types > 30 && twoPages > 0);
            const auto amp = model.knobPagesOf({ 0, -1, -1, true, false });
            // 0.11.0 (WP34): the Amp card is Amp EG (Env 1's 17 places), the Notes card's place the EG card (Env 2's 14)
            namespace pv3 = coolsynth::parameters::v3;
            if (! amp.empty())
            {
                expectEquals(amp[0].ids[0], pv3::envelopeParameterId(pv3::Part::a, 1, "attack"), "Amp EG's knob 1: Env 1's Attack");
                expectEquals(amp[0].name, juce::String("Amp Env 1")); // 0.34.0 (D664): "Amp EG 1" before
            }
            const auto eg = model.knobPagesOf({ 0, -1, -1, false, true });
            expectEquals(static_cast<int>(eg.size()), 2, "the EG card: 16 settings, two pages");
            if (! eg.empty())
            {
                expectEquals(eg[0].ids[0], pv3::envelopeParameterId(pv3::Part::a, 2, "attack"), "EG's knob 1: Env 2's Attack");
                // 0.18.1: EG int third (the first filter's Env); 0.19.0 (D582): Target fourth, Sustain fifth, Release sixth;
                // Delay moves to page 2
                expectEquals(eg[0].ids[2], pv3::voiceParameterId(pv3::Part::a, "env2ToP1"), "EG's knob 3: EG int");
                expectEquals(eg[0].labels[2], juce::String("Env Amount"), "named Env Amount (0.34.0, D664; EG int before)");
                expectEquals(eg[0].ids[3], pv3::voiceParameterId(pv3::Part::a, "env2Target"), "EG's knob 4: Target");
                expectEquals(eg[0].labels[3], juce::String("Target"), "named Target");
                expectEquals(eg[0].ids[4], pv3::envelopeParameterId(pv3::Part::a, 2, "sustain"), "EG's knob 5: Sustain");
                expectEquals(eg[0].ids[5], pv3::envelopeParameterId(pv3::Part::a, 2, "release"), "EG's knob 6: Release");
                if (eg.size() > 1)
                    expectEquals(eg[1].ids[0], pv3::envelopeParameterId(pv3::Part::a, 2, "delay"), "page 2 starts with Delay");
            }
        }

        beginTest("The lid closed, the knobs hold the 8 macros; open, the open card's page");
        {
            processor->getViewState().lidOpen = false;
            model.openSlot(0, 1, 0);
            expect(model.controllerCard().none());
            for (int k = 1; k <= 8; ++k) // the eight knobs themselves; a free 5 to 8 moves its default through its own (WP31)
                expectEquals(model.controllerPage().ids[static_cast<std::size_t>(k - 1)], "macro" + juce::String(k));
            expectEquals(model.knobPagesOf({}).front().ids[7], juce::String("macro8"), "the host's Macros page keeps the macros");
            auto* macro3 = state.getParameter("macro3");
            macro3->setValueNotifyingHost(0.5f);
            model.turnKnobFromDevice(3, 2, false);
            expect(macro3->getValue() > 0.5f, "knob 3 turns macro 3");
            processor->getViewState().lidOpen = true;
            expect(model.controllerCard() == model.knobsCard() && ! model.controllerCard().none(), "the card");
            expectEquals(model.cardWhere(model.controllerCard()).upToFirstOccurrenceOf(" ", false, false), juce::String("A"));
        }

        beginTest("Paging inside a card: the Page button steps on and round; Shift with the browse knob steps and stops");
        {
            // a source with more than eight settings
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.g1.type"));
            int longType = -1;
            for (int t = 1; t < type->choices.size() && longType < 0; ++t)
            {
                type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(t)));
                if (model.knobPagesOf({ 0, 0, 0, false, false }).size() >= 2)
                    longType = t;
            }
            expect(longType > 0, "a source of two pages");
            ControllerMap map;
            const auto cc = [](int number) { return ControlId { ControlId::Kind::cc, 1, number }; };
            map.link(Place::page, cc(20), Encoding::absolute);
            map.link(Place::mainTurn, cc(114), Encoding::binaryOffset);
            map.link(Place::shift, cc(27), Encoding::absolute);
            map.link(Place::knob5, cc(75), Encoding::binaryOffset);
            ControllerSetup::instance().useForTesting(map);
            auto& input = processor->getControllerInput();
            const auto send = [&](int number, int value) { input.handle({ cc(number), value, false }); };
            processor->getViewState().lidOpen = true;
            model.openSlot(0, 0, 0);
            const int count = model.controllerPageCount();
            expectEquals(model.controllerPageIndex(), 0);
            send(20, 127);
            expectEquals(model.controllerPageIndex(), 1, "the Page button: the next page");
            for (int i = 1; i < count; ++i)
                send(20, 127);
            expectEquals(model.controllerPageIndex(), 0, "and round to the first");
            send(27, 127); // Shift held
            send(114, 65);
            expectEquals(model.controllerPageIndex(), 1, "Shift with the browse knob: the next page");
            for (int i = 0; i < count + 2; ++i)
                send(114, 65);
            expectEquals(model.controllerPageIndex(), count - 1, "and it stops at the last");
            expect(model.knobsCard() == InterfaceModel::KnobsCard { 0, 0, 0, false, false }, "the card stayed");
            send(27, 0);
            // knob 5 on the page moves the page's fifth setting
            const auto page = model.controllerPage();
            if (auto* fifth = page.ids[4].isNotEmpty() ? state.getParameter(page.ids[4]) : nullptr)
            {
                const float before = fifth->getValue();
                for (int i = 0; i < 12; ++i)
                    send(75, 65);
                expect(fifth->getValue() != before, "knob 5: " + page.ids[4]);
            }
            send(114, 65); // Shift let go: the browse knob steps the card again
            expect(! (model.knobsCard() == InterfaceModel::KnobsCard { 0, 0, 0, false, false }), "the next card");
            model.openSlot(0, 0, 0);
            expectEquals(model.controllerPageIndex(), count - 1, "each card keeps its page");
            ControllerSetup::instance().useForTesting({});
            type->setValueNotifyingHost(static_cast<juce::RangedAudioParameter*>(type)->getDefaultValue());
        }

        beginTest("The ready profiles: knobs 1-8 are the page's; the Circuit's macros CC 80-87 on channels 1 and 2");
        {
            expectEquals(coolsynth::midi::placeName(Place::knob5), juce::String("Knob 5"));
            expectEquals(coolsynth::midi::placeName(Place::knob8), juce::String("Knob 8"));
            expectEquals(coolsynth::midi::placeName(Place::page), juce::String("Page button"));
            expect(coolsynth::midi::isButtonPlace(Place::page));
            expect(coolsynth::midi::placeFromKey("page") == Place::page);
            const auto* circuit = coolsynth::midi::readyProfile("novation.circuit");
            expect(circuit != nullptr, "a Circuit profile");
            if (circuit != nullptr)
            {
                for (int channel : { 1, 2 })
                    for (int k = 1; k <= 8; ++k)
                    {
                        const auto* link = circuit->map.placeFor({ ControlId::Kind::cc, channel, 79 + k });
                        expect(link != nullptr && link->place == coolsynth::midi::knobPlace(k) && link->encoding == Encoding::absolute,
                               "CC " + juce::String(79 + k) + " ch " + juce::String(channel));
                    }
                expect(circuit->map.placeFor({ ControlId::Kind::cc, 3, 80 }) == nullptr, "not on channel 3");
                expect(coolsynth::midi::readyProfileForPorts({ "Circuit Tracks" }) == circuit);
                expect(coolsynth::midi::readyProfileForPorts({ "Circuit Rhythm" }) == nullptr, "not another Circuit");
            }
        }

        beginTest("The guided setup's 17 steps: Knob 1 to 8 first, then the browse knob and the Page button (K14, 0.9.6)");
        {
            namespace card = coolsynth::ui::controllerCard;
            const auto steps = card::guidedSteps();
            expectEquals(static_cast<int>(steps.size()), 17);
            juce::StringArray names;
            for (auto place : steps)
                names.add(card::guidedStepLines(place)[0]);
            expectEquals(names.joinIntoString(", "), juce::String("Knob 1, Knob 2, Knob 3, Knob 4, Knob 5, Knob 6, Knob 7, Knob 8, Browse knob, Browse knob press, "
                                                                  "Page button, Layer A, Layer B, FX Mix, Volume, Shift, Back")); // WP37: FX send; 0.34.0 (D664): FX Mix
            expect(card::guidedStepLines(Place::page)[1].contains("Skip"), "the Page button step says it may be skipped");
        }
    }
};

static ControllerPagesTests controllerPagesTests;

/*
    K8 and TODO 59 (0.9.2): MIDI learn and the guided setup hear the MiniLab 3 while its own driver drives it. Every
    message enters where the device's do, the driver's MIDI callback (a driver made for tests, which opens no port), with
    what the MiniLab sends in its DAW program (midi/MiniLab3Protocol.h, tested on the device: knobs CC 86 to 117 counting
    0-127, the browse knob CC 28 65 right and 62 left, its press CC 118). The MCP's `controller` tool goes round the
    driver, which is why the old tests passed while the MiniLab did nothing.
*/
class ControllerMiniLabLearnTests final : public juce::UnitTest
{
public:
    ControllerMiniLabLearnTests() : juce::UnitTest("Controller: the MiniLab 3 driver, MIDI learn and the guided setup (K8)", "CoolSynth") {}

    void runTest() override
    {
        using namespace coolsynth::midi;
        namespace ml = coolsynth::midi::minilab3;
        auto cc = [](int number, int channel = 1) { return ControlId { ControlId::Kind::cc, channel, number }; };
        auto& setup = ControllerSetup::instance();
        setup.useForTesting({});
        auto processor = std::make_unique<SynthAudioProcessor>();
        auto& model = processor->getInterfaceModel();
        auto& state = processor->getValueTreeState();
        processor->getViewState().lidOpen = false;
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(model, *processor, coolsynth::ui::MiniLab3Driver::ForTesting {});
        const auto send = [&driver](int number, int value) { driver->feedForTesting(juce::MidiMessage::controllerEvent(1, number, value)); };
        std::optional<ControllerSetup::Heard> heard;
        const auto keep = [&heard](const ControllerSetup::Heard& h) { heard = h; };

        beginTest("MIDI learn hears the MiniLab's knob 1 (CC 86) through its driver, and the knob moves nothing meanwhile");
        {
            auto* macro1 = state.getParameter("macro1");
            macro1->setValueNotifyingHost(0.5f);
            setup.learn(&processor->getControllerInput(), ControllerSetup::Expect::turn, keep);
            for (int v : { 64, 65, 66, 67, 68, 67, 66, 65 })
                send(ml::knobControllers[0], v);
            setup.finishLearningNow();
            expect(heard.has_value() && heard->control == cc(86) && ! heard->button,
                   "heard: " + (heard.has_value() ? heard->control.describe() : juce::String("nothing")));
            expectWithinAbsoluteError(macro1->getValue(), 0.5f, 1.0e-6f, "knob 1's macro did not move while the learn listened");
            setup.stopAllLearning();
        }

        beginTest("The guided setup's browse knob step hears the browse knob (CC 28) as the MiniLab sends it, and the list does not move");
        {
            heard.reset();
            const int before = model.revision();
            setup.learn(&processor->getControllerInput(), ControllerSetup::Expect::turn, keep);
            for (int v : { 65, 65, 65, 62, 62, 62 })
                send(ml::mainTurnController, v);
            setup.finishLearningNow();
            expect(heard.has_value() && heard->control == cc(28), "heard: " + (heard.has_value() ? heard->control.describe() : juce::String("nothing")));
            expect(heard.has_value() && heard->encoding == Encoding::offsetGap, "learned as 65 right, 62 left (one step each), not 64 +/- steps");
            expectEquals(model.revision(), before, "the list's cursor did not move under the setup");
            setup.stopAllLearning();
        }

        beginTest("The browse knob press step hears the browse knob's press (CC 118), and no sound loads");
        {
            heard.reset();
            const auto soundBefore = processor->nameInWork();
            setup.learn(&processor->getControllerInput(), ControllerSetup::Expect::press, keep);
            send(ml::mainPressController, 127);
            send(ml::mainPressController, 0);
            setup.finishLearningNow();
            expect(heard.has_value() && heard->control == cc(118) && heard->button, "heard the press");
            expectEquals(processor->nameInWork(), soundBefore, "the sound stayed");
            setup.stopAllLearning();
        }

        beginTest("A learned setting on the MiniLab's knob 1 acts while the driver drives it; knob 1's own place waits");
        {
            ControllerMap map;
            map.name = "Your controller";
            map.link(coolsynth::parameters::ids::brightness, cc(86), Encoding::absolute);
            setup.useForTesting(map);
            auto* brightness = state.getParameter(coolsynth::parameters::ids::brightness);
            auto* macro1 = state.getParameter("macro1");
            brightness->setValueNotifyingHost(0.5f);
            macro1->setValueNotifyingHost(0.5f);
            send(ml::knobControllers[0], 60);
            send(ml::knobControllers[0], 90);
            expect(brightness->getValue() > 0.5f, "Brightness moved: " + juce::String(brightness->getValue()));
            expectWithinAbsoluteError(macro1->getValue(), 0.5f, 1.0e-6f, "macro 1 did not");
            // knob 2, not learned, still turns what it holds (macro 2 with the lid closed)
            auto* macro2 = state.getParameter("macro2");
            macro2->setValueNotifyingHost(0.5f);
            send(ml::knobControllers[1], 60);
            send(ml::knobControllers[1], 64);
            expect(macro2->getValue() > 0.5f, "knob 2 still the driver's: " + juce::String(macro2->getValue()));
            setup.useForTesting({});
        }

        beginTest("The browse knob learned with the driver off: 62 is one step left, so left turns go one at a time");
        {
            expect(guessEncoding({ 65, 65, 65, 62, 62, 62 }) == Encoding::offsetGap);
            expect(guessEncoding({ 65, 65, 66, 62, 62, 61 }) == Encoding::offsetGap, "a faster turn too");
            expect(guessEncoding({ 65, 65, 66, 65, 63, 63, 62 }) == Encoding::binaryOffset, "a knob that sends 63 is 64 +/- steps");
            expectEquals(relativeSteps(Encoding::offsetGap, 62), -1);
        }

        beginTest("0.9.6 (TODO 62): a turn is guessed only once it went both ways; one way only waits and asks for the other");
        {
            expect(! turnedBothWays({ 62, 61, 62, 61 }), "left only, fast: no guess yet (it read as the offset's gap)");
            expect(! turnedBothWays({ 65, 65, 66 }), "right only");
            expect(! turnedBothWays({ 1, 1, 2 }) && ! turnedBothWays({ 127, 126 }), "two's complement one way");
            expect(turnedBothWays({ 65, 65, 62, 62 }) && turnedBothWays({ 1, 1, 127, 127 }) && turnedBothWays({ 1, 2, 65, 66 }), "both ways, each kind");
            auto& learner = ControllerSetup::instance();
            learner.useForTesting({});
            auto input = std::make_unique<SynthAudioProcessor>();
            std::optional<ControllerSetup::Heard> got;
            juce::String said;
            learner.learn(&input->getControllerInput(), ControllerSetup::Expect::turn, [&got](const ControllerSetup::Heard& h) { got = h; },
                          [&said](const juce::String& w) { said = w; });
            for (int v : { 62, 62, 61, 61, 62, 62 }) // a fast left turn: it repeats, and sends no 63
                learner.hear({ cc(28), v, false }, &input->getControllerInput());
            learner.finishLearningNow();
            expect(! got.has_value(), "left only: still listening");
            expect(learner.isLearning(), "the learn goes on");
            expect(said.contains("Now the other way"), "and asks for the other way: " + said);
            for (int v : { 65, 65, 66 })
                learner.hear({ cc(28), v, false }, &input->getControllerInput());
            learner.finishLearningNow();
            expect(got.has_value() && got->control == cc(28), "both ways: learned");
            learner.stopAllLearning();
            learner.useForTesting({});
        }

        beginTest("Another program has the MiniLab's port: the app says nothing arrives, a plugin that keys still play");
        {
            const auto app = coolsynth::ui::MiniLab3Driver::busyWords(false);
            const auto plugin = coolsynth::ui::MiniLab3Driver::busyWords(true);
            expect(! app.containsIgnoreCase("notes only"), "the app: " + app);
            expect(app.containsIgnoreCase("another app"), app);
            expect(plugin.containsIgnoreCase("keys"), "a plugin: " + plugin);
        }
        driver.reset();
        setup.useForTesting({});
    }
};

static ControllerMiniLabLearnTests controllerMiniLabLearnTests;

/*
    U1 and K9 (0.9.2): on a fresh install every MIDI input is opened, as Vital's standalone and Logic do, and each newly
    plugged one; an input the player switched off stays off. A known controller is announced "detected and mapped" only
    while its input is open. No device is opened here: the decision is pure, and the setup is told the open inputs by
    name as the app tells it.
*/
class ControllerInputsTests final : public juce::UnitTest
{
public:
    ControllerInputsTests() : juce::UnitTest("Controller: MIDI inputs on a fresh install (U1, K9)", "CoolSynth") {}

    void runTest() override
    {
        using namespace coolsynth::midi;
        namespace ml = coolsynth::midi::minilab3;
        const auto info = [](const char* portName, const char* id) { return juce::MidiDeviceInfo(portName, id); };

        beginTest("A fresh install opens every input but the MiniLab's port its driver takes and a Mackie port");
        {
            const juce::Array<juce::MidiDeviceInfo> plugged { info("MPK mini 3", "a"), info("loopMIDI Port", "b"),
                                                              info("Minilab3 MIDI", "c"), info("MIDIIN3 (Minilab3 MCU/HUI)", "d") };
            const auto leave = [](const juce::MidiDeviceInfo& d) { return ml::isDawPort(d.name) || isControlSurfacePort(d.name); };
            const auto first = inputsToOpen(plugged, {}, leave);
            expectEquals(first.open.joinIntoString(","), juce::String("a,b"));
            expectEquals(first.known.joinIntoString(","), juce::String("MPK mini 3,loopMIDI Port"));

            beginTest("The next start: only a newly plugged input opens; one switched off stays off");
            const juce::Array<juce::MidiDeviceInfo> later { info("MPK mini 3", "a"), info("loopMIDI Port", "b"), info("Launchkey Mini MK3 MIDI", "e") };
            const auto next = inputsToOpen(later, first.known, leave);
            expectEquals(next.open.joinIntoString(","), juce::String("e"), "the Launchkey alone; the MPK and loopMIDI keep the player's choice");
            expect(next.known.contains("Launchkey Mini MK3 MIDI") && next.known.contains("MPK mini 3"));
            const auto unplugged = inputsToOpen({ info("loopMIDI Port", "b") }, next.known, leave);
            expect(unplugged.open.isEmpty() && unplugged.known.contains("MPK mini 3"), "an unplugged input is still known: plugged back, it keeps its choice");

            beginTest("0.9.6 (TODO 62): the first start after 0.9.0, which kept no list, opens nothing more; every input is seen");
            const auto upgraded = inputsToOpen(plugged, {}, leave, true);
            expect(upgraded.open.isEmpty(), "only those the saved device state had on: " + upgraded.open.joinIntoString(","));
            expectEquals(upgraded.known.joinIntoString(","), juce::String("MPK mini 3,loopMIDI Port"), "each present input seen");
            const auto afterUpgrade = inputsToOpen(later, upgraded.known, leave);
            expectEquals(afterUpgrade.open.joinIntoString(","), juce::String("e"), "a later new input opens as on any start");
        }

        beginTest("A known controller listed but not open is not announced; open, it is detected and mapped");
        {
            auto& setup = ControllerSetup::instance();
            setup.useForTesting({});
            setup.setOpenInputs({});
            const int notices = setup.noticeSerial();
            setup.lookAmongForTesting({ "MPK mini 3" });
            expect(setup.origin() == ControllerSetup::Origin::none, "not mapped while its input is closed");
            expectEquals(setup.noticeSerial(), notices, "and nothing said");
            expect(! setup.anyInputOpen(), "no input open in the app");
            setup.setOpenInputs({ "MPK mini 3" });
            setup.lookAmongForTesting({ "MPK mini 3" });
            expect(setup.origin() == ControllerSetup::Origin::found, "found once open");
            expect(setup.noticeSerial() > notices && setup.noticeText().contains("detected and mapped"), setup.noticeText());
            expect(setup.anyInputOpen());
            setup.forgetOpenInputsForTesting();
            setup.useForTesting({});
            expect(setup.anyInputOpen(), "a plugin: the host routes, so true");
        }
    }
};

static ControllerInputsTests controllerInputsTests;

/*
    K10 (0.9.2, D467 A): with the lid closed a free macro (no name, no routing reads it) hands its controller knob to
    an Always knob, knob 5 Glide, 6 Brightness, 7 Space, 8 Volume; a macro the sound names keeps its knob; the lid open
    gives the knobs to the card. Entered through the MiniLab's driver with its knobs' DAW messages. The host's own pages
    keep the macros (no saved or automated thing changes).
*/
class ControllerFreeMacroTests final : public juce::UnitTest
{
public:
    ControllerFreeMacroTests() : juce::UnitTest("Controller: knobs 5 to 8 on a free macro (K10)", "CoolSynth") {}

    void runTest() override
    {
        using namespace coolsynth::midi;
        namespace ml = coolsynth::midi::minilab3;
        namespace pv = coolsynth::parameters::v3;
        auto& setup = ControllerSetup::instance();
        setup.useForTesting({});
        auto processor = std::make_unique<SynthAudioProcessor>();
        int supersaw = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                supersaw = i;
        processor->setCurrentProgram(juce::jmax(0, supersaw));
        processor->getViewState().lidOpen = false;
        auto& model = processor->getInterfaceModel();
        auto& state = processor->getValueTreeState();
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(model, *processor, coolsynth::ui::MiniLab3Driver::ForTesting {});
        // a knob's count: the first value is where it stands, the next the clicks turned (D200)
        const auto turn = [&driver, &processor](int knob, int from, int to)
        {
            for (int v : { from, to })
                driver->feedForTesting(juce::MidiMessage::controllerEvent(1, ml::knobControllers[static_cast<std::size_t>(knob - 1)], v));
            processor->mirrorPinsForTesting(); // the next audio block hands a knob's write to its setting (WP31)
        };
        const auto value = [&state](const juce::String& id) { return state.getParameter(id)->getValue(); };
        const auto glideId = pv::voiceParameterId(pv::Part::a, "glide");
        const juce::String volumeId = coolsynth::parameters::ids::volumeMaster;

        // 0.10.3 (WP31, Part 14 A) made the free knob 5 to 8 its default everywhere; 0.14.0 (WP40, D566): the defaults
        // went, a free knob 5 to 8 moves nothing of the sound, on the controller as on the panel
        beginTest("Supersaw, lid closed: knobs 5 to 8 free, Glide, Brightness, Space and Volume untouched (WP40)");
        expect(supersaw >= 0, "Supersaw");
        {
            const std::array<juce::String, 4> handed { glideId, coolsynth::parameters::ids::brightness, coolsynth::parameters::ids::space, volumeId };
            for (int k = 5; k <= 8; ++k)
            {
                const auto& id = handed[static_cast<std::size_t>(k - 5)];
                const float before = value(id);
                turn(k, 60, k == 8 ? 54 : 66);
                expectEquals(value(id), before, juce::String("knob ") + juce::String(k) + " left " + id + " alone");
                expectEquals(model.controllerKnob(k).name, juce::String("Free"), "the MiniLab's screen says Free");
                expect(model.knobTarget(k) == nullptr, "knob " + juce::String(k) + " has no default");
            }
            const float warmth = value("macro1");
            turn(1, 60, 64);
            expect(value("macro1") != warmth, "knob 1 still turns Warmth, a macro the sound names");
            expectEquals(model.knobPagesOf({}).front().ids[4], juce::String("macro5"), "the host's Macros page keeps macro 5");
        }

        beginTest("A macro the sound names keeps its knob; an open card takes the knobs, the lid open with none does not (0.9.6)");
        {
            processor->renameMacro(4, "Drive");
            const float glide = value(glideId), macro5 = value("macro5");
            turn(5, 66, 72); // on from where knob 5 stands
            expect(value("macro5") != macro5, "macro 5, named, moved");
            expectEquals(value(glideId), glide, "Glide stayed");
            expect(model.knobTarget(5) == nullptr);
            expect(model.knobTarget(6) == nullptr, "each knob decided alone: 6 free (WP40)");
            // 0.9.6 (TODO 62): the hand-off follows the card, not the lid: the lid open with no card open keeps it
            processor->getViewState().lidOpen = true;
            model.openHomeFor(0);
            expectEquals(model.controllerKnob(6).name, juce::String("Free"), "the lid open, no card: knob 6 still free (WP40)");
            model.openSlot(0, 1, 1); // A's P2, a card open
            expect(model.controllerKnob(6).name != "Free", "a card open: the card's");
            model.openHomeFor(0);
            processor->getViewState().lidOpen = false;
        }
        driver.reset();
        processor.reset();
        setup.useForTesting({});
    }
};

static ControllerFreeMacroTests controllerFreeMacroTests;
