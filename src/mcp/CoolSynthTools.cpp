#include "CoolSynthTools.h"
#include "SynthLookups.h"

#include <algorithm>
#include <set>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "diagnostics/FlightRecorder.h"
#include "interface/ComputerKeys.h"
#include "interface/ControllerInput.h"
#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/OwnFiles.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/FileNoteNames.h"
#include "synth/v3/UserLibrary.h"
#include "screen/ScreenView.h"
#include "screen/WindowPicture.h"

namespace coolsynth::mcp
{
    namespace
    {
        namespace pv3 = coolsynth::parameters::v3;

        juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties)
        {
            auto* o = new juce::DynamicObject();
            for (const auto& [key, value] : properties)
                o->setProperty(key, value);
            return juce::var(o);
        }

        /** How long drop_files waits for a drop on the screen: the copy of a folder of up to 64 files and its load. */
        constexpr int dropWaitMs = 30000;

        /** The app's window and how to reach its message thread, for the tools that work the screen. They run on the
            server's own thread (Tool::ownThread) and wait there for the page's answers, which come on the message
            thread after it ran their script. */
        struct Screen
        {
            std::function<juce::Component*()> window;
            Server::Runner runner;

            void onMessageThread(const std::function<void()>& job) const
            {
                if (runner)
                    runner(job);
                else
                    job();
            }

            struct Answer
            {
                bool ok = false;
                juce::String text; // the script's string, or why there is none
            };

            /** `script` run in the page (shared/screen.js is there), its answer as text; at most `waitMs`. */
            Answer run(const juce::String& script, int waitMs = 3000) const
            {
                struct Wait
                {
                    juce::WaitableEvent done;
                    juce::var value;
                    juce::String error;
                };
                auto wait = std::make_shared<Wait>();
                bool asked = false;
                onMessageThread([this, &asked, wait, script]
                {
                    auto* page = coolsynth::screen::findPage(window ? window() : nullptr);
                    if (page == nullptr)
                        return;
                    asked = true;
                    page->evaluate("(typeof CS_SCREEN === 'undefined') ? 'The page has no screen.js.' : String(" + script + ")",
                                   [wait](const juce::var& value, const juce::String& error)
                                   {
                                       wait->value = value;
                                       wait->error = error;
                                       wait->done.signal();
                                   });
                });
                if (! asked)
                    return { false, "No page to work: the app's window is closed or shows something else." };
                if (juce::MessageManager::getInstanceWithoutCreating() != nullptr && juce::MessageManager::getInstance()->isThisTheMessageThread())
                    return { false, "The page answers on the message thread: this tool cannot wait for it there." };
                if (! wait->done.wait(waitMs))
                    return { false, "The page did not answer within " + juce::String(waitMs / 1000.0, 1) + " s." };
                if (wait->error.isNotEmpty())
                    return { false, "The page could not run it: " + wait->error };
                const auto text = wait->value.toString();
                return { ! text.startsWith("Nothing") && ! text.startsWith("Not ") && ! text.startsWith("The page has no"), text };
            }

            /** An action's answer, then the page's view, hint line and focus a moment later, once it has answered it. */
            juce::var actAndRead(const juce::String& script) const
            {
                const auto done = run(script);
                if (! done.ok)
                    return textResult(done.text, true);
                juce::Thread::sleep(250);
                const auto after = run("CS_SCREEN.read().split('\\n').slice(0, 3).join('\\n')");
                return textResult(done.text + "\n\n" + after.text, ! after.ok);
            }

            /** A picture of `area` of the page (its own pixels; empty: the whole window), at `zoom` times its size (0: the
                screen's own pixels). */
            juce::var picture(const juce::String& area, double zoom, const juce::String& path) const
            {
                juce::Rectangle<int> box;
                if (area.isNotEmpty())
                {
                    juce::String spelled = area;
                    if (! area.containsOnly("0123456789,. -"))
                    {
                        const auto found = run("CS_SCREEN.box(" + juce::JSON::toString(area) + ")");
                        if (! found.ok)
                            return textResult(found.text, true);
                        if (found.text.isEmpty())
                            return textResult("Nothing named " + area + " is shown.", true);
                        spelled = found.text;
                    }
                    const auto n = juce::StringArray::fromTokens(spelled, ",", {});
                    if (n.size() != 4)
                        return textResult("An area is a name read_screen lists or 'x,y,w,h' in the page's pixels.", true);
                    box = { n[0].trim().getIntValue(), n[1].trim().getIntValue(), n[2].trim().getIntValue(), n[3].trim().getIntValue() };
                }
                // the page's pixels are not the window's points: the view's size in its own pixels, for the real ratio
                // (the page's zoom and the web view's own scale both sit between them)
                juce::Point<double> view;
                if (! box.isEmpty())
                {
                    const auto size = juce::StringArray::fromTokens(run("innerWidth + ',' + innerHeight").text, ",", {});
                    if (size.size() == 2)
                        view = { size[0].trim().getDoubleValue(), size[1].trim().getDoubleValue() };
                    if (view.x <= 0.0 || view.y <= 0.0)
                        return textResult("The page did not say its size, so an area cannot be placed.", true);
                }
                juce::Image image;
                juce::String error, what;
                onMessageThread([&]
                {
                    auto* top = window ? window() : nullptr;
                    auto* page = coolsynth::screen::findPage(top);
                    if (top == nullptr || page == nullptr)
                    {
                        error = "No page to picture: the app's window is closed or shows something else.";
                        return;
                    }
                    auto& pageArea = page->pageArea();
                    // the area from the page's pixels to the page area's points, then to the window's
                    const auto wanted = box.isEmpty() ? top->getLocalBounds()
                                                      : top->getLocalArea(&pageArea, box.toDouble()
                                                                                         .transformedBy(juce::AffineTransform::scale(static_cast<float>(pageArea.getWidth() / view.x),
                                                                                                                                     static_cast<float>(pageArea.getHeight() / view.y)))
                                                                                         .getSmallestIntegerContainer());
                    image = coolsynth::screen::pictureOfWindow(*top, wanted, error);
                    if (image.isValid() && zoom > 0.0)
                        image = image.rescaled(juce::roundToInt(wanted.getWidth() * zoom), juce::roundToInt(wanted.getHeight() * zoom),
                                               juce::Graphics::highResamplingQuality);
                    what = box.isEmpty() ? juce::String("CoolSynth's window, ") : "The page's " + area + ", ";
                });
                if (! image.isValid())
                    return textResult(error, true);
                juce::MemoryOutputStream png;
                juce::PNGImageFormat().writeImageToStream(image, png);
                juce::String saved;
                if (path.isNotEmpty())
                {
                    if (! juce::File::isAbsolutePath(path))
                        return textResult("file must be a full path.", true);
                    const juce::File file(path);
                    (void) file.getParentDirectory().createDirectory();
                    if (! file.replaceWithData(png.getData(), png.getDataSize()))
                        return textResult("Cannot write " + file.getFullPathName() + ".", true);
                    saved = " Written to " + file.getFullPathName() + ".";
                }
                return imageResult(png.getMemoryBlock(), what + juce::String(image.getWidth()) + " x " + juce::String(image.getHeight()) + " pixels." + saved);
            }
        };

        // parameter(), valueOf(), setAsOneChange(), onlyForType() and setSlotType() are in SynthLookups.h, shared with
        // the web page's link

        /** Whether the arp's layer choice (A, B, A+B) names `layer` (0 A, 1 B), whether the arp is on or not. */
        bool arpPlaysLayerNow(SynthAudioProcessor& synth, int layer)
        {
            namespace ids = coolsynth::parameters::ids;
            auto* p = parameter(synth, ids::arpLayers);
            const int choice = p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : ids::arpLayerChoice::both;
            return ids::arpPlaysLayer(choice, layer);
        }

