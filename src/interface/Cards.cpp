#include "interface/Cards.h"

#include <algorithm>
#include <cmath>

#include "interface/InterfaceModel.h"
#include "interface/Modulators.h"
#include "interface/PartNames.h"
#include "interface/SlotClipboard.h"
#include "interface/ModRoutings.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/SynthParameters.h"
#include "synth/v3/FileNoteNames.h"
#include "synth/v3/FolderPlay.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/UserLibrary.h"
#include "synth/v3/Voice.h"

namespace coolsynth::ui
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        /** A row's amount as the Matrix writes it, "-35 %", a pitch's "12 st". */
        juce::String amountOf(const RoutingRow& r) { return r.pitch ? pv::pitchAmountText(r.amount) : pv::routingAmountText(r.amount); }

        /** WP34 bundle 2 ("The combine block"): G2's and G3's Combine and Amount leave the card for the block between it
            and the card before; the card's view only: the controller's and the DAW's pages of G2 and G3 keep them. The
            places after them move up. */
        mainKnobs::Settings withoutCombine(mainKnobs::Settings s)
        {
            const auto combined = [](const mainKnobs::Setting& x) { return x.id.endsWith(".combine") || x.id.endsWith(".amount"); };
            std::vector<mainKnobs::Setting> all;
            for (const auto& x : s.main)
                if (! combined(x))
                    all.push_back(x);
            const auto mainKept = all.size();
            for (const auto& x : s.rest)
                if (! combined(x))
                    all.push_back(x);
            if (mainKept == 4 && all.size() == s.rest.size() + 4)
                return s; // neither was there
            mainKnobs::Settings out;
            for (std::size_t k = 0; k < 4 && k < all.size(); ++k)
                out.main[k] = all[k];
            if (all.size() > 4)
                out.rest.assign(all.begin() + 4, all.end());
            return out;
        }
    }

    juce::String CardView::where() const
    {
        // As the two-faces mock-up words a setting's place: "A · G1 VA", "Master · F1 Delay"; WP34's envelope cards
        // "A · Amp EG" and "A · EG"
        // 0.34.0 (D664): "A · Amp Env", "A · Filter Env"; the Layer lane's cards "A · Output", the Layers card "Layers"
        if (code == "AMP")
            return juce::String(layer == 1 ? "B" : "A") + dot + pv::envelopeName(1);
        if (code == "EG")
            return juce::String(layer == 1 ? "B" : "A") + dot + pv::envelopeName(2);
        if (kind == mainKnobs::Kind::layer)
            return code == "LAYERS" ? label : owner + dot + label;
        // 0.11.0 (WP34 bundle 3): the slot's name, not its code: "A · VA 2", "Master · Reverb 2", "B · Filter 1"
        if (named.isNotEmpty())
            return (owner == "M" ? juce::String("Master") : owner) + dot + named;
        return (owner == "M" ? juce::String("Master") : owner) + dot + code + " " + typeName;
    }

    bool slotless(const CardView& v)
    {
        using K = mainKnobs::Kind;
        return v.kind == K::amp || v.kind == K::eg || v.kind == K::notes || v.kind == K::layer;
    }

    CardView slotCardView(SynthAudioProcessor& synth, int row, int place, int l)
    {
        CardView v;
        v.layer = l;
        v.owner = l == 1 ? "B" : "A";
        auto& state = synth.getValueTreeState();
        v.section = row == 0 ? 0 : row == 1 ? 1 : 3;
        v.slot = place;
        v.kind = row == 0 ? mainKnobs::Kind::source : row == 1 ? mainKnobs::Kind::filter : mainKnobs::Kind::effect;
        const auto slots = synth.getInterfaceModel().slotsOf(v.section, l);
        if (place < 0 || place >= static_cast<int>(slots.size()))
            return v;
        const auto& slot = slots[static_cast<std::size_t>(place)];
        v.code = slot.code;
        if (slot.code.startsWith("F"))
            v.owner = "M";
        v.typeId = slot.typeId;
        v.empty = slot.empty;
        // 0.11.0 (WP34 bundle 3): its name in words by the one rule (names::nameOf), an empty slot's "Source 2"
        v.named = coolsynth::ui::names::nameOf(state, slot.typeId.upToLastOccurrenceOf(".", false, false), true);
        if (! v.empty)
        {
            v.typeName = slot.typeName;
            v.settings = mainKnobs::panelWords(mainKnobs::settingsOf(state, v.kind, slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName),
                                               v.kind, slot.typeName); // the panel's words (0.11.0 repair: "Src 3 > Cut")
            // 0.34.0 (D664): P1's card no longer carries Env (WP34 bundle 2's withEnvKnob): Env Amount is Filter Env's
            if (row == 0 && place > 0)
                v.settings = withoutCombine(std::move(v.settings)); // WP34 bundle 2: on the combine block between the cards
            // its head's name (WP29): the type as shown ("Saturator", "Distortion"), numbered in slot order where its
            // group holds more than one of it, "VA 1", "VA 2"; the numbering is the shared rule's (0.11.0, WP34 bundle 3)
            v.label = coolsynth::ui::names::nameOf(state, slot.typeId.upToLastOccurrenceOf(".", false, false), false);
        }
        return v;
    }

    CardView slotCardOf(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        namespace clip = coolsynth::ui::clip;
        const auto spot = clip::Spot::ofPrefix(prefix);
        if (! spot.has_value() || ! spot->slot())
            return {};
        using K = clip::Spot::Kind;
        const int row = spot->kind == K::source ? 0 : spot->kind == K::filter ? 1 : 2;
        const int place = spot->index - 1 + (spot->kind == K::master ? pv::partInsertSlots : 0);
        auto v = slotCardView(synth, row, place, spot->kind == K::master ? 0 : spot->layer);
        return v.typeId == prefix + ".type" ? v : CardView {};
    }

    CardView envelopeCardView(int layer, bool amp)
    {
        // WP34 (q4 C, q6 A): the Amp env lane's Amp EG card (Env 1; its code stays "AMP", its name card.X.AMPEG) and the
        // Filter env lane's EG card (Env 2); the Notes card is gone
        CardView v;
        v.layer = layer;
        v.owner = layer == 1 ? "B" : "A";
        v.empty = false;
        if (amp)
        {
            // 0.34.0 (D664): "Amp Env", the envelope alone (Level, Pan and Pitch went to the Layer lane's Output)
            v.code = "AMP";
            v.typeName = "Env 1"; // dim after its name
            v.label = pv::envelopeName(1);
            v.kind = mainKnobs::Kind::amp;
            v.settings = mainKnobs::ampEgSettings(layer);
        }
        else
        {
            v.code = "EG";
            v.typeName = "Env 2";
            v.label = pv::envelopeName(2); // 0.34.0 (D664): "Filter Env", Env Amount beside Target
            v.kind = mainKnobs::Kind::eg;
            v.settings = mainKnobs::egSettings(layer);
        }
        return v;
    }

    // ---- A card's little screen as data (RackScreen's, shared with the web page's link) -----------------------------
    namespace cardScreen
    {
        float unitsAt(const juce::RangedAudioParameter& p, float place)
        {
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
            {
                const int n = p.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& d = generic->currentDescriptor();
                if (n >= 1 && n <= d.usedParams)
                    return sv3::descriptorToUnits(d.params[static_cast<std::size_t>(n - 1)], place);
            }
            return p.convertFrom0to1(place);
        }

        float placeOfUnits(const juce::RangedAudioParameter& p, float units)
        {
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
            {
                const int n = p.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& d = generic->currentDescriptor();
                if (n >= 1 && n <= d.usedParams)
                    return sv3::unitsToNormalised(d.params[static_cast<std::size_t>(n - 1)], units);
            }
            return p.convertTo0to1(units);
        }

        Plan planOf(const CardView& v)
        {
            Plan plan;
            const auto idOf = [&v](const juce::String& name)
            {
                for (const auto& s : v.settings.main)
                    if (s.name == name)
                        return s.id;
                for (const auto& s : v.settings.rest)
                    if (s.name == name)
                        return s.id;
                return juce::String();
            };
            // WP34 bundle 2: G2's and G3's Combine and Amount left the card for the combine block; the screen still
            // draws the combined cycle from them
            const auto withCombine = [&v](std::vector<mainKnobs::Setting> all)
            {
                if (v.kind == mainKnobs::Kind::source && ! v.empty && v.code.startsWith("G") && v.code.substring(1).getIntValue() > 1)
                {
                    const auto prefix = v.typeId.upToLastOccurrenceOf(".", false, false);
                    for (const auto& [field, name] : { std::pair<const char*, const char*> { "combine", "Combine" }, { "amount", "Amount" } })
                        if (std::none_of(all.begin(), all.end(), [&](const mainKnobs::Setting& s) { return s.name == name; }))
                            all.push_back(mainKnobs::Setting { prefix + "." + field, name });
                }
                return all;
            };
            const auto everyOne = [&]
            {
                std::vector<mainKnobs::Setting> all(v.settings.main.begin(), v.settings.main.end());
                all.insert(all.end(), v.settings.rest.begin(), v.settings.rest.end());
                for (const auto& s : withCombine(std::move(all)))
                    if (s.id.isNotEmpty())
                    {
                        plan.ids.push_back(s.id);
                        plan.names.add(s.name);
                    }
            };
            const auto part = v.layer == 1 ? pv::Part::b : pv::Part::a;
            plan.kind = v.kind == mainKnobs::Kind::source ? 0 : v.kind == mainKnobs::Kind::filter ? 1 : 2;
            plan.type = v.typeName;
            if (v.empty)
                ;
            else if (v.kind == mainKnobs::Kind::source && v.typeName == "VA")
            {
                plan.drawing = Drawing::wave;
                plan.ids = { idOf("Shape"), idOf("Pulse Width") }; // alone, Unison and Detune do not change the picture
                plan.names = { "Shape", "Pulse Width" };
                everyOne(); // combined, every one does (0.9.7)
            }
            else if (v.kind == mainKnobs::Kind::filter && (v.typeName == "SVF" || v.typeName == "Ladder"))
            {
                plan.drawing = Drawing::filter;
                plan.ids = { idOf("Cutoff"), idOf("Resonance"), idOf("Mode") };
                plan.names = { "", "", "Mode" };
                if (v.typeName == "SVF")
                {
                    plan.ids.push_back(idOf("Morph"));     // LP>HP's blend
                    plan.ids.push_back(idOf("Character")); // a SID's cutoff and steps (0.9.6, TODO 45)
                    plan.ids.push_back(idOf("Curve"));
                }
                else
                    plan.ids.push_back(idOf("Bass")); // the low end the feedback takes, put back (0.9.7, WP23)
            }
            else if (v.kind == mainKnobs::Kind::filter && v.typeName == "Diode")
            {
                plan.drawing = Drawing::filter; // 0.20.0 (D588): its own response, the cutoff and resonance as set
                plan.ids = { idOf("Cutoff"), idOf("Resonance"), idOf("Mode") }; // 0.23.0: and its Mode
                plan.names = { "", "", "Mode" };
            }
            else if (v.kind == mainKnobs::Kind::effect && v.typeName == "Delay")
            {
                plan.drawing = Drawing::delay;
                plan.ids = { idOf("Feedback"), idOf("Time"), idOf("Sync"), idOf("Division") }; // and the tempo, at the end
            }
            else if (v.kind == mainKnobs::Kind::effect && v.typeName == "Reverb")
            {
                plan.drawing = Drawing::reverb;
                plan.ids = { idOf("Size") };
            }
            else if (v.kind == mainKnobs::Kind::amp || v.kind == mainKnobs::Kind::eg)
            {
                plan.drawing = Drawing::envelope;
                // envelope 1 (Amp EG) or 2 (EG, WP34) by the one rule its chip and its modulator row have (D397): its
                // times, sustain and curves; Loop and One Shot marked as the modulator panel's picture marks them (WP34)
                plan.envelopeIndex = v.kind == mainKnobs::Kind::eg ? 1 : 0;
                for (const char* field : { "delay", "attack", "hold", "decay", "sustain", "release", "attackCurve", "decayCurve", "releaseCurve", "loop", "oneShot" })
                    plan.ids.push_back(pv::envelopeParameterId(part, plan.envelopeIndex + 1, field));
            }
            else if (v.kind == mainKnobs::Kind::notes)
            {
                plan.drawing = Drawing::voices;
                plan.ids = { pv::playParameterId(part, "voices") };
            }
            else if (v.kind == mainKnobs::Kind::layer && v.code == "VOICES")
            {
                // Voices has no picture (1.0.0-rc.1's feedback: its four lines said little): its knobs only
            }
            else if (v.kind == mainKnobs::Kind::layer)
            {
                // 0.34.0 (D665, the drawing low-row-2-2026-12-23's pictures): Output a level bar and a pan line with its
                // dot; Range the layer's keys lit on a small keyboard and its velocities on a bar; Layers both layers'
                // keys, A in the drawing's blue, B in the layer's hue, the split between (2, Voices' four lines, is gone)
                plan.drawing = Drawing::layer;
                plan.layerPicture = v.code == "OUTPUT" ? 0 : v.code == "RANGE" ? 1 : 3;
                const auto mixOf = [](pv::Part at, const char* field) { return pv::mixParameterId(at, field); };
                switch (plan.layerPicture)
                {
                    case 0: plan.ids = { mixOf(part, "level"), mixOf(part, "pan") }; break;
                    case 1: plan.ids = { mixOf(part, "keyLow"), mixOf(part, "keyHigh"), mixOf(part, "velLow"), mixOf(part, "velHigh") }; break;
                    default:
                        plan.ids = { mixOf(pv::Part::a, "keyLow"), mixOf(pv::Part::a, "keyHigh"), mixOf(pv::Part::b, "keyLow"), mixOf(pv::Part::b, "keyHigh"),
                                     pv::partModeParameterId, pv::velocitySplitParameterId };
                        break;
                }
            }
            else if (screens::pagePath(plan.kind, plan.type) != nullptr)
            {
                // the other 26 (D381): every setting of the slot, by its name, for its type's picture
                plan.drawing = Drawing::type;
                everyOne();
            }
            return plan;
        }

        bool readsWords(const juce::String& name)
        {
            // the words of the few choices a picture reads (a Sample's or Grain's other texts can ask the library)
            static const juce::StringArray worded { "Mode", "Loop", "Curve", "Grid" };
            return worded.contains(name);
        }

        float unitsOf(const juce::RangedAudioParameter& p) { return unitsAt(p, p.getValue()); }

        std::vector<float> valuesOf(juce::AudioProcessorValueTreeState& state, const Plan& plan)
        {
            std::vector<float> values;
            for (const auto& id : plan.ids)
            {
                auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id));
                values.push_back(p != nullptr ? p->getValue() : 0.0f);
                values.push_back(p != nullptr ? unitsOf(*p) : 0.0f);
            }
            return values;
        }

        screens::Envelope envelopeOf(const std::vector<float>& values)
        {
            const auto u = [&values](std::size_t i) { return 2 * i + 1 < values.size() ? values[2 * i + 1] : 0.0f; };
            screens::Envelope e { u(0) / 1000.0f, u(1) / 1000.0f, u(2) / 1000.0f, u(3) / 1000.0f, u(4), u(5) / 1000.0f, u(6), u(7), u(8) };
            e.loop = u(9) >= 0.5f; // WP34: Loop and One Shot, as the modulator panel's picture reads them
            e.oneShot = u(10) >= 0.5f;
            return e;
        }

        screens::Reading readingOf(const juce::StringArray& names, const std::vector<float>& from, const juce::StringArray& texts)
        {
            // a setting's place (0) or units (1) by its name; 0 when the name or the reading has none
            const auto valueOf = [&names, &from](const juce::String& name, int which)
            {
                const int i = names.indexOf(name);
                if (i < 0)
                    return 0.0f;
                const auto at = 2 * static_cast<std::size_t>(i) + static_cast<std::size_t>(which);
                return at < from.size() ? from[at] : 0.0f;
            };
            screens::Reading reading;
            reading.place = [valueOf](const juce::String& name) { return valueOf(name, 0); };
            reading.units = [valueOf](const juce::String& name) { return valueOf(name, 1); };
            reading.text = [&names, &texts](const juce::String& name)
            {
                const int i = names.indexOf(name);
                return i >= 0 && i < texts.size() ? texts[i] : juce::String();
            };
            return reading;
        }

        screens::Picture lineOf(Drawing drawing, const juce::String& type, const std::vector<float>& from, const juce::StringArray& texts,
                                const std::optional<juce::Path>& joined)
        {
            if (drawing == Drawing::type || drawing == Drawing::none || from.empty())
                return {};
            const auto n = [&from](std::size_t i) { return 2 * i < from.size() ? from[2 * i] : 0.0f; };      // its knob's place
            const auto u = [&from](std::size_t i) { return 2 * i + 1 < from.size() ? from[2 * i + 1] : 0.0f; }; // its units
            screens::Picture p;
            p.drawn = true;
            switch (drawing)
            {
                case Drawing::wave: p.line = joined.has_value() ? *joined : screens::wave(u(0), u(1)); break;
                case Drawing::filter:
                    if (type == "Diode") // 0.20.0 (D588)
                        p.line = screens::diode(n(0), u(1), from.size() > 5 ? juce::roundToInt(u(2)) : 0);
                    else if (type == "Ladder") // its Bass the fourth
                        p.line = screens::filter(texts[2], n(0), u(1), 0.0f, true, 0, 0.5f, u(3));
                    else
                        p.line = screens::filter(texts[2], n(0), u(1), u(3), false, juce::roundToInt(u(4)), from.size() > 11 ? u(5) : 0.5f);
                    p.fill = true;
                    break;
                case Drawing::delay: // synced: its Division at the tempo, as the engine plays it (D381)
                    p.line = screens::taps(u(0), u(2) >= 0.5f ? coolsynth::synth::delayDivisionMs(juce::roundToInt(u(3)), u(4)) : u(1));
                    break;
                case Drawing::reverb: p.line = screens::decay(n(0)); p.fill = true; break;
                case Drawing::envelope:
                    // in the screen's box from 4 to 92, its peak at 8 and its foot at 64, as the drawing's
                    p.line = screens::envelope(envelopeOf(from), envelopeX0, envelopeX1, envelopeTop, envelopeFoot);
                    p.fill = true;
                    break;
                case Drawing::voices: p.line = screens::dashes(juce::roundToInt(u(0))); break;
                case Drawing::type: case Drawing::none: case Drawing::layer: case Drawing::modulator: break; // a Layer card's picture paints itself
            }
            return p;
        }
    }

    // ---- a setting's words for the hint line, of the synth alone (the panel's Rack and the web page's link) ----------
    namespace settingWords
    {
    juce::String soundWideWords(const juce::String& id)
    {
        if (id.startsWith("pA.") || id.startsWith("pB."))
            return {};
        if (id.startsWith("arp"))
            return "Sound's arp, both layers";
        if (id.startsWith("chord."))
            return "Sound's chord, both layers";
        return {};
    }

    juce::String envKnobId(int layer) { return pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2ToP1"); }

    namespace
    {
        juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
        {
            return id.isEmpty() ? nullptr : synth.getValueTreeState().getParameter(id);
        }
    }

    juce::String envMoves(SynthAudioProcessor& synth, int layer)
    {
        auto& modRoutings = synth.getModRoutings();
        auto& interfaceModel = synth.getInterfaceModel();
        // what Env 2 moves through the knob: the EG card's Target (D582), else P1's first setting, as the Matrix's fixed row
        // names it
        if (auto* target = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(
                pv::voiceParameterId(layer == 1 ? pv::Part::b : pv::Part::a, "env2Target"))))
        {
            if (target->getIndex() == sv3::env2Target::pitch)
                return "Pitch";
            if (target->getIndex() == sv3::env2Target::cutoffPitch)
                return "Cutoff and Pitch";
        }
        for (const auto& r : modRoutings.rows())
            if (r.kind == RoutingRow::Kind::builtIn && r.layer == layer && r.source == static_cast<int>(sv3::ModSource::env2) && r.targetSetting.isNotEmpty())
                return r.targetSetting;
        const auto slots = interfaceModel.slotsOf(1, layer);
        if (! slots.empty() && ! slots[0].empty)
        {
            const auto s = mainKnobs::settingsOf(synth.getValueTreeState(), mainKnobs::Kind::filter, slots[0].typeId.upToLastOccurrenceOf(".", false, false), slots[0].typeName);
            if (s.main[0].name.isNotEmpty())
                return s.main[0].name;
        }
        return "Filter 1";
    }

    juce::String ownFileWords(SynthAudioProcessor& synth, const Place& place)
    {
        const auto parameter = [&synth](const juce::String& id) { return parameterOf(synth, id); };
        // 0.26.0: a source slot's Tune ("pA.g1.tune"): the note found in the player's file; its Files ("pA.g1.files"): how
        // the folder plays
        const auto& id = place.setting.id;
        if (! id.startsWith("p") || id.length() < 6 || id.substring(2, 4) != ".g")
            return {};
        const int layer = id[1] == 'B' ? 1 : 0, slot = id.substring(4, 5).getIntValue();
        const auto file = slot >= 1 && slot <= 3 ? synth.getUserFile(layer, slot) : juce::String();
        if (file.isEmpty() || ! coolsynth::samples::cardOf(synth, { layer, slot }).has_value())
            return {};
        const auto onDisk = sv3::UserLibrary::instance().fileFor(file);
        auto* p = parameter(id);
        if (id.endsWith(".tune"))
        {
            if (onDisk.isDirectory())
                return {};
            if (synth.userFileMeasuring(layer, slot))
                return "pitch: measuring";
            const double note = synth.getUserFileNote(layer, slot);
            if (note < -1.5)
                return {}; // a sound saved before Tune, Tune Off: never measured
            if (note < 0.0)
                return "no clear pitch: plays at C4";
            const bool off = p != nullptr && p->getValue() < 0.5f;
            const auto named = sv3::fileNames::describe(note);
            return (synth.userFileNoteByName(layer, slot) ? named.upToFirstOccurrenceOf(" ", false, false) + " from its name" : "found " + named)
                   + (off ? " when on" : "");
        }
        if (! onDisk.isDirectory())
            return {};
        const auto members = sv3::UserLibrary::kitFiles(onDisk);
        const int count = members.size();
        const int mode = p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : 0;
        const auto files = juce::String(count) + (count == 1 ? " file" : " files");
        if (mode == sv3::folderMode::keymap)
        {
            int named = 0;
            for (const auto& m : members)
                if (sv3::fileNames::noteIn(m.getFileNameWithoutExtension()) >= 0)
                    ++named;
            if (named == 0)
                return files + ", none with a note name: played as a kit";
            return juce::String(named) + " files on their keys" + (named < count ? ", " + juce::String(count - named) + " without a note name left out" : juce::String());
        }
        if (mode == sv3::folderMode::roundRobin)
            return files + " in turn";
        if (mode == sv3::folderMode::random)
            return files + " at random";
        return files + ", one a key";
    }

    juce::String gainWords(SynthAudioProcessor& synth, const Place& place)
    {
        const auto parameter = [&synth](const juce::String& id) { return parameterOf(synth, id); };
        // a source slot's Normalize ("pA.g1.norm") or its Sample (the chooser of a Sample or Grain card) with the player's
        // file in it: the gain the file was levelled by (D446 showed none; WP15 bundle 7)
        const auto& id = place.setting.id;
        if (id.endsWith(".tune") || id.endsWith(".files"))
            return ownFileWords(synth, place);
        const bool normalize = id.endsWith(".norm");
        const bool sample = place.setting.name == "Sample" && place.setting.chooser;
        if (! (normalize || sample) || ! id.startsWith("p") || id.length() < 6 || id.substring(2, 4) != ".g")
            return {};
        const int layer = id[1] == 'B' ? 1 : 0, slot = id.substring(4, 5).getIntValue();
        if (slot < 1 || slot > 3 || synth.getUserFile(layer, slot).isEmpty())
            return {};
        if (! coolsynth::samples::cardOf(synth, { layer, slot }).has_value())
            return {}; // levelled only as a Sample or Grain card plays it (a Wavetable's file is not)
        if (synth.userFileMeasuring(layer, slot))
            return "gain: measuring";
        const float db = synth.getUserFileGain(layer, slot);
        const auto amount = (std::abs(db) < 0.05f ? juce::String("0.0") : (db > 0.0f ? "+" : "") + juce::String(db, 1)) + " dB";
        auto* on = parameter(id.upToLastOccurrenceOf(".", true, false) + "norm");
        return "gain " + amount + (on != nullptr && on->getValue() < 0.5f ? " when on" : "");
    }

    /** An arp step's velocity, length or switch as the Arp's large view words it (0.37.0): "Velocity, step 3  50 % of the
        key's velocity", "Length, step 3  50 % of Gate 60 % = 30 %" (the share of the step the note sounds, as the engine's
        Arpeggiator plays it: the step's length times Gate), "Step 3: on"; empty for any other setting. */
    juce::String arpStepWords(SynthAudioProcessor& synth, const juce::String& id)
    {
        namespace ids = coolsynth::parameters::ids;
        const auto stepOf = [&id](const auto& lane)
        {
            const auto at = std::find_if(lane.begin(), lane.end(), [&id](const char* x) { return id == x; });
            return at == lane.end() ? 0 : static_cast<int>(at - lane.begin()) + 1;
        };
        auto* p = parameterOf(synth, id);
        if (p == nullptr)
            return {};
        const auto value = p->getCurrentValueAsText();
        if (const int n = stepOf(ids::arpStepVelocityIds); n > 0)
            return "Velocity, step " + juce::String(n) + "  " + value + " of the key's velocity";
        if (const int n = stepOf(ids::arpStepLengthIds); n > 0)
        {
            auto* gate = parameterOf(synth, ids::arpGate);
            if (gate == nullptr)
                return {};
            const float share = p->convertFrom0to1(p->getValue()) * gate->convertFrom0to1(gate->getValue());
            return "Length, step " + juce::String(n) + "  " + value + " of Gate " + gate->getCurrentValueAsText() + " = "
                   + gate->getText(gate->convertTo0to1(share), 64);
        }
        if (const int n = stepOf(ids::arpStepOnIds); n > 0)
            return "Step " + juce::String(n) + ": " + value.toLowerCase();
        return {};
    }

    juce::String describe(SynthAudioProcessor& synth, const Place& place)
    {
        auto& modRoutings = synth.getModRoutings();
        const auto parameter = [&synth](const juce::String& id) { return parameterOf(synth, id); };
        // the Arp's large view's step words, after the place as every line (hintsOf leaves an empty place out)
        if (const auto step = arpStepWords(synth, place.setting.id); step.isNotEmpty())
            return place.where + dot + step;
        // WP11's line before the mouse's words: "A · P2 Ladder · Cutoff: 12.0 kHz · mod: Warmth -35 %, Env 2"
        auto* p = parameter(place.setting.id);
        // Volume as it plays, the boost over 0 dB included ("+6.0 dB"), as its fader and get_sound read it (0.11.0 repair)
        const bool volume = place.setting.id == coolsynth::parameters::ids::volumeMaster;
        juce::String text = place.where + dot + place.setting.name + ": "
                            + (volume ? synth.getInterfaceModel().volumeText() : p != nullptr ? p->getCurrentValueAsText() : juce::String());
        for (int envLayer = 0; envLayer < 2; ++envLayer)
            if (p != nullptr && place.setting.id == envKnobId(envLayer))
            {
                // WP34 bundle 2: "A · Ladder · Env: +20 % · how far Env 2 moves Cutoff", signed as it runs both ways
                const auto value = p->getCurrentValueAsText();
                text = place.where + dot + place.setting.name + ": " + (p->convertFrom0to1(p->getValue()) >= 0.005f && ! value.startsWith("+") ? "+" + value : value)
                       + dot + "how far Env 2 moves " + envMoves(synth, envLayer); // 0.34.0 (D664): "A · Filter Env · Env Amount: +20 % · how far Env 2 moves Cutoff"
            }
        // 0.19.0 (D582): the designer's two words for his two new parts
        if (place.setting.id.endsWith(".voice.env2Target"))
            text << dot << "what the envelope moves: every filter's cutoff, every source's pitch or both";
        else if (place.setting.id.endsWith(".voice.wheelToGlfo1"))
            text << dot << "how far the mod wheel raises Layer LFO 1's depth";
        else if (place.setting.id.endsWith(".voice.velToP1")) // 0.34.0 (D664): Velocity to Cutoff follows every cutoff, as the envelope
            text << dot << "how far velocity moves every filter's cutoff";
        else if (place.setting.id == coolsynth::parameters::ids::arpLatch) // 0.43.0: one Hold with the keys' while the arp is on
        {
            const auto* arp = parameter(coolsynth::parameters::ids::arpEnabled);
            text << dot << (arp != nullptr && arp->getValue() >= 0.5f ? "the arp keeps playing after the keys are let go; Hold under the keys is the same switch"
                                                                       : "with the arp on, the arp keeps playing after the keys are let go");
        }
        else if (place.setting.id == pv::soundChordParameterId("learn") && synth.chordLearning())
            text << dot << "play the chord, or click its keys on the screen and then Learn again";
        // a Step Seq's step on a Quantized pitch route: the note it plays too, "Step 3: +58 % · +7 st"; such a route's
        // amount too small to play any
        else if (const auto note = modRoutings.stepNoteWords(place.setting.id); note.isNotEmpty())
            text = place.where + dot + place.setting.name + ": " + note;
        else if (modRoutings.quantizedStill(place.setting.id))
            text << dot << "Quantized: under 0.5 st it moves nothing";
        juce::StringArray by;
        for (const auto& row : modRoutings.movers(place.setting.id))
            by.add(modRoutings.sourceName(row.layer, row.source) + (row.kind == RoutingRow::Kind::builtIn ? juce::String() : " " + amountOf(row)));
        if (! by.isEmpty())
            text << dot << "mod: " << by.joinIntoString(", ");
        if (const auto wide = soundWideWords(place.setting.id); wide.isNotEmpty())
            text << dot << wide; // WP15 E10: the Notes card's arp with Own arp off plays both layers
        if (const auto gain = gainWords(synth, place); gain.isNotEmpty())
            text << dot << gain; // WP15 bundle 7: what Normalize levelled the player's file by
        return text;
    }

    }
}
