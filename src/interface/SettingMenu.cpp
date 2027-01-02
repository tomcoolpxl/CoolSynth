#include "interface/SettingMenu.h"

#include <array>
#include <memory>
#include <optional>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "interface/Notices.h"
#include "interface/RouteLines.h"
#include "synth/v3/Part.h"

namespace coolsynth::ui::settingMenu
{
    namespace
    {
        using Item = menu::Item;

        /** A mapping at MIDI learn's right (D448): "CC 74", the channel only when it is not 1. */
        juce::String mappingWords(const coolsynth::midi::ControlId& control)
        {
            const auto words = control.describe().replace(", channel ", " ch ");
            return words.endsWith(" ch 1") ? words.dropLastCharacters(5) : words;
        }

        /** A control as WP11 writes it in a notice: "CC 74 ch 1". */
        juce::String shortControl(const coolsynth::midi::ControlId& control) { return control.describe().replace(", channel ", " ch "); }

        /** A learn's progress in WP11's words (D403). The controller setup's card keeps ControllerSetup's own words, which
            are read here by their fixed starts and put in the list's. */
        juce::String learnProgressWords(const juce::String& progress, const juce::String& what)
        {
            const juce::String escape(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel"));
            if (progress.startsWith("Heard "))
            {
                const auto control = progress.fromFirstOccurrenceOf("Heard ", false, false).upToFirstOccurrenceOf(". ", false, false).replace(", channel ", " ch ");
                if (progress.contains("Now the other way"))
                    return control + " received. Turn the other way, then release" + escape;
                if (progress.contains("a little more"))
                    return control + " received. Turn a bit more, right then left" + escape;
            }
            if (progress.startsWith("That was a knob or fader"))
                return what + " needs a pad or button, not a knob.";
            return progress + escape;
        }

        Item row(int id, const juce::String& text, const juce::String& right = {}, bool enabled = true)
        {
            Item i;
            i.text = text;
            i.right = right;
            i.id = id;
            i.enabled = enabled;
            return i;
        }

        Item ruleItem()
        {
            Item rule;
            rule.kind = Item::Kind::separator;
            return rule;
        }

        /** The host's own rows for the setting (WP11): JUCE's HostProvidedContextMenu, which the VST3 wrapper and
            clap-juce-extensions give (https://docs.juce.com/master/structHostProvidedContextMenu.html); none in the app.
            A host's submenus come flat, their names before their rows ("Automation › Show"), as the kit's menus nest
            one deep. Their actions to `actions`, a row's id hostFirst plus its place there. */
        std::vector<Item> hostRows(const juce::PopupMenu& menu, std::vector<std::function<void()>>& actions)
        {
            std::vector<Item> out;
            const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x80\xba "));
            std::function<void(const juce::PopupMenu&, const juce::String&)> add = [&](const juce::PopupMenu& from, const juce::String& prefix)
            {
                for (juce::PopupMenu::MenuItemIterator it(from); it.next();)
                {
                    const auto& item = it.getItem();
                    if (item.isSeparator)
                    {
                        if (! out.empty() && out.back().kind != Item::Kind::separator)
                            out.push_back(ruleItem());
                        continue;
                    }
                    if (item.isSectionHeader)
                        continue;
                    if (item.subMenu != nullptr)
                    {
                        add(*item.subMenu, prefix + item.text + arrow);
                        continue;
                    }
                    Item r;
                    r.text = prefix + item.text;
                    r.enabled = item.isEnabled && item.action != nullptr;
                    r.ticked = item.isTicked;
                    r.lens = item.isTicked;
                    r.id = hostFirst + static_cast<int>(actions.size());
                    actions.push_back(item.action);
                    out.push_back(r);
                }
            };
            add(menu, {});
            while (! out.empty() && out.back().kind == Item::Kind::separator)
                out.pop_back();
            return out;
        }
    }