        /** One slot as the screen shows it: its type and, when it is not Off, every value of its pages by name. */
        juce::var describeSlot(SynthAudioProcessor& synth, const pv3::SlotPath& path)
        {
            const auto prefix = pv3::slotPrefix(path);
            const auto type = valueOf(synth, pv3::typeParameterId(path));
            auto slot = object({ { "slot", prefix }, { "type", type } });
            if (type.isEmpty() || type == "Off")
                return slot;
            juce::Array<juce::var> values;
            if (auto* first = dynamic_cast<pv3::GenericSlotParameter*>(parameter(synth, pv3::genericParameterId(path, 1))))
            {
                const auto& d = first->currentDescriptor();
                for (int i = 0; i < d.usedParams; ++i)
                {
                    const auto id = pv3::genericParameterId(path, i + 1);
                    values.add(object({ { "id", id }, { "name", juce::String(d.params[static_cast<std::size_t>(i)].name) },
                                        { "value", valueOf(synth, id) } }));
                }
            }
            if (path.kind == pv3::SlotKind::generator)
            {
                for (const char* fixed : { "level", "pan", "oct", "fine", "norm", "tune", "files", "end" })
                    if (auto* p = parameter(synth, pv3::fixedParameterId(path, fixed)); p != nullptr && (onlyForType(fixed).isEmpty() || type == onlyForType(fixed)))
                        values.add(object({ { "id", pv3::fixedParameterId(path, fixed) }, { "name", pv3::settingNameOf(*p) },
                                            { "value", p->getCurrentValueAsText() } })); // 0.28.0: End, a Sample's only
                const auto file = synth.getUserFile(path.part == pv3::Part::a ? 0 : 1, path.index);
                if (file.isNotEmpty())
                {
                    slot.getDynamicObject()->setProperty("file", file);
                    slot.getDynamicObject()->setProperty("fileStatus", synth.getUserFileStatus(path.part == pv3::Part::a ? 0 : 1, path.index));
                    // 0.26.0: the note found in it, for Tune
                    const double note = synth.getUserFileNote(path.part == pv3::Part::a ? 0 : 1, path.index);
                    slot.getDynamicObject()->setProperty("fileNote", note >= 0.0 ? coolsynth::synth::v3::fileNames::describe(note)
                                                                       + (synth.userFileNoteByName(path.part == pv3::Part::a ? 0 : 1, path.index) ? " (from its name)" : "")
                                                                   : juce::String(note < -1.5 ? "not measured" : "no clear pitch"));
                }
            }
            slot.getDynamicObject()->setProperty("values", values);
            return slot;
        }

        juce::var describeSound(SynthAudioProcessor& synth)
        {
            juce::Array<juce::var> layers;
            for (const auto part : { pv3::Part::a, pv3::Part::b })
            {
                const juce::String p = part == pv3::Part::a ? "pA" : "pB";
                juce::Array<juce::var> slots;
                for (int i = 1; i <= pv3::partGeneratorSlots; ++i)
                    slots.add(describeSlot(synth, { part, pv3::SlotKind::generator, i }));
                for (int i = 1; i <= pv3::partProcessorSlots; ++i)
                    slots.add(describeSlot(synth, { part, pv3::SlotKind::processor, i }));
                for (int i = 1; i <= pv3::partInsertSlots; ++i)
                    slots.add(describeSlot(synth, { part, pv3::SlotKind::insert, i }));
                layers.add(object({ { "layer", part == pv3::Part::a ? "A" : "B" },
                                    { "playMode", valueOf(synth, p + ".play.mode") },
                                    { "voices", valueOf(synth, p + ".play.voices") },
                                    { "level", valueOf(synth, p + ".mix.level") },
                                    // On while the sound's arp plays this layer: its layer choice names it (0.31.0, D640)
                                    { "arp", arpPlaysLayerNow(synth, part == pv3::Part::a ? 0 : 1) ? "On" : "Off" },
                                    { "slots", slots } }));
            }
            // The sound's 8 macros (D375, D380), each with its id, the sound's name for it (empty: none) and its value.
            // 0.10.3 (WP31): each knob's kind ("pin", "macro", "free", "default"), a pin's or a default's target and where
            // it is ("A · Ladder", its slot's type), a macro's settings, the knob's name, the target's value, idle's reason
            juce::Array<juce::var> macros;
            auto& model = synth.getInterfaceModel();
            for (int m = 1; m <= coolsynth::synth::v3::macroCount; ++m)
            {
                using Kind = coolsynth::ui::InterfaceModel::KnobKind;
                const auto kind = model.knobKind(m);
                auto* target = model.knobTarget(m);
                auto* entry = new juce::DynamicObject();
                entry->setProperty("id", pv3::macroParameterId(m));
                entry->setProperty("kind", kind == Kind::pin ? "pin" : kind == Kind::defaultPin ? "default" : kind == Kind::macro ? "macro" : "free");
                entry->setProperty("name", model.knobName(m));
                entry->setProperty("soundName", synth.macroNames()[static_cast<std::size_t>(m - 1)]);
                // the knob's lane: the target's words, a write waiting included; on Volume its reading with the Boost, as the
                // Volume fader and the knob read it (0.11.0 repair)
                const bool onVolume = target != nullptr && target->getParameterID() == juce::String(coolsynth::parameters::ids::volumeMaster);
                entry->setProperty("value", onVolume ? model.volumeText() : valueOf(synth, pv3::macroParameterId(m)));
                if (target != nullptr)
                {
                    entry->setProperty("target", target->getParameterID());
                    entry->setProperty("where", model.pinTagOf(target->getParameterID()).words);
                    if (const auto type = synth.pinOf(m - 1).slotType; type.isNotEmpty())
                        entry->setProperty("type", type);
                }
                if (kind == Kind::macro)
                    entry->setProperty("settings", model.macroSettingCount(m));
                if (const auto idle = model.idleOf(pv3::macroParameterId(m)); idle.idle())
                    entry->setProperty("idle", idle.words());
                macros.add(juce::var(entry));
            }
            // the settings locked through sound changes (WP11 bundle 3), each its id and name; a slot's setting locked on
            // another type than the slot holds names that type and is not held now (WP15 E7)
            juce::Array<juce::var> locked;
            for (const auto& id : synth.lockedSettings())
                if (synth.getValueTreeState().getParameter(id) != nullptr)
                    locked.add(object({ { "id", id }, { "name", synth.getInterfaceModel().lockedName(id) },
                                        { "lockedOn", synth.lockedOnType(id) }, { "heldNow", synth.isLocked(id) } }));
            juce::Array<juce::var> master;
            for (int i = 1; i <= coolsynth::synth::v3::masterSlotCount; ++i)
                master.add(describeSlot(synth, { pv3::Part::a, pv3::SlotKind::master, i }));
            return object({ { "sound", synth.getPatchName() }, { "edited", synth.isPatchDirty() },
                            { "layerMode", valueOf(synth, pv3::partModeParameterId) },
                            { "macros", macros }, { "arp", valueOf(synth, "arpEnabled") }, { "arpLayers", valueOf(synth, "arpLayers") },
                            { "layers", layers }, { "master", master }, { "locked", locked },
                            { "voicesPlaying", synth.voicesPlaying() }, { "voiceLimit", synth.voiceLimit() } });
        }

