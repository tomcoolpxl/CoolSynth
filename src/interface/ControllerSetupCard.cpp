#include "interface/ControllerSetupCard.h"

#include <cmath>

#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui::controllerCard
{
    namespace cm = coolsynth::midi;

    namespace
    {
        juce::String utf8(const char* text) { return juce::String(juce::CharPointer_UTF8(text)); }

        /** A step's place as the card names it. */
        juce::String stepName(cm::Place place)
        {
            using cm::Place;
            if (place >= Place::knob1 && place <= Place::knob8)
                return "Knob " + juce::String(cm::knobOf(place)); // the card's settings, eight a page (WP11 bundle 4)
            switch (place)
            {
                case Place::mainTurn:  return "Browse knob";
                case Place::mainLeft:  return "Browse left";
                case Place::mainRight: return "Browse right";
                case Place::mainPress: return "Browse knob press";
                case Place::page:      return "Page button";
                case Place::fader1:    return "Layer A";
                case Place::fader2:    return "Layer B";
                case Place::fader3:    return "FX Mix"; // WP37: the panel's fader's name; 0.34.0 (D664): FX Mix
                case Place::fader4:    return "Volume";
                case Place::shift:     return "Shift";
                case Place::back:      return "Back";
                default:               return cm::placeName(place);
            }
        }

        /** What a step asks, in the card's words. */
        juce::String stepHow(cm::Place place)
        {
            using cm::Place;
            switch (place)
            {
                case Place::mainTurn:
                    return "Turn the knob for browsing sounds a little right, then left, and release. No spare knob? Press a button instead: it "
                           "steps left, and the next step asks for the button that steps right.";
                case Place::mainRight: return "Press the button that steps right.";
                case Place::mainPress: return "Press the control that opens and loads: the browse knob's push, a button or a pad.";
                case Place::page:      return "Press the button for the next page of a card's settings. None spare? Press Skip: Shift with the browse knob changes pages too.";
                case Place::shift:     return "Press the button to hold for fine adjustment.";
                case Place::back:      return "Press the button for Back.";
                default:               break;
            }
            if (place >= Place::fader1 && place <= Place::fader4)
                return "Move the fader or knob for this volume up and down.";
            return "Turn the knob a little right, then left, and release.";
        }
    }

    const Words& words()
    {
        static const Words w { "MIDI controller", utf8("MIDI controller \xc2\xb7 Guided setup"), "Choose a controller", "none chosen", "Load",
                               utf8("Start\xe2\x80\xa6"), "On", "Off", utf8("Remove all mappings\xe2\x80\xa6"), "Remove", "Cancel", "Back", "Skip", "Done",
                               "Learned controls", "none", utf8("Remove all\xe2\x80\xa6"), "Learn", "Controller", "Moves", "Range, lowest to highest",
                               utf8("Move a control\xe2\x80\xa6"), "Lowest", "Highest" };
        return w;
    }

    juce::String statusWords(const InterfaceModel& model)
    {
        // who is set up, then that it is shared, then the MiniLab
        const auto& setup = cm::ControllerSetup::instance();
        const auto& links = setup.map();
        juce::String text;
        const int controls = static_cast<int>(links.places.size() + links.settings.size());
        // The MiniLab on its driver is set up and mapped: "None" said otherwise while it drove the panel (0.9.2).
        const bool miniLab = model.hardwareConnected();
        switch (setup.origin())
        {
            case cm::ControllerSetup::Origin::found: text = links.name + " (detected)."; break;
            case cm::ControllerSetup::Origin::saved: text = "Custom mapping: " + juce::String(controls) + (controls == 1 ? " control." : " controls."); break;
            case cm::ControllerSetup::Origin::none:
            default:
                text = miniLab ? juce::String() : juce::String("None. Keys play notes; knobs and faders are not mapped.");
                break;
        }
        if (miniLab)
            text += juce::String(text.isEmpty() ? "" : " ") + "MiniLab 3 on its driver: knobs, faders and browse knob mapped; MIDI learn hears it too.";
        text += " Shared by the app and the plugin, in every project.";
        return text;
    }

    std::vector<Row> rows(const InterfaceModel& model, int chosen, bool confirmingReset)
    {
        const auto& all = cm::readyProfiles();
        const auto* p = chosen >= 0 && chosen < static_cast<int>(all.size()) ? &all[static_cast<std::size_t>(chosen)] : nullptr;
        const bool on = cm::ControllerSetup::instance().miniLabDriverOn();
        // 0.35.0 (D669): Single control's words gave way to the learned controls' list under the columns
        return { { "status", "Status", statusWords(model), 0 },
                 { "presets", "Controller presets", p != nullptr ? p->note : juce::String("Pick your keyboard and click Load."), 0 },
                 { "guided", "Guided setup", "Maps the browse knob, the knobs, the faders, Shift and Back one by one. Skip what your keyboard lacks.", 0 },
                 { "driver", "MiniLab 3 driver", on ? "On: CoolSynth drives the MiniLab's screen and knobs." : "Off: the MiniLab 3 works like any other keyboard.", 1 },
                 { "reset", "Reset", confirmingReset ? "Removes every mapping on this computer. Continue?" : "Removes the guided setup's and the learned ones.", 1 } };
    }

    int presetInUse()
    {
        if (const auto* p = cm::readyProfile(cm::ControllerSetup::instance().map().profileId))
            for (std::size_t i = 0; i < cm::readyProfiles().size(); ++i)
                if (cm::readyProfiles()[i].id == p->id)
                    return static_cast<int>(i);
        return -1;
    }

    bool loadPreset(int index)
    {
        const auto& all = cm::readyProfiles();
        if (index < 0 || index >= static_cast<int>(all.size()))
            return false;
        cm::ControllerSetup::instance().setMap(all[static_cast<std::size_t>(index)].map);
        return true;
    }

    void removeEverything() { cm::ControllerSetup::instance().setMap({}); }

    juce::String learnedEmptyWords(Surface surface)
    {
        if (surface == Surface::page)
            return "No learned controls yet: right-click a control and choose MIDI learn, then move a knob or fader on your keyboard.";
        return utf8("No learned controls yet. Right-click a knob on the panel and choose MIDI learn, then move a control: it shows here, with its range.");
    }

    juce::String removeAllLearnedWords(int count)
    {
        return "Remove all " + juce::String(count) + " learned controls? The guided setup's stay.";
    }

    std::vector<Learned> learnedLines(const InterfaceModel& model)
    {
        std::vector<Learned> lines;
        const auto dot = utf8(" \xc2\xb7 ");
        for (const auto& s : cm::ControllerSetup::instance().map().settings)
        {
            Learned l;
            l.id = s.parameterId;
            l.control = shortControl(s.control);
            const auto place = model.pinTagOf(s.parameterId).words; // the place by the pin's rule (WP34 bundle 3): "A · Ladder"
            const auto name = model.settingName(s.parameterId);
            l.moves = place.isNotEmpty() && place != name ? place + dot + name : name;
            l.low = s.low;
            l.high = s.high;
            lines.push_back(std::move(l));
        }
        return lines;
    }

    juce::String rangeText(SynthAudioProcessor& synth, const juce::String& id, float value)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            return p->getText(value, 32).trim();
        return juce::String(juce::roundToInt(value * 100.0f)) + " %";
    }

    float rangeValue(SynthAudioProcessor& synth, const juce::String& id, const juce::String& text, float fallback)
    {
        const auto typed = text.trim();
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            return juce::jlimit(0.0f, 1.0f, p->getValueForText(typed));
        if (! typed.containsAnyOf("0123456789"))
            return fallback;
        return juce::jlimit(0.0f, 1.0f, typed.getFloatValue() / 100.0f);
    }

    void editMap(SynthAudioProcessor& synth, const juce::String& label, cm::ControllerMap changed)
    {
        auto& setup = cm::ControllerSetup::instance();
        if (changed.name.isEmpty())
            changed.name = "Your controller";
        synth.performUndoableControllerEdit(label, [&setup, &changed] { setup.setMap(std::move(changed)); });
    }

    void removeLearned(SynthAudioProcessor& synth, const juce::String& id, const juce::String& moves)
    {
        auto changed = cm::ControllerSetup::instance().map();
        changed.forget(id);
        if (changed.empty())
            changed = {};
        editMap(synth, "Remove MIDI mapping " + moves, std::move(changed));
    }

    bool removeAllLearned(SynthAudioProcessor& synth)
    {
        auto changed = cm::ControllerSetup::instance().map();
        if (changed.settings.empty())
            return false;
        changed.settings.clear(); // the learned ones only: the guided setup's knobs and faders stay (D669)
        if (changed.empty())
            changed = {};
        editMap(synth, "Remove all MIDI mappings", std::move(changed));
        return true;
    }

    bool setRange(SynthAudioProcessor& synth, const juce::String& id, const juce::String& moves, float low, float high)
    {
        auto changed = cm::ControllerSetup::instance().map();
        const auto* link = changed.linkOf(id);
        if (link == nullptr || (std::abs(link->low - low) < 1.0e-6f && std::abs(link->high - high) < 1.0e-6f))
            return false;
        (void) changed.setRange(id, low, high);
        editMap(synth, "MIDI range " + moves, std::move(changed));
        return true;
    }

    juce::String shortControl(const cm::ControlId& control) { return control.describe().replace(", channel ", " ch "); }

    juce::String progressWords(const juce::String& progress)
    {
        if (progress.startsWith("Heard "))
        {
            const auto control = progress.fromFirstOccurrenceOf("Heard ", false, false).upToFirstOccurrenceOf(". ", false, false).replace(", channel ", " ch ");
            if (progress.contains("Now the other way"))
                return control + " received. Turn the other way, then release.";
            if (progress.contains("a little more"))
                return control + " received. Turn a bit more, right then left.";
        }
        return progress;
    }

    std::vector<cm::Place> guidedSteps()
    {
        // D411's steps with pages of 8 (WP11 bundle 4, D448): the Page button in the page knob's place, skippable as
        // every step is; knobs 1 to 8; no pads, as they do nothing in CoolSynth (D404). Knob 1 first, the browse knob
        // after the knobs (K14, 0.9.6): the knobs are what most controllers have
        using cm::Place;
        return { Place::knob1, Place::knob2, Place::knob3, Place::knob4, Place::knob5, Place::knob6, Place::knob7, Place::knob8,
                 Place::mainTurn, Place::mainPress, Place::page, Place::fader1, Place::fader2, Place::fader3,
                 Place::fader4, Place::shift, Place::back };
    }

    juce::StringArray guidedStepLines(cm::Place place) { return { stepName(place), stepHow(place) }; }

    // ---- the guided setup (D211, its steps D404, D411) -------------------------------------------------------------------

    GuidedSetup::GuidedSetup(SynthAudioProcessor& s) : synth(s) {}

    GuidedSetup::~GuidedSetup() { listenNoMore(); }

    void GuidedSetup::start()
    {
        steps = guidedSteps();
        before = cm::ControllerSetup::instance().keep();
        stepping = true;
        goTo(0);
    }

    void GuidedSetup::done()
    {
        stop();
        if (onEnd)
            onEnd();
    }

    void GuidedSetup::cancel()
    {
        // K14 (0.9.6): the setup as it was before Start, the map and whether it was found or the player's own
        cm::ControllerSetup::instance().putBack(before);
        done();
    }

    void GuidedSetup::stop()
    {
        listenNoMore();
        stepping = false;
        advanceAt = 0;
    }

    juce::StringArray GuidedSetup::texts() const
    {
        if (steps.empty())
            return { {}, {}, {}, {}, {} };
        const auto place = steps[static_cast<std::size_t>(step)];
        const auto* link = cm::ControllerSetup::instance().map().linkOf(place);
        const auto lines = guidedStepLines(place);
        return { "Step " + juce::String(step + 1) + " of " + juce::String(count()), lines[0], lines[1],
                 "Current: " + (link != nullptr ? shortControl(link->control) : juce::String("not mapped")),
                 heardWords.isNotEmpty() ? heardWords : utf8("Waiting for input\xe2\x80\xa6") };
    }

    void GuidedSetup::goTo(int next)
    {
        next = std::max(0, next);
        if (next >= count())
        {
            done();
            return;
        }
        listenNoMore();
        step = next;
        heardWords = {};
        advanceAt = 0;
        listen();
        if (onStep)
            onStep();
    }

    void GuidedSetup::listen()
    {
        const auto place = steps[static_cast<std::size_t>(step)];
        std::weak_ptr<bool> living = alive;
        listening = true;
        waitingForOther = false;
        token = cm::ControllerSetup::instance().learn(&synth.getControllerInput(),
                                                      cm::isButtonPlace(place) ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
                                                      [this, living, place](const cm::ControllerSetup::Heard& h)
                                                      {
                                                          if (! living.expired())
                                                              heardControl(place, h);
                                                      },
                                                      [this, living](const juce::String& progress)
                                                      {
                                                          if (! living.expired())
                                                              setHeard(progressWords(progress));
                                                      });
    }

    void GuidedSetup::listenNoMore()
    {
        if (listening)
            cm::ControllerSetup::instance().stopLearning(token);
        listening = false;
        waitingForOther = false;
    }

    void GuidedSetup::heardControl(cm::Place place, const cm::ControllerSetup::Heard& h)
    {
        listening = false;
        auto& setup = cm::ControllerSetup::instance();
        auto next = setup.map();
        using cm::Place;
        if (h.button && ! cm::isButtonPlace(place))
        {
            if (place != Place::mainTurn)
            {
                setHeard("That was a button, but this needs a knob. Turn a knob, or press Skip.");
                listen();
                return;
            }
            // no knob for browsing: two buttons, left and right
            next.forget(Place::mainTurn);
            next.link(Place::mainLeft, h.control, cm::Encoding::absolute);
            if (step + 1 >= count() || steps[static_cast<std::size_t>(step + 1)] != Place::mainRight)
                steps.insert(steps.begin() + step + 1, Place::mainRight);
        }
        else
            next.link(place, h.control, h.encoding);
        if (next.name.isEmpty() || setup.origin() == cm::ControllerSetup::Origin::none)
            next.name = "Your controller";
        setup.setMap(std::move(next));
        advanceAt = juce::Time::getMillisecondCounter() + 900; // a moment to read it, then the next step
        setHeard("Got it: " + shortControl(h.control) + ".");
    }

    void GuidedSetup::setHeard(const juce::String& words)
    {
        heardWords = words;
        if (onHeard)
            onHeard();
    }

    void GuidedSetup::tick()
    {
        if (! stepping)
            return;
        // another CoolSynth window started learning meanwhile: this step waits until it is done, then listens again
        auto& setup = cm::ControllerSetup::instance();
        if (listening && ! setup.learningWith(token))
        {
            listening = false;
            waitingForOther = true;
            setHeard("Another CoolSynth window is learning: this step waits for it.");
        }
        if (waitingForOther && ! setup.isLearning())
        {
            waitingForOther = false;
            setHeard({});
            listen();
        }
        if (advanceAt != 0 && static_cast<juce::int32>(juce::Time::getMillisecondCounter() - advanceAt) >= 0)
        {
            advanceAt = 0;
            goTo(step + 1);
        }
    }
}
