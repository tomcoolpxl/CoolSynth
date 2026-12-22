#include "CoolSynthTools.h"

#include <algorithm>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "diagnostics/FlightRecorder.h"
#include "interface/ControllerInput.h"
#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/panel/Board.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/FileNoteNames.h"
#include "synth/v3/UserLibrary.h"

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

        /** The panel in the app's window, wherever it sits among the window's components (D227). */
        PanelEditor* findPanel(juce::Component* component)
        {
            if (component == nullptr)
                return nullptr;
            if (auto* panel = dynamic_cast<PanelEditor*>(component))
                return panel;
            for (auto* child : component->getChildren())
                if (auto* panel = findPanel(child))
                    return panel;
            return nullptr;
        }

        juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
        {
            return synth.getValueTreeState().getParameter(id);
        }

        juce::String valueOf(SynthAudioProcessor& synth, const juce::String& id)
        {
            if (auto* p = parameter(synth, id))
                return p->getCurrentValueAsText();
            return {};
        }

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
                    if (auto* p = parameter(synth, pv3::fixedParameterId(path, fixed)); p != nullptr && (juce::String(fixed) != "end" || type == "Sample"))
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

        void set(juce::RangedAudioParameter& p, float normalised)
        {
            p.beginChangeGesture();
            p.setValueNotifyingHost(normalised);
            p.endChangeGesture();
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
                                          set(*p, p->getValueForText(property.value.toString()));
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
                          "Gives a slot a type (e.g. slot 'pA.g1', type 'Sample'), with that type's own defaults, as the panel's "
                          "type list does. Types: generators Off, VA, Noise, FM2, FM4, Wavetable, String, Modal, Sample, Grain, Chip; "
                          "processors Off, Ladder, SVF, Crusher, Folder, Saturator, Formant, Comb, Diode; effects by their names (Distortion). "
                          "The stored name Drive works for both.",
                          objectSchema({ { "slot", typeSchema("string", "e.g. 'pA.g1', 'pB.p2', 'pA.i3', 'f1'") },
                                         { "type", typeSchema("string", "The type's name as the screen shows it") } },
                                       { "slot", "type" }),
                          [&synth](const juce::var& args)
                          {
                              const auto prefix = args["slot"].toString();
                              auto* type = parameter(synth, prefix + ".type");
                              if (type == nullptr)
                                  return textResult("No slot " + prefix, true);
                              // as the panel's type list: the model's one change of type (its file and modulations, WP15)
                              auto* choice = dynamic_cast<juce::AudioParameterChoice*>(type);
                              // the shown word or the stored one: "Saturator", "Distortion" and "Drive" (0.11.0, WP34 bundle 3)
                              const int index = choice != nullptr ? choice->choices.indexOf(coolsynth::ui::names::storedType(args["type"].toString()), true) : -1;
                              if (index < 0)
                                  return textResult("No type " + args["type"].toString() + " in " + prefix, true);
                              auto& model = synth.getInterfaceModel();
                              // the step by the slot's name as it was, "Type VA"; the type as the panel shows it, "Saturator"
                              namespace names = coolsynth::ui::names;
                              const auto shown = [&] { return names::shownType(names::sectionOf(prefix), type->getCurrentValueAsText()); };
                              const bool changed = model.changeType(prefix + ".type", index, "Type " + names::nameOf(synth.getValueTreeState(), prefix));
                              const auto words = changed ? model.typeChangeWords() : juce::String();
                              if (! changed)
                                  return textResult(prefix + " is " + shown() + " already; nothing changed.");
                              return textResult(prefix + " is now " + shown() + ", at its defaults"
                                                + (words.isNotEmpty() ? "; " + words : juce::String()) + ".");
                          } });

        tools.push_back({ "list_presets",
                          "The factory presets: index, room, family and name, optionally only one room's. Listed in the "
                          "panel's order (the Atelier first); the index is the host's program number.",
                          objectSchema({ { "room", typeSchema("string", "A room's name, e.g. 'Night Bus'; empty lists all.") } }),
                          [](const juce::var& args)
                          {
                              const auto room = args["room"].toString();
                              juce::StringArray lines;
                              for (int i : coolsynth::presets::factoryShownOrder()) // as the panel lists them (D469)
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
                              synth.setCurrentProgram(index);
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
                          "card the knobs follow, eight a page, or the 8 macros with the Editor view hidden) or the main knob (the browse knob) by "
                          "steps, press a knob or the main knob, or 'page': press steps to the card's next page and round, turn steps "
                          "and stops at the ends. The pads do nothing in CoolSynth (D406). What it moves is heard and shows on the "
                          "panel's knobs; the card and page show in read_screen's MINILAB DISPLAY line and its outline's numbers.",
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
                          "A picture of CoolSynth's window as the player sees it now, in its theme, or of one part of the panel, enlarged: "
                          "for checking the drawing itself (text cut off, overlaps, colours). Anything set a moment before is in it. "
                          "read_screen gives what it shows as text.",
                          objectSchema({ { "area", typeSchema("string", "Optional: a section ('playStrip', 'soundList' (the sound list's popup while open), 'arpBox' (the Play view's Arp and Chord lanes and the Layer lane, "
                                                                        "lane.arp, lane.chord, lane.layer), 'editor', 'matrix', "
                                                                        "'hintLine', 'keysRow'; the Editor view shows 'editor' and on its Matrix tab 'matrix'), "
                                                                        "'browser' and 'saveSound' while open, "
                                                                        "any name read_screen lists ('macro.1', 'list.row.3', 'card.A.G1', 'prefs', a card's 'prefs.theme.silver'), or 'x,y,w,h' in the "
                                                                        "panel's design pixels (1280 wide, as high as read_screen's first line says); "
                                                                        "empty: the whole window") },
                                         { "zoom", typeSchema("number", "With an area: 1 to 3 times its size, 2 by default") },
                                         { "scale", typeSchema("number", "The whole window: pixels per point, 1 to 4; 2 by default, "
                                                                         "sharp enough for a README") },
                                         { "file", typeSchema("string", "Optional: a full path to write the PNG to as well") } }),
                          [window](const juce::var& args)
                          {
                              auto* component = window ? window() : nullptr;
                              if (component == nullptr || component->getWidth() <= 0)
                                  return textResult("No window to picture.", true);
                              const auto area = args["area"].toString();
                              juce::Image image;
                              juce::String what;
                              if (auto* shown = findPanel(component))
                                  shown->frameNow(); // what moved since the last frame, drawn now
                              if (area.isNotEmpty())
                              {
                                  auto* panel = findPanel(component);
                                  if (panel == nullptr)
                                      return textResult("No panel in the window.", true);
                                  juce::String error;
                                  const float zoom = args.hasProperty("zoom") ? static_cast<float>(static_cast<double>(args["zoom"])) : 2.0f;
                                  image = panel->pictureForMcp(area, zoom, error);
                                  if (! image.isValid())
                                      return textResult(error, true);
                                  what = "The panel's " + area + ", ";
                              }
                              else
                              {
                                  const float scale = args.hasProperty("scale")
                                                          ? juce::jlimit(1.0f, 4.0f, static_cast<float>(static_cast<double>(args["scale"])))
                                                          : 2.0f;
                                  image = component->createComponentSnapshot(component->getLocalBounds(), true, scale);
                                  what = "CoolSynth's window at " + juce::String(scale, 1) + " times its size, ";
                              }
                              juce::MemoryOutputStream png;
                              juce::PNGImageFormat().writeImageToStream(image, png);
                              juce::String saved;
                              if (const auto path = args["file"].toString(); path.isNotEmpty())
                              {
                                  if (! juce::File::isAbsolutePath(path))
                                      return textResult("file must be a full path.", true);
                                  const juce::File file(path);
                                  (void) file.getParentDirectory().createDirectory();
                                  if (! file.replaceWithData(png.getData(), png.getDataSize()))
                                      return textResult("Cannot write " + file.getFullPathName() + ".", true);
                                  saved = " Written to " + file.getFullPathName() + ".";
                              }
                              return imageResult(png.getMemoryBlock(), what + juce::String(image.getWidth()) + " x "
                                                                           + juce::String(image.getHeight()) + " pixels." + saved);
                          } });

        tools.push_back({ "read_screen",
                          "The panel as text, as it is now: its first lines say which views show (Controls, Play, Editor, Keys) and which tab; the top "
                          "card and bar (the sound's name, room and kind, tempo, load; the chain's chips as printed, one line each, narrowed "
                          "or full width, and the links between them; the slots switched off and left out; the scope's stage, locked or not), the sound list's popup while open with its "
                          "cursor and what plays, the Play view's Arp, Voices and Chord lanes, the Editor view's tabs and, on a layer's tab, each card with its type and four values (a compressor's card also its screen's input peak and reduction, its dot), on the Matrix, every routing under its group, "
                          "while a source is dragged its DRAG line (what it is over, what lights), "
                          "the hint line, the keys (48 white keys, C0 to A6 since 0.31.0, moved by the octave or a MiniLab), and every name in the panel's map with what it is and its value (macro.1 to "
                          "macro.8 in the pinned row of the Controls view (each a pin, a default, a macro or free; macro.N.unpin its x), a macro's name macro.N.name and its handle macro.N.handle (the drag tool takes either; the handle's drag shows the Editor view; a click on the name selects the macro, on the handle arms it: read_screen's \"armed macro:\" line), a free knob's \"+\" macro.N.pick (a click starts pick mode, read_screen's \"pick mode:\" line; the drag tool takes macro.N), the bar's view switch view.controls, view.play, view.editor, view.keys (each on or off; lid is view.editor's old name, pinned and macros view.controls'), "
                          "the top card's low row (0.34.0): with two layers its two sliders brightness and space at the left; with one layer two lines of eight small knobs, "
                          "row.brightness, row.space, row.glide, row.pan, row.transpose, row.fine, row.mode, row.voices, then row.bend, row.glideMode, row.priority, row.accent, row.threshold, row.slide, row.unison and the button row.more (the layer's big screen), "
                          "glide and closed.voices.mode/voices/bend/accent/threshold/slide leading to them (with two layers to the Layer lane's cards), "
                          "the faders fader.layerA, fader.layerB (each layer's Level, pA.mix.level and pB.mix.level), fader.effects (FX Mix), fader.volume (volumeFx, volume their second names; "
                          "each with its meter's level and peak left and right, over 0 dBFS or not, Volume's clip), "
                          "meter.out on Volume's fader, the scope (a click shows the main output) and its padlock scope.lock, the low row's sound unit sound.previous, sound.name, sound.next, "
                          "and its dark block sound.init, sound.save and sound.revert (play.save, play.revert; Save and Revert dim and doing nothing while nothing is edited, Save's lamp lit while it is), "
                          "the logo (a click opens the About box about.box with about.version and about.close; a click outside it or Escape closes it), prefs (the gear; prefs.version its version line), undo, redo, play.tap (the app), tempo, play.panic, "
                          "play.arp (top.arp), the Play view's Arp, Voices and Chord "
                          "lanes arpBox (lane.arp, then lane.chord under it; 0.34.0: the Layer lane lane.layer under them) with the sound's one arp: its switches arp.on (Arp), arp.latch (Hold) and arp.rhythm (Euclid), the layers it plays arp.layers.a, arp.layers.b and arp.layers.ab (A, B, A+B: one lit; 0.31.0), its knobs arp.rate (Div), arp.pattern, arp.octaves (Oct), "
                          "arp.gate, arp.swing, arp.chance, arp.rotation (Offset, -8 to +8 steps), the trigger loop's arp.steps (Length) and arp.pulses (Triggers), the note loop's arp.noteSteps (Length) and arp.notePulses (Triggers), ""all in view while Play shows (pale with the arp off; Offset and the loops also while Euclid is off), "
                          "chord.type (Custom 1 to 3 its last three), chord.strum, the round Learn button chord.learn (read_screen says its lamp: dimmed on a built-in chord or with Chord off, ready, or listening) and the Chord switch chord.on (0.31.0: the chord's own switch; chord.type runs from Octave to Custom 3), 0.32.0: the Arp's side column arp.more (opens its full view arp.full with arp.full.close, arp.full.screen (the pattern), arp.full.head.On, .Hold, .Euclid, .playsA, .playsB, .playsAB, .Div, .Pattern, .Oct (a choice's list .<name>.menu) and arp.full.knob.N), the Chord's chord.more (normal: makes it wide; wide: opens chord.full with chord.full.keys, chord.full.head.On, .Learn, .Chord and chord.full.knob.1, Strum), chord.less (the wide Chord's upper arrow, smaller again), the wide Chord's keys chord.keys, the Layer lane (lane.layer, 0.34.0: the layer picked; its cards layer.output, layer.range, layer.voices, layer.layers, each with .knob.N, .grow and .picture; the old names closed.voices.mode, .voices, .glide, .bend, .accent, .threshold, .slide, glide, tab.balance, tab.detune and tab.spread lead to its knobs), the zone lines under the keys keys.zones (the split note), the chain's chips "
                          "chain.A.G1, chain.A.amp, chain.B.P1, chain.master.F1 and so on, the sound list's popup sound.list (sound.name opens and closes it) with list.browse (Browse, the full browser), search, list.byRoom, "
                          "list.byKind, list.scroll (the scroll mark, read only: the rows in view and the count), list.row.1 and on (row.1 too), a sound row's menu list.row.N.menu (while open its rows by their words, "
                          "list.row.N.menu.Load into layer A and so on), "
                          "sound.name with (edited), the small boxes rename, rename.field, rename.Rename, rename.Cancel, "
                          "rename.Name already in use, replace, replace.Replace, replace.Cancel, delete, delete.Delete, delete.Cancel "
                          "while open, the sound browser while open (list.browse opens it): browser, browser.close, browser.tab.sounds, "
                          "browser.tab.mine, browser.tab.samples, browser.search, browser.layerA and browser.layerB (the head's names of each "
                          "layer's sound and room, kept on the sound loaded during an audition), browser.locks (the locked settings a load keeps), "
                          "browser.intoWhole, browser.intoA, browser.intoB (Load into: Whole by default and after closing; no Whole on Samples; "
                          "none from a card), "
                          "browser.for (from a Sample or Grain card: the head's For label, the card and what its slot plays; on Samples from the "
                          "sound's name the slot a click fills), browser.room.<name>, "
                          "browser.kind.<name>, browser.madeWith.<name>, on Samples browser.source.<name> (Instruments, Your files, Recent) "
                          "and browser.family.<name> (All families, Keys, ...), browser.row.N (N the row in view from 1) with .play, .star.K and "
                          ".menu (while open its rows browser.row.N.menu.<words>; a sample's row has none), browser.foot.stop, browser.foot.star.K, browser.undo, "
                          "browser.clear (not from a card), browser.hint, browser.showFolder (My sounds empty); Save sound while open (prefs.saveSound "
                          "opens it): saveSound, saveSound.close, saveSound.name, saveSound.kind (its menu saveSound.kind.menu and its "
                          "rows by their words), saveSound.save, saveSound.replace in its Replace step, saveSound.cancel; tab.layerA, tab.layerB, tab.matrix, tab.copy, matrix.list, matrix.grid, "
                          "matrix.row.N with .source, .amount, .remove, .via, .curve, matrix.fixed.A and .B, matrix.cell.*, the rack's card.A.G1 (card.<layer>.<slot>, M for a master effect) with .type, .grow (the arrow strip at its side: wider in its row, or its full view where the row has no room; .arrow and .more its old names), .fold (Fold under the picture, on cards that fold; .shrink its old name), the full view card.A.G1.opened (over the rows, which dim) with .opened.close (x), .opened.type, .opened.dim (the dimmed rows: a click closes it) and .opened.head.<name> (its switches and stepped choices; a choice's list .opened.head.<name>.menu), the editable pictures (0.33.0): card.A.AMPEG.picture (a click opens the big screen), .opened.picture with .point.attack, .point.decay, .point.release, .bend.attack, .bend.decay, .bend.release and a filter's .picture.handle (on the card too; the choice \"x y\", 0 to 1 of the picture, drags it there as one undo step; a value sets a bend), modrow.picture (an LFO's picture; a click opens its editor), the LFO editor lfo with lfo.picture (.point.N, .point.N.delete, .bend.N, .add and .step with the choice \"phase level\", a value types a point's level), lfo.grid (a value 1 to 16), lfo.shape.Sine, .Triangle, .Saw, .Square, .Randomsteps, lfo.<setting> (its knobs) and lfo.close, .lamp, .knob.N (with each modulation and its amount, its value in use, the span it shows and whether its track is dashed), .knob.N.name, .knob.N.mod (the rest dot under a modulated knob: its sources and amounts), .clear (x on the head, drawn while the pointer is on the card), .drag (the head, for the drag tool), an effect's .keep (Keep this size), the \"+\" tiles add.A.sources, add.A.filters, add.A.effects and add.master (add.B.* on Layer B), rack.A.sources, .filters, .effects and rack.M.effects (the lanes' name strips), the modulation lane's chips source.env1, source.lfo1 and so on (Env 1 and the sources in use; one without a chip is not listed) and source.add (+ Add modulator, its menu's rows source.add.menu.<name>), the modulation row's head with its power dot modrow.dot, drag.copy and drag.line while a source is dragged, drag.insert while a card is dragged, a big screen's group captions card.A.G1.opened.group.N, box.* for a knob's box, the sections), then the MiniLab's display. "
                          "Use it instead of a screenshot to see what the panel says.",
                          objectSchema({}),
                          [window](const juce::var&)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to read: the app's window is closed or shows something else.", true);
                              return textResult(panel->describeForMcp());
                          } });

        // 0.26.0: the player's own files in, as the panel takes them (OwnFiles.h)
        tools.push_back({ "drop_files",
                          "Drops files or a folder (full paths) on a layer's Sample or Grain card, as a drop from the file manager does: "
                          "they are copied into your files (Documents/CoolSynth/My Samples; the same name with the same contents is the one there, "
                          "other contents are saved as 'Name (2).wav'), then loaded as one undo step. A Sample card takes one file, a folder (at most 64 "
                          "files, no subfolders) or several loose files (a new folder named after the first); a Grain card the first file. A single file "
                          "turns the card's Tune to Auto (its note found when it is measured: read_sound's fileNote); a folder sets Files to Keymap when every "
                          "file names a note, else Kit. Without a card, the answer is what the hint line would say while dragging.",
                          objectSchema({ { "layer", typeSchema("string", "'A' or 'B'") },
                                         { "slot", typeSchema("integer", "The generator slot, 1 to 3") },
                                         { "files", typeSchema("array", "Full paths of WAV, AIFF or FLAC files, or of one folder") } },
                                       { "layer", "slot", "files" }),
                          [window, &synth](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel: the app's window is closed or shows something else.", true);
                              juce::StringArray paths;
                              if (const auto* list = args["files"].getArray())
                                  for (const auto& p : *list)
                                      paths.add(p.toString());
                              const int part = args["layer"].toString().equalsIgnoreCase("B") ? 1 : 0;
                              const int slot = juce::jlimit(1, pv3::partGeneratorSlots, static_cast<int>(args["slot"]));
                              const auto said = panel->board().dropFilesOn(part, slot, paths);
                              synth.levelUserFilesNow(); // its gain and note here and now
                              const auto file = synth.getUserFile(part, slot);
                              const double note = synth.getUserFileNote(part, slot);
                              const auto* tune = synth.getValueTreeState().getParameter(pv3::tuneParameterId({ part == 0 ? pv3::Part::a : pv3::Part::b, pv3::SlotKind::generator, slot }));
                              const auto* files = synth.getValueTreeState().getParameter(pv3::filesParameterId({ part == 0 ? pv3::Part::a : pv3::Part::b, pv3::SlotKind::generator, slot }));
                              return textResult("Hint line: " + said + ". " + juce::String(part == 0 ? "A" : "B") + " G" + juce::String(slot) + " plays '" + file + "'"
                                                + (file.isNotEmpty() ? ", levelled by " + juce::String(synth.getUserFileGain(part, slot), 2) + " dB" : juce::String())
                                                + (note >= 0.0 ? ", found " + coolsynth::synth::v3::fileNames::describe(note) + (synth.userFileNoteByName(part, slot) ? " from its name" : "")
                                                               : note > -1.5 ? juce::String(", no clear pitch") : juce::String())
                                                + (tune != nullptr ? ", Tune " + tune->getCurrentValueAsText() : juce::String())
                                                + (files != nullptr ? ", Files " + files->getCurrentValueAsText() : juce::String()) + ".");
                          } });

        tools.push_back({ "add_files",
                          "Copies files (full paths) into your files as the Samples tab's Add files button does after its window (the button itself "
                          "opens the system's file window, which this tool leaves out): the same rules for a name in use; nothing is loaded. With the "
                          "browser open on Samples, Your files, the list shows them, the first scrolled to.",
                          objectSchema({ { "files", typeSchema("array", "Full paths of WAV, AIFF or FLAC files") } }, { "files" }),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel: the app's window is closed or shows something else.", true);
                              juce::StringArray paths;
                              if (const auto* list = args["files"].getArray())
                                  for (const auto& p : *list)
                                      paths.add(p.toString());
                              return textResult(panel->board().addFiles(paths));
                          } });

        tools.push_back({ "click",
                          "Clicks a part of the panel by the name read_screen gives it, as the mouse does: a row of the sound list "
                          "(loads the whole sound, as the top bar's sound.previous and sound.next do; opens a room), a chip of the chain ('chain.A.P1' shows its stage on the scope and shows the Editor view on its card, the card in hand), "
                          "a button (the sound before or after, Prefs, By room, By kind, 'sound.name' opens or closes the sound list's popup and its 'list.browse' the browser, "
                          "'view.controls', 'view.play', 'view.editor' and 'view.keys' show or hide their part of the page ('lid' is view.editor's old name, 'pinned' and 'macros' view.controls'), "
                          "'scope.lock' locks the scope's trace as it stands and a click on 'scope' shows the main output, 'play.arp' and 'arp.on' switch the sound's arp, "
                          "'arp.latch', 'arp.rhythm', 'chord.learn' (only while ready or listening) and 'chord.on' switch theirs, 'arp.layers.a', 'arp.layers.b' and 'arp.layers.ab' choose the arp's layers; each "
                          "one undo step), a tab ('tab.layerA', 'tab.layerB', 'tab.matrix'), or sets a knob to a "
                          "value as one drag (one undo step; the lane's arp.rate and the other arp.* knobs, chord.type, chord.strum too). On the Matrix: 'matrix.list' and 'matrix.grid' switch; 'matrix.row.N' "
                          "selects a routing and 'matrix.cell.<source>.<target>' its lens (an empty socket's adds nothing and says how to add, as a single click; with the choice 'double-click' it adds the routing at +25 %, one undo step); 'matrix.row.N.amount' (or a lens's name) takes a value as a knob "
                          "does (0.5 is none); 'matrix.row.N.remove' removes it; 'matrix.row.N.source', '.via' and '.curve' take a choice by name; "
                          "'matrix.fixed.A' and 'matrix.fixed.B' open or fold the connections the engine always makes. On a layer's tab: 'card.A.G1' opens that slot for the MiniLab, its '.knob.N' takes a value, '.type' a type by its choice, '.grow' (the arrow strip at its side; '.arrow' and '.more' its old names) unfolds a folded card or opens all settings, '.fold' (Fold under the picture; '.shrink' its old name) folds a card that folds, and the opened card's '.shrink' (its strip) closes all settings (a dimmed one is refused; '.compact' and '.bar.N' went with compact cards in 0.12.0; read_screen gives each card's size: folded, folded by the lane, normal or all settings), '.keep' keeps an effect's card at its size (Keep this size in the head's menu), '.clear' empties the slot (one undo step; drawn while the pointer is on the card), 'add.A.sources' and the other \"+\" tiles open the type menu at the \"+\" or take a type by its choice (the group's first empty slot, one undo step), '.lamp' switches the slot on or off (one undo step; an off slot's knobs read 'idle: slot off'), '.grow.dot' is read only (a hidden setting modulated), '.knob.N.name' and '.knob.N.mod' (the rest dot) open its box (box.row.N.amount, .remove, box.matrix, box.reset, box.close); 'rack.A.sources', '.filters', '.effects' and 'rack.M.effects' fold every card of their lane, or unfold them all when all are folded. "
                          "The low row's sliders 'brightness' and 'space' take a value as a knob does (the Layer lane's knobs layer.<card>.knob.N take theirs), and their '.menu' (as every knob's '.menu') opens the knob menu: Reset, Enter value, MIDI learn, Lock through sound changes; on a card's knob also 'Modulate with' (its rows '...menu.Modulate with.<source>', as a tile dropped on the knob) and 'Remove modulation' (plain with one modulation; with several its rows '...menu.Remove modulation.<source>' and '...menu.Remove modulation.All'; dim with none). "
                          "A macro's 'macro.N', 'macro.N.name' or 'macro.N.handle' clicked with no value or choice selects it: what it moves outlined in its colour, the way to what does not show ringed, until a click elsewhere or 'escape' (read_screen's \"selected macro:\" line). "
                          "A macro's 'macro.N.handle' clicked arms it (again ends it; the Editor view shows): the answer names the knobs ringed; while armed a ringed or outlined knob or bar clicked with a value 0 to 1 sets how much the macro moves it (0.5 is none, 0 is -100 %, 1 is +100 %; one undo step; a routing made where there is none; at 0.5 it is removed), with the choice 'remove' removes it; a setting that cannot take it says why; a click elsewhere, 'escape', the Matrix tab or a load ends it; the layer tabs, the view switch, the side tabs and strips, the chain's chips and the handles work as ever. "
                          "A knob, a macro, a slider of the top card, a fader or an Arp lane knob clicked with a choice (no value) takes it as typed text, as Enter value then Return: '40%' on Brightness, '1.2 kHz' on a Cutoff; a text that says no value is refused, the answer and the hint line say '<name>: \"abc\" is not a value', and the box stays open until the keys tool's Escape from that name. "
                          "The sound list: 'list.row.N.menu' opens a sound row's menu as a right-click does, then "
                          "'list.row.N.menu.Load into layer A', '.Load into layer B', '.Rename' and '.Delete' (each with the menu's one-character "
                          "ellipsis U+2026 after it, as read_screen lists them), '.Show in folder' and '.Back' pick "
                          "its rows (a dim row does nothing); in the Rename box 'rename.field' takes the new name as its choice, "
                          "'rename.Rename' renames (a name in use asks 'replace.Replace' or 'replace.Cancel' next, the old sound to the "
                          "Recycle Bin), 'rename.Cancel' closes it; a macro's menu 'macro.N.menu' (or 'macro.N.name.menu') has Rename (with "
                          "the ellipsis) for the same box, where a blank name gives the macro its plain name back (also 'macro.N.menu.rename'), and a pinned knob's 'macro.N.menu.unpin' lets its pin go; any pinnable knob's menu, e.g. 'card.A.P1.knob.2.menu', has 'Pin to knob' ('...menu.pin') with the rows '...menu.pin.1' to '...menu.pin.8' and, while pinned, '...menu.unpin'; the Delete box's 'delete.Delete' moves the sound to the Recycle Bin, "
                          "'delete.Cancel' closes it. 'play.revert' loads the edited sound again as it was loaded (Ctrl+Z takes it back). "
                          "'undo' and 'redo' on the top bar take the last step back or do it again, as Ctrl+Z and Ctrl+Y, and name it on "
                          "the hint line; read_screen gives the step each would take, or dim with none. "
                          "The browser: 'list.browse' in the sound list's popup opens it; a tab, a filter row ('browser.room.Main Stage', 'browser.kind.Bass', "
                          "'browser.madeWith.FM') or 'browser.row.N' loads or chooses as a click does (the whole sound, or into layer A or B "
                          "after 'browser.intoA' or 'browser.intoB', one undo step; the loaded sound's own row does nothing); "
                          "'browser.intoWhole', 'browser.intoA' and 'browser.intoB' set Load into, which goes back to Whole when the browser closes; 'browser.row.N.play' auditions the row's sound with its kind's phrase "
                          "while every name and mark stays on the sound loaded (the sound loaded comes back on a second play of that row, another "
                          "row's play, 'escape', a load, a filter, a search, a tab, Load into changing or the browser's closing, not when the "
                          "pointer leaves),'browser.row.N.star.K' and 'browser.foot.star.K' rate (the "
                          "stars a sound has clear it), 'browser.search' takes the text as its choice, 'browser.row.N.menu' opens the row "
                          "menu, 'browser.undo' and 'browser.clear' as the foot's buttons, 'browser.close' or 'escape' closes it ('escape' ends "
                          "an audition first). "
                          "The Samples tab ('browser.tab.samples'): a Sample or Grain card's sample, its 'card.A.G1.knob.1' clicked with "
                          "no choice, opens the browser on Samples as that card's (with a choice it still picks from its list by name); "
                          "'browser.source.Your files' and 'browser.family.Keys' filter; 'browser.row.N' puts that sample in the card's "
                          "slot, one undo step (from the sound's name: into the first Sample or Grain card of Into's layer, A or B, else its first "
                          "empty slot made a Sample, and the browser becomes that card's); 'browser.row.N.play' puts it in the slot for a "
                          "preview and plays C3 for a second; 'browser.foot.stop' plays the slot's sample; 'browser.undo' puts back what the "
                          "slot played when the browser became the card's; from a card, a row of Sounds or My sounds loads into the card's "
                          "layer and the browser is the sound's again. A player's own file chosen is levelled in the background to the "
                          "library's -11.5 LUFS, a loud note's (its gain kept beside the file in the sound). Save "
                          "sound: 'saveSound.name' takes the name as its choice, 'saveSound.kind' a kind by name, 'saveSound.save' saves "
                          "(a name in use asks 'saveSound.replace' or 'saveSound.cancel' next, the old sound to the Recycle Bin), "
                          "'saveSound.cancel' and 'saveSound.close' close it. "
                          "layer.A and layer.B open Home on that layer; "
                          "chain.A.<code> puts the MiniLab's knobs on that slot. While Preferences shows, its buttons by their prefs.* names "
                          "(the theme, the value marks, your keyboard...); 'escape' closes a menu, a small box or a card. Answers with what the panel says afterwards, without the list of names (read_screen has it).",
                          objectSchema({ { "name", typeSchema("string", "e.g. 'list.row.3' (or 'row.3'), 'sound.next', 'list.byKind', 'view.keys', 'macro.1', "
                                                                        "'fader.volume', 'glide', 'view.controls', 'view.editor', 'scope.lock', 'tab.matrix', 'matrix.row.2.amount', 'layer.B', 'chain.A.P1'") },
                                         { "value", typeSchema("number", "For a knob, a card's bar or a routing's amount: 0 to 1 of its travel") },
                                         { "choice", typeSchema("string", "For matrix.row.N.source, .via or .curve, or a card's .type: the choice's name, e.g. 'Vibrato', 'Wavetable', "
                                                                          "'Off', 'Exponential'; saveSound.kind: a kind, e.g. 'Bass'; for a text field (rename.field, search, "
                                                                          "browser.search, saveSound.name): the text it takes; for a knob, a slider or a fader: a value typed; "
                                                                          "for an empty socket matrix.cell.*: 'double-click'") } },
                                       { "name" }),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to click: the app's window is closed or shows something else.", true);
                              const auto result = panel->clickForMcp(args["name"].toString(),
                                                                     args.hasProperty("value") ? std::optional<double>(static_cast<double>(args["value"]))
                                                                                                 : std::nullopt,
                                                                     args["choice"].toString());
                              return textResult(result + "\n\n" + panel->describeForMcp(false), result.startsWith("Nothing") || result.startsWith("Not "));
                          } });

        tools.push_back({ "drag",
                          "Drags a modulation source onto a knob, as the mouse does (WP09): 'from' a chip of a layer's tab "
                          "('source.env2', 'source.lfo1', 'source.velocity') or a macro's handle or name ('macro.1.handle', 'macro.1.name'), 'onto' a "
                          "knob by the name read_screen gives it ('card.A.P2.knob.1') or "
                          "'nothing'. A knob that can take the source gets a routing at +25 %, -25 % where a one-way source has less than "
                          "25 % room above the value (one undo step), and its box opens beside it; "
                          "one the source modulates already opens its box; one that cannot, or nothing, adds nothing. With drop false the "
                          "source stays in the air over its target: read_screen's DRAG line says what it is over and what lights, "
                          "screenshot shows the copy, the dotted line and the knobs that can take it, their empty track dashed (drag.copy and drag.line are their names); the "
                          "next drag or click 'escape' puts it back. 'from' a knob's span ('card.A.P2.knob.1.span': the span the selected or armed source shows on it) with 'amount' "
                          "drags that modulation's amount there, one undo step, as the mouse drags a span; at 0 the modulation is removed, with a notice and Undo (a fixed connection "
                          "is not dragged). 'from' an empty socket of the Matrix grid ('matrix.cell.Warmth.A.P2.Ladder.Cutoff') with 'amount' "
                          "drags up or down from it: the routing made and turned in one move, one undo step. 'from' a card's head ('card.A.G2.drag') "
                          "'onto' another card of its lane ('card.A.G1', its place; 'card.A.G1.before' or '.after', the gap on that side) moves "
                          "the card there with all its settings, the cards between one place along, one undo step (0.35.0; a source takes its "
                          "Combine along, the first source's Combine goes Off; the DAW's parameters stay with the places); with drop false the "
                          "card is lifted, its place an empty slot, and drag.insert is the insertion line. 'from' a free knob of the pinned row ('macro.3', its \"+\" macro.3.pick) 'onto' "
                          "a setting pins that setting to the knob, one undo step; only the setting under the pointer lights (0.11.0). "
                          "Answers with what the panel "
                          "says afterwards.",
                          objectSchema({ { "from", typeSchema("string", "A chip ('source.env2'), a macro's name ('macro.3.name'), a free knob's place ('macro.3'), a card's head ('card.A.G2.drag'), a knob's span ('card.A.G1.knob.3.span', a selected or armed source's) or a Matrix grid's socket ('matrix.cell.Warmth.A.P2.Ladder.Cutoff')") },
                                         { "onto", typeSchema("string", "A knob's or a bar's name, e.g. 'card.A.P2.knob.1', a card for a card's head ('card.A.G1'), or 'nothing' (not for a span)") },
                                         { "drop", typeSchema("boolean", "Let go (true by default); false keeps the drag on over its target") },
                                         { "amount", typeSchema("number", "For a ring or a socket: the modulation's amount, -1 to 1 (0.25 is +25 %)") } },
                                       { "from" }),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to drag on: the app's window is closed or shows something else.", true);
                              const bool drop = ! args.hasProperty("drop") || static_cast<bool>(args["drop"]);
                              const auto result = panel->dragForMcp(args["from"].toString(), args["onto"].toString(), drop,
                                                                    args.hasProperty("amount") ? std::optional<double>(static_cast<double>(args["amount"])) : std::nullopt);
                              return textResult(result + "\n\n" + panel->describeForMcp(false), result.startsWith("Nothing") || result.startsWith("Not "));
                          } });

        tools.push_back({ "hover",
                          "Rests the pointer on a part by the name read_screen gives it, as the mouse does without a click (WP15 E14): "
                          "the hint line says what it says there, and a chip ('source.lfo1'), a macro's name ('macro.1.name') or the "
                          "modulator row ('modrow') outlines every knob and bar the source moves in its colour; read_screen's OUTLINE "
                          "line names them, screenshot shows them. 'nothing' moves the pointer off. Answers with the hint line and the "
                          "outline, then the screen.",
                          objectSchema({ { "name", typeSchema("string", "A part's name, e.g. 'source.lfo1', 'macro.1.name', or 'nothing'") } }, { "name" }),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to hover on: the app's window is closed or shows something else.", true);
                              const auto result = panel->hoverForMcp(args["name"].toString());
                              return textResult(result + "\n\n" + panel->describeForMcp(false), result.startsWith("Nothing"));
                          } });

        tools.push_back({ "keys",
                          "Presses keys on the panel as the computer's keyboard does (WP12), never sent to the system: each goes to the "
                          "control with the keys' focus and up to the panel. Tab and Shift+Tab walk every control, F6 and Shift+F6 jump "
                          "between regions, Return and Space press a button, Shift+F10 or Menu open the focused control's menu, Escape "
                          "closes; letters, arrows, Page Up, Page Down, Home, End, Delete, Backspace, Ctrl+Z. Answers with the focus after "
                          "each key: its name and what a screen reader hears (role, name, value, states). read_screen's FOCUS line says "
                          "where it is; 'focus.mark' pictures the mark round it.",
                          objectSchema({ { "keys", juce::var(object({ { "type", "array" }, { "items", object({ { "type", "string" } }) },
                                                                      { "description", "Key presses in order, e.g. [\"Tab\", \"Shift+Tab\", \"F6\", \"Return\", \"Shift+F10\"]" } })) },
                                         { "from", typeSchema("string", "Optional: a name read_screen lists, given the focus first (as a Tab to it would)") } },
                                       { "keys" }),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to press keys on: the app's window is closed or shows something else.", true);
                              juce::StringArray keys;
                              if (const auto* list = args["keys"].getArray())
                                  for (const auto& k : *list)
                                      keys.add(k.toString());
                              else if (args["keys"].isString())
                                  keys.addTokens(args["keys"].toString(), ",", {});
                              const auto result = panel->keysForMcp(keys, args["from"].toString());
                              return textResult(result, result.startsWith("Nothing") || result.contains("Not a key"));
                          } });

        tools.push_back({ "computer_keys",
                          "The computer keyboard as piano keys, the app's (0.9.5): holds keys by their place, named as on a US keyboard "
                          "whatever the layout (A S D F G H J K L ; ' play C4 to F5 white, W E T Y U O P the black keys; Z and X the "
                          "octave, C and V the velocity, Space Hold; the on-screen keys show C0 to A6 at octave 0). Each call holds exactly the keys listed: what was held and is not "
                          "listed is let go, an empty list lets every one go and reads the real keyboard again. 'hold' sets Hold, 'on' "
                          "switches the computer keys (KEYS on the hint line). Answers with the keys, octave, velocity, Hold and the "
                          "notes sounding; read_screen's KEYS line says the same.",
                          objectSchema({ { "keys", juce::var(object({ { "type", "array" }, { "items", object({ { "type", "string" } }) },
                                                                      { "description", "The keys held, by US names, e.g. [\"A\", \"D\", \"G\"]; [] lets go" } })) },
                                         { "hold", typeSchema("boolean", "Optional: Hold on or off") },
                                         { "on", typeSchema("boolean", "Optional: the computer keys on or off") } },
                                       {}),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to play on: the app's window is closed or shows something else.", true);
                              juce::StringArray keys;
                              if (const auto* list = args["keys"].getArray())
                                  for (const auto& k : *list)
                                      keys.add(k.toString());
                              else if (args["keys"].isString())
                                  keys.addTokens(args["keys"].toString(), ",", {});
                              std::optional<bool> hold, on;
                              if (args.hasProperty("hold"))
                                  hold = static_cast<bool>(args["hold"]);
                              if (args.hasProperty("on"))
                                  on = static_cast<bool>(args["on"]);
                              const auto result = panel->computerKeysForMcp(keys, hold, on);
                              return textResult(result, result.startsWith("Not") || result.startsWith("No "));
                          } });

        tools.push_back({ "read_access",
                          "Reads the panel as a screen reader (Narrator, VoiceOver) gets it (WP12): one element a line, indented by its "
                          "place in the tree: its role, name, value, range, states (checked, expanded, selected...), actions and "
                          "description. Without 'name' the whole panel as shown; with a name read_screen lists, that part and what it "
                          "holds (a card, a region, a dialog).",
                          objectSchema({ { "name", typeSchema("string", "Optional: a name read_screen lists, e.g. 'card.A.P2'") } }),
                          [window](const juce::var& args)
                          {
                              auto* panel = findPanel(window ? window() : nullptr);
                              if (panel == nullptr)
                                  return textResult("No panel to read: the app's window is closed or shows something else.", true);
                              const auto result = panel->accessForMcp(args["name"].toString());
                              return textResult(result, result.startsWith("Nothing"));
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