        /** The user's files and kits, as the Sample list shows them (InterfaceModel::refreshUserEntries). */
        juce::StringArray userEntries()
        {
            // 0.26.0: My Samples, then the older User folder (a name in both is My Samples')
            juce::StringArray entries;
            for (const auto& folder : coolsynth::synth::v3::UserLibrary::instance().folders())
                for (const auto& file : folder.findChildFiles(juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac"))
                {
                    entries.addIfNotAlreadyThere(file.getRelativePathFrom(folder).replaceCharacter('\\', '/'));
                    if (const auto parent = file.getParentDirectory(); parent != folder)
                        entries.addIfNotAlreadyThere(parent.getRelativePathFrom(folder).replaceCharacter('\\', '/') + "/ (a kit)");
                }
            entries.sortNatural();
            return entries;
        }

        juce::String noteName(int note)
        {
            return juce::MidiMessage::getMidiNoteName(note, true, true, 4);
        }
    }

    std::vector<Tool> coolSynthTools(SynthAudioProcessor& synth, std::function<juce::Component*()> window, Server::Runner runner,
                                     std::function<void(const juce::MidiMessage&)> sendMidi)
    {
        std::vector<Tool> tools;
        const Screen screen { window, runner };

        tools.push_back({ "get_sound",
                          "The sound playing now: its name, its 8 knobs (id 'macro1' to 'macro8'; kind pin, macro, free or "
                          "default; a pin's or default's target id, where (as its tag reads) and slot type; a macro's settings count; "
                          "the knob's name, the sound's name for the macro, the value, idle with its reason), whether the sound's arp is on and "
                          "the layers it plays (arpLayers: A, B or A+B), both layers (play mode, voices, level, arp: On "
                          "while the arp's layer choice names that layer) with every slot (G1-G3 "
                          "generators, P1-P3 processors, I1-I6 effects) and the master effects F1-F6; each slot's type and its "
                          "values by name, as the screen shows them, with each value's id for set_values. A Sample slot also "
                          "names its file. 'locked' lists the settings locked through sound changes.",
                          objectSchema({}),
                          [&synth](const juce::var&) { return textResult(juce::JSON::toString(describeSound(synth), false)); } });

        tools.push_back({ "list_parameters",
                          "Every parameter whose id starts with a prefix (e.g. 'pA.play', 'pA.g1', 'f2', 'macro' for the sound's "
                          "8 macros, 'arp' and 'chord.' for the sound's arp and chord (one each since 0.29.0; 'arpLayers' the layers "
                          "the arp plays, A, B or A+B): id, name and value as the screen shows them, then the name a DAW "
                          "lists for it ('in a DAW: A Filter 2 Cutoff', the place first: a layer's Source 1-3 (id g1-g3), "
                          "Filter 1-3 (p1-p3), Effect 1-6 (i1-i6), the sound's Master Effect 1-6 (f1-f6), by the slot's number, "
                          "not its type).",
                          objectSchema({ { "prefix", typeSchema("string", "The start of the ids, e.g. 'pA.mix'; empty lists all.") } }),
                          [&synth](const juce::var& args)
                          {
                              const auto prefix = args["prefix"].toString();
                              juce::StringArray lines;
                              for (auto* p : synth.getParameters())
                                  if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
                                      if (withId->paramID.startsWith(prefix))
                                          lines.add(withId->paramID + " | " + pv3::settingNameOf(*p) + " | " + p->getCurrentValueAsText() + " | in a DAW: " + p->getName(128));
                              return textResult(lines.isEmpty() ? juce::String("No parameter starts with '" + prefix + "'.") : lines.joinIntoString("\n"));
                          } });

        tools.push_back({ "set_values",
                          "Sets parameters by id to values written as the screen shows them ('Mono', '21 %', '-6.0 dB', 'On'), "
                          "each as one undoable change. Returns each value as it then is.",
                          objectSchema({ { "values", typeSchema("object", "id to value, e.g. {\"pA.play.mode\": \"Mono\", \"pA.g1.p2\": \"0 %\", "
                                                                          "\"macro5\": \"40 %\", \"arpLayers\": \"A+B\"}") } },
                                       { "values" }),
                          [&synth](const juce::var& args)
                          {
                              juce::StringArray lines;
                              bool failed = false;
                              if (auto* values = args["values"].getDynamicObject())
                                  for (const auto& property : values->getProperties())
                                  {
                                      const auto id = property.name.toString();
                                      if (auto* p = parameter(synth, id))
                                      {
                                          setAsOneChange(*p, p->getValueForText(property.value.toString()));
                                          lines.add(id + " = " + p->getCurrentValueAsText());
                                      }
                                      else
                                      {
                                          failed = true;
                                          lines.add(id + ": no such parameter");
                                      }
                                  }
                              return textResult(lines.isEmpty() ? juce::String("Nothing to set.") : lines.joinIntoString("\n"), failed);
                          } });

        tools.push_back({ "set_slot_type",
                          "Gives a slot a type (e.g. slot 'pA.g1', type 'Sample'), with that type's own defaults, as the page's "
                          "type list does. Types: generators Off, VA, Noise, FM2, FM4, Wavetable, String, Modal, Sample, Grain, Chip; "
                          "processors Off, Ladder, SVF, Crusher, Folder, Saturator, Formant, Comb, Diode; effects by their names (Distortion). "
                          "The stored name Drive works for both.",
                          objectSchema({ { "slot", typeSchema("string", "e.g. 'pA.g1', 'pB.p2', 'pA.i3', 'f1'") },
                                         { "type", typeSchema("string", "The type's name as the screen shows it") } },
                                       { "slot", "type" }),
                          [&synth](const juce::var& args)
                          {
                              // the change itself in SynthLookups.cpp, shared with the web page's link
                              const auto change = setSlotType(synth, args["slot"].toString(), args["type"].toString());
                              return textResult(change.words, ! change.ok);
                          } });

        tools.push_back({ "list_presets",
                          "The factory presets: index, room, family and name, optionally only one room's. Listed in the "
                          "sound list's order (the Atelier first); the index is the host's program number.",
                          objectSchema({ { "room", typeSchema("string", "A room's name, e.g. 'Night Bus'; empty lists all.") } }),
                          [](const juce::var& args)
                          {
                              const auto room = args["room"].toString();
                              juce::StringArray lines;
                              for (int i : coolsynth::presets::factoryShownOrder()) // as the sound list lists them (D469)
                              {
                                  const auto& p = coolsynth::presets::getFactoryPreset(i);
                                  if (room.isEmpty() || p.category.equalsIgnoreCase(room))
                                      lines.add(juce::String(i) + " | " + p.category + (p.section.isNotEmpty() ? " | " + p.section : juce::String()) + " | " + p.name);
                              }
                              return textResult(lines.joinIntoString("\n"));
                          } });

        tools.push_back({ "load_preset",
                          "Loads a factory preset by its index (from list_presets) or its name (the first of that name).",
                          objectSchema({ { "index", typeSchema("integer", "The preset's index") },
                                         { "name", typeSchema("string", "Or its name") } }),
                          [&synth](const juce::var& args)
                          {
                              int index = args.hasProperty("index") ? static_cast<int>(args["index"]) : -1;
                              if (index < 0)
                                  for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && index < 0; ++i)
                                      if (coolsynth::presets::getFactoryPreset(i).name.equalsIgnoreCase(args["name"].toString())
                                          && ! coolsynth::presets::getFactoryPreset(i).retired)
                                          index = i;
                              if (index < 0 || index >= coolsynth::presets::getFactoryPresetCount()
                                  || coolsynth::presets::getFactoryPreset(index).retired) // a place kept for a sound that left (D590)
                                  return textResult("No such preset.", true);
                              synth.loadProgram(index);
                              // A sampled instrument is read in after the preset loads, and the audio thread raises the flag
                              // a block later: wait for it, so notes played next are heard (at most 20 s).
                              juce::Thread::sleep(80);
                              const auto started = juce::Time::getMillisecondCounter();
                              while (synth.isLoadingInstrument() && juce::Time::getMillisecondCounter() - started < 20000)
                                  juce::Thread::sleep(20);
                              const auto waited = juce::Time::getMillisecondCounter() - started;
                              return textResult("Loaded " + juce::String(index) + ": " + coolsynth::presets::getFactoryPreset(index).name
                                                + (waited >= 40 ? " (its samples took " + juce::String(waited / 1000.0, 1) + " s to load)" : juce::String())
                                                + (synth.isLoadingInstrument() ? "; still loading" : juce::String()));
                          } });

        tools.push_back({ "list_files",
                          "The player's own sound files and kits (folders) in your files (Documents/CoolSynth/My Samples, then the "
                          "older User folder of the sample library), as the Sample list offers them.",
                          objectSchema({}),
                          [](const juce::var&)
                          {
                              const auto entries = userEntries();
                              juce::StringArray places;
                              for (const auto& f : coolsynth::synth::v3::UserLibrary::instance().folders())
                                  places.add(f.getFullPathName());
                              return textResult("In " + places.joinIntoString(", then ") + ":\n"
                                                + (entries.isEmpty() ? juce::String("nothing yet") : entries.joinIntoString("\n")));
                          } });

        tools.push_back({ "set_file",
                          "Puts one of the player's files or kits (a name from list_files, without ' (a kit)') into a layer's "
                          "generator slot, which should be of type Sample (or Wavetable or Grain for a file); an empty file lets go. "
                          "In a Sample or Grain slot it is levelled as the browser's choice is (its loudest 400 ms to -11.5 LUFS, as that "
                          "slot plays it) and the answer gives the gain.",
                          objectSchema({ { "layer", typeSchema("string", "'A' or 'B'") },
                                         { "slot", typeSchema("integer", "The generator slot, 1 to 3") },
                                         { "file", typeSchema("string", "e.g. 'CST1.wav' or the kit 'CST2'") } },
                                       { "layer", "slot", "file" }),
                          [&synth](const juce::var& args)
                          {
                              const int part = args["layer"].toString().equalsIgnoreCase("B") ? 1 : 0;
                              const int slot = juce::jlimit(1, pv3::partGeneratorSlots, static_cast<int>(args["slot"]));
                              synth.setUserFile(part, slot, args["file"].toString().upToFirstOccurrenceOf("/ (a kit)", false, false));
                              synth.levelUserFilesNow(); // its levelling here and now, so a play after it hears it (WP10 chunk 11)
                              const auto file = synth.getUserFile(part, slot);
                              return textResult(juce::String(part == 0 ? "A" : "B") + " G" + juce::String(slot) + " now plays '" + file + "'"
                                                + (file.isNotEmpty() ? ", levelled by " + juce::String(synth.getUserFileGain(part, slot), 2) + " dB" : juce::String())
                                                + ".");
                          } });

        tools.push_back({ "play",
                          "Plays notes (MIDI numbers, 60 is C4 here, the MiniLab's leftmost key at its normal octave is 48 = C3) "
                          "as if keys were held for a time, then let go, and tells the loudest output and the most voices meanwhile. "
                          "Controllers can move while the keys are held (the mod wheel is controller 1), and a trace gives the "
                          "loudest level of every 50 ms, to see when something starts or stops. Instead of notes, a sequence "
                          "plays keys at their own times, overlapping or not (a legato line, an accented 303 line). With a file "
                          "(a full path), what it played is written there as a WAV: stereo, 32-bit float, at the audio device's "
                          "rate, from the first key to the end of the release, for measuring or a click check.",
                          objectSchema({ { "notes", typeSchema("array", "MIDI note numbers, e.g. [48, 52, 55]") },
                                         { "velocity", typeSchema("integer", "1 to 127, 100 by default") },
                                         { "seconds", typeSchema("number", "How long the keys are held, 1 by default, at most 10") },
                                         { "release", typeSchema("number", "Seconds listened to after letting go, 0.5 by default, at most 10") },
                                         { "sequence", typeSchema("array", "Instead of notes: [{\"note\": 36, \"at\": 0.0, \"length\": 0.1, \"velocity\": 120}], "
                                                                              "at and length in seconds, velocity 100 by default; the last key up at most 20 s in") },
                                         { "controllers", typeSchema("array", "Moves while held: [{\"at\": 1.0, \"number\": 1, \"value\": 100}], "
                                                                                 "at in seconds from the keys going down, value 0 to 127") },
                                         { "trace", typeSchema("boolean", "Also the loudest level of every 50 ms, in dBFS") },
                                         { "file", typeSchema("string", "Optional: a full path to write what it played to, as a WAV "
                                                                        "(stereo, 32-bit float, the device's rate)") } }),
                          [&synth, runner, sendMidi](const juce::var& args)
                          {
                              // Every key as a press and a release in time; plain notes go down together and up at `seconds`.
                              struct Key { double at; int note; float velocity; bool down; };
                              std::vector<Key> events;
                              juce::Array<int> notes;
                              const float velocity = juce::jlimit(1, 127, args.hasProperty("velocity") ? static_cast<int>(args["velocity"]) : 100) / 127.0f;
                              double held = juce::jlimit(0.01, 10.0, args.hasProperty("seconds") ? static_cast<double>(args["seconds"]) : 1.0);
                              if (const auto* steps = args["sequence"].getArray())
                              {
                                  held = 0.0;
                                  for (const auto& step : *steps)
                                  {
                                      const int note = juce::jlimit(0, 127, static_cast<int>(step["note"]));
                                      const double at = juce::jlimit(0.0, 20.0, static_cast<double>(step["at"]));
                                      const double length = juce::jlimit(0.005, 20.0 - at, step.hasProperty("length") ? static_cast<double>(step["length"]) : 0.25);
                                      const float v = juce::jlimit(1, 127, step.hasProperty("velocity") ? static_cast<int>(step["velocity"]) : 100) / 127.0f;
                                      events.push_back({ at, note, v, true });
                                      events.push_back({ at + length, note, 0.5f, false });
                                      held = std::max(held, at + length);
                                      notes.addIfNotAlreadyThere(note);
                                  }
                              }
                              else if (const auto* list = args["notes"].getArray())
                              {
                                  for (const auto& n : *list)
                                      notes.add(juce::jlimit(0, 127, static_cast<int>(n)));
                                  for (const int n : notes)
                                      events.push_back({ 0.0, n, velocity, true });
                                  for (const int n : notes)
                                      events.push_back({ held, n, 0.5f, false });
                              }
                              if (notes.isEmpty())
                                  return textResult("No notes given.", true);
                              // In time order; at the same moment a release before a press, so a repeated key strikes again.
                              std::stable_sort(events.begin(), events.end(), [](const Key& a, const Key& b)
                                               { return a.at < b.at || (a.at == b.at && ! a.down && b.down); });
                              const double after = juce::jlimit(0.0, 10.0, args.hasProperty("release") ? static_cast<double>(args["release"]) : 0.5);
                              auto& keys = synth.getKeyboardState();
                              const auto onMessageThread = [&runner](std::function<void()> job) { if (runner) runner(std::move(job)); else job(); };
                              (void) synth.takeLoudest();
                              (void) synth.takeMostVoices();
                              struct Move { double at; int number, value; };
                              std::vector<Move> moves;
                              if (const auto* list = args["controllers"].getArray())
                                  for (const auto& m : *list)
                                      moves.push_back({ static_cast<double>(m["at"]), juce::jlimit(0, 127, static_cast<int>(m["number"])),
                                                        juce::jlimit(0, 127, static_cast<int>(m["value"])) });
                              std::sort(moves.begin(), moves.end(), [](const Move& a, const Move& b) { return a.at < b.at; });
                              if (! moves.empty() && ! sendMidi)
                                  return textResult("No MIDI input to move controllers here.", true);
                              const bool trace = args.hasProperty("trace") && static_cast<bool>(args["trace"]);
                              // D443: with a file, the output from the first key to the end of the release, as a WAV
                              const auto path = args["file"].toString();
                              if (path.isNotEmpty() && ! juce::File::isAbsolutePath(path))
                                  return textResult("file must be a full path.", true);
                              std::vector<float> takeLeft, takeRight;
                              const double rate = synth.getSampleRate() > 0.0 ? synth.getSampleRate() : 48000.0;
                              if (path.isNotEmpty())
                              {
                                  const auto most = static_cast<std::size_t>(rate * (held + after + 1.0));
                                  takeLeft.reserve(most);
                                  takeRight.reserve(most);
                                  synth.armTake(true);
                              }
                              juce::StringArray traceLines;
                              float loudHeld = 0.0f, loudAfter = 0.0f, window = 0.0f;
                              double nextWindow = 0.05;
                              std::size_t nextMove = 0;
                              const auto db = [](float g) { return g > 0.0f ? juce::String(juce::Decibels::gainToDecibels(g), 1) + " dBFS" : juce::String("silence"); };
                              // In 1 ms steps: due keys and controller moves, each 50 ms window's loudest; the last key up at `held`.
                              const double started = juce::Time::getMillisecondCounterHiRes() * 0.001;
                              std::size_t nextKey = 0;
                              bool keysUp = false;
                              for (;;)
                              {
                                  const double now = juce::Time::getMillisecondCounterHiRes() * 0.001 - started;
                                  if (nextKey < events.size() && events[nextKey].at <= now)
                                  {
                                      std::vector<Key> due;
                                      while (nextKey < events.size() && events[nextKey].at <= now)
                                          due.push_back(events[nextKey++]);
                                      onMessageThread([due, &keys]
                                                      {
                                                          for (const auto& k : due)
                                                              if (k.down) keys.noteOn(1, k.note, k.velocity);
                                                              else keys.noteOff(1, k.note, k.velocity);
                                                      });
                                  }
                                  while (nextMove < moves.size() && moves[nextMove].at <= now)
                                  {
                                      sendMidi(juce::MidiMessage::controllerEvent(1, moves[nextMove].number, moves[nextMove].value)
                                                   .withTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001));
                                      ++nextMove;
                                  }
                                  if (now >= nextWindow)
                                  {
                                      const float loud = synth.takeLoudest();
                                      window = loud;
                                      (keysUp ? loudAfter : loudHeld) = std::max(keysUp ? loudAfter : loudHeld, loud);
                                      if (trace)
                                          traceLines.add(juce::String(nextWindow, 2) + " s " + db(window));
                                      nextWindow += 0.05;
                                  }
                                  if (! keysUp && nextKey >= events.size())
                                      keysUp = true;
                                  if (path.isNotEmpty())
                                      (void) synth.drainTake(takeLeft, takeRight);
                                  if (keysUp && now >= held + after)
                                      break;
                                  juce::Thread::sleep(1);
                              }
                              juce::String saved;
                              if (path.isNotEmpty())
                              {
                                  synth.armTake(false);
                                  (void) synth.drainTake(takeLeft, takeRight);
                                  // the last blocks since the last 50 ms window count as after letting go, as they are in the file
                                  loudAfter = std::max(loudAfter, synth.takeLoudest());
                                  const int dropped = synth.takeDropped();
                                  const juce::File file(path);
                                  (void) file.getParentDirectory().createDirectory();
                                  (void) file.deleteFile();
                                  auto opened = std::make_unique<juce::FileOutputStream>(file);
                                  if (! opened->openedOk())
                                      return textResult("Cannot write " + file.getFullPathName() + ".", true);
                                  std::unique_ptr<juce::OutputStream> stream = std::move(opened);
                                  juce::WavAudioFormat wav;
                                  const auto options = juce::AudioFormatWriterOptions {}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(32)
                                                                                         .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
                                  auto writer = wav.createWriterFor(stream, options);
                                  if (writer == nullptr)
                                      return textResult("Cannot write a WAV to " + file.getFullPathName() + ".", true);
                                  const float* channels[] { takeLeft.data(), takeRight.data() };
                                  const bool written = writer->writeFromFloatArrays(channels, 2, static_cast<int>(takeLeft.size()));
                                  writer.reset();
                                  if (! written)
                                      return textResult("Cannot write a WAV to " + file.getFullPathName() + ".", true);
                                  saved = "\nWritten to " + file.getFullPathName() + ": " + juce::String(static_cast<double>(takeLeft.size()) / rate, 3) + " s, stereo, 32-bit float, "
                                          + juce::String(juce::roundToInt(rate)) + " Hz"
                                          + (takeLeft.empty() ? juce::String(" (no audio came: is the audio device running?)") : juce::String())
                                          + (dropped > 0 ? ", " + juce::String(dropped) + " samples lost (the ring was full)" : juce::String()) + ".";
                              }
                              else
                                  (void) synth.takeLoudest();
                              const int voices = synth.takeMostVoices();
                              juce::StringArray names;
                              for (const int n : notes)
                                  names.add(noteName(n) + " (" + juce::String(n) + ")");
                              return textResult("Played " + names.joinIntoString(", ") + " for " + juce::String(held, 2) + " s: loudest while held "
                                                + db(loudHeld) + ", after letting go " + db(loudAfter) + ", at most " + juce::String(voices) + " voices."
                                                + (trace ? "\nEvery 50 ms:\n" + traceLines.joinIntoString("\n") : juce::String()) + saved);
                          },
                          true });

