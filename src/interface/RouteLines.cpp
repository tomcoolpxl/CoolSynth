#include "interface/RouteLines.h"

#include <algorithm>

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "interface/CardSettings.h"
#include "interface/Modulators.h"
#include "interface/Notices.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"

namespace coolsynth::ui::routes
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using Kind = coolsynth::ui::RoutingRow::Kind;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
    }

    juce::String Line::target() const
    {
        return row.targetType.isEmpty() ? row.targetSetting : row.targetType + dot + row.targetSetting;
    }

    bool Line::sameStill(const Line& o) const
    {
        const auto& a = row;
        const auto& b = o.row;
        return a.kind == b.kind && a.layer == b.layer && a.index == b.index && a.source == b.source && a.via == b.via && a.curve == b.curve
               && a.targetName == b.targetName && a.targetTag == b.targetTag && a.targetType == b.targetType && a.targetSetting == b.targetSetting
               && a.stale == b.stale && a.bypassed == b.bypassed && group == o.group && source == o.source && via == o.via && curve == o.curve && owner == o.owner && fixed == o.fixed;
    }

    juce::String groupName(int group)
    {
        // a layer's effects in the rack's words for their row ("Layer A effects"; 0.12.2)
        static const char* const names[groupTotal] { "Layer A", "Layer B", "Layer A effects", "Layer B effects", "Master effects" };
        return names[juce::jlimit(0, groupTotal - 1, group)];
    }

    bool layerThere(const coolsynth::ui::InterfaceModel& model, int group)
    {
        const int layer = groupLayer(group);
        return layer < 0 || ! model.layerEmpty(layer);
    }

    int groupRoom(int group) { return effectGroup(group) ? 0 : sv3::matrixSlotCount; }

    juce::String headWords(int group, int routes)
    {
        const int of = groupRoom(group);
        return groupName(group) + dot + juce::String(routes) + (of > 0 ? " of " + juce::String(of) : juce::String());
    }

    juce::String fixedWords(int count) { return juce::String(count) + " fixed"; }

    juce::String emptyWords()
    {
        return juce::String(juce::CharPointer_UTF8("No modulation yet. Click + Add route, or right-click a knob \xe2\x80\xba Modulate with."));
    }

    juce::String idleWords(const coolsynth::ui::RoutingRow& row) { return row.slotEmpty ? juce::String("idle: slot empty") : juce::String(); }

    juce::String keyOf(Kind kind, int layer, int index)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        if (kind == Kind::matrix)
            return pv::matrixParameterId(part, index + 1, "amount").upToLastOccurrenceOf(".", false, false);
        if (kind == Kind::effectRoute)
            return pv::effectRouteParameterId(part, index + 1, "amount").upToLastOccurrenceOf(".", false, false);
        return {};
    }

    juce::String keyOf(const coolsynth::ui::RoutingRow& r) { return keyOf(r.kind, r.layer, r.index); }

    juce::String amountId(const coolsynth::ui::RoutingRow& r)
    {
        const auto key = keyOf(r);
        return key.isEmpty() ? juce::String() : key + ".amount";
    }

    std::vector<Line> linesOf(coolsynth::ui::ModRoutings& routings)
    {
        std::vector<Line> out;
        const auto& curves = pv::modCurveNames();
        int fixedSeen[2] {};
        for (const auto& r : routings.rows())
        {
            Line l;
            l.row = r;
            // an effect route under its layer's effects, or under the master effects when it moves one (0.12.2)
            l.group = r.kind == Kind::effectRoute ? (r.targetTag.startsWith("F") ? 4 : (r.layer == 1 ? 3 : 2)) : (r.layer == 1 ? 1 : 0);
            l.source = routings.sourceName(r.layer, r.source);
            l.via = r.via > 0 ? routings.sourceName(r.layer, r.via) : juce::String();
            l.curve = curves[juce::jlimit(0, curves.size() - 1, r.curve)];
            l.fixed = r.kind == Kind::builtIn;
            // D431: which layer an effect route belongs to is not printed, the source's name alone; its grid letter is
            // "M" on a master effect, as the drawing's, and the layer's on an insert
            l.owner = r.targetTag.startsWith("F") ? "M" : (r.layer == 1 ? "B" : "A");
            const int layer = r.layer == 1 ? 1 : 0;
            l.key = l.fixed ? juce::String(layer == 1 ? "pB" : "pA") + ".fixed" + juce::String(++fixedSeen[layer]) : keyOf(r);
            out.push_back(std::move(l));
        }
        std::stable_sort(out.begin(), out.end(), [](const Line& a, const Line& b) { return a.group < b.group; });
        return out;
    }

    bool slotTag(const juce::String& tag)
    {
        return tag.length() >= 2 && juce::String("GPIF").containsChar(tag[0]) && tag.substring(1).containsOnly("0123456789");
    }

    juce::String tagWords(const juce::AudioProcessorValueTreeState& state, const Line& l)
    {
        const auto& tag = l.row.targetTag;
        if (! slotTag(tag))
            return tag;
        return coolsynth::ui::names::nameOf(state, coolsynth::ui::names::prefixOf(l.row.layer, tag));
    }

    juce::String settingWords(const juce::AudioProcessorValueTreeState& state, const Line& l)
    {
        if (! slotTag(l.row.targetTag))
            return l.row.targetSetting;
        namespace mk = coolsynth::ui::mainKnobs;
        const auto prefix = coolsynth::ui::names::prefixOf(l.row.layer, l.row.targetTag);
        const int section = coolsynth::ui::names::sectionOf(prefix);
        const auto* type = dynamic_cast<const juce::AudioParameterChoice*>(state.getParameter(prefix + ".type"));
        if (type == nullptr || section < 0)
            return l.row.targetSetting;
        const auto kind = section == 0 ? mk::Kind::source : section == 1 ? mk::Kind::filter : mk::Kind::effect;
        return mk::panelName(kind, type->getCurrentChoiceName(), l.row.targetSetting);
    }

    juce::String afterTag(const juce::AudioProcessorValueTreeState& state, const Line& l)
    {
        return slotTag(l.row.targetTag) ? settingWords(state, l) : l.target();
    }

    const std::vector<SourceGroup>& sourceGroups()
    {
        // the source strip's families (sources::all(), in its order), then the macros by their numbers; what no family
        // names stands under Playing. A source the engine does not feed is in none (sources::offered, D722)
        static const std::vector<SourceGroup> list = []
        {
            namespace src = coolsynth::ui::sources;
            std::vector<SourceGroup> groups { { "Envelopes", {}, false }, { "LFOs and random", {}, false }, { "Playing", {}, true }, { "Macros", {}, false } };
            std::vector<bool> placed(static_cast<std::size_t>(sv3::ModSources::count), false);
            const auto place = [&placed](SourceGroup& group, int source)
            {
                if (! src::offered(source) || placed[static_cast<std::size_t>(source)])
                    return;
                group.sources.push_back(source);
                placed[static_cast<std::size_t>(source)] = true;
            };
            for (const auto& s : src::all())
                place(groups[s.family == src::Family::envelope ? 0u : s.family == src::Family::lfo ? 1u : 2u], s.id);
            for (int m = 0; m < sv3::macroCount; ++m)
                place(groups[3], static_cast<int>(sv3::macroSource(m)));
            for (auto& g : groups)
                for (int s = 1; g.rest && s < sv3::ModSources::count; ++s)
                    place(g, s);
            return groups;
        }();
        return list;
    }

    int sourceRank(int source)
    {
        int rank = 0;
        for (const auto& g : sourceGroups())
            for (const int s : g.sources)
            {
                if (s == source)
                    return rank;
                ++rank;
            }
        return 100 + source;
    }

    int macroOf(int source)
    {
        for (int k = 0; k < sv3::macroCount; ++k)
            if (source == static_cast<int>(sv3::macroSource(k)))
                return k;
        return -1;
    }

    Hue hueOf(int source)
    {
        // as the drawing's source chips colour them: the macros their own, the envelopes theirs, the LFOs theirs, the
        // step sequencer, Chaos and Drift the sequencer's lime (0.29.0), the rest the ink (D382)
        if (macroOf(source) >= 0)
            return Hue::macro;
        namespace src = coolsynth::ui::sources;
        for (const auto& s : src::all())
            if (s.id == source)
            {
                if (s.family == src::Family::envelope)
                    return Hue::envelope;
                if (s.family == src::Family::lfo)
                    return s.kind == src::Kind::lfo || s.kind == src::Kind::globalLfo ? Hue::lfo : Hue::seq;
            }
        return Hue::ink;
    }

    menu::Spec menuOf(coolsynth::ui::ModRoutings& routings, const coolsynth::ui::RoutingRow& row, Field field)
    {
        // the etched menu (D402): a choice, the current one's lens lit
        menu::Spec spec;
        spec.choice = true;
        const int current = field == Field::source ? row.source : field == Field::via ? row.via : row.curve;
        const auto itemOf = [current](int choice, const juce::String& words)
        {
            menu::Item i;
            i.text = words;
            i.id = choice + 1;
            i.ticked = choice == current;
            return i;
        };
        if (field == Field::curve)
        {
            spec.head = "Curve";
            spec.columns.push_back({});
            const auto& curves = pv::modCurveNames();
            for (int i = 0; i < curves.size(); ++i)
                spec.columns.front().items.push_back(itemOf(i, curves[i]));
            return spec;
        }
        // the sources in their groups side by side; Scaled by in the same groups, "None" a row above them (D405). A
        // source's menu has no "none" (D378)
        if (field == Field::via)
        {
            spec.head = "Scaled by";
            spec.above.push_back(itemOf(0, "None"));
        }
        // the row's own source though no menu offers it (a saved sound's MPE Pressure, D722): last in the group marked for
        // the rest, until the row is given another
        const bool kept = current > 0 && current < sv3::ModSources::count && ! coolsynth::ui::sources::offered(current);
        for (const auto& g : sourceGroups())
        {
            menu::Column column { g.name, {} };
            for (const int s : g.sources)
                column.items.push_back(itemOf(s, routings.sourceName(row.layer, s)));
            if (kept && g.rest)
                column.items.push_back(itemOf(current, routings.sourceName(row.layer, current)));
            spec.columns.push_back(std::move(column));
        }
        return spec;
    }

    void choose(coolsynth::ui::ModRoutings& routings, const coolsynth::ui::RoutingRow& row, Field field, int choice)
    {
        if (field == Field::source)
            routings.setSource(row, choice); // one undo step
        else if (field == Field::via)
            routings.setVia(row, choice);
        else
            routings.setCurve(row, choice);
    }

    juce::String removeFrom(coolsynth::ui::ModRoutings& routings, const std::vector<coolsynth::ui::RoutingRow>& asked)
    {
        std::vector<coolsynth::ui::RoutingRow> gone;
        for (const auto& r : asked)
            if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                gone.push_back(r);
        if (gone.empty())
            return {};
        // the step and the notice named by what goes (WP15 E9's grammar: the step carries its layer and slot)
        const auto& first = gone.front();
        const auto target = first.targetName;
        const auto from = routings.sourceName(first.layer, first.source);
        const bool one = gone.size() == 1;
        routings.remove(gone, one ? "Remove " + from + dot + target : "Remove all modulation" + dot + target);
        return undoNotice::of(one ? "Modulation removed: " + from + arrow + target
                                  : juce::String(static_cast<int>(gone.size())) + " modulations removed from " + target);
    }

    juce::String slotsFullWords(coolsynth::ui::ModRoutings& routings, int l, const juce::String& id)
    {
        coolsynth::ui::RoutingRow::Kind kind = coolsynth::ui::RoutingRow::Kind::matrix;
        (void) routings.rowKindFor(l, id, kind);
        return "Layer " + juce::String(l == 1 ? "B" : "A") + ": all "
               + (kind == coolsynth::ui::RoutingRow::Kind::effectRoute ? juce::String("effect mod slots") : juce::String("24 mod slots")) + " in use.";
    }
}
