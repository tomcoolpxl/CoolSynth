#include "interface/Chain.h"

#include <cstring>

#include "interface/CardSettings.h"
#include "interface/CombineModes.h"
#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/LiveTap.h"

namespace coolsynth::ui::chain
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        /** A source's combine mode as the engine plays it (WP34): the mode's word while it acts on the source before it,
            empty where the engine does nothing with it. The rule is combine::idleWhy (CombineModes.h), the one the
            combine block and the idle rules read. `typeId` is the source's, "pA.g2.type". */
        juce::String combineActing(SynthAudioProcessor& synth, const juce::String& typeId)
        {
            const auto prefix = typeId.upToFirstOccurrenceOf(".", true, false);                        // "pA."
            const int g = typeId.fromFirstOccurrenceOf(".g", false, false).getIntValue();              // 2
            const auto link = coolsynth::ui::combine::linkOf(synth.getValueTreeState(), synth.getModRoutings(), prefix, g);
            return link.mode != "Off" && coolsynth::ui::combine::acts(link) ? link.mode : juce::String();
        }
    }

    /** A chip's second line (WP29): the SVF's and the Ladder's Mode (D442 view 2), a VA's shape, the list setting
        found in the slot's descriptor by its id; null for every other type. `prefix` is the slot's, "pA.p1". */
    juce::RangedAudioParameter* modeSettingOf(juce::AudioProcessorValueTreeState& state, const juce::String& prefix, const juce::String& type)
    {
        const char* id = type == "SVF" || type == "Ladder" ? "mode" : type == "VA" ? "shape" : nullptr;
        if (id == nullptr)
            return nullptr;
        for (int n = 1; n <= pv::genericParameterCount; ++n)
            if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter(prefix + ".p" + juce::String(n))))
            {
                const auto& d = p->currentDescriptor();
                const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                if (n <= d.usedParams && one.options != nullptr && std::strcmp(one.id, id) == 0)
                    return p;
            }
        return nullptr;
    }

    juce::String hzWords(float hz)
    {
        return juce::String(hz, 1) + " Hz";
    }

    juce::String scopeWords(const coolsynth::synth::v3::LiveScope& s)
    {
        if (s.who == 0 || s.note < 0)
            return "No note"; // no voice, or a trace with no note
        return (s.who == 2 ? juce::String("on ") : juce::String()) + juce::MidiMessage::getMidiNoteName(s.note, true, true, 4) + dot
               + (s.hz > 0.0f ? hzWords(s.hz) : juce::String("no pitch"));
    }

    Picture pictureOf(SynthAudioProcessor& synth, coolsynth::ui::InterfaceModel& model)
    {
        // Every block that sounds, in order (D412): a layer's sources, its filters and shapers, the Amp, its own effects
        // I1 to I6; then the master effects F1 to F6. A filled slot switched off is left out (D417); the others keep
        // their codes. Each block's trace is its slot's in the record (LiveTap.h).
        namespace sv3 = coolsynth::synth::v3;
        Picture now;
        const auto plays = [&synth](const auto& slot)
        {
            const auto* on = synth.getValueTreeState().getRawParameterValue(slot.typeId.upToLastOccurrenceOf(".", false, false) + ".on");
            return on == nullptr || on->load() >= 0.5f;
        };
        // 0.11.0 (WP34 bundle 3): a slot's place in words, "A · VA 2", "Master · Reverb 2"; its type as shown
        namespace names = coolsynth::ui::names;
        const auto placeOfSlot = [&synth](const auto& slot)
        { return names::placeOf(synth.getValueTreeState(), slot.typeId.upToLastOccurrenceOf(".", false, false)); };
        // 0.32.0 (D647): the main value of a tile at its largest, read only while the tiles can be that large: with one
        // layer, the only full-height row (the picture compares it, so a turned knob draws the strip again then only)
        const bool valuesShown = model.layerEmpty(1);
        const auto valueOf = [&synth](Block& b, const juce::String& id, const char* name)
        {
            if (auto* parameter = synth.getValueTreeState().getParameter(id))
            {
                b.valueName = name;
                b.value = parameter->getCurrentValueAsText();
            }
        };
        const auto mainValue = [&](Block& b, const auto& slot, int section)
        {
            if (! valuesShown)
                return;
            const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
            if (section == 0)
            {
                valueOf(b, prefix + ".level", "Level");
                return;
            }
            const auto kind = section == 1 ? mainKnobs::Kind::filter : mainKnobs::Kind::effect;
            const auto settings = mainKnobs::settingsOf(synth.getValueTreeState(), kind, prefix, slot.typeName);
            const juce::String wanted = section == 1 ? "Cutoff" : "Mix";
            for (const auto& s : settings.main)
                if (s.name == wanted)
                    return valueOf(b, s.id, section == 1 ? "Cutoff" : "Mix");
            for (const auto& s : settings.rest)
                if (s.name == wanted)
                    return valueOf(b, s.id, section == 1 ? "Cutoff" : "Mix");
        };
        const auto named = [&](Block& b, const auto& slot, int section)
        {
            b.word = names::shownType(section, slot.typeName);
            b.place = placeOfSlot(slot);
            mainValue(b, slot, section);
        };
        for (int layer = 0; layer < 2; ++layer)
        {
            if (model.layerEmpty(layer))
                continue;
            auto& row = now.layers[static_cast<std::size_t>(layer)];
            for (int section = 0; section < 2; ++section)
            {
                const auto slots = model.slotsOf(section, layer);
                for (std::size_t i = 0; i < slots.size(); ++i)
                {
                    const auto& slot = slots[i];
                    if (slot.empty)
                        continue;
                    if (! plays(slot))
                        now.off.add(placeOfSlot(slot));
                    else
                    {
                        row.push_back({ slot.code, slot.typeName, section, section * 3 + static_cast<int>(i) });
                        named(row.back(), slot, section);
                        if (section == 0) // 0.25.0 (D604): the designer's source chip, "VA 1", "VA 2"
                            row.back().numbered = names::nameOf(synth.getValueTreeState(), names::prefixOf(layer, slot.code)); // sourceNameOf's
                        // the chip's second line (WP29): a filter's Mode, a VA's shape, as the card prints it
                        if (auto* mode = modeSettingOf(synth.getValueTreeState(), slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName))
                            row.back().mode = mode->getCurrentValueAsText();
                        if (section == 0 && slot.code.startsWith("G"))
                            row.back().missing = synth.missingUserFile(layer, slot.code.substring(1).getIntValue()); // K15
                        // WP34: the combine mode's word in the "+"'s place while it acts on the slot right before
                        if (section == 0 && i > 0 && ! slots[i - 1].empty && plays(slots[i - 1]))
                            row.back().join = combineActing(synth, slot.typeId);
                    }
                }
            }
            row.push_back({ {}, "Amp", 3, sv3::liveTraceAmp });
            if (valuesShown)
                valueOf(row.back(), pv::mixParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "level"), "Level");
            const auto inserts = model.slotsOf(3, layer);
            for (std::size_t i = 0; i < inserts.size() && i < static_cast<std::size_t>(pv::partInsertSlots); ++i) // I1 to I6
            {
                const auto& slot = inserts[i];
                if (slot.empty)
                    continue;
                if (! plays(slot))
                    now.off.add(placeOfSlot(slot));
                else
                {
                    row.push_back({ slot.code, slot.typeName, 2, sv3::liveTraceInsert(static_cast<int>(i)) });
                    named(row.back(), slot, 3);
                }
            }
        }
        const auto effects = model.slotsOf(3, 0);
        for (std::size_t i = static_cast<std::size_t>(pv::partInsertSlots); i < effects.size(); ++i) // F1 to F6, the chain at the end
        {
            const auto& slot = effects[i];
            if (slot.empty)
                continue;
            if (! plays(slot))
                now.off.add(placeOfSlot(slot));
            else
            {
                now.effects.push_back({ slot.code, slot.typeName, 2, static_cast<int>(i) - pv::partInsertSlots });
                named(now.effects.back(), slot, 3);
            }
        }
        // a layer soloed while the other plays (U6): the other's row is dimmed, so the closed lid shows why it is silent
        if (const int solo = synth.soloLayer(); solo >= 0 && ! model.layerEmpty(0) && ! model.layerEmpty(1))
            now.muted = 1 - solo;
        now.opening = synth.openingShows() && model.layerEmpty(1);
        return now;
    }

    juce::String bridgeWordOf(const juce::String& mode)
    {
        // the designer's bridge words: Sync and Ring shortened to three letters, FM, AM and Live whole
        if (mode == "Sync")
            return "Syn";
        if (mode == "Ring")
            return "Rng";
        return mode;
    }

    juce::String chipWordOf(const Block& b)
    {
        const auto name = b.code.isEmpty() ? juce::String("Amp") : b.word.isNotEmpty() ? b.word : b.name;
        return name == "Lo-Fi" ? juce::String("LoFi") : name;
    }

    juce::String chipModeOf(const Block& b)
    {
        return b.missing.isEmpty() && ! (b.colour == 0 && b.numbered.isNotEmpty()) ? b.mode : juce::String();
    }

    juce::String chipCardOf(int row, const Block& b)
    {
        return juce::String(row == 0 ? "A" : row == 1 ? "B" : "M") + "." + (b.code.isEmpty() ? juce::String("AMP") : b.code);
    }

    juce::String joinBefore(const std::vector<Block>& line, std::size_t i)
    {
        if (i == 0 || i >= line.size() || line[i].colour != 0 || line[i - 1].colour != 0)
            return {};
        return line[i].join.isNotEmpty() ? line[i].join : juce::String("+");
    }

    juce::String stageWordsOf(int row, const Block& b)
    {
        return (row == 2 ? juce::String("Master") : row == 1 ? juce::String("B") : juce::String("A")) + dot
               + (b.code.isEmpty() ? juce::String("Amp") : b.word.isNotEmpty() ? b.word : b.name);
    }

    int scopeCodeOf(int row, const Block& b)
    {
        if (b.wave < 0)
            return -1;
        return row < 2 ? row * 16 + b.wave : coolsynth::synth::v3::liveScopeMaster + b.wave;
    }
}