        tools.push_back({ "panel",
                          "Works CoolSynth as a controller's knobs do, on the model they drive: turn a knob (1-8: the settings of the "
                          "card the knobs follow, eight a page, or the 8 macros when they follow no card) or the main knob (the browse knob) by "
                          "steps, press a knob or the main knob, or 'page': press steps to the card's next page and round, turn steps "
                          "and stops at the ends. The pads do nothing in CoolSynth (D406). What it moves is heard and shows on the "
                          "page's knobs; the controller tool's answer names the card and page the knobs follow.",
                          objectSchema({ { "control", typeSchema("string", "'knob', 'main' (the big knob under the screen), 'page' (the Page button)") },
                                         { "number", typeSchema("integer", "The knob (1-8); not for 'main'") },
                                         { "action", typeSchema("string", "'press' or 'turn'") },
                                         { "steps", typeSchema("integer", "For 'turn': steps, negative turns left; 1 by default") } },
                                       { "control", "action" }),
                          [&synth](const juce::var& args)
                          {
                              auto& model = synth.getInterfaceModel();
                              const auto control = args["control"].toString();
                              const auto action = args["action"].toString();
                              const int number = static_cast<int>(args["number"]);
                              const int steps = args.hasProperty("steps") ? static_cast<int>(args["steps"]) : 1;
                              if (control == "pad")
                                  return textResult("The pads do nothing in CoolSynth (D406).", true);
                              if (control == "page" && action == "press")
                                  model.stepControllerPage(1, true);
                              else if (control == "page" && action == "turn")
                                  model.stepControllerPage(steps, false);
                              else if (control == "knob" && action == "turn" && number >= 1 && number <= 8)
                                  model.turnControllerKnob(number, steps, false); // the controller's page (WP11 bundle 4)
                              else if (control == "knob" && action == "press" && number >= 1 && number <= 8)
                                  model.pressKnob(number);
                              else if (control == "main" && action == "turn")
                                  model.turnMain(steps);
                              else if (control == "main" && action == "press")
                                  model.pressMain();
                              else
                                  return textResult("Not a control: " + control + " " + juce::String(number) + " " + action, true);
                              return textResult("Done: " + control + (control != "knob" ? juce::String() : " " + juce::String(number)) + " " + action
                                                + (action == "turn" ? " " + juce::String(steps) : juce::String()) + ".");
                          } });

