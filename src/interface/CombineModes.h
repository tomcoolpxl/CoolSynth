#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

#include "interface/ModRoutings.h"

/*
    The combine modes a source type uses with the slot before it (WP34 "The combine block"), as the engine's generators
    play them (external/coolsynth-engine, src/synth/v3/*Generator.h): VA and Chip take Sync and FM, FM2, FM4 and
    Wavetable take FM, Grain takes Live, and every type takes Ring and AM. Never Off, in the parameter's order, which is
    the order the block's word steps through them.

    And when a mode acts on the source before it (0.11.0 bundle 3): the one rule the combine block, the idle rules and
    the chain read, so the block's word is pale exactly where the chain reads "+". From the engine: Voice.cpp hands a
    generator the previous slot's link while its Combine is not Off, and an empty or switched-off slot plays the off
    module, whose link is empty; Sync follows the link's wrap track, which only VA, Chip, FM2, FM4 and Wavetable hand on;
    FM is skipped at Amount 0 (useFm needs an amount above 0); only the first Grain on Live gets the voice's recording.
    The tables, any thread; linkOf, the message thread.
*/
namespace coolsynth::ui::combine
{
    /** The parameter's choices, pX.gN.combine: Off, Sync, Ring, FM, AM, Live. */
    inline const juce::StringArray& modeNames()
    {
        static const juce::StringArray names { "Off", "Sync", "Ring", "FM", "AM", "Live" };
        return names;
    }

    /** The modes `type` ("VA", "Noise") uses, never Off. */
    inline juce::StringArray modesOf(const juce::String& type)
    {
        if (type == "VA" || type == "Chip")
            return { "Sync", "Ring", "FM", "AM" };
        if (type == "FM2" || type == "FM4" || type == "Wavetable")
            return { "Ring", "FM", "AM" };
        if (type == "Grain")
            return { "Ring", "AM", "Live" };
        return { "Ring", "AM" };
    }

    /** The mode a click on the word goes to from `mode`: the next the type uses, round to the first; from Off or a
        mode the type does not use, the first. */
    inline juce::String nextOf(const juce::String& type, const juce::String& mode)
    {
        const auto modes = modesOf(type);
        const int at = modes.indexOf(mode);
        return modes[at < 0 ? 0 : (at + 1) % modes.size()];
    }

    /** The mode before `mode` among the type's, round to the last; from Off or a mode it does not use, the last. */
    inline juce::String previousOf(const juce::String& type, const juce::String& mode)
    {
        const auto modes = modesOf(type);
        const int at = modes.indexOf(mode);
        return modes[at < 0 ? modes.size() - 1 : (at + modes.size() - 1) % modes.size()];
    }

    /** True for a type whose link hands on a wrap track, which a Sync after it follows. */
    inline bool handsOnWraps(const juce::String& type)
    {
        return type == "VA" || type == "Chip" || type == "FM2" || type == "FM4" || type == "Wavetable";
    }

    /** A source after the first and what its mode works with. */
    struct Link
    {
        juce::String type;            // its own ("VA")
        juce::String before;          // the type right before it; empty when that slot is empty or switched off
        juce::String mode { "Off" };  // its Combine: Off, Sync, Ring, FM, AM, Live
        bool amountOn = true;         // Amount above 0, or moved by a routing
        bool liveTaken = false;       // an earlier Grain of the layer is on Live (it alone gets the recording)
    };

    /** Why the mode does nothing with the source before it; empty while it acts. Off; a mode the type does not use;
        nothing before it; Sync after a source with no wrap track; FM at Amount 0; Live after another Grain on Live. */
    inline juce::String idleWhy(const Link& l)
    {
        if (l.mode.isEmpty() || l.mode == "Off")
            return "Combine Off";
        if (! modesOf(l.type).contains(l.mode))
            return l.type + " has no " + l.mode;
        if (l.before.isEmpty())
            return "nothing before it";
        if (l.mode == "Sync" && ! handsOnWraps(l.before))
            return "Sync needs a VA, Chip, FM2, FM4 or Wavetable before it";
        if (l.mode == "FM" && ! l.amountOn)
            return "FM at Amount 0";
        if (l.mode == "Live" && l.liveTaken)
            return "another Grain plays Live";
        return {};
    }

    /** What wakes it, for idleWhy's reason (the hint's words after the reason). */
    inline juce::String stepFor(const Link& l)
    {
        if (l.mode.isEmpty() || l.mode == "Off")
            return "choose a Combine";
        if (! modesOf(l.type).contains(l.mode))
            return "click: " + modesOf(l.type)[0];
        if (l.before.isEmpty())
            return "add a source before it";
        if (l.mode == "Sync")
            return "choose Ring, FM or AM";
        if (l.mode == "FM")
            return "raise Amount";
        return "choose Ring or AM";
    }

    /** True while the mode acts on the source before it (idleWhy is empty). */
    inline bool acts(const Link& l) { return idleWhy(l).isEmpty(); }

    /** True while a routing moves `parameterId`: a source, an amount, not bypassed, not stale. */
    inline bool movedByRouting(ModRoutings& routings, const juce::String& parameterId)
    {
        for (const auto& r : routings.movers(parameterId))
            if (r.source > 0 && r.amount != 0.0f && ! r.bypassed && ! r.stale)
                return true;
        return false;
    }

    /** A layer's source `g` (1 to 3) read from the parameters: `layerPrefix` "pA." or "pB.". G1 has no link (Off). */
    inline Link linkOf(juce::AudioProcessorValueTreeState& state, ModRoutings& routings, const juce::String& layerPrefix, int g)
    {
        const auto slot = [&layerPrefix](int n) { return layerPrefix + "g" + juce::String(n); };
        const auto choice = [&state](const juce::String& id)
        {
            auto* c = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(id));
            return c != nullptr ? c->getCurrentChoiceName() : juce::String();
        };
        const auto plays = [&](int n)
        {
            const auto type = choice(slot(n) + ".type");
            auto* on = state.getParameter(slot(n) + ".on");
            return type.isNotEmpty() && type != "Off" && (on == nullptr || on->getValue() >= 0.5f);
        };
        Link l;
        l.type = choice(slot(g) + ".type");
        if (g < 2)
            return l;
        l.mode = choice(slot(g) + ".combine");
        l.before = plays(g - 1) ? choice(slot(g - 1) + ".type") : juce::String();
        const auto amountId = slot(g) + ".amount";
        auto* amount = state.getParameter(amountId);
        l.amountOn = (amount != nullptr && amount->getValue() > 0.0f) || movedByRouting(routings, amountId);
        // the engine gives the recording to the first Grain on Live from G2 on, switched on or not (Voice.cpp)
        for (int n = 2; n < g; ++n)
            if (choice(slot(n) + ".type") == "Grain" && choice(slot(n) + ".combine") == "Live")
                l.liveTaken = true;
        return l;
    }
}
