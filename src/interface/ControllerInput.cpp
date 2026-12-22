#include "ControllerInput.h"

#include "InterfaceModel.h"

namespace coolsynth::ui
{
    namespace cm = coolsynth::midi;

    ControllerInput::ControllerInput(InterfaceModel& m) : model(m) {}

    int ControllerInput::keyOf(const cm::ControlId& c) noexcept
    {
        return ((c.kind == cm::ControlId::Kind::note ? 1 : 0) * 17 + c.channel) * 128 + c.number;
    }

    void ControllerInput::handle(const cm::ControllerEvent& event)
    {
        auto& setup = cm::ControllerSetup::instance();
        if (setup.isLearning())
        {
            setup.hear(event, this);
            return;
        }
        followSetup();
        const auto& map = setup.map();
        // a learned setting before the place the same control is linked to: the place waits under it (K5)
        const auto* setting = map.settingFor(event.control);
        const auto* place = setting == nullptr ? map.placeFor(event.control) : nullptr;
        if (place == nullptr && setting == nullptr)
            return;

        int previous = -1;
        const auto encoding = encodingOf(event, place != nullptr ? place->encoding : setting->encoding, previous);
        if (place != nullptr)
        {
            play(*place, event, encoding, previous);
            return;
        }
        moveSetting(*setting, event, encoding, previous);
    }

    bool ControllerInput::handleSetting(const cm::ControllerEvent& event)
    {
        // The MiniLab's driver plays its places itself; a setting learned on one of its controls plays here (K8).
        followSetup();
        const auto* setting = cm::ControllerSetup::instance().map().settingFor(event.control);
        if (setting == nullptr)
            return false;
        int previous = -1;
        const auto encoding = encodingOf(event, setting->encoding, previous);
        moveSetting(*setting, event, encoding, previous);
        return true;
    }

    void ControllerInput::followSetup()
    {
        // A changed setup starts every control afresh: what was guessed of it belonged to the old one.
        const auto revision = cm::ControllerSetup::instance().revision();
        if (revision != seenRevision)
        {
            seenRevision = revision;
            lastValues.clear();
        }
    }

    void ControllerInput::moveSetting(const cm::SettingLink& setting, const cm::ControllerEvent& event, cm::Encoding encoding,
                                      int previous)
    {
        if (encoding == cm::Encoding::absolute)
            model.moveSettingFromController(setting.parameterId, previous, event.value, setting.low, setting.high); // its range (0.35.0)
        else
            model.turnSettingFromController(setting.parameterId, cm::relativeSteps(encoding, event.value), model.hardwareShiftHeld(),
                                            setting.low, setting.high);
    }

    cm::Encoding ControllerInput::encodingOf(const cm::ControllerEvent& event, cm::Encoding encoding, int& previous)
    {
        auto& last = lastValues[keyOf(event.control)];
        previous = last.value;
        last.value = event.value;
        if (encoding == cm::Encoding::absolute && ! event.note)
        {
            // Three times the same value an endless knob sends for one step (63-65, 1-3, 125-126): this control turns.
            // Any other repeat is not evidence (a 14-bit fader's coarse half, a resend), so a knob is never taken for
            // an endless one by chance (review of D211).
            const bool turnLike = (event.value >= 61 && event.value <= 67 && event.value != 64)
                               || (event.value >= 1 && event.value <= 3) || (event.value >= 125 && event.value <= 126);
            last.repeats = previous == event.value && turnLike ? last.repeats + 1 : 0;
            if (! last.turns && last.repeats >= 2)
                last.turns = cm::guessEncoding({ event.value, event.value, event.value });
            if (last.turns)
                encoding = *last.turns;
        }
        return encoding;
    }

    void ControllerInput::play(const cm::PlaceLink& link, const cm::ControllerEvent& event, cm::Encoding encoding, int previous)
    {
        using cm::Place;
        const bool down = event.value >= 64 || (event.note && event.value > 0);
        const bool shift = model.hardwareShiftHeld();
        const auto place = link.place;

        if (cm::isButtonPlace(place))
        {
            if (place == Place::shift)
            {
                model.setHardwareShift(down);
                return;
            }
            // pressed: a note-on, or a controller in its upper half (some buttons send 127 for each press and nothing
            // when let go; none sends while held)
            if (! down)
                return;
            switch (place)
            {
                case Place::mainLeft:  model.browseKnob(-1); break; // D411: the cards with the lid open, else the list
                case Place::mainRight: model.browseKnob(1); break;
                case Place::mainPress: model.pressMain(); break;
                case Place::back:      model.back(); break;
                case Place::page:      model.stepControllerPage(1, true); break; // the next page of the card, round (WP11)
                default:               break; // a pad: nothing in CoolSynth (D404); its link only keeps its note off the sound
            }
            return;
        }

        const bool turns = encoding != cm::Encoding::absolute;
        const int steps = turns ? cm::relativeSteps(encoding, event.value) : 0;
        if (place == Place::mainTurn)
        {
            if (turns)
            {
                model.browseKnob(steps); // D411: the cards with the lid open, else the list
                return;
            }
            // A knob with end stops browses by its movement: a step for every two counts (D211).
            if (previous < 0)
                return;
            int counts = event.value - previous;
            if (counts == 0 && (event.value == 0 || event.value == 127))
                counts = event.value == 127 ? 2 : -2; // an endless knob at its end goes on (D200)
            if ((mainCounts > 0) != (counts > 0))
                mainCounts = 0;
            mainCounts += counts;
            const int moved = mainCounts / 2;
            mainCounts -= moved * 2;
            if (moved != 0)
                model.browseKnob(moved);
            return;
        }
        if (place >= Place::knob1 && place <= Place::knob8)
        {
            const int knob = cm::knobOf(place);
            if (turns)
                model.turnKnobFromDevice(knob, steps, shift);
            else if (previous >= 0)
                model.moveKnobFromController(knob, previous, event.value);
            // a Sample or Style knob only browses, and a press of the browse knob loads; a profile that maps no such
            // press loads what the knob shows, as the panel's knob does (WP26 C9)
            if (cm::ControllerSetup::instance().map().linkOf(Place::mainPress) == nullptr)
                model.pressKnob(knob);
            return;
        }
        if (place >= Place::fader1 && place <= Place::fader4)
        {
            // The faders are volumes the player keeps (D184): taken as they stand; the Master's throw is its whole
            // travel, its boost above 0 dB included (D228).
            const int fader = cm::faderOf(place);
            if (turns)
                model.moveFaderFromController(fader, model.controllerFaderPosition(fader) + static_cast<float>(steps) / 100.0f);
            else
                model.moveFaderFromController(fader, static_cast<float>(event.value) / 127.0f);
        }
    }
}