        tools.push_back({ "controller",
                          "Sends one message of a MIDI controller into CoolSynth's controller input, as a real controller's arrives "
                          "(TODO 28): a CC with a value, a note (its velocity; 0 lets it go) or a relative step of an endless knob, on any "
                          "channel. Answers with the place or setting it reached by this computer's mapping (the setup card's), what moved "
                          "and to what, and the card and page the knobs follow then. Nothing of it reaches the sound; a message the "
                          "mapping does not have reaches nothing, unless a learn is listening.",
                          objectSchema({ { "kind", typeSchema("string", "'cc' (the default), 'note', or 'program': a program change at the app's "
                                                                        "MIDI input, number 0-127, which loads that factory sound (0.22.0)") },
                                         { "channel", typeSchema("integer", "1-16; 1 by default") },
                                         { "number", typeSchema("integer", "The controller or note number, 0-127") },
                                         { "value", typeSchema("integer", "0-127: a CC's value, or a note's velocity (0 lets it go)") },
                                         { "steps", typeSchema("integer", "In place of value: a turn of an endless knob by that many steps (negative: left), "
                                                                          "sent in the way the mapping says the control turns") } },
                                       { "number" }),
                          [&synth](const juce::var& args)
                          {
                              namespace cm = coolsynth::midi;
                              auto& model = synth.getInterfaceModel();
                              if (args["kind"].toString() == "program")
                              {
                                  // 0.22.0: as a program change heard at the app's own input (followed at once here)
                                  const int program = static_cast<int>(args["number"]);
                                  if (program < 0 || program > 127)
                                      return textResult("Not a program change: number 0-127.", true);
                                  synth.hearProgramChange(program);
                                  const bool loaded = synth.followProgramChange();
                                  return textResult("Sent program change " + juce::String(program) + ". "
                                                    + (loaded ? "Loaded " + synth.getPatchName() + "." : juce::String("Nothing loaded (outside the app, or past the bank's end).")));
                              }
                              auto& setup = cm::ControllerSetup::instance();
                              cm::ControllerEvent event;
                              event.note = args["kind"].toString() == "note";
                              event.control.kind = event.note ? cm::ControlId::Kind::note : cm::ControlId::Kind::cc;
                              event.control.channel = args.hasProperty("channel") ? static_cast<int>(args["channel"]) : 1;
                              event.control.number = static_cast<int>(args["number"]);
                              if (! event.control.isValid())
                                  return textResult("Not a control: channel 1-16 and number 0-127.", true);
                              const auto& map = setup.map();
                              const auto* setting = map.settingFor(event.control); // before its place (K5)
                              const auto* place = setting == nullptr ? map.placeFor(event.control) : nullptr;
                              const auto encoding = place != nullptr ? place->encoding : setting != nullptr ? setting->encoding : cm::Encoding::binaryOffset;
                              if (args.hasProperty("steps"))
                              {
                                  if (event.note || encoding == cm::Encoding::absolute)
                                      return textResult("Not sent: " + event.control.describe() + " is mapped as a knob or fader with end stops; give it a value.", true);
                                  const int steps = juce::jlimit(-63, 63, static_cast<int>(args["steps"]));
                                  switch (encoding)
                                  {
                                      case cm::Encoding::twosComplement: event.value = steps < 0 ? 128 + steps : steps; break;
                                      case cm::Encoding::signBit:        event.value = steps < 0 ? 64 - steps : steps; break;
                                      case cm::Encoding::offsetGap:      event.value = steps < 0 ? 63 + steps : 64 + steps; break;
                                      case cm::Encoding::binaryOffset:
                                      case cm::Encoding::absolute:
                                      default:                           event.value = 64 + steps; break;
                                  }
                              }
                              else if (args.hasProperty("value"))
                                  event.value = juce::jlimit(0, 127, static_cast<int>(args["value"]));
                              else
                                  return textResult("Not sent: give a value or steps.", true);

                              const bool learning = setup.isLearning();
                              const int serial = model.popup().serial;
                              const auto where = [&model]
                              {
                                  const int pages = model.controllerPageCount();
                                  juce::StringArray knobs;
                                  for (int k = 1; k <= coolsynth::ui::InterfaceModel::knobsPerPage; ++k)
                                      if (auto* p = model.controllerKnobParameter(k))
                                          knobs.add("knob " + juce::String(k) + " " + model.controllerKnob(k).name + " (" + p->getParameterID() + ")");
                                  return model.cardWhere(model.controllerCard()) + ", page " + juce::String(model.controllerPageIndex() + 1) + " of "
                                         + juce::String(juce::jmax(1, pages)) + (knobs.isEmpty() ? juce::String() : ": " + knobs.joinIntoString(", "));
                              };
                              const auto before = where();
                              synth.getControllerInput().handle(event);
                              juce::String out = "Sent " + event.control.describe() + (event.note ? ", velocity " : ", value ") + juce::String(event.value) + ". ";
                              if (learning)
                                  out << "A learn was listening: it heard it.";
                              else if (place != nullptr)
                                  out << "It reached " + cm::placeName(place->place) + " (as " + (encoding == cm::Encoding::absolute ? "a " : "an ") + cm::encodingName(encoding) + ").";
                              else if (setting != nullptr)
                                  out << "It reached the setting " + model.settingName(setting->parameterId) + " (" + setting->parameterId + ").";
                              else
                                  out << "It reached nothing: this computer's mapping does not have it.";
                              if (model.popup().serial != serial)
                                  out << " Moved: " + model.popup().name + " to " + model.popup().value + ".";
                              else
                                  out << " Nothing moved.";
                              const auto after = where();
                              out << (after == before ? " The knobs follow " : " The knobs follow now ") + after + ".";
                              return textResult(out);
                          } });

