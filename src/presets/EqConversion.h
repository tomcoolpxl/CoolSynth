#pragma once

#include <array>
#include <cmath>
#include <functional>

#include <juce_core/juce_core.h>

#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/Inserts.h"

/*
    CoolSynth 0.35.0: a state or sound saved before the four-band EQ, read in memory as it played. Each EQ slot's Low,
    Tilt and High (P1 to P3, normalised in +-12, +-6 and +-12 dB) become four bands: a low shelf at 150 Hz, a low and a
    high shelf at 1 kHz with half the tilt each way, a high shelf at 6 kHz (EqInsert::oldEqAsBands), so the sound is the
    same to float rounding. An effect route to Low or High moves to band 1's or band 4's Gain, its amount scaled from
    the old 24 dB span to the bands' 36; a route to Tilt to band 2's Gain, the half that falls, and a copy on the layer's
    first free route to band 3's, the half that rises. A slot of another type, and a route to anything else, are left.

    `valueOf` reads a setting's value as saved (a slot's values normalised, a route's target its choice's index, its
    amount -1 to 1); `set` writes one. Run once, on a state that names no effect's P13.
*/
namespace coolsynth::presets
{
    inline void convertOldEqs(const std::function<float(const juce::String&)>& valueOf,
                              const std::function<void(const juce::String&, float)>& set)
    {
        namespace pv3 = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        namespace d = sv3::effectDestination;

        const auto isEq = [&](const pv3::SlotPath& path)
        {
            return static_cast<int>(std::lround(valueOf(pv3::typeParameterId(path)))) == sv3::insertType::eq;
        };
        const auto convert = [&](const pv3::SlotPath& path)
        {
            if (! isEq(path))
                return;
            const auto p = sv3::eqFromOld(valueOf(pv3::genericParameterId(path, 1)), valueOf(pv3::genericParameterId(path, 2)),
                                          valueOf(pv3::genericParameterId(path, 3)));
            for (int i = 0; i < pv3::effectParameterCount; ++i)
                set(pv3::genericParameterId(path, i + 1), p[static_cast<std::size_t>(i)]);
        };
        // the routes first, while the slots' types are read; the values after
        for (const auto part : { pv3::Part::a, pv3::Part::b })
        {
            const auto routeId = [&](int route, const char* field) { return pv3::effectRouteParameterId(part, route, field); };
            const auto used = [&](int route)
            {
                return std::lround(valueOf(routeId(route, "src"))) != 0 && std::lround(valueOf(routeId(route, "dst"))) != d::off
                       && valueOf(routeId(route, "amount")) != 0.0f;
            };
            std::array<bool, sv3::effectRouteCount + 1> made {}; // a Tilt's copy: already the bands'
            for (int r = 1; r <= sv3::effectRouteCount; ++r)
            {
                if (! used(r) || made[static_cast<std::size_t>(r)])
                    continue;
                const int dst = static_cast<int>(std::lround(valueOf(routeId(r, "dst"))));
                const bool master = d::isMaster(dst);
                if (! master && ! d::isInsert(dst))
                    continue;
                const int slot = d::slotOf(dst), parameter = d::parameterOf(dst);
                const pv3::SlotPath path = master ? pv3::SlotPath { pv3::Part::a, pv3::SlotKind::master, slot + 1 }
                                                  : pv3::SlotPath { part, pv3::SlotKind::insert, slot + 1 };
                if (parameter > 2 || ! isEq(path))
                    continue;
                const auto to = [&](int band) { return master ? d::master(slot, sv3::eqParameter::gain(band)) : d::insert(slot, sv3::eqParameter::gain(band)); };
                const float amount = valueOf(routeId(r, "amount"));
                if (parameter != 1)
                {
                    set(routeId(r, "dst"), static_cast<float>(to(parameter == 0 ? 0 : 3)));
                    set(routeId(r, "amount"), amount * 24.0f / 36.0f);
                    continue;
                }
                set(routeId(r, "dst"), static_cast<float>(to(1)));
                set(routeId(r, "amount"), -amount * 6.0f / 36.0f);
                for (int free = 1; free <= sv3::effectRouteCount; ++free)
                    if (! used(free))
                    {
                        for (const char* field : { "src", "via", "curve", "bypass" })
                            set(routeId(free, field), valueOf(routeId(r, field)));
                        set(routeId(free, "dst"), static_cast<float>(to(2)));
                        set(routeId(free, "amount"), amount * 6.0f / 36.0f);
                        made[static_cast<std::size_t>(free)] = true;
                        break;
                    }
            }
        }
        for (const auto part : { pv3::Part::a, pv3::Part::b })
            for (int i = 1; i <= pv3::partInsertSlots; ++i)
                convert({ part, pv3::SlotKind::insert, i });
        for (int i = 1; i <= pv3::masterEffectSlots; ++i)
            convert({ pv3::Part::a, pv3::SlotKind::master, i });
    }
}