    Built build(SynthAudioProcessor& synth, Opener opener)
    {
        // One knob menu for every knob (WP11 bundle 1, D402's drawing, D448's picks): its head the place, Reset (as a
        // double-click), Enter value…, MIDI learn with the mapping at its right, Remove MIDI mapping, MIDI controller
        // setup…, Lock through sound changes (on Arp and on Hold also both at once, D719), and Host › with the host's own
        // rows for the setting where the host gives any. On a rack's knob Modulate with › and its modulations, each with Remove, and Remove all modulation (WP15 E13).
        namespace cm = coolsynth::midi;
        auto& model = synth.getInterfaceModel();
        auto* parameter = opener.parameter;
        const auto parameterId = parameter != nullptr ? parameter->getParameterID() : juce::String();
        // a knob that learns a controller's place (the faders: Layer A, Layer B, Effects 10 to 12, Volume 9), else its setting
        const int placeNumber = opener.place;
        const bool byPlace = placeNumber >= 9 && placeNumber <= 12;
        const auto place = placeNumber == 9 ? cm::Place::fader4
                                            : static_cast<cm::Place>(static_cast<int>(cm::Place::fader1) + juce::jlimit(0, 2, placeNumber - 10));
        const auto& map = cm::ControllerSetup::instance().map();
        std::optional<cm::ControlId> mapped;
        if (byPlace)
        {
            if (const auto* link = map.linkOf(place))
                mapped = link->control;
        }
        else if (parameterId.isNotEmpty())
            if (const auto* link = map.linkOf(parameterId))
                mapped = link->control;

        const auto rule = ruleItem();
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        const bool learnable = byPlace || parameterId.isNotEmpty();
        menu::Column column;
        // Enter value… names its click (WP15 bundle 6), as Reset names the double-click
       #if JUCE_MAC
        const juce::String typeClick("Cmd-click");
       #else
        const juce::String typeClick("Ctrl-click");
       #endif
        if (opener.resetIt)
            column.items.push_back(row(Row::reset, words::reset(), words::resetClick(), parameter != nullptr));
        if (opener.typeIt)
            column.items.push_back(row(Row::type, words::enterValue(), typeClick, opener.canType));
        // an idle knob's menu starts with its step where one action does it (WP26 pick 2 A): "Turn on Arp", "Choose a
        // sound for B…", a rule after it; none where the step needs a choice ("lower Mix")
        coolsynth::ui::Idle idle;
        if (opener.shownIdle && parameterId.isNotEmpty())
            idle = model.idleOf(parameterId);
        if (idle.action.isNotEmpty() && opener.wakeIt && (idle.chooseSoundFor < 0 || opener.opensSoundList))
            column.items.insert(column.items.begin(), { row(Row::wake, idle.action), rule });
        // a macro's knob on the Play strip: Rename… (WP15 E16), as Surge XT and Phase Plant rename a macro from its menu
        const int macro = opener.macro;
        if (macro >= 0)
        {
            if (opener.renameIt)
            {
                auto renameRow = row(Row::rename, "Rename" + ellipsis);
                renameRow.name = "rename";
                column.items.push_back(std::move(renameRow));
            }
            // a pinned knob's own menu (WP31): "Unpin Cutoff" between rules
            if (model.knobKind(macro + 1) == coolsynth::ui::InterfaceModel::KnobKind::pin)
            {
                auto unpinRow = row(Row::unpin, "Unpin " + model.knobName(macro + 1));
                unpinRow.name = "unpin";
                column.items.push_back(rule);
                column.items.push_back(std::move(unpinRow));
            }
            // a real macro's Clear (after 0.11.0), in its own group: the place emptied, Free with its "+" (the slot
            // menu's word for emptying a place)
            if (opener.clearMacro && model.knobKind(macro + 1) == coolsynth::ui::InterfaceModel::KnobKind::macro)
            {
                auto clearRow = row(Row::clear, "Clear");
                clearRow.name = "clear";
                column.items.push_back(rule);
                column.items.push_back(std::move(clearRow));
            }
        }
        // Modulate with › (WP12 "Making a routing without a mouse"), on a rack's knob or bar a source can reach: the
        // source strip's groups, then the macros by their names, a rule between; ticked when it moves the knob already,
        // left out when it cannot reach it; with the layer's slots in use, its rows dim under the notice's words
        auto& routings = synth.getModRoutings();
        const int modLayer = opener.modLayer;
        const bool onRack = parameterId.isNotEmpty() && modLayer >= 0;
        if (onRack && opener.modulateWith)
        {
            using Reach = coolsynth::ui::ModRoutings::Reach;
            std::vector<Item> sourcesRows;
            juce::String fullWords;
            // the sources in the one order every menu offers them (routes::sourceGroups, the Matrix's Source menu's
            // too), each group named for a screen reader as that menu heads its columns (0.9.6, TODO 57)
            for (const auto& group : coolsynth::ui::routes::sourceGroups())
            {
                std::vector<Item> found;
                for (const int source : group.sources)
                {
                    const auto reach = routings.reach(modLayer, source, parameterId);
                    if (reach == Reach::cannot)
                        continue;
                    auto r = row(Row::modFirst + source, routings.sourceName(modLayer, source), {}, reach != Reach::full);
                    r.ticked = reach == Reach::already;
                    r.group = group.name;
                    if (reach == Reach::full && fullWords.isEmpty() && opener.fullWords)
                        fullWords = opener.fullWords(source);
                    found.push_back(std::move(r));
                }
                if (found.empty())
                    continue;
                if (! sourcesRows.empty())
                    sourcesRows.push_back(rule);
                for (auto& r : found)
                    sourcesRows.push_back(std::move(r));
            }
            if (! sourcesRows.empty())
            {
                if (fullWords.isNotEmpty()) // the slots in use: said above the dim rows, itself dim
                    sourcesRows.insert(sourcesRows.begin(), { row(0, fullWords.trimCharactersAtEnd("."), {}, false), rule });
                auto modulateRow = row(Row::modulate, "Modulate with");
                modulateRow.children = std::move(sourcesRows);
                column.items.push_back(std::move(modulateRow));
            }
        }
        // Remove modulation (0.25.1, D619), right under Modulate with as Serum 2's knob menu keeps its sources and
        // removes together: with one modulation a plain row that removes it, its source and amount at the right; with
        // several, its rows, each source with its amount, then All; greyed with none. The engine's fixed connections
        // are not listed.
        std::vector<coolsynth::ui::RoutingRow> removable;
        if (onRack && opener.removeModulations)
        {
            for (const auto& r : routings.movers(parameterId))
                if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                    removable.push_back(r);
            const auto wordsOf = [&removable, &routings](std::size_t i)
            {
                const auto& r = removable[i];
                auto words = routings.sourceName(r.layer, r.source);
                // a master effect's setting moved by both layers' same source: "LFO 1 (A)", "LFO 1 (B)"
                for (std::size_t j = 0; j < removable.size(); ++j)
                    if (j != i && removable[j].source == r.source && removable[j].layer != r.layer)
                        words << (r.layer == 1 ? " (B)" : " (A)");
                return words;
            };
            const bool offered = ! column.items.empty() && column.items.back().id == Row::modulate;
            if (removable.size() == 1)
                column.items.push_back(row(Row::removeFirst, "Remove modulation", wordsOf(0) + " " + coolsynth::ui::amountWords(removable[0].amount, removable[0].pitch)));
            else if (removable.size() >= 2)
            {
                auto remove = row(Row::removeModulation, "Remove modulation");
                for (std::size_t i = 0; i < removable.size(); ++i)
                    remove.children.push_back(row(Row::removeFirst + static_cast<int>(i), wordsOf(i), coolsynth::ui::amountWords(removable[i].amount, removable[i].pitch)));
                remove.children.push_back(rule);
                remove.children.push_back(row(Row::removeAll, "All"));
                column.items.push_back(std::move(remove));
            }
            else if (offered)
                column.items.push_back(row(Row::removeModulation, "Remove modulation", {}, false));
        }
        // Pin to knob › (WP31, Fork 1 A): on every setting with a knob but the eight themselves, the Matrix's amounts and
        // "Scaled by"; its eight rows by what each knob holds now, then "Unpin from knob N" while it is pinned
        int pinnedOn = 0;
        if (macro < 0 && parameterId.isNotEmpty() && synth.canPin(parameterId))
        {
            pinnedOn = model.pinnedKnobOf(parameterId);
            auto pinRow = row(Row::pin, words::pin());
            pinRow.name = "pin";
            for (int k = 1; k <= coolsynth::synth::v3::macroCount; ++k)
            {
                auto r = row(Row::pinFirst + k - 1, model.pinRowWords(k, parameterId)); // "pinned here ✓" picks nothing
                r.name = juce::String(k);
                pinRow.children.push_back(std::move(r));
            }
            column.items.push_back(std::move(pinRow));
            if (pinnedOn > 0)
            {
                auto unpinRow = row(Row::unpin, words::unpinFrom(pinnedOn));
                unpinRow.name = "unpin";
                column.items.push_back(std::move(unpinRow));
            }
        }
        column.items.push_back(rule);
        if (opener.learnIt)
            column.items.push_back(row(Row::learn, "MIDI learn", mapped.has_value() ? mappingWords(*mapped) : juce::String(), learnable));
        column.items.push_back(row(Row::forget, "Remove MIDI mapping", {}, mapped.has_value()));
        if (opener.controllerSetup)
            column.items.push_back(row(Row::setup, "MIDI controller setup" + ellipsis));
        column.items.push_back(rule);
        // Lock through sound changes (WP11 bundle 3, D447): "Unlock" while locked
        column.items.push_back(row(Row::lock, words::lock(parameterId.isNotEmpty() && synth.isLocked(parameterId)), {}, parameterId.isNotEmpty()));
        namespace ids = coolsynth::parameters::ids;
        if (parameterId == ids::arpEnabled || parameterId == ids::arpLatch)
            column.items.push_back(row(Row::lockArpHold, words::lockArpHold(synth.isLocked(ids::arpEnabled) && synth.isLocked(ids::arpLatch))));
        auto hostActions = std::make_shared<std::vector<std::function<void()>>>();
        if (parameter != nullptr && opener.hostMenu)
            if (auto hosts = hostRows(opener.hostMenu(*parameter), *hostActions); ! hosts.empty())
            {
                // K16 (0.9.6, as drawn): two dim lines over the DAW's own rows, the name the DAW lists and what its lane
                // follows: a slot's value follows the slot whatever type it holds, every other setting itself
                namespace pv3 = coolsynth::parameters::v3;
                // the slot's place without its layer: "Filter 2" from "A Filter 2", "Master Effect 1" as it is
                const auto hostPlace = pv3::hostPlaceOf(parameterId);
                const auto slotPlace = hostPlace.startsWith("A ") || hostPlace.startsWith("B ") ? hostPlace.substring(2) : hostPlace;
                const auto follows = dynamic_cast<const pv3::GenericSlotParameter*>(parameter) != nullptr
                                         ? "Automation follows " + slotPlace + ", whatever type it holds"
                                         : juce::String("Automation follows this setting");
                hosts.insert(hosts.begin(), { row(0, "In your DAW: " + parameter->getName(128), {}, false), row(0, follows, {}, false), rule });
                auto hostRow = row(Row::host, "Host");
                hostRow.children = std::move(hosts);
                column.items.push_back(std::move(hostRow));
            }

        Built built;
        built.spec.head = opener.head;
        built.spec.columns.push_back(std::move(column));

        // the setting's name for the notices of a pin (WP31): a card knob's own, a strip knob's pinned setting's
        const auto pinnedName = macro >= 0 ? model.knobName(macro + 1) : opener.label;
        auto* processor = &synth;
        built.picked = [processor, opener, byPlace, place, parameterId, removable, macro, idle, pinnedOn, pinnedName, hostActions](int chosen)
        {
            if (chosen == 0)
                return;
            auto& s = *processor;
            const auto notice = [&opener](const juce::String& words, int milliseconds)
            {
                if (opener.notice)
                    opener.notice(words, milliseconds);
            };
            const auto changed = [&opener]
            {
                if (opener.changed)
                    opener.changed();
            };
            auto& controllers = cm::ControllerSetup::instance();
            auto edited = controllers.map();
            switch (chosen)
            {
                case Row::wake:
                    if (opener.wakeIt)
                        (void) opener.wakeIt(idle);
                    return;
                case Row::reset:
                    if (opener.resetIt)
                        opener.resetIt();
                    changed();
                    return;
                case Row::type:
                    if (opener.typeIt)
                        opener.typeIt();
                    return;
                case Row::rename:
                    if (opener.renameIt)
                        opener.renameIt();
                    return;
                case Row::unpin:
                {
                    // one undo step (WP31): "Cutoff unpinned from knob 1 · Undo brings it back"
                    const int knob = macro >= 0 ? macro + 1 : pinnedOn;
                    if (knob <= 0)
                        return;
                    s.unpinKnob(knob - 1);
                    notice(coolsynth::ui::undoNotice::of(pinnedName + " unpinned from knob " + juce::String(knob)), 4000);
                    changed();
                    return;
                }
                case Row::clear:
                    if (macro >= 0 && opener.clearMacro)
                        opener.clearMacro(macro + 1);
                    return;
                case Row::learn:
                    if (opener.learnIt)
                        opener.learnIt(static_cast<int>(byPlace ? place : cm::Place::knob1), byPlace ? juce::String() : parameterId, opener.label);
                    return;
                case Row::forget:
                    if (byPlace)
                        edited.forget(place);
                    else
                        edited.forget(parameterId);
                    break;
                case Row::setup:
                    if (opener.controllerSetup)
                        opener.controllerSetup();
                    return;
                case Row::lock:
                {
                    const bool locking = ! s.isLocked(parameterId);
                    s.setLocked(parameterId, locking);
                    notice(opener.head + (locking ?": locked, it keeps its value when a sound loads" : ": unlocked"), 4000);
                    changed();
                    return;
                }
                case Row::lockArpHold:
                {
                    namespace ids = coolsynth::parameters::ids;
                    const bool locking = ! (s.isLocked(ids::arpEnabled) && s.isLocked(ids::arpLatch));
                    for (const auto* id : { ids::arpEnabled, ids::arpLatch })
                        s.setLocked(id, locking);
                    notice(locking ? "Arp and Hold: locked, they keep their values when a sound loads" : "Arp and Hold: unlocked", 4000);
                    changed();
                    return;
                }
                case Row::removeAll:
                    if (opener.removeModulations)
                        opener.removeModulations(removable); // one undo step, its notice (WP15 E13)
                    changed();
                    return;
                default:
                    if (chosen >= Row::pinFirst && chosen < Row::pinFirst + coolsynth::synth::v3::macroCount)
                    {
                        // one undo step that replaces whatever the knob held (WP31, Part 11 A)
                        const int knob = chosen - Row::pinFirst + 1;
                        if (knob != pinnedOn)
                        {
                            s.pinToKnob(parameterId, knob - 1);
                            notice(pinnedName + " pinned to knob " + juce::String(knob), 4000);
                        }
                        changed();
                        return;
                    }
                    if (chosen >= Row::removeFirst && chosen < Row::modFirst)
                    {
                        if (const auto i = static_cast<std::size_t>(chosen - Row::removeFirst); i < removable.size() && opener.removeModulations)
                            opener.removeModulations({ removable[i] });
                        changed();
                        return;
                    }
                    if (chosen >= Row::modFirst)
                    {
                        if (opener.modulateWith)
                            opener.modulateWith(chosen - Row::modFirst);
                        return;
                    }
                    if (chosen >= Row::hostFirst && chosen - Row::hostFirst < static_cast<int>(hostActions->size()))
                        if (const auto action = (*hostActions)[static_cast<std::size_t>(chosen - Row::hostFirst)])
                            action();
                    return;
            }
            // one undo step (0.9.3); a place a removed setting had taken its control from has it back (K5)
            s.performUndoableControllerEdit("Remove MIDI mapping " + opener.label, [&controllers, &edited] { controllers.setMap(std::move(edited)); });
            notice("MIDI mapping removed.", 2500);
        };
        return built;
    }