        tools.push_back({ "screenshot",
                          "A picture of CoolSynth's window as the player sees it now, or of one part of the page, enlarged: for checking "
                          "the drawing itself (text cut off, overlaps, colours). Anything set a moment before is in it. read_screen gives "
                          "what it shows as text. Windows only for the page (on the Mac and Linux it says it is not available).",
                          objectSchema({ { "area", typeSchema("string", "Optional: any name read_screen lists ('fader.volume', 'arpView'), or "
                                                                        "'x,y,w,h' in the view's pixels, as read_screen's boxes; empty: the whole window") },
                                         { "zoom", typeSchema("number", "With an area: 1 to 3 times its size, 2 by default") },
                                         { "scale", typeSchema("number", "The whole window: 1 to 4 times its size; the screen's own pixels by default") },
                                         { "file", typeSchema("string", "Optional: a full path to write the PNG to as well") } }),
                          [screen](const juce::var& args)
                          {
                              const auto area = args["area"].toString();
                              const double zoom = area.isNotEmpty() ? (args.hasProperty("zoom") ? juce::jlimit(1.0, 3.0, static_cast<double>(args["zoom"])) : 2.0)
                                                                    : (args.hasProperty("scale") ? juce::jlimit(1.0, 4.0, static_cast<double>(args["scale"])) : 0.0);
                              return screen.picture(area, zoom, args["file"].toString());
                          },
                          true });

        tools.push_back({ "read_screen",
                          "The page as text, as it is now: its view's size, the hint line, the focus, then every part shown, one a line: "
                          "its name (the page's part= name, else the setting's id, else its id), what it is, its words, its value as the "
                          "screen shows it, its states (chosen, dim, on...) and its box x,y,w,h in the view's pixels. With a name, that "
                          "part and the parts inside it. click, hover, drag and screenshot take these names.",
                          objectSchema({ { "name", typeSchema("string", "Optional: a part's name, to read only it and what it holds") } }),
                          [screen](const juce::var& args)
                          {
                              const auto read = screen.run("CS_SCREEN.read(" + juce::JSON::toString(args["name"].toString()) + ")");
                              return textResult(read.text, ! read.ok);
                          },
                          true });

        // 0.26.0: the player's own files in, as a drop on a card takes them (OwnFiles.h)
        tools.push_back({ "drop_files",
                          "Drops files or a folder (full paths) on a layer's Sample or Grain card, as a drop from the file manager does: "
                          "they are copied into your files (Documents/CoolSynth/My Samples; the same name with the same contents is the one there, "
                          "other contents are saved as 'Name (2).wav'), then loaded as one undo step. A Sample card takes one file, a folder (at most 64 "
                          "files, no subfolders) or several loose files (a new folder named after the first); a Grain card the first file. A single file "
                          "turns the card's Tune to Auto (its note found when it is measured: read_sound's fileNote); a folder sets Files to Keymap when every "
                          "file names a note, else Kit. Without a card, the answer is what the hint line would say while dragging. "
                          "With name instead of layer and slot, the files are dragged onto the screen as from the file manager: onto the middle of the "
                          "part read_screen lists by that name, the page naming the card under it, which is lit while it takes them; drop false keeps "
                          "them hovering there (the card lit, the hint line's words), a later call drops or names another part.",
                          objectSchema({ { "layer", typeSchema("string", "'A' or 'B'") },
                                         { "slot", typeSchema("integer", "The generator slot, 1 to 3") },
                                         { "name", typeSchema("string", "Optional, instead of layer and slot: a part read_screen lists (a card's picture 'pA.g2', any part on the card)") },
                                         { "drop", typeSchema("boolean", "Optional, with name: false hovers without dropping (default true)") },
                                         { "files", typeSchema("array", "Full paths of WAV, AIFF or FLAC files, or of one folder") } },
                                       { "files" }),
                          [&synth, screen](const juce::var& args)
                          {
                              namespace s = coolsynth::samples;
                              juce::StringArray paths;
                              if (const auto* list = args["files"].getArray())
                                  for (const auto& p : *list)
                                      paths.add(p.toString());
                              int part = args["layer"].toString().equalsIgnoreCase("B") ? 1 : 0;
                              int slot = juce::jlimit(1, pv3::partGeneratorSlots, static_cast<int>(args["slot"]));
                              juce::String said;
                              if (const auto name = args["name"].toString(); name.isNotEmpty())
                              {
                                  // the screen's way: the part's middle in the page's pixels, then the view's points, as a drag
                                  // from the file manager arrives (ScreenView.cpp's FileDragAndDropTarget)
                                  const auto found = screen.run("CS_SCREEN.box(" + juce::JSON::toString(name) + ") + '|' + innerWidth + ',' + innerHeight");
                                  if (! found.ok)
                                      return textResult(found.text, true);
                                  const auto box = juce::StringArray::fromTokens(found.text.upToFirstOccurrenceOf("|", false, false), ",", {});
                                  const auto view = juce::StringArray::fromTokens(found.text.fromFirstOccurrenceOf("|", false, false), ",", {});
                                  if (box.size() != 4 || view.size() != 2 || view[0].getDoubleValue() <= 0.0 || view[1].getDoubleValue() <= 0.0)
                                      return textResult("Nothing named " + name + " is shown.", true);
                                  const bool drop = ! args.hasProperty("drop") || static_cast<bool>(args["drop"]);
                                  struct Wait
                                  {
                                      juce::WaitableEvent done;
                                      juce::String words, card;
                                  };
                                  auto wait = std::make_shared<Wait>();
                                  bool asked = false;
                                  screen.onMessageThread([&, wait]
                                  {
                                      auto* page = coolsynth::screen::findPage(screen.window ? screen.window() : nullptr);
                                      if (page == nullptr)
                                          return;
                                      asked = true;
                                      auto& area = page->pageArea();
                                      const auto x = (box[0].getDoubleValue() + box[2].getDoubleValue() / 2.0) * area.getWidth() / view[0].getDoubleValue();
                                      const auto y = (box[1].getDoubleValue() + box[3].getDoubleValue() / 2.0) * area.getHeight() / view[1].getDoubleValue();
                                      page->dragFiles(paths, { static_cast<float>(x), static_cast<float>(y) }, drop, [wait](const juce::String& words, const juce::String& card)
                                      {
                                          wait->words = words;
                                          wait->card = card;
                                          wait->done.signal();
                                      });
                                  });
                                  if (! asked)
                                      return textResult("No page to drop on: the app's window is closed or shows something else.", true);
                                  if (! wait->done.wait(dropWaitMs))
                                      return textResult("The drop did not finish within " + juce::String(dropWaitMs / 1000) + " s.", true);
                                  if (! drop)
                                      return textResult("Hovering over " + (wait->card.isNotEmpty() ? wait->card : juce::String("no card")) + ". Hint line: " + wait->words + ".");
                                  if (wait->card.isEmpty() || ! wait->card.startsWith("p") || ! wait->card.contains(".g"))
                                      return textResult("Dropped on " + (wait->card.isNotEmpty() ? wait->card : juce::String("no card")) + ". Hint line: " + wait->words + ".");
                                  part = wait->card.startsWith("pB") ? 1 : 0;
                                  slot = juce::jlimit(1, pv3::partGeneratorSlots, wait->card.fromLastOccurrenceOf(".g", false, false).getIntValue());
                                  said = wait->words;
                              }
                              juce::var result;
                              screen.onMessageThread([&]
                              {
                                  const s::SlotRef ref { part, slot };
                                  if (args["name"].toString().isEmpty())
                                  {
                                      const auto card = s::cardOf(synth, ref);
                                      said = card.has_value() ? s::own::load(synth, ref, s::own::take(paths, *card)) : s::own::hoverWords(paths, std::nullopt, {});
                                  }
                                  synth.levelUserFilesNow(); // its gain and note here and now
                                  const auto file = synth.getUserFile(part, slot);
                                  const double note = synth.getUserFileNote(part, slot);
                                  const auto* tune = synth.getValueTreeState().getParameter(pv3::tuneParameterId({ part == 0 ? pv3::Part::a : pv3::Part::b, pv3::SlotKind::generator, slot }));
                                  const auto* files = synth.getValueTreeState().getParameter(pv3::filesParameterId({ part == 0 ? pv3::Part::a : pv3::Part::b, pv3::SlotKind::generator, slot }));
                                  result = textResult("Hint line: " + said + ". " + juce::String(part == 0 ? "A" : "B") + " G" + juce::String(slot) + " plays '" + file + "'"
                                                      + (file.isNotEmpty() ? ", levelled by " + juce::String(synth.getUserFileGain(part, slot), 2) + " dB" : juce::String())
                                                      + (note >= 0.0 ? ", found " + coolsynth::synth::v3::fileNames::describe(note) + (synth.userFileNoteByName(part, slot) ? " from its name" : "")
                                                                     : note > -1.5 ? juce::String(", no clear pitch") : juce::String())
                                                      + (tune != nullptr ? ", Tune " + tune->getCurrentValueAsText() : juce::String())
                                                      + (files != nullptr ? ", Files " + files->getCurrentValueAsText() : juce::String()) + ".");
                              });
                              return result;
                          },
                          true });

        tools.push_back({ "add_files",
                          "Copies files (full paths) into your files as the Samples tab's Add files button does after its window (the button itself "
                          "opens the system's file window, which this tool leaves out): the same rules for a name in use; nothing is loaded.",
                          objectSchema({ { "files", typeSchema("array", "Full paths of WAV, AIFF or FLAC files") } }, { "files" }),
                          [](const juce::var& args)
                          {
                              juce::StringArray paths;
                              if (const auto* list = args["files"].getArray())
                                  for (const auto& p : *list)
                                      paths.add(p.toString());
                              juce::String said;
                              const auto added = coolsynth::samples::own::add(paths, said);
                              return textResult(said + (added.isEmpty() ? juce::String() : " (" + added.joinIntoString(", ") + ")"));
                          } });

        tools.push_back({ "click",
                          "Clicks a part of the page by the name read_screen gives it, or a place 'x,y' in the view's pixels, as the mouse "
                          "does: pressed and let go on whatever lies there, so a box or a menu over it takes the click as it would take "
                          "the player's. A setting (a knob, a slider, a fader: its name is its id or its part= name) with a value 0 to 1 is "
                          "moved there as one drag, one undo step; with a choice the text is typed on its value line, as Enter value then "
                          "Return. A text field takes the choice as its text; a part whose click opens one of the page's menus (the Arp's "
                          "large view's 'arpView.notes.3' or 'arpView.notes.3.octave') takes it as the row to pick there. The Arp's large "
                          "view's bars and keys are settings by id ('arpStepVelocity3', 'arpStepLength3', 'arpStepOn3'). A picture's handle "
                          "(read_screen lists it as '<picture>.<handle>' with its value: 'pA.p1.cutoff', 'pA.amp.large.decay', "
                          "'pA.mod.step.s3', 'pA.i2.large.band1') takes a choice 'x y', each 0 to 1 of its picture across and down, and "
                          "moves there as one drag, one undo step; a small picture that opens a large view says so ('opens pA.amp.large') "
                          "and opens it with a click. A card picture's large view holds the card's controls under the picture, "
                          "each '<picture>.knob.<setting>' ('pA.amp.large.knob.attack', 'pA.g1.large.knob.sample'), and its "
                          "readout line ('pA.amp.large.readout'). A large view stays open until its × ('picture.close' for a card "
                          "picture's, 'arpView.close' for the Arp's), Escape (it closes the topmost), the same opener again (where "
                          "the box does not cover it), a view switch, or for a card picture's a click on the dimmed views round "
                          "it ('picture.dim'; a drag begun in the box and let go outside closes nothing). A Sample's loop band "
                          "('pA.g1.large.loop', between the loop's flags at the foot) takes a choice 'x y' and moves the loop "
                          "whole, its length kept. The faders' meters are parts of their own ('meter.layerA', 'meter.layerB', "
                          "'meter.effects', 'meter.volume'), their value the level shown ('-6.0 dB peak', '-inf dB'), the hint line "
                          "saying it while the pointer rests there (hover). "
                          "A knob a modulator moves says its value in use while a note sounds ('(live dot at 62 %)'). On "
                          "the Mods card, with several routes, 'modrow.route' ('Route 1 of 2') steps the amount bar and "
                          "the row to the next route on a click; its Matrix button selects that route in the Matrix; a card driven by a route while folded is listed with 'hidden-mod', an effect "
                          "kept at its size with 'kept', a combine block whose mode does nothing with 'pale'. The Layer "
                          "lane's pictures ('pA.layer.output' and the like) say their values. An EQ card's small "
                          "picture has its bands as handles ('pA.i1.band2') while they lie 8 px apart on it, else it "
                          "opens its large view. "
                          "A large view's head buttons are parts too ('pA.mod.lfo1.large.sine', "
                          "'pA.mod.lfo1.large.steps', 'pA.g1.large.snap'); its count takes a choice, the number ('pA.mod.lfo1.large.grid' "
                          "'16'). The drawn LFO's picture itself ('pA.mod.lfo1.large') takes a choice 'x y' and adds a point there; a "
                          "Sample's overview ('pA.g1.large.overview') a choice 'from to', each 0 to 1 of the recording, and shows that "
                          "span; its selection ('pA.g1.large.select', its value the selection's times) a choice 'x0 x1', each 0 to 1 "
                          "of the picture across, as one drag across the wave, and its buttons 'pA.g1.large.setStartEnd', "
                          "'.setLoop' and '.zoomToSelection' use it (dim without one). The sound browser's foot: 'browser.preview' "
                          "switches Preview, a phrase after each sound the player picks (never after load_preset), 'browser.undo' "
                          "puts back what the last load replaced and stays open, 'browser.cancel' puts back the sound as the "
                          "browser opened (or became a card's) as one undo step and closes, 'browser.done' closes and keeps "
                          "it, as the × 'browser.close' does; its rows are 'browser.row.1' on, and right true opens a sample row's "
                          "menu on the page ('sampleMenu.loadA', 'sampleMenu.loadB', 'sampleMenu.show'). Menus the synth opens "
                          "itself (a setting's right-click, a sound row's) are the system's own and not on the page. Answers with what was clicked, then the view, the hint line and the focus "
                          "a moment later.",
                          objectSchema({ { "name", typeSchema("string", "A part's name from read_screen, e.g. 'sound.next', 'view.editor', "
                                                                        "'pA.p1.p1', or 'x,y'") },
                                         { "value", typeSchema("number", "For a setting: 0 to 1 of its travel") },
                                         { "choice", typeSchema("string", "For a setting: a value typed ('40%', '1.2 kHz'); for a text field: its text; "
                                                                          "for a part that opens a menu: the row to pick ('3rd note', '+1 oct'); "
                                                                          "for a picture's handle: 'x y' ('0.4 0.25'); for a count: "
                                                                          "its number; for an overview: 'from to'; for a Sample's "
                                                                          "selection: 'x0 x1'") },
                                         { "right", typeSchema("boolean", "A right-click: the page's menu there opens (a sample row's in the "
                                                                          "browser, 'browser.row.3'; a card's), its rows parts of their own "
                                                                          "('sampleMenu.loadA') to click next") } },
                                       { "name" }),
                          [screen](const juce::var& args)
                          {
                              const bool right = args.hasProperty("right") && static_cast<bool>(args["right"]);
                              return screen.actAndRead("CS_SCREEN.click(" + juce::JSON::toString(args["name"].toString()) + ", "
                                                       + (args.hasProperty("value") ? juce::String(static_cast<double>(args["value"])) : juce::String("null")) + ", "
                                                       + juce::JSON::toString(args["choice"].toString()) + ", " + (right ? "true" : "false") + ")");
                          },
                          true });