    int macroOf(const juce::String& parameterId)
    {
        for (int m = 0; m < coolsynth::synth::v3::macroCount; ++m)
            if (parameterId == coolsynth::parameters::v3::macroParameterId(m + 1))
                return m;
        return -1;
    }

    juce::String renameStart(SynthAudioProcessor& synth, int macro, const juce::String& shown)
    {
        if (! juce::isPositiveAndBelow(macro, coolsynth::synth::v3::macroCount))
            return {};
        const auto own = synth.macroNames()[static_cast<std::size_t>(macro)];
        return own.isNotEmpty() ? own : shown == "Free" ? "Macro " + juce::String(macro + 1) : shown;
    }

    juce::String renameMacro(SynthAudioProcessor& synth, int macro, const juce::String& name)
    {
        if (! juce::isPositiveAndBelow(macro, coolsynth::synth::v3::macroCount))
            return {};
        const auto plain = "Macro " + juce::String(macro + 1);
        synth.renameMacro(macro, name == plain ? juce::String() : name);
        return name.isEmpty() || name == plain ? plain + ": its plain name back" : plain + " renamed " + name;
    }

    juce::String clearMacro(SynthAudioProcessor& synth, int knob)
    {
        auto& model = synth.getInterfaceModel();
        if (knob < 1 || knob > coolsynth::synth::v3::macroCount || model.knobKind(knob) != coolsynth::ui::InterfaceModel::KnobKind::macro)
            return {};
        const auto name = model.knobName(knob);
        auto& routings = synth.getModRoutings();
        const int source = static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1));
        int removed = 0, scalings = 0;
        synth.clearMacro(knob - 1, "Clear " + name, [&] { removed = routings.clearSource(source, scalings); });
        const int count = removed + scalings;
        return coolsynth::ui::undoNotice::of("Cleared " + name + (count > 0 ? ": " + juce::String(count) + (count == 1 ? " modulation" : " modulations") + " removed" : juce::String()));
    }

    int midiLearn(SynthAudioProcessor& synth, int placeNumber, const juce::String& parameterId, const juce::String& label, Notice notice,
              std::function<bool()> heard)
    {
        namespace cm = coolsynth::midi;
        const auto place = static_cast<cm::Place>(placeNumber);
        const bool press = parameterId.isEmpty() && cm::isButtonPlace(place);
        // WP11: the knob's own name ("MIDI learn Brightness"), else the controller's place
        const auto what = label.isNotEmpty() ? label : cm::placeName(place);
        const juce::String escape(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel"));
        const auto say = [notice](const juce::String& words, int milliseconds)
        {
            if (notice)
                notice(words, milliseconds);
        };
        say("MIDI learn " + what + ": " + (press ? "press a pad or button" : "turn a knob right, then left") + escape, 0);
        synth.getInterfaceModel().setLearnTarget(parameterId); // the knob waiting: an amber ring and a Learn tag (WP27 pick 3 A)
        auto* processor = &synth;
        return cm::ControllerSetup::instance().learn(
            &synth.getControllerInput(),
            press ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
            [processor, place, parameterId, what, say, heard](const cm::ControllerSetup::Heard& h)
            {
                if (heard && ! heard())
                    return;
                processor->getInterfaceModel().setLearnTarget({});
                auto& setup = cm::ControllerSetup::instance();
                auto changed = setup.map();
                if (changed.name.isEmpty())
                    changed.name = "Your controller";
                if (h.button && (parameterId.isNotEmpty() || ! cm::isButtonPlace(place)))
                {
                    say(what + " needs a knob, not a button. Right-click to retry.", 6000);
                    return;
                }
                if (parameterId.isNotEmpty())
                    changed.link(parameterId, h.control, h.encoding);
                else
                    changed.link(place, h.control, h.encoding);
                // one undo step (0.9.3): Ctrl+Z gives the mapping back as it was
                processor->performUndoableControllerEdit("MIDI learn " + what, [&setup, &changed] { setup.setMap(std::move(changed)); });
                // WP11 (D403): "Brightness: CC 74 ch 1", "(relative)" for an endless knob (a knob and a fader look alike)
                say(what + ": " + shortControl(h.control)
                        + (! h.button && h.encoding != cm::Encoding::absolute ? juce::String(" (relative)") : juce::String()), 6000);
            },
            [say, what](const juce::String& progress) { say(learnProgressWords(progress, what), 0); });
    }

    void stopLearning(SynthAudioProcessor& synth, int token)
    {
        coolsynth::midi::ControllerSetup::instance().stopLearning(token); // only its own (review of D211)
        synth.getInterfaceModel().setLearnTarget({}); // its knob's ring and tag go (WP27 pick 3 A)
    }
}