        tools.push_back({ "drag",
                          "Drags on the page as the mouse does: pressed on 'from' (a part's name from read_screen or 'x,y'), moved in "
                          "steps onto 'onto' (a name, 'x,y', or 'nothing': off the page), then let go, so the page does what a hand's drag "
                          "does there (a modulator's tile onto a knob makes a route; a card's head along its lane moves the card). With "
                          "drop false it stays held over 'onto': read_screen and screenshot show it, and the next drag or a click on "
                          "'release' lets go. Answers with what it was dropped on, then the view, the hint line and the focus.",
                          objectSchema({ { "from", typeSchema("string", "Where it is pressed: a part's name, e.g. 'source.lfo1', or 'x,y'; 'release' lets a held drag go") },
                                         { "onto", typeSchema("string", "Where it is let go: a part's name, e.g. 'pA.p1.p1', 'x,y' or 'nothing'") },
                                         { "drop", typeSchema("boolean", "Let go (true by default); false keeps it held over 'onto'") } },
                                       { "from" }),
                          [screen](const juce::var& args)
                          {
                              const bool drop = ! args.hasProperty("drop") || static_cast<bool>(args["drop"]);
                              return screen.actAndRead(args["from"].toString() == "release" ? juce::String("CS_SCREEN.release()")
                                                       : "(CS_SCREEN.release(), CS_SCREEN.drag(" + juce::JSON::toString(args["from"].toString()) + ", "
                                                             + juce::JSON::toString(args["onto"].toString()) + ", " + (drop ? "true" : "false") + "))");
                          },
                          true });

        tools.push_back({ "hover",
                          "Rests the pointer on a part by the name read_screen gives it, or at 'x,y', as the mouse does without a click: "
                          "the hint line says what it says there, and the page shows what it shows under a resting pointer. 'nothing' "
                          "moves the pointer off the page. Answers with where it rests, then the view, the hint line and the focus.",
                          objectSchema({ { "name", typeSchema("string", "A part's name, e.g. 'source.lfo1', 'x,y', or 'nothing'") } }, { "name" }),
                          [screen](const juce::var& args)
                          {
                              return screen.actAndRead("CS_SCREEN.hover(" + juce::JSON::toString(args["name"].toString()) + ")");
                          },
                          true });

        tools.push_back({ "computer_keys",
                          "The computer keyboard as piano keys, the app's (0.9.5): holds keys by their place, named as on a US keyboard "
                          "whatever the layout (A S D F G H J K L ; ' play C4 to F5 white, W E T Y U O P the black keys; Z and X the "
                          "octave, C and V the velocity, Space Hold; the on-screen keys show C0 to A6 at octave 0). Each call holds exactly the keys listed: what was held and is not "
                          "listed is let go, an empty list lets every one go and reads the real keyboard again. 'hold' sets Hold, 'on' "
                          "switches the computer keys (KEYS on the hint line). Answers with the keys, octave, velocity, Hold and the "
                          "notes sounding.",
                          objectSchema({ { "keys", juce::var(object({ { "type", "array" }, { "items", object({ { "type", "string" } }) },
                                                                      { "description", "The keys held, by US names, e.g. [\"A\", \"D\", \"G\"]; [] lets go" } })) },
                                         { "hold", typeSchema("boolean", "Optional: Hold on or off") },
                                         { "on", typeSchema("boolean", "Optional: the computer keys on or off") } },
                                       {}),
                          [window, &synth](const juce::var& args)
                          {
                              using coolsynth::ui::ComputerKeys;
                              auto* page = coolsynth::screen::findPage(window ? window() : nullptr);
                              if (page == nullptr)
                                  return textResult("No page to play on: the app's window is closed or shows something else.", true);
                              if (! synth.isApp() || synth.inDaw())
                                  return textResult("Not here: the computer keys are the app's; in a host the keys are the host's.", true);
                              juce::StringArray held;
                              if (const auto* list = args["keys"].getArray())
                                  for (const auto& k : *list)
                                      held.add(k.toString());
                              else if (args["keys"].isString())
                                  held.addTokens(args["keys"].toString(), ",", {});
                              std::set<int> places;
                              juce::StringArray unknown;
                              for (const auto& k : held)
                                  if (k.trim().isNotEmpty())
                                  {
                                      if (const int p = ComputerKeys::placeNamed(k); p != 0)
                                          places.insert(p);
                                      else
                                          unknown.add(k.trim());
                                  }
                              if (! unknown.isEmpty())
                                  return textResult("Not a computer key: " + unknown.joinIntoString(", ") + " (A S D F G H J K L ; ' W E T Y U O P Z X C V Space).", true);
                              auto& typing = page->computerKeys();
                              auto& model = synth.getInterfaceModel();
                              if (args.hasProperty("on") && static_cast<bool>(args["on"]) != synth.computerKeysOn())
                              {
                                  synth.chooseComputerKeys(static_cast<bool>(args["on"]));
                                  if (! synth.computerKeysOn())
                                      typing.releaseAll();
                              }
                              if (args.hasProperty("hold") && static_cast<bool>(args["hold"]) != model.holdOn())
                                  model.toggleHold();
                              if (synth.computerKeysOn())
                              {
                                  const bool letGo = places.empty();
                                  typing.holdFromOutside(std::move(places));
                                  (void) typing.readKeys(true);
                                  if (typing.takeSpace())
                                      model.toggleHold();
                                  if (letGo)
                                      typing.holdFromOutside(std::nullopt);
                              }
                              if (! synth.computerKeysOn())
                                  return textResult("Computer keys: off (Keys on the hint line switches them on)");
                              const auto name = [](int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 4); };
                              juce::StringArray down, notes;
                              for (const int p : typing.placesDown())
                                  down.add(ComputerKeys::usNameOf(p));
                              for (const int n : typing.notesSounding())
                                  notes.add(name(n));
                              return textResult("Computer keys: on, layout " + typing.layout().name + " (" + typing.letterOf(ComputerKeys::placeA) + " plays "
                                                + name(typing.lowNote()) + "), octave " + name(typing.lowNote()) + " to " + name(typing.lowNote() + 17) + ", velocity "
                                                + juce::String(typing.velocity()) + ", Hold " + (model.holdOn() ? "on" : "off") + ", held "
                                                + (down.isEmpty() ? juce::String("none") : down.joinIntoString(" ")) + ", sounding "
                                                + (notes.isEmpty() ? juce::String("none") : notes.joinIntoString(" ")));
                          } });

        tools.push_back({ "read_log",
                          "The latest lines of this session's flight log: notes, knob changes ('set id value'), file choices, "
                          "presets, MiniLab events, and each second's voices and loudest level.",
                          objectSchema({ { "lines", typeSchema("integer", "How many of the last lines, 60 by default, at most 2000") },
                                         { "quiet", typeSchema("boolean", "Leave out the once-a-second lines without voices (true by default)") } }),
                          [](const juce::var& args)
                          {
                              const auto file = coolsynth::diag::FlightRecorder::instance().logFile();
                              if (! file.existsAsFile())
                                  return textResult("No flight log in this session.", true);
                              const int wanted = juce::jlimit(1, 2000, args.hasProperty("lines") ? static_cast<int>(args["lines"]) : 60);
                              const bool quiet = ! args.hasProperty("quiet") || static_cast<bool>(args["quiet"]);
                              juce::StringArray all;
                              file.readLines(all);
                              juce::StringArray kept;
                              for (const auto& line : all)
                              {
                                  if (quiet && (line.contains("% of the second") || line.contains("memory: working set")
                                                || (line.contains("second: worst block") && line.contains("voices 0,"))))
                                      continue;
                                  kept.add(line);
                              }
                              kept.removeRange(0, std::max(0, kept.size() - wanted));
                              return textResult(file.getFileName() + ":\n" + kept.joinIntoString("\n"));
                          } });

        return tools;
    }
}
