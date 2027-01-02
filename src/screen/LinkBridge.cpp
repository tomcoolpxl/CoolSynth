#include "screen/LinkBridge.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/CombineModes.h"
#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "interface/SlotClipboard.h"
#include "interface/SoundCatalog.h"
#include "mcp/SynthLookups.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "interface/ArpPattern.h"
#include "interface/CardSettings.h"
#include "interface/Cards.h"
#include "interface/Chain.h"
#include "interface/HintCard.h"
#include "interface/ControlRules.h"
#include "interface/KeysRules.h"
#include "interface/Levels.h"
#include "interface/MenuSpec.h"
#include "interface/Modulators.h"
#include "interface/PictureEdit.h"
#include "interface/Notices.h"
#include "interface/Pictures.h"
#include "interface/RouteLines.h"
#include "interface/SettingMenu.h"
#include "interface/SlotMenu.h"
#include "interface/ViewSteps.h"
#include "interface/AddFiles.h"
#include "interface/ComputerKeys.h"
#include "interface/LayerMenu.h"
#include "interface/Preferences.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/OwnFiles.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "standalone/StandaloneAudioSupport.h"
#include "synth/v3/Samples.h"
#include "presets/BankFile.h"
#include "presets/Ratings.h"
#include "synth/SynthParameters.h"
#include "synth/v3/ChordMemory.h"
#include "screen/WebEditor.h"
#include "screen/ScreenView.h"

/*
    The link's C++ half. The page's side is src/screen/shared/link.js; the API is written down in
    docs/design/screen.md, "The link". A setting is read and written as the MCP server does (mcp/SynthLookups.h:
    the lookup by id, the text as the screen shows it, whether the slot's type uses it, the change of type), and moved
    through the old panel's gestures (InterfaceModel's beginDrag, dragTo, endDrag, resetToDefault: one undo step per
    drag, the host's gesture with it).
*/
namespace coolsynth::screen
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;

        juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties)
        {
            auto* o = new juce::DynamicObject();
            for (const auto& [key, value] : properties)
                o->setProperty(key, value);
            return juce::var(o);
        }

        /** The generator slot a card's picture key names ("pA.g2", "pB.g1"), or none. */
        std::optional<coolsynth::samples::SlotRef> slotOfKey(const juce::String& key)
        {
            const auto letter = key.substring(0, 2), rest = key.substring(2);
            if ((letter != "pA" && letter != "pB") || ! rest.startsWith(".g") || ! rest.substring(2).containsOnly("0123456789") || rest.length() < 3)
                return std::nullopt;
            const int slot = rest.substring(2).getIntValue();
            if (slot < 1 || slot > pv::partGeneratorSlots)
                return std::nullopt;
            return coolsynth::samples::SlotRef { letter == "pB" ? 1 : 0, slot };
        }

        juce::var pair(float left, float right)
        {
            juce::Array<juce::var> a;
            a.add(left);
            a.add(right);
            return a;
        }

        /** Whether two topics' data would be sent as the same JSON, without writing it: objects by their properties in
            order, arrays by their items, numbers by value whatever their type, as their text reads. Writing a topic as
            JSON to compare it cost more than all its reading (the pictures' thousands of numbers: about 55 ms a tick in
            an optimised Debug build, four times a second and at every tick a knob moved). */
        bool sameData(const juce::var& a, const juce::var& b)
        {
            if (const auto* x = a.getDynamicObject())
            {
                const auto* y = b.getDynamicObject();
                if (y == nullptr)
                    return false;
                const auto& p = x->getProperties();
                const auto& q = y->getProperties();
                if (p.size() != q.size())
                    return false;
                for (int i = 0; i < p.size(); ++i)
                    if (p.getName(i) != q.getName(i) || ! sameData(p.getValueAt(i), q.getValueAt(i)))
                        return false;
                return true;
            }
            if (const auto* x = a.getArray())
            {
                const auto* y = b.getArray();
                if (y == nullptr || x->size() != y->size())
                    return false;
                for (int i = 0; i < x->size(); ++i)
                    if (! sameData(x->getReference(i), y->getReference(i)))
                        return false;
                return true;
            }
            if (b.getDynamicObject() != nullptr || b.isArray())
                return false;
            const auto number = [](const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble(); };
            if (number(a) && number(b))
                return static_cast<double>(a) == static_cast<double>(b);
            return a.equalsWithSameType(b);
        }

        /** A picture's line as the page draws it (pictures.js): each run of points x, y, 0 to 1 across and down its box,
            w by h, to a thousandth. */
        juce::var linesOf(const juce::Path& path, float w, float h)
        {
            juce::Array<juce::var> lines, run;
            const auto add = [&run, w, h](float x, float y)
            {
                run.add(juce::roundToInt(x / w * 1000.0f) / 1000.0);
                run.add(juce::roundToInt(y / h * 1000.0f) / 1000.0);
            };
            juce::PathFlatteningIterator it(path, {}, 0.5f);
            float lastX = 0.0f, lastY = 0.0f;
            bool any = false;
            while (it.next())
            {
                if (! any || it.x1 != lastX || it.y1 != lastY)
                {
                    if (run.size() >= 4)
                        lines.add(run);
                    run.clear();
                    add(it.x1, it.y1);
                }
                add(it.x2, it.y2);
                lastX = it.x2;
                lastY = it.y2;
                any = true;
            }
            if (run.size() >= 4)
                lines.add(run);
            return lines;
        }

        /** The Mods lane's tiles of a layer (Modulators.h sources::tilesOf): the modulators the layer
            uses and those kept since the last load; their keys. */
        juce::StringArray tilesShown(SynthAudioProcessor& synth, int layer)
        {
            namespace src = coolsynth::ui::sources;
            return src::tilesOf(synth.getViewState().keptTiles, src::usedIn(synth.getModRoutings(), layer), layer, synth.loadsMade());
        }

        /** Whether a card's picture is one the link serves: the seven drawn screens and the types' pictures; a Layer
            card's paints itself and has no line. */
        bool served(const coolsynth::ui::cardScreen::Plan& plan)
        {
            using D = coolsynth::ui::cardScreen::Drawing;
            return plan.drawing != D::none && plan.drawing != D::layer && plan.drawing != D::modulator;
        }

        /** A number for the page to a thousandth, so a trace of hundreds of points stays short. */
        double thousandths(float v) { return juce::roundToInt(v * 1000.0f) / 1000.0; }
        /** A level, 1.0 the full scale, to -100 dB: a quiet tail is served as itself, not as 0 (the lens's -inf). */
        double levelOf(float v) { return std::round(static_cast<double>(v) * 1.0e5) / 1.0e5; }

        juce::StringArray stringsOf(const juce::var& v)
        {
            juce::StringArray out;
            if (const auto* list = v.getArray())
                for (const auto& x : *list)
                    out.add(x.toString());
            else if (v.isString())
                out.add(v.toString());
            return out;
        }

        bool continuous(const juce::RangedAudioParameter& p)
        {
            return ! p.isDiscrete() && ! p.isBoolean() && p.getNumSteps() == juce::AudioProcessor::getDefaultNumParameterSteps();
        }

        /** A slot's card's key in the view state's card sizes, as the rack keys them (owner and code: "A.G1", "M.F2"),
            from its prefix ("pA.g1", "f2"); empty for no slot. */
        juce::String cardKeyOf(const juce::String& prefix)
        {
            namespace clip = coolsynth::ui::clip;
            const auto spot = clip::Spot::ofPrefix(prefix);
            if (! spot.has_value() || ! spot->slot())
                return {};
            return juce::String(spot->kind == clip::Spot::Kind::master ? "M" : spot->layer == 1 ? "B" : "A") + "." + spot->code();
        }

        /** The cards the player folded (the rack's size 2), by their slots' prefixes. */
        juce::Array<juce::var> foldedCards(const coolsynth::ui::ViewState& view)
        {
            juce::Array<juce::var> out;
            for (const auto& [card, size] : view.cardSizes)
                if (size == 2)
                    if (const auto spot = coolsynth::ui::clip::Spot::ofCard(card.fromFirstOccurrenceOf(".", false, false), card.startsWith("B.") ? 1 : 0))
                        out.add(spot->prefix());
            return out;
        }

        /** The cards the player keeps at their size (Keep this size, the slot menu's: ViewState pinnedCards), by their
            slots' prefixes: they give way last in their row. */
        juce::Array<juce::var> keptCards(const coolsynth::ui::ViewState& view)
        {
            juce::Array<juce::var> out;
            for (const auto& card : view.pinnedCards)
                if (const auto spot = coolsynth::ui::clip::Spot::ofCard(card.fromFirstOccurrenceOf(".", false, false), card.startsWith("B.") ? 1 : 0))
                    out.add(spot->prefix());
            return out;
        }
    }

    /** One setting of a card's description: its id, the name the card letters (the short one where it has one),
        the whole name, whether it is one of the card's main ones, and how the page draws it: "knob", "switch" (an
        upright switch) or "chooser" (a file or sample chosen from a list, never turned). A choice (a choice, a switch, a
        slot value with option names, as InterfaceModel's optionCount) has its words in `choices`, the ones offered
        (offersChoice: Play Mode's Kit is not), up to 128, and in `shorts` their short forms where any has one
        (mainKnobs::shortValueOf, "" for a choice without); a number has none, stepped or not (Voices), so a page
        tells a choice from a number by the description alone. A slot value whose named positions it blends between
        (VA's Shape, Modal's Material) has `blends` too: its names are stops on a continuous value. */
    juce::var LinkBridge::settingItem(const juce::String& id, const juce::String& name, const juce::String& lettered, bool main,
                                      const juce::String& control) const
    {
        auto item = object({ { "id", id }, { "name", lettered.isNotEmpty() ? lettered : name }, { "wholeName", name }, { "main", main },
                             { "control", control } });
        if (auto* p = coolsynth::mcp::parameter(synth, id))
        {
            const int steps = choiceSteps(id, *p);
            if (steps >= 2 && steps <= 128)
            {
                juce::Array<juce::var> choices, shorts;
                bool anyShort = false;
                for (int k = 0; k < steps; ++k)
                    if (pv::offersChoice(*p, k))
                    {
                        const auto text = p->getText(static_cast<float>(k) / static_cast<float>(steps - 1), 64);
                        const auto shorter = coolsynth::ui::mainKnobs::shortValueOf(id, text);
                        choices.add(text);
                        shorts.add(shorter);
                        anyShort = anyShort || shorter.isNotEmpty();
                    }
                item.getDynamicObject()->setProperty("choices", choices);
                // each choice's short form ("" where it has none), shown only where its whole words do not fit
                if (anyShort)
                    item.getDynamicObject()->setProperty("shorts", shorts);
            }
            // a value that blends between its named positions (VA's Shape, "Saw > Pulse 40 %"), not a stepped choice:
            // the module descriptor's own fact (pv::blendsBetweenNames), so a page gives it a knob
            if (pv::blendsBetweenNames(*p))
                item.getDynamicObject()->setProperty("blends", true);
        }
        // a Sample or Grain card's sample: a click opens the sound browser on Samples for that card (browser.open { id },
        // D442), as the old panel's card did; any other chooser keeps its list
        // Its value, a sample's name, says what it is: `selfNamed`, shown without its name beside it (the name stays in
        // the hint line, the pop-up hint and read_screen)
        if (control == "chooser" && coolsynth::samples::slotOfSampleSetting(synth, id).has_value())
        {
            item.getDynamicObject()->setProperty("opensSamples", true);
            item.getDynamicObject()->setProperty("selfNamed", true);
        }
        return item;
    }

    /** A card's description from the shared tables (docs/design/screen.md, "The Synth view page"): a slot's
        main four and the rest as its card stands them (CardSettings.h mainKnobs::settingsOf, through panelWords), the types its
        menu offers (the type parameter's choices less Off and the retired sources, offersType, in the shown words); the
        layer's two envelope cards by "pA.amp" and "pA.eg" (ampEgSettings, egSettings). `detail`: the words dim after a
        card's name, as the old panel's card head had them: none on any card since D604, which took Amp Env's
        "Env 1" and Filter Env's "Env 2" away. */
    /** A card's settings as description items: the main ones, then the rest. */
    juce::Array<juce::var> LinkBridge::cardItems(const coolsynth::ui::mainKnobs::Settings& s) const
    {
        namespace mk = coolsynth::ui::mainKnobs;
        juce::Array<juce::var> list;
        const auto controlOf = [](const mk::Setting& one)
        {
            // the upright switches on a card, as the old panel had them: Env Amount's Target and the Layers
            // card's Mode; a Sample's or Grain's sample is chosen from a list
            if (one.chooser)
                return juce::String("chooser");
            if (one.id.endsWith(".voice.env2Target") || one.id == pv::partModeParameterId)
                return juce::String("switch");
            return juce::String("knob");
        };
        // each one kept by id with its card's name for it, so its hint line says what the old panel's did (hintsOf)
        for (const auto& m : s.main)
            if (m.id.isNotEmpty())
            {
                servedSettings[m.id] = { m.name, m.chooser };
                list.add(settingItem(m.id, m.name, m.lettered, true, controlOf(m)));
            }
        for (const auto& r : s.rest)
            if (r.id.isNotEmpty())
            {
                servedSettings[r.id] = { r.name, r.chooser };
                list.add(settingItem(r.id, r.name, r.lettered, false, controlOf(r)));
            }
        return list;
    }

    /** The Layer lane of each layer, as the old panel's: the cards it shows now (mainKnobs::laneCards,
        layerCardShown: with one layer Output and Voices), each with its settings from mainKnobs::layerSettings, Unison's
        while Mode is Unison and the Split knob by the Layer Mode. In Split the split note's moves go through the action
        layer.split (`moves`), which moves A's High key with it. */
    juce::var LinkBridge::layerLane() const
    {
        namespace mk = coolsynth::ui::mainKnobs;
        auto& state = synth.getValueTreeState();
        const bool two = ! synth.getInterfaceModel().layerEmpty(1), splitByKey = mk::splitByKeyMode(state);
        juce::Array<juce::var> layers;
        for (int layer = 0; layer < 2; ++layer)
        {
            juce::Array<juce::var> cards;
            for (const auto card : mk::laneCards)
            {
                if (! mk::layerCardShown(card, two))
                    continue;
                auto items = cardItems(mk::layerSettings(card, layer, mk::unisonMode(state, layer), splitByKey));
                if (splitByKey)
                    for (auto& item : items)
                        if (item["id"].toString() == mk::splitId(true))
                            item.getDynamicObject()->setProperty("moves", "layer.split");
                const juce::String name = mk::layerCardName(card);
                auto entry = object({ { "code", name.toUpperCase() }, { "name", name }, { "settings", items } });
                // its picture's key in the topic pictures (pictures(): the old panel's two-colour Layer pictures), where
                // its plan draws one (Voices none)
                coolsynth::ui::CardView v;
                v.code = name.toUpperCase();
                v.owner = layer == 0 ? "A" : "B";
                v.layer = layer;
                v.empty = false;
                v.kind = mk::Kind::layer;
                if (coolsynth::ui::cardScreen::planOf(v).drawing == coolsynth::ui::cardScreen::Drawing::layer)
                    entry.getDynamicObject()->setProperty("picture", juce::String(layer == 0 ? "pA" : "pB") + ".layer." + name.toLowerCase());
                cards.add(entry);
            }
            layers.add(object({ { "letter", layer == 0 ? "A" : "B" }, { "cards", cards } }));
        }
        return object({ { "layers", layers } });
    }

    /** The Play view's Arp or Chord lane, as the Layer lane's (layerLane): its one card, its settings in their
        groups (mainKnobs::playCardGroups, the old panel's ArpBox layout), each with its group's number, and the groups' captions; the
        Chord's Learn a lamp. */
    juce::var LinkBridge::playLane(coolsynth::ui::mainKnobs::PlayCard which) const
    {
        namespace mk = coolsynth::ui::mainKnobs;
        juce::Array<juce::var> items, groups;
        const auto all = mk::playCardGroups(which);
        for (std::size_t g = 0; g < all.size(); ++g)
        {
            groups.add(object({ { "caption", all[g].caption } }));
            for (std::size_t i = 0; i < all[g].settings.size(); ++i)
            {
                const auto& one = all[g].settings[i];
                auto item = settingItem(one.id, one.name, one.lettered, true, all[g].lamp[i] ? "lamp" : one.chooser ? "chooser" : "knob");
                item.getDynamicObject()->setProperty("group", static_cast<int>(g));
                items.add(item);
            }
        }
        const juce::String code = which == mk::PlayCard::arp ? "ARP" : "CHORD";
        juce::Array<juce::var> cards;
        cards.add(object({ { "code", code }, { "name", "" }, { "settings", items }, { "groups", groups } }));
        return object({ { "cards", cards } });
    }

    /** Every card's picture as the old panel drew it, by the key its description gives (describeSlot's and modulators'
        picture=): both layers' slots, the master's and the two envelopes by the card's own plan (Cards.h cardScreen,
        Pictures.h screens::pictureOf) from the settings as set; the modulators in use by their shape (Modulators.h
        sources::shapeOf). A Sample's and a Grain's the outline of what the slot plays with their marks, as the old
        card (recordingRead). Not served: a combined source's cycle, the values in use while a note sounds, a user
        wavetable's frames. */
    /** What pictures() drew, per card: what it was drawn from and what it made, so a card whose own settings, texts,
        recording and the pictures' edits stand is served as it was instead of drawn again (its handles' words with it),
        and a zooming picture's columns read again only when its card or the edits changed. */
    struct LinkBridge::PictureCache
    {
        struct Card
        {
            std::vector<float> values;
            juce::StringArray texts;
            std::vector<float> outline;
            double grain = -1.0;
            bool waiting = false;
            std::optional<coolsynth::ui::sources::Settings> tile; // a modulator's tile: what its shape is drawn from
            std::uint32_t edits = 0, structure = 0;
            bool drawn = false;
            juce::var entry, large; // the card's entry (void: none) and its large picture's
            juce::String opens;
            int version = 0;        // counts its drawings, so its columns follow it
        };
        std::map<juce::String, Card> cards;
        struct Columns
        {
            std::uint32_t edits = 0;
            int version = -1;
            juce::var wave, whole;
        };
        std::map<juce::String, Columns> columns;
        std::uint32_t edits = 0; // rises with each action on a picture (pictureDone) and when the page goes
    };

    juce::var LinkBridge::pictures() const
    {
        namespace cs = coolsynth::ui::cardScreen;
        namespace src = coolsynth::ui::sources;
        namespace screens = coolsynth::ui::screens;
        auto& state = synth.getValueTreeState();
        auto& model = synth.getInterfaceModel();
        auto& cache = *pictureCache;
        const auto structure = synth.structureEpoch();
        auto* cards = new juce::DynamicObject();
        std::set<juce::String> seenNow; // the cards drawn or served in this pass
        // a card drawn before from the same inputs: served as it was, its large picture beside it
        const auto serve = [&](const juce::String& key, const PictureCache::Card& c)
        {
            if (c.entry.isVoid())
                return;
            cards->setProperty(key, c.entry);
            if (c.opens.isNotEmpty() && ! c.large.isVoid())
                cards->setProperty(c.opens, c.large);
        };
        const auto standing = [&](const PictureCache::Card& c) { return c.drawn && c.edits == cache.edits && c.structure == structure; };
        const auto drawnNow = [&](PictureCache::Card& c, juce::var entry)
        {
            c.entry = std::move(entry);
            c.edits = cache.edits;
            c.structure = structure;
            c.drawn = true;
            ++c.version;
        };
        // a picture the player edits (pictureEdit::Editing): its handles; a small one the key of the large one it opens,
        // and that large picture (its line in a box 0 to 1, its rulers) beside it
        const auto editable = [&](const juce::String& key, juce::DynamicObject& entry, const juce::Path& cardLine, PictureCache::Card& c)
        {
            c.opens = {};
            c.large = juce::var();
            if (const auto h = handlesOf(key, cardLine); h.size() > 0)
                entry.setProperty("handles", h);
            const auto opens = editing->opensOf(key);
            const auto large = opens.isEmpty() ? std::nullopt : editing->largeOf(opens);
            if (! large)
                return;
            entry.setProperty("opens", opens);
            // with handles too (the EQ's card): edited in place while they lie this far apart as the page draws it
            if (entry.hasProperty("handles"))
                entry.setProperty("gap", coolsynth::ui::pictureEdit::handleGap);
            const auto marks = [](const std::vector<coolsynth::ui::pictureEdit::Mark>& list)
            {
                juce::Array<juce::var> out;
                for (const auto& m : list)
                {
                    auto one = object({ { "at", m.at }, { "words", m.words } });
                    if (m.main)
                        one.getDynamicObject()->setProperty("main", true);
                    out.add(one);
                }
                return out;
            };
            auto big = object({ { "name", large->name }, { "card", large->card }, { "lines", linesOf(large->line, 1.0f, 1.0f) },
                                { "fill", large->fill }, { "handles", handlesOf(opens) },
                                { "rulers", object({ { "x", marks(large->x) }, { "y", marks(large->y) } }) } });
            // 0.39.0: its head's buttons, its words while it has nothing to edit, its tinted stretches, how it zooms
            auto* b = big.getDynamicObject();
            if (! large->buttons.empty())
            {
                juce::Array<juce::var> list;
                for (const auto& one : large->buttons)
                {
                    auto item = object({ { "name", one.name }, { "words", one.words }, { "kind", one.kind }, { "says", one.says } });
                    if (one.kind == "toggle")
                        item.getDynamicObject()->setProperty("on", one.on);
                    if (one.dim)
                        item.getDynamicObject()->setProperty("dim", true);
                    if (one.kind == "count")
                        for (const auto& [k, v] : { std::pair { "value", one.value }, std::pair { "low", one.low }, std::pair { "high", one.high } })
                            item.getDynamicObject()->setProperty(k, v);
                    list.add(item);
                }
                b->setProperty("buttons", list);
            }
            if (large->words.isNotEmpty())
                b->setProperty("words", large->words);
            if (large->adds)
                b->setProperty("adds", true);
            if (! large->spans.empty())
            {
                juce::Array<juce::var> list;
                for (const auto& [from, to] : large->spans)
                    list.add(juce::Array<juce::var> { thousandths(from), thousandths(to) });
                b->setProperty("spans", list);
            }
            if (large->zoom)
            {
                auto zoom = object({ { "least", large->zoom->least }, { "notch", large->zoom->notch }, { "scroll", large->zoom->scroll },
                                     { "seconds", large->zoom->seconds } });
                // 0.40.0: a span asked of the page (Zoom to selection), numbered so the page takes each once
                if (large->zoom->asked > 0)
                    zoom.getDynamicObject()->setProperty("ask", juce::Array<juce::var> { large->zoom->askFrom, large->zoom->askTo, large->zoom->asked });
                b->setProperty("zoom", zoom);
            }
            // 0.40.0: a drag off the handles selects (a Sample's); the selection across the span shown and its words
            if (large->selects)
                b->setProperty("selects", true);
            if (large->selection)
                b->setProperty("selection", object({ { "from", thousandths(large->selection->from) }, { "to", thousandths(large->selection->to) },
                                                     { "words", large->selection->words } }));
            c.opens = opens;
            c.large = big;
        };
        const auto draw = [&](const juce::String& key, const coolsynth::ui::CardView& v)
        {
            const auto plan = cs::planOf(v);
            if (! served(plan))
                return;
            auto values = cs::valuesOf(state, plan);
            juce::StringArray texts;
            for (std::size_t i = 0; i < plan.ids.size(); ++i)
            {
                auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(plan.ids[i]));
                texts.add(p != nullptr && i < static_cast<std::size_t>(plan.names.size()) && cs::readsWords(plan.names[static_cast<int>(i)])
                              ? p->getCurrentValueAsText() : juce::String());
            }
            if (plan.drawing == cs::Drawing::delay) // a synced delay's taps follow the tempo, as the card's
                values.insert(values.end(), 2, synth.tempoBpm());
            const auto reading = cs::readingOf(plan.names, values, texts);
            auto recording = recordingRead(key, plan.kind, plan.type, juce::roundToInt(reading.units ? reading.units("Sample") : 0.0f),
                                           juce::roundToInt(reading.units ? reading.units("Style") : 0.0f));
            auto& c = cache.cards[key];
            seenNow.insert(key);
            if (standing(c) && ! c.tile && c.values == values && c.texts == texts && c.waiting == recording.waiting
                && c.grain == recording.grainSeconds && c.outline == recording.outline)
                return serve(key, c);
            c.tile.reset();
            c.values = values;
            c.texts = texts;
            c.waiting = recording.waiting;
            c.grain = recording.grainSeconds;
            c.outline = recording.outline;
            if (recording.waiting)
            {
                // a player's file or an instrument still being read: nothing drawn until it is, as the old card
                auto entry = object({ { "lines", juce::Array<juce::var>() }, { "fill", false } });
                editable(key, *entry.getDynamicObject(), {}, c);
                drawnNow(c, entry);
                return serve(key, c);
            }
            const auto picture = plan.drawing == cs::Drawing::type
                                     ? screens::pictureOf(plan.kind, plan.type, reading, recording.outline, nullptr, recording.grainSeconds)
                                     : cs::lineOf(plan.drawing, plan.type, values, texts, std::nullopt);
            auto entry = object({ { "lines", linesOf(picture.line, screens::boxWidth, screens::boxHeight) }, { "fill", picture.fill } });
            editable(key, *entry.getDynamicObject(), picture.line, c);
            drawnNow(c, entry);
            serve(key, c);
        };
        for (int layer = 0; layer < 2; ++layer)
        {
            const juce::String letter = layer == 0 ? "pA" : "pB";
            // the envelope cards as the rack makes them (envelopeCardView): a card of its own copy here had no "empty"
            // false, so its plan drew nothing and the page's two envelope pictures stayed blank
            draw(letter + ".amp", coolsynth::ui::envelopeCardView(layer, true));
            draw(letter + ".eg", coolsynth::ui::envelopeCardView(layer, false));
            for (const int section : { 0, 1, 3 })
            {
                const auto slots = model.slotsOf(section, layer);
                for (std::size_t i = 0; i < slots.size(); ++i)
                {
                    if (section == 3 && layer == 1 && i >= static_cast<std::size_t>(pv::partInsertSlots))
                        break; // the master's slots once, with layer A's
                    const auto prefix = slots[i].typeId.upToLastOccurrenceOf(".", false, false);
                    if (! slots[i].empty)
                        draw(prefix, coolsynth::ui::slotCardOf(synth, prefix));
                }
            }
            // a modulator's shape in the modulator row's box, 96 by 40 (Modulators.h sources::shapeOf); an envelope's
            // filled as the old panel's modulator card filled it, under its whole outline where Loop or One Shot leave
            // the sustain out of its line (`under`). Drawn again only when what it is drawn from changed
            const auto tiles = tilesShown(synth, layer);
            for (const auto& s : src::all())
                if (tiles.contains(s.key))
                {
                    const auto key = letter + ".mod." + s.key;
                    auto settings = src::settingsOf(state, s, layer, synth.tempoBpm());
                    auto& c = cache.cards[key];
                    seenNow.insert(key);
                    if (standing(c) && c.tile && *c.tile == settings)
                    {
                        serve(key, c);
                        continue;
                    }
                    c.values.clear();
                    c.texts.clear();
                    c.outline.clear();
                    c.opens = {};
                    c.large = juce::var();
                    const auto shape = src::shapeOf(s, settings, screens::boxWidth);
                    c.tile = std::move(settings);
                    if (shape.line.isEmpty())
                    {
                        drawnNow(c, {});
                        continue;
                    }
                    auto entry = object({ { "lines", linesOf(shape.line, screens::boxWidth, src::pictureHeight) },
                                          { "fill", s.family == src::Family::envelope } });
                    if (! shape.under.isEmpty())
                        entry.getDynamicObject()->setProperty("under", linesOf(shape.under, screens::boxWidth, src::pictureHeight));
                    editable(key, *entry.getDynamicObject(), shape.line, c); // the step sequencer's bars
                    drawnNow(c, entry);
                    serve(key, c);
                }
        }
        // the Layer lane's cards (0.34.0, D665): the old panel drew them in two colours, shapes a served line cannot
        // carry, so their plan's values go as they are, `layer` { picture: 0 Output, 1 Range, 3 Layers (Voices has none), shows:
        // the layer, values: each setting's place and units in pairs (cardScreen::valuesOf), says: read_screen's words },
        // and the page draws v0.35.1's paintLayer from them (pictures.js)
        for (int layer = 0; layer < 2; ++layer)
            for (const auto* code : { "OUTPUT", "RANGE", "LAYERS" })
            {
                coolsynth::ui::CardView v;
                v.code = code;
                v.owner = layer == 0 ? "A" : "B";
                v.layer = layer;
                v.empty = false;
                v.kind = coolsynth::ui::mainKnobs::Kind::layer;
                const auto plan = cs::planOf(v);
                if (plan.drawing != cs::Drawing::layer)
                    continue;
                const auto values = cs::valuesOf(state, plan);
                juce::Array<juce::var> list;
                for (const auto x : values)
                    list.add(thousandths(x));
                const auto text = [&](std::size_t i)
                {
                    auto* p = i < plan.ids.size() ? state.getParameter(plan.ids[i]) : nullptr;
                    return p != nullptr ? p->getCurrentValueAsText() : juce::String();
                };
                const auto unit = [&](std::size_t i) { return 2 * i + 1 < values.size() ? juce::roundToInt(values[2 * i + 1]) : 0; };
                juce::String says;
                switch (plan.layerPicture)
                {
                    case 0: says = "the level on a bar (" + text(0) + ") and the pan as a dot on a line (" + text(1) + ")"; break;
                    case 1: says = "a keyboard with the layer's keys lit, " + text(0) + " to " + text(1) + ", and its velocities on a bar, " + text(2) + " to " + text(3); break;
                    default:
                        says = "a keyboard with layer A's keys (" + text(0) + " to " + text(1) + ") and B's (" + text(2) + " to " + text(3) + "), "
                               + (unit(4) == 1 ? "the split line at " + text(2) : unit(4) == 2 ? "the velocity bar split at " + text(5) : juce::String("no split (Layer)")) + ", letters A and B";
                        break;
                }
                const auto key = juce::String(layer == 0 ? "pA" : "pB") + ".layer." + juce::String(code).toLowerCase();
                auto drawn = object({ { "picture", plan.layerPicture }, { "shows", layer }, { "values", list }, { "says", says } });
                auto entry = object({ { "lines", juce::Array<juce::var>() }, { "fill", false }, { "layer", drawn } });
                if (plan.layerPicture == 0)
                {
                    // Output's places, which the page draws it by, and its dot as a handle (pictureEdit::outputPicture)
                    const auto& o = coolsynth::ui::pictureEdit::outputPicture;
                    drawn.getDynamicObject()->setProperty("geometry", object({ { "barX", o.barX }, { "barW", o.barW }, { "barTop", o.barTop }, { "barFoot", o.barFoot },
                                                                              { "panFrom", o.panFrom }, { "panTo", o.panTo }, { "panY", o.panY } }));
                    if (const auto h = handlesOf(key, {}); h.size() > 0)
                        entry.getDynamicObject()->setProperty("handles", h);
                }
                cards->setProperty(key, entry);
            }
        // 0.39.0: a zooming large picture's recording (a Sample's), in the columns the page shows it in: `waves` the span
        // shown, `overviews` the whole; apart from the cards, so a flag's move resends neither (the patch is by entry).
        // Read again only when its card was drawn again or a picture was edited (its zoom, its span)
        auto* waves = new juce::DynamicObject();
        auto* overviews = new juce::DynamicObject();
        const auto peaks = [](const coolsynth::ui::pictureEdit::Peaks& p, bool span)
        {
            juce::Array<juce::var> low, high;
            for (std::size_t i = 0; i < p.low.size(); ++i)
            {
                low.add(thousandths(p.low[i]));
                high.add(thousandths(p.high[i]));
            }
            auto out = object({ { "low", low }, { "high", high } });
            if (span)
                for (const auto& [k, v] : { std::pair { "from", p.from }, std::pair { "to", p.to } })
                    out.getDynamicObject()->setProperty(k, v);
            return out;
        };
        std::map<juce::String, PictureCache::Columns> columnsNow;
        for (const auto& key : editing->viewKeys())
            if (cards->hasProperty(key))
            {
                // the card the large picture belongs to: the one whose `opens` names it, else its own key
                int version = 0;
                for (const auto& [k, c] : cache.cards)
                    if (c.opens == key || k == key)
                        version += c.version;
                auto col = cache.columns[key];
                if (col.version != version || col.edits != cache.edits)
                {
                    col.version = version;
                    col.edits = cache.edits;
                    const auto wave = editing->peaksOf(key);
                    const auto whole = editing->overviewOf(key);
                    col.wave = wave ? peaks(*wave, true) : juce::var();
                    col.whole = whole ? peaks(*whole, false) : juce::var();
                }
                if (! col.wave.isVoid())
                    waves->setProperty(key, col.wave);
                if (! col.whole.isVoid())
                    overviews->setProperty(key, col.whole);
                columnsNow[key] = std::move(col);
            }
        cache.columns = std::move(columnsNow);
        // the cards no longer drawn (a slot emptied, a tile hidden) let go
        for (auto it = cache.cards.begin(); it != cache.cards.end();)
            it = seenNow.count(it->first) > 0 ? std::next(it) : cache.cards.erase(it);
        return object({ { "cards", juce::var(cards) }, { "waves", juce::var(waves) }, { "overviews", juce::var(overviews) } });
    }

    LinkBridge::RecordingRead LinkBridge::recordingRead(const juce::String& key, int kind, const juce::String& type, int sample, int style) const
    {
        namespace screens = coolsynth::ui::screens;
        namespace sv3 = coolsynth::synth::v3;
        RecordingRead out;
        const auto slot = slotOfKey(key);
        if (kind != 0 || (type != "Sample" && type != "Grain") || ! slot.has_value())
            return out;
        // the old card's order (v0.35.1 Rack.cpp readOutline): the player's file, a library instrument (a Sample's
        // only: a Grain plays none), the factory's sample
        const auto file = synth.getUserFile(slot->layer, slot->slot);
        const bool instrument = type == "Sample" && sample >= sv3::SampleBank::sampleCount;
        if (file.isEmpty() && ! instrument)
        {
            out.outline = screens::factoryOutline(juce::jlimit(0, sv3::SampleBank::sampleCount - 1, sample));
            return out;
        }
        // a file of the player's that is not there (K15): nothing drawn and nothing read, as while it is read
        if (file.isNotEmpty() && synth.missingUserFile(slot->layer, slot->slot).isNotEmpty())
        {
            out.waiting = true;
            return out;
        }
        if (recordingReads == nullptr)
            recordingReads = screens::keepReads();
        const auto read = file.isNotEmpty() ? screens::userFileRead(file) : screens::instrumentRead(sample - sv3::SampleBank::sampleCount, style);
        if (read == nullptr)
        {
            out.waiting = true;
            return out;
        }
        out.outline = read->outline;
        out.grainSeconds = read->grainSeconds;
        return out;
    }

    juce::var LinkBridge::handlesOf(const juce::String& key, const juce::Path& cardLine) const
    {
        // each handle's words as its settings' own (hintsOf's says), the place said once: "A · Amp Env · Decay 200 ms ·
        // Sustain 60 %"
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        juce::Array<juce::var> out;
        for (const auto& h : editing->handlesOf(key, cardLine))
        {
            juce::StringArray words;
            for (const auto& id : h.ids)
                if (auto* p = coolsynth::mcp::parameter(synth, id))
                {
                    auto says = hintsOf(id, *p).says;
                    if (const auto where = synth.getInterfaceModel().settingWhere(id, dot); ! words.isEmpty() && where.isNotEmpty() && says.startsWith(where + dot))
                        says = says.fromFirstOccurrenceOf(where + dot, false, false);
                    words.add(says);
                }
            if (h.says.isNotEmpty()) // its own words after its settings' (a flag's time; an LFO point's step and level)
                words.add(h.says);
            auto one = object({ { "name", h.name }, { "x", h.x }, { "y", h.y }, { "axes", h.axes }, { "kind", h.kind }, { "says", words.joinIntoString(dot) } });
            auto* o = one.getDynamicObject();
            if (h.label.isNotEmpty())
                o->setProperty("label", h.label);
            if (h.side.isNotEmpty())
                o->setProperty("side", h.side);
            if (h.wheel.isNotEmpty())
                o->setProperty("wheel", h.wheel);
            if (h.kind == "bar")
            {
                o->setProperty("w", h.w);
                o->setProperty("base", h.base);
            }
            else if (h.kind == "band") // a span dragged whole: its width
                o->setProperty("w", h.w);
            out.add(one);
        }
        return out;
    }

    std::map<juce::String, juce::var> LinkBridge::entriesOf(const juce::var& data)
    {
        std::map<juce::String, juce::var> entries;
        if (auto* fields = data.getDynamicObject())
            for (const auto& field : fields->getProperties())
            {
                if (auto* each = field.value.getDynamicObject())
                    for (const auto& entry : each->getProperties())
                        entries[field.name.toString() + "/" + entry.name.toString()] = entry.value;
                else
                    entries[field.name.toString()] = field.value; // a list, a number, words, none: whole
            }
        return entries;
    }

    juce::var LinkBridge::describeSlot(const juce::String& slot)
    {
        namespace mk = coolsynth::ui::mainKnobs;
        namespace names = coolsynth::ui::names;
        auto& state = synth.getValueTreeState();
        juce::Array<juce::var> list;
        const auto addAll = [&](const mk::Settings& s) { list.addArray(cardItems(s)); };
        const bool amp = slot.endsWith(".amp"), eg = slot.endsWith(".eg");
        if ((amp || eg) && (slot.startsWith("pA.") || slot.startsWith("pB.")))
        {
            const int layer = slot.startsWith("pB.") ? 1 : 0;
            addAll(amp ? mk::ampEgSettings(layer) : mk::egSettings(layer));
            const juce::String type = amp ? "Amp Env" : "Filter Env";
            return object({ { "ok", true }, { "slot", slot }, { "type", type }, { "name", type }, { "detail", "" }, { "group", "envelope" },
                            { "settings", list }, { "types", juce::Array<juce::var>() }, { "picture", slot } });
        }
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(coolsynth::mcp::parameter(synth, slot + ".type"));
        const int section = names::sectionOf(slot);
        if (type == nullptr || section < 0)
            return object({ { "ok", false }, { "error", "No slot " + slot } });
        const auto kind = section == 0 ? mk::Kind::source : section == 1 ? mk::Kind::filter : mk::Kind::effect;
        const auto stored = type->getCurrentValueAsText();
        const bool empty = type->getIndex() == 0;
        if (! empty)
            addAll(mk::panelWords(mk::settingsOf(state, kind, slot, stored), kind, stored));
        // the "+" menu's and the head's list, as the old panel's: Off left out, the filters' Shapers apart
        static const juce::StringArray shapers { "Crusher", "Folder", "Drive" };
        juce::Array<juce::var> types;
        for (int i = 1; i < type->choices.size(); ++i)
            if (pv::offersType(*type, i))
                types.add(object({ { "name", names::shownType(section, type->choices[i]) },
                                   { "head", section != 1 ? "" : shapers.contains(type->choices[i]) ? "Shapers" : "Filters" } }));
        // its picture's key in the topic pictures, where its type has one (cardScreen::planOf)
        const bool drawn = served(coolsynth::ui::cardScreen::planOf(coolsynth::ui::slotCardOf(synth, slot)));
        return object({ { "ok", true }, { "slot", slot }, { "type", empty ? juce::String() : names::shownType(section, stored) },
                        { "name", empty ? juce::String() : names::nameOf(state, slot, false) }, { "detail", "" },
                        { "group", section == 0 ? "source" : section == 1 ? "filter" : "effect" }, { "settings", list }, { "types", types },
                        { "picture", drawn ? juce::var(slot) : juce::var() } });
    }

    /** The modulators in use in each layer, as the modulation lane's tiles (tilesShown): a routing of
        the layer with the source, a destination and an amount; never Amp Env and Filter Env, which have their cards. Each
        with its settings card's settings (sources::cardSettings), the drawn ones the main ones. */
    juce::var LinkBridge::modulators() const
    {
        namespace src = coolsynth::ui::sources;
        namespace screens = coolsynth::ui::screens;
        auto& state = synth.getValueTreeState();
        juce::Array<juce::var> layers;
        for (int layer = 0; layer < 2; ++layer)
        {
            // an empty layer B has no lane: no tiles and nothing to add (it has no tab)
            const bool none = layer == 1 && synth.getInterfaceModel().layerEmpty(1);
            const auto tiles = none ? juce::StringArray() : tilesShown(synth, layer);
            juce::Array<juce::var> list;
            for (const auto& s : src::all())
            {
                if (! tiles.contains(s.key))
                    continue;
                int drawn = 0;
                const auto settings = src::cardSettings(s, layer, &drawn);
                juce::Array<juce::var> items;
                for (std::size_t i = 0; i < settings.size(); ++i)
                {
                    auto* p = coolsynth::mcp::parameter(synth, settings[i].id);
                    if (p == nullptr)
                        continue;
                    const bool main = drawn == 0 || static_cast<int>(i) < drawn;
                    items.add(settingItem(settings[i].id, settings[i].name, {}, main, p->isBoolean() ? "switch" : "knob"));
                }
                const auto family = s.family == src::Family::envelope ? "envelope" : s.family == src::Family::lfo ? "lfo" : "hands";
                // its picture's key in the topic pictures while its settings fix a shape (the modulator row's)
                const bool shaped = ! src::shapeOf(s, src::settingsOf(state, s, layer, synth.tempoBpm()), screens::boxWidth).line.isEmpty();
                // source: the engine's number, the routes' source; idleWords: the card's words while no route has it
                juce::Array<juce::var> idle;
                for (const auto& w : src::idleWords(s))
                    idle.add(w);
                list.add(object({ { "key", s.key }, { "name", src::lettered(s) }, { "source", s.id }, { "family", family },
                                  { "shape", s.kind == src::Kind::step ? "step" : s.family == src::Family::envelope ? "env" : s.family == src::Family::lfo ? "lfo" : "flat" },
                                  { "settings", items },
                                  { "picture", shaped ? juce::var(juce::String(layer == 0 ? "pA" : "pB") + ".mod." + s.key) : juce::var() },
                                  { "idleWords", idle } }));
            }
            // "+ Add modulator"'s columns: the sources without a tile in their four groups (sources::addableBesides)
            juce::Array<juce::var> addable;
            if (! none)
                for (const auto& g : src::addableBesides(tiles))
                {
                    juce::Array<juce::var> items;
                    for (const auto& key : g.keys)
                        items.add(object({ { "key", key }, { "name", src::lettered(*src::find(key)) } }));
                    addable.add(object({ { "head", g.head }, { "items", items } }));
                }
            layers.add(object({ { "letter", layer == 0 ? "A" : "B" }, { "list", list }, { "addable", addable } }));
        }
        // loads: the sounds loaded so far, so the page opens a fresh row of cards for each (mods.js)
        return object({ { "layers", layers }, { "loads", static_cast<int>(synth.loadsMade()) } });
    }

    LinkBridge::LinkBridge(SynthAudioProcessor& s, Emit e, int liveReader)
        : synth(s), emit(std::move(e)), reader(liveReader)
    {
        // a picture's drag through the link's own gestures: begun at a setting's first touch, all ended at the release
        coolsynth::ui::pictureEdit::Editing::Hand hand;
        hand.begin = [this](const juce::String& id) { begin(id); };
        hand.end = [this](const juce::String& id) { end(id); };
        hand.move = [this](const juce::String& id, float normalised) { setFraction(id, normalised); };
        hand.step = [this](const juce::String& id, float normalised) { setFraction(id, normalised); };
        hand.toDefault = [this](const juce::String& id)
        {
            if (auto* p = coolsynth::mcp::parameter(synth, id))
                setFraction(id, coolsynth::ui::InterfaceModel::stepRuleOf(*p).getDefaultValue());
        };
        editing = std::make_unique<coolsynth::ui::pictureEdit::Editing>(synth, std::move(hand));
        pictureCache = std::make_unique<PictureCache>();
        addTopics();
        addActions();
        addBrowser();
        addController();
        addPrefs();
        for (const auto* name : { "sound", "chain", "modulators", "routes", "layerLane", "arpLane", "chordLane", "pinned", "chord", "tempo", "knobs", "view" })
            topics.at(name).stamped = true;
    }

    LinkBridge::~LinkBridge() { pageGone(); }

    /** The app's own tempo, which the page may change; in a host the host's (as the old PanelEditor's appOwnsTempo). */
    bool LinkBridge::tempoSettable() const { return synth.isApp() && ! synth.inDaw(); }

    juce::WebBrowserComponent::Options LinkBridge::addTo(juce::WebBrowserComponent::Options options)
    {
        const auto str = [](const juce::Array<juce::var>& a, int i) { return i < a.size() ? a[i].toString() : juce::String(); };
        return options
            // the page handled the last link.tick (link.js onTick): the next may go
            .withEventListener("linkTaken", [this](const juce::var&) { tickTaken(); })
            .withNativeFunction("linkWatch", [this](const juce::Array<juce::var>& a, auto done) { done(watch(a.isEmpty() ? juce::var() : a[0])); })
            // what the page sends with no answer to wait for: events, in the order sent with the calls (one channel), so a
            // drag's begin, its moves and its end keep their order. A call's answer would be a second message each
            .withEventListener("linkUnwatch", [this](const juce::var& e)
            {
                for (const auto& id : stringsOf(e["ids"]))
                    watched.erase(id);
            })
            .withEventListener("linkSet", [this](const juce::var& e)
            {
                // {values: {id: normalised, ...}}: the page's moves of one animation frame together
                if (auto* values = e["values"].getDynamicObject())
                    for (const auto& property : values->getProperties())
                        set(property.name.toString(), static_cast<float>(property.value));
            })
            .withEventListener("linkMove", [this](const juce::var& e)
            {
                // a move through an action (data-link-moves: Volume's whole travel), its newest place once a frame
                act(e["name"].toString(), object({ { "norm", e["norm"] } }));
            })
            .withEventListener("linkBegin", [this](const juce::var& e) { begin(e["id"].toString()); })
            .withEventListener("linkEnd", [this](const juce::var& e) { end(e["id"].toString()); })
            .withEventListener("linkReset", [this](const juce::var& e)
            {
                if (auto* p = coolsynth::mcp::parameter(synth, e["id"].toString()))
                    synth.getInterfaceModel().resetToDefault(*p);
            })
            .withEventListener("linkUnsubscribe", [this](const juce::var& e)
            {
                for (const auto& name : stringsOf(e["names"]))
                {
                    subscribed.erase(name);
                    sentEntries.erase(name);
                }
            })
            .withNativeFunction("linkSetText", [this, str](const juce::Array<juce::var>& a, auto done) { done(setText(str(a, 0), str(a, 1))); })
            .withNativeFunction("linkSubscribe", [this](const juce::Array<juce::var>& a, auto done) { done(subscribe(a.isEmpty() ? juce::var() : a[0])); })
            .withNativeFunction("linkAction", [this, str](const juce::Array<juce::var>& a, auto done)
            {
                const auto name = str(a, 0);
                const auto args = a.size() > 1 ? a[1] : juce::var();
                const auto answer = act(name, args);
                // each action in the log with its answer, so a click's result can be read after it (an error included)
                if (log)
                    log("action " + name + " " + juce::JSON::toString(args, true).substring(0, 200) + " -> "
                        + juce::JSON::toString(answer, true).substring(0, 300));
                done(answer);
            })
            .withNativeFunction("linkList", [this](const juce::Array<juce::var>&, auto done)
            {
                juce::Array<juce::var> t, n;
                for (const auto& [name, topic] : topics)
                    t.add(name);
                for (const auto& [name, action] : actions)
                    n.add(name);
                done(object({ { "topics", t }, { "actions", n } }));
            });
    }

    // ---- ready and gone ---------------------------------------------------------------------------------------------
    void LinkBridge::pageReady()
    {
        pageGone();
        ready = true;
        typesSeen = slotTypes();
        structureSeen = synth.structureEpoch();
    }

    void LinkBridge::tickTaken() noexcept { tickOut = false; }

    void LinkBridge::pageGone()
    {
        auto& model = synth.getInterfaceModel();
        if (editing != nullptr)
        {
            editing->letGo(); // a picture's drag on ends with the page
            editing->forgetViews(); // and the spans its large pictures showed
            ++pictureCache->edits;
        }
        dropLit.clear(); // a file's drag over the page: nothing lit on the next
        dropSaid.clear();
        for (const auto& id : gestures)
            if (auto* p = coolsynth::mcp::parameter(synth, id))
                model.endDrag(*p);
        gestures.clear();
        for (const int note : pageNotes)
            synth.getKeyboardState().noteOff(1, note, 0.5f);
        pageNotes.clear();
        synth.releaseLearnKeys(); // a chord being learned by clicks ends with the page, nothing stored
        if (learnToken != 0 && coolsynth::midi::ControllerSetup::instance().learningWith(learnToken))
            coolsynth::ui::settingMenu::stopLearning(synth, learnToken);
        learnToken = 0;
        watched.clear();
        if (browserOpen)
            browsing.close(); // an audition ends with the page
        synth.stopPreviewedPick(); // and Preview's phrase, the browser open or not
        browserOpen = false;
        browserAsk = juce::var();
        closeController(); // a guided setup's step stops listening with the page
        subscribed.clear();
        sentEntries.clear();
        scopeLocked = false; // the padlock was the page's
        tickOut = false;
        ready = false;
    }

    int LinkBridge::takeTicksSent() noexcept
    {
        const int n = ticksSent;
        ticksSent = 0;
        return n;
    }

    // ---- settings -----------------------------------------------------------------------------------------------------
    juce::var LinkBridge::valueOf(const juce::String& id, juce::RangedAudioParameter& p, bool withIdle)
    {
        // a spared choice's place over its offered entries alone, so a knob's travel ends at its last real one (1.0)
        const float norm = coolsynth::parameters::travelOf(p, p.getValue());
        // Volume as it plays, "+6.0 dB" while boosted (InterfaceModel::volumeText, its fader's reading)
        // a Sample's source playing a file of the player's: the file's name, " · missing" when it is not there (K15)
        const auto ownFile = synth.getInterfaceModel().ownFileText(id);
        const auto text = id == coolsynth::parameters::ids::volumeMaster ? synth.getInterfaceModel().volumeText()
                        : ownFile.isNotEmpty() ? ownFile : p.getCurrentValueAsText();
        auto v = object({ { "id", id }, { "norm", norm }, { "value", p.convertFrom0to1(p.getValue()) }, { "text", text } });
        // the short value where it has one (mainKnobs::shortValueOf: the knobs' short words, Strum's, else D439's short form), for a
        // control too narrow for the whole text
        if (const auto shorter = coolsynth::ui::mainKnobs::shortValueOf(id, text); shorter.isNotEmpty())
            v.getDynamicObject()->setProperty("short", shorter);
        if (withIdle)
            v.getDynamicObject()->setProperty("idle", synth.getInterfaceModel().idleOf(id).words());
        return v;
    }

    int LinkBridge::choiceSteps(const juce::String& id, juce::RangedAudioParameter& p) const
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&p))
            return choice->choices.size();
        if (p.isBoolean())
            return 2;
        if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(&p))
        {
            // the ID ends in ".p<n>": the n-th value of the slot's current type, a choice where it names its positions
            const int n = id.fromLastOccurrenceOf(".p", false, false).getIntValue();
            const auto& descriptor = generic->currentDescriptor();
            if (n >= 1 && n <= descriptor.usedParams)
                if (const char* options = descriptor.params[static_cast<std::size_t>(n - 1)].options)
                    return juce::StringArray::fromTokens(options, "|", {}).size();
        }
        return 0;
    }

    LinkBridge::Hints LinkBridge::hintsOf(const juce::String& id, juce::RangedAudioParameter& p) const
    {
        const auto idle = synth.getInterfaceModel().idleOf(id);
        return hintsOf(id, p, idle.idle() ? idle.words() : juce::String());
    }

    LinkBridge::Hints LinkBridge::hintsOf(const juce::String& id, juce::RangedAudioParameter& p, const juce::String& idleWords) const
    {
        // as a card's knob on the old panel said it (settingWords::describe through controlRules::hintLine): its place, name and value, what
        // moves it, idle, locked, the mouse's words; the place as the cards word it ("A · VA 2"), none for the sound's own
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        auto& model = synth.getInterfaceModel();
        coolsynth::ui::Place place;
        place.setting.id = id;
        const auto it = servedSettings.find(id);
        place.setting.name = it != servedSettings.end() ? it->second.name : pv::settingNameOf(p);
        place.setting.chooser = it != servedSettings.end() && it->second.chooser;
        place.where = model.settingWhere(id, dot);
        auto says = coolsynth::ui::settingWords::describe(synth, place);
        if (place.where.isEmpty())
            says = says.fromFirstOccurrenceOf(dot, false, false);
        const bool locked = model.isLocked(p);
        // a switch's click goes to the next position offered, from the last back to the first, as the old panel's knob did
        juce::String clickTo;
        if (const int steps = choiceSteps(id, p); steps >= 2)
        {
            const int now = juce::jlimit(0, steps - 1, juce::roundToInt(p.getValue() * static_cast<float>(steps - 1)));
            for (int k = 1; k < steps && clickTo.isEmpty(); ++k)
                if (const int at = (now + k) % steps; pv::offersChoice(p, at))
                    clickTo = p.getText(static_cast<float>(at) / static_cast<float>(steps - 1), 64);
        }
        const auto waiting = locked ? juce::String() : model.lockElsewhere(p);
        namespace rules = coolsynth::ui::controlRules;
        return { rules::hintLine(says, idleWords, locked, waiting, true),
                 clickTo.isEmpty() ? juce::String() : rules::hintLine(says, idleWords, locked, waiting, true, clickTo), says };
    }

    /** All a page needs to draw one setting, or {id, absent: true} when it does not exist now. */
    juce::var LinkBridge::describe(const juce::String& id)
    {
        auto* p = coolsynth::mcp::parameter(synth, id);
        if (p == nullptr || ! coolsynth::mcp::settingInUse(synth, id))
            return object({ { "id", id }, { "absent", true } });
        auto d = valueOf(id, *p, true);
        auto* o = d.getDynamicObject();
        const float def = p->getDefaultValue();
        o->setProperty("name", pv::settingNameOf(*p));
        o->setProperty("where", synth.getInterfaceModel().settingWhere(id));
        const auto hints = hintsOf(id, *p);
        o->setProperty("hint", hints.drag);
        o->setProperty("clickHint", hints.click); // a switch's line (link.js takes it for a switch)
        o->setProperty("says", hints.says);       // the words alone, for a part with mouse words of its own (arp.js's larger view)
        o->setProperty("default", def);
        o->setProperty("defaultText", p->getText(def, 64));
        o->setProperty("unit", p->getLabel());
        o->setProperty("min", p->getNormalisableRange().start);
        o->setProperty("max", p->getNormalisableRange().end);
        // a fader whose travel goes on past this setting's top (Volume's boost): the setting there and its share of the
        // travel, the moves through volume.travel, the only one there is (InterfaceModel::travelOverOf)
        if (const auto over = coolsynth::ui::InterfaceModel::travelOverOf(id); over.setting.isNotEmpty())
        {
            o->setProperty("over", object({ { "setting", over.setting }, { "share", over.share } }));
            o->setProperty("moves", "volume.travel");
        }
        const bool stepped = ! continuous(*p);
        o->setProperty("stepped", stepped);
        if (stepped)
        {
            const int steps = p->isBoolean() ? 2 : p->getNumSteps();
            o->setProperty("steps", steps);
            if (steps >= 2 && steps <= 128)
            {
                juce::Array<juce::var> choices;
                for (int k = 0; k < steps; ++k)
                    if (pv::offersChoice(*p, k))
                        choices.add(p->getText(static_cast<float>(k) / static_cast<float>(steps - 1), 64));
                o->setProperty("choices", choices);
            }
        }
        return d;
    }

    std::optional<coolsynth::ui::RoutingRow> LinkBridge::addRoute(int layer, int source, const juce::String& id)
    {
        auto& routings = synth.getModRoutings();
        auto* q = coolsynth::mcp::parameter(synth, id);
        if (q == nullptr || routings.reach(layer, source, id) != coolsynth::ui::ModRoutings::Reach::yes)
            return std::nullopt;
        const auto start = routings.startOf(layer, source, id, q->getValue());
        if (routings.add(layer, source, id, start.amount, start.curve) < 0)
            return std::nullopt;
        lastSlow = 0.0; // the routes topic first, with the next tick
        return routings.routed(layer, source, id);
    }

    juce::var LinkBridge::slotMenu(const juce::String& slot, const juce::String& pick)
    {
        namespace sm = coolsynth::ui::slotMenu;
        const auto no = [](const juce::String& why) { return object({ { "ok", false }, { "error", why } }); };
        // the slot's card and its menu as the old panel's rack made them, with no rack (the web editor has none)
        const auto view = coolsynth::ui::slotCardOf(synth, slot);
        const auto menu = view.typeId.isNotEmpty() ? sm::of(synth, view) : std::nullopt;
        if (! menu.has_value())
            return no("No slot " + slot);
        using Item = coolsynth::ui::menu::Item;
        // the rows as the page's menu shows them: a rule, or a row with its word, its dim state and the words at its right
        // (a key, or why it is dim); Keep this size ticked while the card is kept (the topic view's kept)
        std::function<juce::Array<juce::var>(const std::vector<Item>&)> rowsOf = [&](const std::vector<Item>& items)
        {
            juce::Array<juce::var> out;
            for (const auto& item : items)
            {
                if (item.kind == Item::Kind::separator)
                    out.add(object({ { "rule", true } }));
                else if (const auto key = sm::rowKey(*menu, item.id); item.kind == Item::Kind::row && key.isNotEmpty())
                    out.add(object({ { "key", key }, { "name", item.text }, { "dim", ! item.enabled }, { "note", item.right }, { "ticked", item.ticked },
                                     { "more", ! item.children.empty() }, { "rows", rowsOf(item.children) } }));
            }
            return out;
        };
        const auto& items = menu->spec.columns.front().items;
        if (pick.isEmpty())
            return object({ { "ok", true }, { "head", menu->spec.head }, { "rows", rowsOf(items) } });
        // a pick: a row of the menu, not dim, as the old panel's menu let it be clicked
        const int id = sm::rowId(*menu, pick);
        std::function<const Item*(const std::vector<Item>&)> find = [&](const std::vector<Item>& list) -> const Item*
        {
            for (const auto& item : list)
            {
                if (item.kind == Item::Kind::row && item.id == id && id != 0)
                    return &item;
                if (const auto* inside = find(item.children))
                    return inside;
            }
            return nullptr;
        };
        const auto* row = find(items);
        if (row == nullptr)
            return no("no row " + pick);
        if (! row->enabled || ! row->children.empty())
            return no(row->text + (row->right.isNotEmpty() && ! row->enabled ? ": " + row->right : juce::String(" does nothing here")));
        const auto words = sm::pick(synth, *menu, id);
        lastSlow = 0.0;
        if (words.isNotEmpty())
            notice(words, 4000);
        return object({ { "ok", true }, { "words", words } });
    }

    /** A setting's right-click menu: settingMenu::build's (the old panel's knob menu), as
        JUCE's PopupMenu over the web view where the page was clicked. The rows the link does: the idle step (not one
        that opens the sound list), Reset, Enter value… (the page types on its value line: the event link.type), a
        macro's Rename… (typed on its name line, link.type with its action) and Clear, Modulate with › (the routing
        added, then route.made), Remove modulation, Pin to knob ›, Unpin, MIDI learn,
        Remove MIDI mapping, MIDI controller setup… (the page's box, the topic controller), Lock, on Arp and Hold both locks at once, Host › in a host. Their notices
        on the page's hint line (link.notice). The page hears the results through the settings and topics it watches.
        The menu is a window of its own on the desktop, so it may reach past the editor; scaled as the web view
        (withTargetComponent). */
    juce::var LinkBridge::showMenu(const juce::var& a)
    {
        namespace sm = coolsynth::ui::settingMenu;
        const auto id = a["id"].toString();
        auto* p = coolsynth::mcp::parameter(synth, id);
        if (p == nullptr || ! coolsynth::mcp::settingInUse(synth, id))
            return object({ { "ok", false }, { "error", "no setting " + id } });
        auto* place = menuPlace.getComponent();
        if (place == nullptr || ! place->isShowing())
            return object({ { "ok", false }, { "error", "no web view to open a menu over" } });
        auto& model = synth.getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const auto served = servedSettings.find(id);

        sm::Opener opener;
        opener.parameter = p;
        opener.label = served != servedSettings.end() ? served->second.name : pv::settingNameOf(*p);
        const auto where = model.settingWhere(id, dot);
        opener.head = where.isEmpty() ? opener.label : where + dot + opener.label; // as the old panel's rack knob's (D448)
        opener.shownIdle = model.idleOf(id).idle();
        // the layer whose sources move it: its own, else the layer in view, as the old rack's
        opener.modLayer = id.startsWith("pB.") ? 1 : id.startsWith("pA.") ? 0 : synth.getViewState().layerInView();
        const int layer = opener.modLayer;
        opener.macro = sm::macroOf(id);
        const int macro = opener.macro;
        std::weak_ptr<bool> living = alive;
        opener.notice = [this, living](const juce::String& words, int milliseconds) { if (! living.expired()) notice(words, milliseconds); };
        opener.resetIt = [this, id]
        {
            if (auto* q = coolsynth::mcp::parameter(synth, id))
                synth.getInterfaceModel().resetToDefault(*q);
        };
        opener.typeIt = [this, id] { emit("link.type", object({ { "id", id } })); };
        // a macro's Rename…: typed on the page's name line from renameStart's words, Return to macro.rename
        opener.renameIt = [this, id, macro]
        {
            emit("link.type", object({ { "id", id }, { "text", sm::renameStart(synth, macro, synth.getInterfaceModel().knobName(macro + 1)) },
                                       { "action", "macro.rename" }, { "maxLength", sm::macroNameLength } }));
        };
        opener.clearMacro = [this](int knob)
        {
            if (const auto words = sm::clearMacro(synth, knob); words.isNotEmpty())
                notice(words, coolsynth::ui::undoNotice::milliseconds);
        };
        // MIDI learn: the setting waits shown on the page (the learn topic), Escape there stops it (learn.cancel)
        opener.learnIt = [this, living](int place, const juce::String& learnId, const juce::String& label)
        {
            learnToken = sm::midiLearn(synth, place, learnId, label,
                                   [this, living](const juce::String& words, int milliseconds) { if (! living.expired()) notice(words, milliseconds); },
                                   [this, living]
                                   {
                                       if (living.expired())
                                           return false;
                                       learnToken = 0;
                                       return true;
                                   });
        };
        opener.wakeIt = [this](const coolsynth::ui::Idle& idle) { return synth.getInterfaceModel().wake(idle); };
        // MIDI controller setup…: the page's box opens (the topic controller)
        opener.controllerSetup = [this, living] { if (! living.expired()) openController(); };
        opener.fullWords = [this, id, layer](int) { return coolsynth::ui::routes::slotsFullWords(synth.getModRoutings(), layer, id); };
        opener.modulateWith = [this, id, layer](int source)
        {
            // as the old rack's drop (addRoute); then the page opens the setting's routes beside its knob (route.made), as
            // the old panel's knob box did; a source that moves it already (ticked) opens them at its route
            auto r = synth.getModRoutings().routed(layer, source, id);
            if (! r.has_value())
                r = addRoute(layer, source, id);
            if (r.has_value())
                emit("route.made", object({ { "key", coolsynth::ui::routes::keyOf(*r) }, { "id", id } }));
        };
        opener.removeModulations = [this](const std::vector<coolsynth::ui::RoutingRow>& rows)
        {
            (void) coolsynth::ui::routes::removeFrom(synth.getModRoutings(), rows);
        };
        // the host's own rows, in a host: from the editor the web view lies in (the web editor)
        juce::Component::SafePointer<juce::Component> safePlace(place);
        opener.hostMenu = [safePlace](juce::RangedAudioParameter& q)
        {
            juce::PopupMenu menu;
            if (auto* editor = safePlace != nullptr ? safePlace->findParentComponentOfClass<juce::AudioProcessorEditor>() : nullptr)
                if (auto* context = editor->getHostContext())
                    if (const auto found = context->getContextMenuForParameter(&q))
                        menu = found->getEquivalentPopupMenu();
            return menu;
        };
        auto built = sm::build(synth, std::move(opener));
        popupAt(a, *place, coolsynth::ui::menu::popupOf(built.spec), [living, picked = std::move(built.picked)](int chosen)
        {
            if (! living.expired() && picked)
                picked(chosen);
        });
        return object({ { "ok", true } });
    }

    void LinkBridge::popupAt(const juce::var& a, juce::Component& place, juce::PopupMenu menu, std::function<void(int)> picked)
    {
        // the page's point in the web view's own pixels: the page's viewport (its CSS pixels, its zoom included) spans
        // the web view, so a share of the one is that share of the other whatever the screen's or the host's scale
        const double width = a["width"], height = a["height"];
        const double x = a["x"], y = a["y"];
        const auto local = width > 0.0 && height > 0.0
                               ? juce::Point<double>(x / width * place.getWidth(), y / height * place.getHeight())
                               : juce::Point<double>(x, y);
        const auto screen = place.localPointToGlobal(local.toFloat()).roundToInt();
        // the page told while a menu lies over it (link.menu { open }), so no pop-up hint shows behind it (D720): counted,
        // as one opened over another closes the first after it
        const auto told = [this] { emit("link.menu", object({ { "open", menusOpen > 0 } })); };
        ++menusOpen;
        told();
        std::weak_ptr<bool> living = alive;
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&place).withTargetScreenArea(juce::Rectangle<int>().withPosition(screen)),
                           [this, living, told, done = std::move(picked)](int chosen)
                           {
                               if (! living.expired())
                               {
                                   --menusOpen;
                                   told();
                               }
                               done(chosen);
                           });
    }

    // ---- the routes: the Matrix's list (routes::linesOf, RouteLines.h) ---------------------------------------------

    /** The topic routes: the groups with their heads, every routing with what the page shows of it, the source groups
        and the curves' names. A route by its key, its parameters' prefix ("pA.mod3"); its amount the setting
        "<key>.amount", watched as any. */
    juce::var LinkBridge::routeList() const
    {
        namespace routes = coolsynth::ui::routes;
        auto& routings = synth.getModRoutings();
        const auto& state = synth.getValueTreeState();
        const auto lines = routes::linesOf(routings);
        std::array<int, routes::groupTotal> used {}, fixed {};
        for (const auto& l : lines)
            (l.fixed ? fixed : used)[static_cast<std::size_t>(l.group)]++;
        juce::Array<juce::var> groups, list, sourceGroups;
        for (int g = 0; g < routes::groupTotal; ++g)
        {
            const auto n = used[static_cast<std::size_t>(g)];
            groups.add(object({ { "name", routes::groupName(g) }, { "head", routes::headWords(g, n) }, { "used", n },
                                { "free", routes::groupRoom(g) > 0 ? routes::groupRoom(g) - n : 0 },
                                { "shown", routes::groupShown(g, n, routes::layerThere(synth.getInterfaceModel(), g)) }, { "fixed", routes::fixedWords(fixed[static_cast<std::size_t>(g)]) } }));
        }
        // a source's colour by the look's name for it (routes::hueOf), as the old panel's skin named it
        static constexpr const char* hues[] { "macro", "envelope", "lfo", "seqHue", "ink" };
        for (const auto& l : lines)
        {
            const auto& r = l.row;
            const auto hue = routes::hueOf(r.source);
            const int macro = routes::macroOf(r.source);
            const auto colour = hue == routes::Hue::macro ? "macro" + juce::String(macro + 1) : juce::String(hues[static_cast<int>(hue)]);
            list.add(object({ { "key", l.key }, { "group", l.group }, { "layer", r.layer == 1 ? "B" : "A" }, { "fixed", l.fixed },
                              { "kind", r.kind == coolsynth::ui::RoutingRow::Kind::matrix ? "matrix" : r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute ? "effect" : "fixed" },
                              { "source", r.source }, { "sourceName", l.source },
                              { "colour", colour },
                              { "via", r.via }, { "viaName", l.via.isEmpty() ? juce::String("None") : l.via },
                              { "curve", r.curve }, { "curveName", l.curve },
                              { "tag", routes::tagWords(state, l) }, { "target", routes::afterTag(state, l) },
                              // targetId the knob its ring is on, reach the share of that knob's travel an amount of 1 is;
                              // moves what it moves, the same for the two knobs of a pitch; pitch: its amount in st and ct
                              { "targetName", r.targetName }, { "targetId", r.targetId }, { "reach", r.reach }, { "pitch", r.pitch },
                              { "moves", l.fixed ? juce::String() : (r.targetTag.startsWith("F") ? "M" : (r.layer == 1 ? "B" : "A"))
                                                                        + juce::String(r.kind == coolsynth::ui::RoutingRow::Kind::matrix ? "m" : "e") + juce::String(r.destination) },
                              { "amount", routes::amountId(r) }, { "bypassed", r.bypassed }, { "stale", r.stale },
                              { "slotEmpty", r.slotEmpty }, { "idle", routes::idleWords(r) } }));
        }
        for (const auto& g : routes::sourceGroups())
        {
            juce::Array<juce::var> ids;
            for (const int s : g.sources)
                ids.add(s);
            sourceGroups.add(object({ { "name", g.name }, { "sources", ids } }));
        }
        juce::Array<juce::var> curves;
        for (const auto& c : pv::modCurveNames())
            curves.add(c);
        // the head line's words over a row's columns (RouteLines.h columnWords)
        juce::Array<juce::var> columns;
        for (const auto* w : routes::columnWords)
            columns.add(juce::String(w));
        return object({ { "groups", groups }, { "routes", list }, { "sourceGroups", sourceGroups }, { "curves", curves },
                        { "columns", columns }, { "empty", routes::emptyWords() } });
    }

    /** A route found again by its key ("pA.mod3"), as the routings stand now. */
    std::optional<coolsynth::ui::RoutingRow> LinkBridge::routeOf(const juce::String& key) const
    {
        for (const auto& r : synth.getModRoutings().rows())
            if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn && coolsynth::ui::routes::keyOf(r) == key)
                return r;
        return std::nullopt;
    }

    /** A route's Source, Scaled by or Curve menu: routes::menuOf (RouteLines.h), over the web view at the
        page's point: { key, field, x, y, width, height }. */
    juce::var LinkBridge::showRouteMenu(const juce::var& a)
    {
        namespace routes = coolsynth::ui::routes;
        const auto row = routeOf(a["key"].toString());
        const auto word = a["field"].toString();
        auto* place = menuPlace.getComponent();
        if (! row.has_value())
            return object({ { "ok", false }, { "error", "no route " + a["key"].toString() } });
        if (word != "source" && word != "via" && word != "curve")
            return object({ { "ok", false }, { "error", "a route's menus: source, via, curve" } });
        if (place == nullptr || ! place->isShowing())
            return object({ { "ok", false }, { "error", "no web view to open a menu over" } });
        const auto field = word == "source" ? routes::Field::source : word == "via" ? routes::Field::via : routes::Field::curve;
        auto& routings = synth.getModRoutings();
        std::weak_ptr<bool> living = alive;
        popupAt(a, *place, coolsynth::ui::menu::popupOf(routes::menuOf(routings, *row, field)), [this, living, row = *row, field](int chosen)
        {
            if (! living.expired() && chosen > 0)
                routes::choose(synth.getModRoutings(), row, field, chosen - 1); // one undo step
        });
        return object({ { "ok", true } });
    }

    void LinkBridge::notice(const juce::String& words, int milliseconds)
    {
        if (! ready)
            return;
        if (coolsynth::ui::undoNotice::offers(words))
            milliseconds = coolsynth::ui::undoNotice::milliseconds;
        emit("link.notice", object({ { "words", words }, { "ms", milliseconds } }));
    }

    // ---- a file dropped from the system's file manager (the view takes the drop, the page names the card) --------------

    namespace
    {
        // the hint line's words: kept up while a file hovers (each move says them again at most this often, held a
        // little longer), "Copying…" while the worker copies, then what the drop did (the old panel's Board.cpp times)
        constexpr int hoverNoticeMs = 2000, hoverRepeatMs = 1000, copyingNoticeMs = 60000, droppedNoticeMs = 6000;
        juce::String copyingWords() { return juce::String(juce::CharPointer_UTF8("Copying\xe2\x80\xa6")); }
    }

    juce::String LinkBridge::dropOver(const juce::String& card, const juce::StringArray& files)
    {
        namespace s = coolsynth::samples;
        const auto slot = files.isEmpty() ? std::nullopt : slotOfKey(card);
        const auto kind = slot.has_value() ? s::cardOf(synth, *slot) : std::nullopt;
        const bool takes = kind.has_value() && s::own::holdsSound(files);
        const auto lit = takes ? card : juce::String();
        if (lit != dropLit)
        {
            dropLit = lit;
            if (ready)
                emit("link.drop", object({ { "card", lit } }));
        }
        if (files.isEmpty())
        {
            dropSaid.clear();
            return {};
        }
        const auto words = s::own::hoverWords(files, kind, kind.has_value() ? coolsynth::ui::names::placeOf(synth.getValueTreeState(), card) : juce::String());
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (words != dropSaid || now - dropSaidAt >= hoverRepeatMs)
        {
            dropSaid = words;
            dropSaidAt = now;
            notice(words, hoverNoticeMs);
        }
        return words;
    }

    void LinkBridge::dropFiles(const juce::String& card, const juce::StringArray& files, bool here, std::function<void(const juce::String&)> done)
    {
        namespace s = coolsynth::samples;
        (void) dropOver({}, {}); // the drag ends: no card lit
        const auto slot = slotOfKey(card);
        const auto kind = slot.has_value() ? s::cardOf(synth, *slot) : std::nullopt;
        const auto finish = [this, done](const juce::String& words)
        {
            notice(words, droppedNoticeMs);
            ++samplesRead; // your files changed: the Samples tab reads them again
            lastSlow = 0.0;
            if (done)
                done(words);
        };
        if (! kind.has_value() || ! s::own::holdsSound(files))
        {
            const auto words = s::own::hoverWords(files, std::nullopt, {});
            notice(words, droppedNoticeMs);
            if (done)
                done(words);
            return;
        }
        if (here)
        {
            finish(s::own::load(synth, *slot, s::own::take(files, *kind)));
            return;
        }
        // the copy on a worker, so a folder of takes does not hold the screen; then the load on the message thread
        notice(copyingWords(), copyingNoticeMs);
        std::weak_ptr<bool> living = alive;
        juce::Thread::launch([this, living, files, ref = *slot, card = *kind, finish]
        {
            auto taken = s::own::take(files, card);
            juce::MessageManager::callAsync([this, living, ref, taken, finish]
            {
                if (! living.expired())
                    finish(s::own::load(synth, ref, taken));
            });
        });
    }

    juce::var LinkBridge::watch(const juce::var& ids)
    {
        auto* all = new juce::DynamicObject();
        for (const auto& id : stringsOf(ids))
        {
            const auto d = describe(id);
            auto& w = watched[id];
            w.present = ! d["absent"];
            w.norm = w.present ? static_cast<float>(d["norm"]) : -1.0f;
            auto* over = w.present ? coolsynth::mcp::parameter(synth, d["over"]["setting"].toString()) : nullptr;
            w.over = over != nullptr ? over->getValue() : 0.0f;
            w.idle = w.present ? d["idle"].toString() : juce::String();
            w.hint = w.present ? d["hint"].toString() : juce::String();
            w.clickHint = w.present ? d["clickHint"].toString() : juce::String();
            w.described = d;
            all->setProperty(id, d);
        }
        return juce::var(all);
    }

    void LinkBridge::begin(const juce::String& id)
    {
        if (auto* p = coolsynth::mcp::parameter(synth, id); p != nullptr && gestures.insert(id).second)
            synth.getInterfaceModel().beginDrag(*p);
    }

    void LinkBridge::end(const juce::String& id)
    {
        if (auto* p = coolsynth::mcp::parameter(synth, id); p != nullptr && gestures.erase(id) > 0)
            synth.getInterfaceModel().endDrag(*p);
    }

    void LinkBridge::set(const juce::String& id, float normalised)
    {
        // the page's travel, as valueOf gave it (1.0: a spared choice's offered entries over the whole travel)
        if (auto* p = coolsynth::mcp::parameter(synth, id))
            setFraction(id, coolsynth::parameters::fractionOfTravel(*p, juce::jlimit(0.0f, 1.0f, normalised)));
    }

    void LinkBridge::setFraction(const juce::String& id, float normalised)
    {
        auto* p = coolsynth::mcp::parameter(synth, id);
        if (p == nullptr)
            return;
        auto& model = synth.getInterfaceModel();
        normalised = juce::jlimit(0.0f, 1.0f, normalised);
        // the Chord's Learn clicked off with keys clicked down: their chord stored, Learn off in the same undo step
        if (normalised < 0.5f && id == pv::soundChordParameterId("learn") && synth.storeLearnKeys())
            return;
        if (gestures.count(id) > 0)
        {
            model.dragTo(*p, normalised);
            return;
        }
        // a set outside a drag (a wheel, a click, a typed value): a gesture of its own, joined with the one before on the
        // same setting within 300 ms into one undo step, as the old panel's wheel and keys (InterfaceModel::nudge)
        synth.setAsJoinedStep(*p, normalised, coolsynth::ui::InterfaceModel::nudgeJoinMilliseconds);
    }

    juce::var LinkBridge::setText(const juce::String& id, const juce::String& text)
    {
        auto* p = coolsynth::mcp::parameter(synth, id);
        if (p == nullptr)
            return object({ { "id", id }, { "absent", true } });
        // Volume's words over its whole travel, the boost's included (the old panel's Volume, PlayStrip volumeTravel)
        if (coolsynth::ui::InterfaceModel::travelOverOf(id).setting.isNotEmpty())
        {
            if (const auto place = synth.getInterfaceModel().masterPlaceOfText(text))
            {
                moveVolume(*place);
                return valueOf(id, *p, false);
            }
        }
        setFraction(id, p->getValueForText(text));
        return valueOf(id, *p, false);
    }

    void LinkBridge::moveVolume(float place)
    {
        namespace pids = coolsynth::parameters::ids;
        auto* master = coolsynth::mcp::parameter(synth, pids::volumeMaster);
        auto* boost = coolsynth::mcp::parameter(synth, pids::masterBoost);
        if (master == nullptr || boost == nullptr)
            return;
        auto& model = synth.getInterfaceModel();
        const auto places = model.masterPlacesAt(place);
        const auto move = [&]
        {
            model.dragTo(*master, places.master);
            model.dragTo(*boost, places.boost);
        };
        if (gestures.count(pids::volumeMaster) > 0)
            return move();
        // a move of its own (a wheel's notch, a typed value): both settings' gestures around it, one undo step, joined
        // with the one before within 300 ms as a wheel's notches on any setting (InterfaceModel::nudge)
        synth.runAsJoinedStep(master, coolsynth::ui::InterfaceModel::nudgeJoinMilliseconds, [&]
        {
            model.beginDrag(*master);
            model.beginDrag(*boost);
            move();
            model.endDrag(*boost);
            model.endDrag(*master);
        });
    }

    // ---- the structure: which settings exist and the chain ----------------------------------------------------------
    std::map<juce::String, int> LinkBridge::slotTypes() const
    {
        std::map<juce::String, int> out;
        for (auto* p : synth.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p); withId != nullptr && withId->paramID.endsWith(".type"))
                out[withId->paramID.upToLastOccurrenceOf(".", false, false)] = juce::roundToInt(p->getValue() * 1000.0f);
        return out;
    }

    // ---- topics -------------------------------------------------------------------------------------------------------
    juce::var LinkBridge::chain() const
    {
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        const auto slotOf = [&state](const coolsynth::ui::Slot& slot, const char* group)
        {
            const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
            const auto* on = state.getRawParameterValue(prefix + ".on");
            return object({ { "slot", prefix }, { "code", slot.code }, { "group", group }, { "type", slot.empty ? juce::String() : slot.typeName },
                            { "name", slot.empty ? juce::String() : coolsynth::ui::names::nameOf(state, prefix, false) },
                            { "empty", slot.empty }, { "on", on == nullptr || on->load() >= 0.5f } });
        };
        // the chips as the chain has them (Chain.h chain::pictureOf and its chip rules): a row a layer, then the
        // master effects; a slot switched off left out
        namespace Strip = coolsynth::ui::chain;
        const auto picture = Strip::pictureOf(synth, model);
        // quiet, as the old panel's silent chip (v0.35.1 PlayStrip::followBars, LevelBar): its stage in the newest record
        // under levels::silentDb for levels::silentSeconds while its notes play (a layer's: that layer has a voice; a
        // master effect's: either layer); G1 to P3 on the voice scale, the rest on the bus's
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const auto quietOf = [this, now](int row, const Strip::Block& b, const juce::String& card)
        {
            namespace levels = coolsynth::ui::levels;
            float peak = 0.0f;
            bool playing = false;
            if (b.wave >= 0)
            {
                const auto wave = static_cast<std::size_t>(b.wave);
                if (row < 2)
                {
                    const auto r = static_cast<std::size_t>(row);
                    peak = wave < frame.meters.layerStage[r].size() ? frame.meters.layerStage[r][wave] : 0.0f;
                    playing = frame.layers[r].voices > 0;
                }
                else
                {
                    peak = wave < frame.meters.masterStage.size() ? frame.meters.masterStage[wave] : 0.0f;
                    playing = frame.layers[0].voices > 0 || frame.layers[1].voices > 0;
                }
            }
            const bool voice = row < 2 && b.wave >= 0 && b.wave < sv3::liveTraceAmp;
            if (! playing || levels::dbOf(peak, voice ? levels::voiceFullScale : levels::busFullScale) >= levels::silentDb)
            {
                quietSince.erase(card);
                return false;
            }
            const double since = quietSince.try_emplace(card, now).first->second;
            return now - since >= levels::silentSeconds - 1.0e-9;
        };
        const auto chipsOf = [&quietOf](const std::vector<Strip::Block>& line, int row)
        {
            static const char* const groups[] { "source", "filter", "effect", "amp" };
            juce::Array<juce::var> out;
            for (std::size_t i = 0; i < line.size(); ++i)
            {
                const auto& b = line[i];
                const auto card = Strip::chipCardOf(row, b);
                out.add(object({ { "card", card }, { "code", b.code }, { "group", groups[juce::jlimit(0, 3, b.colour)] },
                                 { "name", b.colour == 0 && b.numbered.isNotEmpty() ? b.numbered : Strip::chipWordOf(b) },
                                 { "mode", Strip::chipModeOf(b) }, { "join", Strip::joinBefore(line, i) }, { "missing", b.missing },
                                 { "quiet", quietOf(row, b, card) },
                                 { "scope", Strip::scopeCodeOf(row, b) }, { "stage", Strip::stageWordsOf(row, b) } }));
            }
            return out;
        };
        juce::Array<juce::var> layers;
        for (int layer = 0; layer < 2; ++layer)
        {
            juce::Array<juce::var> sources, filters, effects;
            const auto generators = model.slotsOf(0, layer);
            for (std::size_t i = 0; i < generators.size(); ++i)
            {
                const auto& slot = generators[i];
                auto item = slotOf(slot, "source");
                // the mix block before a source whose slot right before holds one (as the old panel's rack had it): its mode
                // setting, Amount, and the modes the source's type uses (combine::modesOf, never Off)
                if (i > 0 && ! slot.empty && ! generators[i - 1].empty)
                {
                    const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
                    if (coolsynth::mcp::parameter(synth, prefix + ".combine") != nullptr)
                    {
                        juce::Array<juce::var> modes;
                        for (const auto& m : coolsynth::ui::combine::modesOf(slot.typeName))
                            modes.add(m);
                        item.getDynamicObject()->setProperty("combine", object({ { "setting", prefix + ".combine" }, { "amount", prefix + ".amount" }, { "modes", modes } }));
                    }
                }
                sources.add(item);
            }
            for (const auto& slot : model.slotsOf(1, layer))
                filters.add(slotOf(slot, "filter"));
            const auto inserts = model.slotsOf(3, layer);
            for (std::size_t i = 0; i < inserts.size() && i < static_cast<std::size_t>(pv::partInsertSlots); ++i)
                effects.add(slotOf(inserts[i], "effect"));
            layers.add(object({ { "letter", layer == 0 ? "A" : "B" }, { "empty", model.layerEmpty(layer) },
                                { "sources", sources }, { "filters", filters }, { "effects", effects },
                                { "chips", chipsOf(picture.layers[static_cast<std::size_t>(layer)], layer) } }));
        }
        juce::Array<juce::var> master;
        const auto all = model.slotsOf(3, 0);
        for (std::size_t i = static_cast<std::size_t>(pv::partInsertSlots); i < all.size(); ++i)
            master.add(slotOf(all[i], "effect"));
        // the main output, what a click on the scope shows (chain::outputCard, its head "Output")
        const auto output = object({ { "card", Strip::outputCard }, { "scope", sv3::liveScopeOutput }, { "stage", "Output" } });
        return object({ { "layers", layers }, { "master", master }, { "masterChips", chipsOf(picture.effects, 2) }, { "output", output } });
    }

    juce::var LinkBridge::meters() const
    {
        const auto& m = frame.meters;
        // the faders' meters' rules (Levels.h levels): the scale, the fall, the peak's hold, and the
        // clip's hold and words on the meter it lights (Volume's, "out")
        namespace levels = coolsynth::ui::levels;
        const auto rules = object({ { "low", levels::meterLowDb }, { "high", levels::meterHighDb }, { "fallDbPerSecond", levels::fallDbPerSecond },
                                           { "peakHoldSeconds", levels::peakHoldSeconds }, { "clipHoldSeconds", levels::lampHoldSeconds },
                                           { "clipWords", levels::clipWords }, { "limitWords", levels::limitWords },
                                           { "limitHint", levels::limitHint }, { "limitFromDb", levels::limitShownFromDb }, { "clipMeter", "out" } });
        // a level under the scale's low end is drawn as none: sent as none, so a tail that rings on under it sends nothing
        const float least = juce::Decibels::decibelsToGain(levels::meterLowDb);
        const auto shown = [least](float l, float r) { return pair(l < least ? 0.0f : l, r < least ? 0.0f : r); };
        return object({ { "a", shown(m.layerFader[0][0], m.layerFader[0][1]) }, { "b", shown(m.layerFader[1][0], m.layerFader[1][1]) },
                        { "fx", shown(m.effects[0], m.effects[1]) }, { "out", shown(frame.outputPeakLeft, frame.outputPeakRight) },
                        { "clip", frame.outputClipped != 0 },
                        // the output limiter's reduction in dB (D696), to a tenth: 0 at rest, so silence sends nothing
                        { "limit", std::round(frame.outputLimitDb * 10.0f) / 10.0f }, { "levels", rules } });
    }

    juce::var LinkBridge::liveDots()
    {
        // the settings looked at: watched, and moved by a route or a built-in connection, or carrying a value in use of
        // their own in the record (the Amp's Level and Pan, an LFO's Rate, a generator's Level, Pan, Amount and pitch)
        if (liveCandidatesAt != stateSerial || liveCandidatesOf != watched.size())
        {
            liveCandidatesAt = stateSerial;
            liveCandidatesOf = watched.size();
            liveCandidates.clear();
            auto& routings = synth.getModRoutings();
            for (const auto& [id, w] : watched)
            {
                if (! w.present)
                    continue;
                const auto field = id.fromLastOccurrenceOf(".", false, false);
                const bool own = id.endsWith(".mix.level") || id.endsWith(".mix.pan") || id.endsWith(".rate")
                                 || field == "level" || field == "pan" || field == "amount" || field == "semi"; // Transpose and the Fines only with a route on them
                if (own || ! routings.movers(id).empty())
                    liveCandidates.push_back(id);
            }
        }
        // each to a thousandth of its travel, finer than any knob's pixel, and only where it differs from the value set:
        // a dot that stands still sends nothing again, and in silence there are none
        constexpr float steps = 1000.0f;
        auto* dots = new juce::DynamicObject();
        for (const auto& id : liveCandidates)
            if (auto* p = coolsynth::mcp::parameter(synth, id))
                if (const auto live = synth.getModRoutings().inUse(*p, frame))
                {
                    const float shown = std::round(juce::jlimit(0.0f, 1.0f, *live) * steps) / steps;
                    if (std::abs(shown - p->getValue()) * steps >= 1.0f)
                        dots->setProperty(id, shown);
                }
        return object({ { "dots", juce::var(dots) } });
    }

    juce::var LinkBridge::scope() const
    {
        // the columns once, as the lens's trace (addLens) with the window's peak: the small scope scales them itself
        const auto& s = frame.scope;
        auto out = object({ { "who", s.who }, { "stage", s.stage }, { "hz", s.hz }, { "note", s.note }, { "words", coolsynth::ui::chain::scopeWords(s) } });
        addLens(*out.getDynamicObject());
        return out;
    }

    /** The stage lens's fields from the live record as the engine has it (LiveTap.h): the scope's 192 columns as the
        trace (the engine's resolution; the page draws them at its own size), the per-stage traces' 128 points for the
        stage before, the layer's Amp Env for the envelope. The stages are the chain topic's chips, made again four times
        a second with the Amp Env's times, not with each record. */
    void LinkBridge::addLens(juce::DynamicObject& into) const
    {
        const auto& s = frame.scope;
        auto& view = synth.getViewState();
        // the layer whose chain the lens lists: the one the stage shown lies in, else the one scope.show named, else the
        // layer in view
        const int layer = s.stage >= 0 && s.stage < sv3::liveScopeMaster ? s.stage / 16
                          : scopeLayer >= 0 ? scopeLayer : (view.lastLayerTab == 1 ? 1 : 0);
        if (lensStages.madeAt != stateSerial || lensStages.stages[0].isVoid())
        {
            lensStages.madeAt = stateSerial;
            const auto c = chain();
            for (int l = 0; l < 2; ++l)
            {
                juce::Array<juce::var> list;
                const auto add = [&list](const juce::var& chips)
                {
                    if (const auto* a = chips.getArray())
                        for (const auto& x : *a)
                        {
                            const auto mode = x["mode"].toString();
                            list.add(object({ { "card", x["card"] }, { "code", x["scope"] },
                                              { "name", x["name"].toString() + (mode.isNotEmpty() ? juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + mode : juce::String()) },
                                              { "kind", x["group"] } }));
                        }
                };
                add(c["layers"][l]["chips"]);
                add(c["masterChips"]);
                list.add(object({ { "card", c["output"]["card"] }, { "code", c["output"]["scope"] }, { "name", "Out" }, { "kind", "out" } }));
                lensStages.stages[static_cast<std::size_t>(l)] = list;
                // the Amp Env's times and sustain, as its card's picture reads them (cardScreen::envelopeOf)
                namespace cs = coolsynth::ui::cardScreen;
                const auto e = cs::envelopeOf(cs::valuesOf(synth.getValueTreeState(), cs::planOf(coolsynth::ui::envelopeCardView(l, true))));
                // and the key of its large view, which a click on the lens's envelope opens (its card's picture's)
                lensStages.envelope[static_cast<std::size_t>(l)] = object({ { "attack", e.attack }, { "decay", e.decay }, { "sustain", e.sustain }, { "release", e.release },
                                                                            { "opens", editing->opensOf(juce::String(l == 0 ? "pA" : "pB") + ".amp") } });
            }
        }
        const auto& stages = *lensStages.stages[static_cast<std::size_t>(layer)].getArray();

        // the trace: the scope's columns at their true level, 1.0 the full scale (0 dBFS; a voice's stage after the
        // voices' headroom, as the engine records it); minMax are -127..127 of max(peak, 0.001). In hundred-thousandths,
        // not thousandths, so a quiet stage (a -60 dB tail) is not served as silence; the topic's low and high are the
        // same columns over the window's own peak, as the old panel's scope drew them
        // A window whose peak is under -80 dBFS (a reverb's last tail) is served as silence, its trace, the stage before and
        // its peak none, so the topic stops changing once the sound is gone (each record is compared with the last sent)
        const bool quiet = s.peak < 1.0e-4f;
        const float full = quiet ? 0.0f : std::max(s.peak, 0.001f) / 127.0f;
        juce::Array<juce::var> low, high;
        for (int c = 0; c < sv3::liveScopeColumns; ++c)
        {
            low.add(levelOf(s.minMax[static_cast<std::size_t>(2 * c)] * full));
            high.add(levelOf(s.minMax[static_cast<std::size_t>(2 * c + 1)] * full));
        }
        into.setProperty("trace", object({ { "low", low }, { "high", high } }));

        // the stage shown: the chip with the record's stage code, else the layer's Amp, else the output
        int at = -1, amp = -1;
        for (int i = 0; i < stages.size(); ++i)
        {
            if (static_cast<int>(stages[i]["code"]) == s.stage && at < 0)
                at = i;
            if (stages[i]["kind"].toString() == "amp" && amp < 0)
                amp = i;
        }
        if (at < 0)
            at = amp >= 0 ? amp : stages.size() - 1;
        const auto& shown = stages[at];

        // a stage's trace by its scope code (LiveTap.h: a layer's G1 .. I6 at layer x 16 + 0 .. 12, the master's F1 .. F6
        // at 32 + 0 .. 5), in its units; none for the output
        const auto traceOf = [this](int code) -> const sv3::LiveTrace*
        {
            if (code >= 0 && code < sv3::liveScopeMaster && code % 16 < sv3::liveLayerTraces)
                return &frame.layers[static_cast<std::size_t>(code / 16)].traces[static_cast<std::size_t>(code % 16)];
            if (code >= sv3::liveScopeMaster && code < sv3::liveScopeMaster + static_cast<int>(frame.masterTraces.size()))
                return &frame.masterTraces[static_cast<std::size_t>(code - sv3::liveScopeMaster)];
            return nullptr;
        };
        juce::var before;
        if (shown["kind"].toString() != "source" && at > 0)
        {
            // the stage before; after the sources their mix: the engine has no trace of it, so the sources' traces
            // added point by point (each one is synced to the same voice's pitch), named "VA + Noise"
            const auto& prev = stages[at - 1];
            const bool mix = prev["kind"].toString() == "source";
            std::array<float, sv3::liveTracePoints> sum {};
            juce::StringArray names;
            for (int i = 0; i < at; ++i)
            {
                const auto& st = stages[i];
                if (mix ? st["kind"].toString() != "source" : i != at - 1)
                    continue;
                names.add(st["name"].toString());
                if (const auto* t = traceOf(static_cast<int>(st["code"])))
                    for (int p = 0; p < sv3::liveTracePoints; ++p)
                        sum[static_cast<std::size_t>(p)] += t->points[static_cast<std::size_t>(p)] / 127.0f * t->peak;
            }
            juce::Array<juce::var> points;
            for (const float v : sum)
                points.add(levelOf(quiet ? 0.0f : v));
            before = object({ { "card", mix ? juce::var("") : prev["card"] }, { "kind", prev["kind"] }, { "name", names.joinIntoString(" + ") },
                              { "points", points } });
        }
        into.setProperty("before", before);
        into.setProperty("stages", stages);
        into.setProperty("chosen", shown["card"]);
        into.setProperty("locked", scopeLocked);

        // the note: the newest voice's, the last one heard while it rings out; its pitch the scope's sync, else the key's
        const bool sounding = s.who != 0;
        const int note = s.note >= 0 ? s.note : lastNote;
        into.setProperty("sounding", sounding);
        into.setProperty("note", sounding ? note : -1);
        into.setProperty("pitch", thousandths(s.hz > 0.0f ? s.hz : note >= 0 ? static_cast<float>(juce::MidiMessage::getMidiNoteInHertz(note)) : 0.0f));
        into.setProperty("noteName", note >= 0 ? juce::MidiMessage::getMidiNoteName(note, true, true, 4) : juce::String());
        into.setProperty("peak", levelOf(quiet ? 0.0f : s.peak));

        // the layer's Amp Env (envelope 1) now: the engine's stage (Envelope::Stage: idle, delay, attack, hold, decay,
        // sustain, release) in the lens's four, a delay at the attack's start and a hold at the decay's; its level over
        // the note's own peak, as the mark reads it (Pictures.h screens::envelopeMark)
        const auto& live = frame.layers[static_cast<std::size_t>(layer)];
        static const char* const stageWords[] { "idle", "attack", "attack", "decay", "decay", "sustain", "release" };
        const int stage = juce::jlimit(0, 6, static_cast<int>(live.envelopeStage[0]));
        const bool waiting = stage == 1 || stage == 3; // delay and hold: at their next stage's start
        const float peak = live.envelopePeak[0];
        auto env = lensStages.envelope[static_cast<std::size_t>(layer)].getDynamicObject()->clone();
        env->setProperty("stage", stageWords[stage]);
        env->setProperty("progress", thousandths(waiting ? 0.0f : live.envelopeProgress[0]));
        env->setProperty("level", thousandths(juce::jlimit(0.0f, 1.0f, peak > 0.0f ? live.envelopeLevel[0] / peak : live.envelopeLevel[0])));
        into.setProperty("env", juce::var(env.release()));
    }

    juce::var LinkBridge::pinned() const
    {
        // knob 1 first, as the old panel's row: a pin's or a default's setting by its own id (InterfaceModel::knobTarget),
        // a macro by its own (macroN), "" a free knob; a pin whose slot holds another type now moves nothing, so it is
        // free here, as the old panel's empty place
        using Kind = coolsynth::ui::InterfaceModel::KnobKind;
        auto& model = synth.getInterfaceModel();
        juce::Array<juce::var> knobs;
        for (int k = 1; k <= sv3::macroCount; ++k)
        {
            const auto kind = model.knobKind(k);
            juce::RangedAudioParameter* p = kind == Kind::free ? nullptr
                                            : kind == Kind::macro ? coolsynth::mcp::parameter(synth, pv::macroParameterId(k))
                                                                  : model.knobTarget(k);
            const char* word = p == nullptr ? "free" : kind == Kind::pin ? "pin" : kind == Kind::defaultPin ? "default" : "macro";
            knobs.add(object({ { "number", k }, { "kind", word }, { "id", p != nullptr ? p->getParameterID() : juce::String() },
                               { "name", p != nullptr ? model.knobName(k) : juce::String("Free") },
                               { "tag", p != nullptr ? model.knobTag(k) : juce::String() },
                               { "text", p != nullptr ? p->getCurrentValueAsText() : juce::String() } }));
        }
        return object({ { "knobs", knobs } });
    }

    juce::var LinkBridge::keys() const
    {
        juce::Array<juce::var> held;
        auto& k = synth.getKeyboardState();
        const auto& learnt = synth.learnKeysDown(); // the keys clicked down while Learn listens
        for (int n = 0; n < 128; ++n)
            if (k.isNoteOnForChannels(0xffff, n) || learnt.count(n) > 0)
                held.add(n);
        // the note each layer's arp plays now (its step just played), lit as a held key is
        juce::Array<juce::var> arp;
        if (frameAny)
            for (std::size_t l = 0; l < 2; ++l)
                if (const auto& st = frame.arpSteps[l]; frame.arps[l].on != 0 && st.slot >= 0 && st.slot < static_cast<int>(st.notes.size()))
                    if (const int n = st.notes[static_cast<std::size_t>(st.slot)]; n >= 0 && ! arp.contains(n))
                        arp.add(n);
        // the keys' first key and span (keysRules::firstShown), its octave shift; the wheels as the sound
        // heard them (a keyboard's or the page's), with their words (keysRules::wheelWords)
        namespace KR = coolsynth::ui::keysRules;
        auto& model = synth.getInterfaceModel();
        const auto w = synth.wheelsHeard();
        const float bend = w.bend >= 0 ? juce::jlimit(-1.0f, 1.0f, static_cast<float>(w.bend - 8192) / 8191.0f) : 0.0f;
        const float mod = w.mod >= 0 ? static_cast<float>(w.mod) / 127.0f : 0.0f;
        // the computer keys' letters on the keys they play while they are on (the old keys row's), from their lowest
        // note: "" where no key plays that note
        juce::var letters;
        if (typing != nullptr && synth.computerKeysOn())
        {
            juce::Array<juce::var> each;
            for (int n = typing->lowNote(); n <= typing->lowNote() + 17; ++n)
                each.add(typing->letterForNote(n));
            letters = object({ { "low", typing->lowNote() }, { "each", each } });
        }
        // the player's keyboard over the keys (D192, D218): its notes and its words, none without a size
        juce::var keyboard;
        if (const int count = model.keyboardKeys(); count > 0)
        {
            const int low = model.keyboardLowKey(), high = low + model.keyboardKeySpan();
            keyboard = object({ { "low", low }, { "high", high },
                                { "says", "Your keyboard's " + juce::String(count) + " keys: " + juce::MidiMessage::getMidiNoteName(low, true, true, 4)
                                              + " to " + juce::MidiMessage::getMidiNoteName(high, true, true, 4) } });
        }
        return object({ { "held", held }, { "learn", synth.chordLearning() }, { "newest", frameAny ? frame.scope.note : -1 }, { "arp", arp },
                        { "keyboard", keyboard },
                        { "first", KR::firstShown(model) }, { "span", KR::shownSpan }, { "octave", model.octaveShift() },
                        { "maxOctave", coolsynth::ui::InterfaceModel::maxOctaveShift },
                        { "bend", bend }, { "mod", mod },
                        { "bendWords", KR::wheelWords(true, bend, KR::bendRangeInView(synth)) }, { "modWords", KR::wheelWords(false, mod, 2.0f) },
                        { "computer", appKeys() ? object({ { "on", synth.computerKeysOn() }, { "hold", model.holdOn() }, { "arp", model.holdIsArps() },
                                                           { "velocity", typing != nullptr ? juce::var(typing->velocity()) : juce::var() },
                                                           { "letters", letters } })
                                                : juce::var() } });
    }

    juce::var LinkBridge::arp() const
    {
        juce::Array<juce::var> layers;
        for (std::size_t l = 0; l < 2; ++l)
        {
            const auto& a = frame.arps[l];
            const auto& st = frame.arpSteps[l];
            juce::Array<juce::var> notes, stepNotes;
            for (int i = 0; i < juce::jlimit(0, sv3::liveArpNotes, a.noteCount); ++i)
                notes.add(static_cast<int>(a.notes[static_cast<std::size_t>(i)]));
            for (const auto n : st.notes)
                stepNotes.add(static_cast<int>(n));
            layers.add(object({ { "on", a.on != 0 }, { "steps", a.steps }, { "length", a.length }, { "euclidStep", a.euclidStep },
                                { "notes", notes }, { "step", st.slot }, { "stepNotes", stepNotes } }));
        }
        juce::Array<juce::var> own;
        for (int step = 0; step < coolsynth::synth::maxArpSteps; ++step)
        {
            const auto n = synth.arpStepNote(step);
            own.add(object({ { "step", step + 1 }, { "note", n.note }, { "octave", n.octave } }));
        }
        // the two Euclid loops of the layer the arp plays, as the engine built them (LiveArpLoops): each slot's hit and
        // the slot just played, -1 none
        const auto& loops = frame.arpLoops[static_cast<std::size_t>(arpLayer())];
        const auto loop = [](int length, std::uint32_t bits, int now)
        {
            juce::Array<juce::var> hits;
            for (int i = 0; i < length; ++i)
                hits.add(((bits >> i) & 1u) != 0);
            return object({ { "length", length }, { "hits", hits }, { "now", now } });
        };
        return object({ { "layers", layers }, { "stepNotes", own },
                        { "loops", object({ { "on", loops.on != 0 },
                                            { "trigger", loop(loops.triggerLength, loops.triggerHits, loops.on != 0 ? frame.arps[static_cast<std::size_t>(arpLayer())].euclidStep : -1) },
                                            { "note", loop(loops.noteLength, loops.noteHits, loops.noteStep) } }) } });
    }

    int LinkBridge::arpLayer() const
    {
        // B alone when the arp plays B, else A (as the old panel's ArpBox had it)
        auto* p = coolsynth::mcp::parameter(synth, coolsynth::parameters::ids::arpLayers);
        return p != nullptr && juce::roundToInt(p->convertFrom0to1(p->getValue())) == coolsynth::parameters::ids::arpLayerChoice::b ? 1 : 0;
    }

    juce::var LinkBridge::chord() const
    {
        auto* type = coolsynth::mcp::parameter(synth, pv::soundChordParameterId("type"));
        auto* on = coolsynth::mcp::parameter(synth, pv::soundChordParameterId("on"));
        auto* learn = coolsynth::mcp::parameter(synth, pv::soundChordParameterId("learn"));
        const int t = type != nullptr ? juce::roundToInt(type->convertFrom0to1(type->getValue())) : 0;
        // as the old panel's Chord keys drew it: the engine's own chordShape of the type as set, on C
        sv3::ChordSettings settings;
        settings.enabled = true;
        settings.type = t;
        if (sv3::chordType::isCustom(t))
        {
            const int custom = t - sv3::chordType::custom1 + 1;
            auto& notes = settings.custom[static_cast<std::size_t>(custom - 1)];
            for (int i = 0; i < 5 && i < static_cast<int>(notes.size()); ++i)
                if (auto* p = coolsynth::mcp::parameter(synth, pv::soundChordParameterId(pv::customChordNoteField(custom, i + 1))))
                    notes[static_cast<std::size_t>(i)] = juce::roundToInt(p->convertFrom0to1(p->getValue()));
        }
        const auto shape = sv3::chordShape(settings);
        juce::Array<juce::var> semitones;
        for (int i = 0; i < shape.count; ++i)
            semitones.add(shape.semitones[static_cast<std::size_t>(i)]);
        return object({ { "on", on != nullptr && on->getValue() >= 0.5f }, { "type", t },
                        { "typeText", type != nullptr ? type->getCurrentValueAsText() : juce::String() },
                        { "custom", sv3::chordType::isCustom(t) }, { "learning", learn != nullptr && learn->getValue() >= 0.5f },
                        { "semitones", semitones } });
    }

    /** The arp's pattern as the Arp's large view and the Arp window draw it (ArpPattern.h arppattern): the page of 16 slots
        holding the step playing (else the first), over the notes the arp walks now (none: the screen's example, C E G). */
    juce::var LinkBridge::arpPattern() const
    {
        namespace ap = coolsynth::ui::arppattern;
        namespace ids = coolsynth::parameters::ids;
        const auto settings = ap::fromParameters(synth.getValueTreeState());
        const auto& live = frame.arps[static_cast<std::size_t>(arpLayer())];
        std::vector<int> notes;
        for (int i = 0; i < juce::jlimit(0, sv3::liveArpNotes, static_cast<int>(live.noteCount)); ++i)
            notes.push_back(live.notes[static_cast<std::size_t>(i)]);
        auto* enabled = coolsynth::mcp::parameter(synth, ids::arpEnabled);
        const bool on = enabled != nullptr && enabled->getValue() >= 0.5f;
        auto made = ap::make(settings, notes);
        if (on && settings.euclidean && ! made.example)
            if (const int want = ap::alignedFirstPick(settings, made, live.steps, live.euclidStep); want != made.firstPick)
                made = ap::make(settings, notes, want);
        const int playing = on ? ap::playingSlot(settings, made, live.steps, live.euclidStep) : -1;
        const int page = playing >= 0 ? playing / ap::slotsPerPage : 0;
        juce::Array<juce::var> steps;
        for (int i = page * ap::slotsPerPage; i < std::min(static_cast<int>(made.steps.size()), (page + 1) * ap::slotsPerPage); ++i)
        {
            const auto& s = made.steps[static_cast<std::size_t>(i)];
            juce::Array<juce::var> played;
            for (const int n : s.notes)
                played.add(n);
            steps.add(object({ { "rest", s.rest }, { "range", s.range }, { "notes", played }, { "low", s.low }, { "high", s.high } }));
        }
        auto* pattern = coolsynth::mcp::parameter(synth, ids::arpPattern);
        return object({ { "steps", steps }, { "low", made.low }, { "high", made.high }, { "example", made.example },
                        { "playing", playing >= 0 ? playing - page * ap::slotsPerPage : -1 }, { "page", page }, { "pages", ap::pages(made) },
                        { "pattern", pattern != nullptr ? pattern->getCurrentValueAsText() : juce::String() } });
    }

    void LinkBridge::addTopics()
    {
        using Rate = Topic::Rate;
        topics["sound"] = { Rate::slow, [this]
        {
            const int program = synth.getCurrentProgram();
            return object({ { "name", synth.nameInWork() }, { "edited", synth.dirtyInWork() }, { "kind", synth.soundKind() },
                            { "program", program }, { "room", SynthAudioProcessor::roomOf(program) },
                            { "canUndo", synth.canUndo() }, { "canRedo", synth.canRedo() } });
        } };
        topics["load"] = { Rate::slow, [this]
        {
            // the title bar's reading: the voices and the audio thread's share of the last second (D172)
            return object({ { "voices", synth.voicesPlaying() }, { "voiceLimit", synth.voiceLimit() },
                            { "cpu", juce::roundToInt(synth.cpuLoad().percent[0]) } });
        } };
        topics["arpPattern"] = { Rate::tick, [this] { return arpPattern(); } };
        topics["chain"] = { Rate::slow, [this] { return chain(); } };
        topics["modulators"] = { Rate::slow, [this] { return modulators(); } };
        topics["routes"] = { Rate::slow, [this] { return routeList(); } };
        topics["layerLane"] = { Rate::slow, [this] { return layerLane(); } };
        topics["arpLane"] = { Rate::slow, [this] { return playLane(coolsynth::ui::mainKnobs::PlayCard::arp); } };
        topics["chordLane"] = { Rate::slow, [this] { return playLane(coolsynth::ui::mainKnobs::PlayCard::chord); } };
        // drawn from the settings as set; a drag's tick sends the pictures it changed alone
        topics["pictures"] = { Rate::settings, [this] { return pictures(); }, true };
        // the eight knobs (pinned()): a pin, a macro, a name or a value's words changed shows within a quarter second
        topics["pinned"] = { Rate::slow, [this] { return pinned(); } };
        // each new live record, only what changed (patched): in silence one silent record, then nothing
        topics["meters"] = { Rate::frame, [this] { return meters(); }, true };
        topics["scope"] = { Rate::frame, [this] { return scope(); }, true };
        // the knobs' live dots, as the meters: each new record, only the dots that moved; none in silence
        topics["live"] = { Rate::frame, [this] { return liveDots(); }, true };
        topics["keys"] = { Rate::tick, [this] { return keys(); } };
        topics["arp"] = { Rate::tick, [this] { return arp(); } };
        topics["chord"] = { Rate::slow, [this] { return chord(); } };
        topics["tempo"] = { Rate::slow, [this]
        {
            // settable: the app's own tempo, which the page may change (tempoSettable); in a host the host's,
            // read only. The drag, the wheel and the reset (controlRules::tempo), as the old panel's tempo did
            namespace TW = coolsynth::ui::controlRules::tempo;
            namespace Knob = coolsynth::ui::controlRules;
            return object({ { "bpm", synth.tempoBpm() }, { "app", synth.appTempo() }, { "clock", synth.followedClockTempo() },
                            { "settable", tempoSettable() }, { "low", TW::lowest }, { "high", TW::highest }, { "reset", TW::reset },
                            { "dragPixels", Knob::dragPixels }, { "fineDragPixels", Knob::fineDragPixels },
                            { "wheelStep", TW::wheelStep }, { "fineWheelStep", TW::fineWheelStep } });
        } };
        // how a knob moves (ControlRules.h controlRules): the pixels of its whole travel, Shift's finer ones, a wheel's notch;
        // link.js gives them to the kit's drag and wheel of every value control
        topics["knobs"] = { Rate::slow, []
        {
            namespace Knob = coolsynth::ui::controlRules;
            return object({ { "dragPixels", Knob::dragPixels }, { "fineDragPixels", Knob::fineDragPixels }, { "wheelStep", Knob::wheelStep } });
        } };
        // the setting a MIDI learn waits for (InterfaceModel::learnTargetId), "" none; tag the
        // word its value line shows meanwhile, as the old panel's knob did (its Learn tag, WP27 pick 3 A)
        topics["learn"] = { Rate::tick, [this]
        {
            return object({ { "id", synth.getInterfaceModel().learnTargetId() }, { "tag", "Learn" } });
        } };
        topics["view"] = { Rate::slow, [this]
        {
            const auto& v = synth.getViewState();
            return object({ { "play", v.playOpen }, { "editor", v.lidOpen }, { "keys", ! v.keysFolded },
                            { "tab", v.tab == 2 ? "matrix" : v.tab == 1 ? "B" : "A" }, { "layer", v.lastLayerTab == 1 ? "B" : "A" },
                            { "twoLayers", ! synth.getInterfaceModel().layerEmpty(1) }, { "folded", foldedCards(v) }, { "kept", keptCards(v) },
                            { "popupHints", v.popupHints } });
        } };
    }

    juce::var LinkBridge::subscribe(const juce::var& names)
    {
        auto* all = new juce::DynamicObject();
        for (const auto& name : stringsOf(names))
        {
            const auto t = topics.find(name);
            if (t == topics.end())
            {
                all->setProperty(name, object({ { "absent", true } }));
                continue;
            }
            const auto data = t->second.read();
            // a copy of its own: a topic may serve a var it keeps (the browser's rows), which a later read must not
            // change under the comparison
            subscribed[name] = data.clone();
            if (t->second.patched)
                sentEntries[name] = entriesOf(subscribed[name]);
            all->setProperty(name, data);
        }
        return juce::var(all);
    }

    // ---- actions --------------------------------------------------------------------------------------------------------
    bool LinkBridge::isOutsideAddress(const juce::String& address)
    {
        // the project's page, its releases and Microsoft's WebView2 runtime page (ScreenView's start notice names it)
        static const juce::StringArray known { "https://github.com/tomcoolpxl/CoolSynth",
                                               "https://github.com/tomcoolpxl/CoolSynth/releases",
                                               "https://developer.microsoft.com/microsoft-edge/webview2/consumer/" };
        return known.contains(address);
    }

    void LinkBridge::addActions()
    {
        const auto ok = [](juce::var extra = {})
        {
            if (! extra.isObject())
                extra = juce::var(new juce::DynamicObject());
            extra.getDynamicObject()->setProperty("ok", true);
            return extra;
        };
        const auto no = [](const juce::String& why) { return object({ { "ok", false }, { "error", why } }); };
        const auto note = [](const juce::var& a) { return juce::jlimit(0, 127, static_cast<int>(a["note"])); };

        // editing on the pictures (docs/design/screen.md, "Editable pictures"; interface/PictureEdit.h): a drag
        // from its begin to its end one undo step, a double-click's reset one, the wheel's notches close together one
        const auto pictureDone = [this, ok, no](const juce::String& why)
        {
            drawnDue = true;
            ++pictureCache->edits; // every picture drawn again: its handles, its large picture, its columns
            return why.isEmpty() ? ok() : no(why);
        };
        const auto number = [](const juce::var& v) { return v.isVoid() ? std::numeric_limits<float>::quiet_NaN() : static_cast<float>(v); };
        actions["picture.drag"] = [this, pictureDone, number](const juce::var& a)
        {
            return pictureDone(editing->drag(a["key"].toString(), a["handle"].toString(), number(a["x"]), number(a["y"]), static_cast<bool>(a["fine"]),
                                             a["phase"].toString(), static_cast<bool>(a["free"])));
        };
        actions["picture.reset"] = [this, pictureDone](const juce::var& a) { return pictureDone(editing->reset(a["key"].toString(), a["handle"].toString())); };
        actions["picture.wheel"] = [this, pictureDone, number](const juce::var& a)
        {
            return pictureDone(editing->wheel(a["key"].toString(), a["handle"].toString(), number(a["steps"])));
        };
        // 0.39.0: a double-click off the handles (the LFO's point added), a large picture's head button (a starting shape,
        // a toggle, a count to `value`), and the span a zooming picture shows in how many columns (0: closed)
        actions["picture.add"] = [this, pictureDone, number](const juce::var& a)
        {
            return pictureDone(editing->add(a["key"].toString(), number(a["x"]), number(a["y"]), static_cast<bool>(a["free"])));
        };
        actions["picture.press"] = [this, pictureDone](const juce::var& a)
        {
            const auto v = a["value"];
            return pictureDone(editing->press(a["key"].toString(), a["button"].toString(),
                                              v.isVoid() || v.toString().isEmpty() ? std::nullopt : std::optional<int>(static_cast<int>(v))));
        };
        // 0.40.0: a drag off the handles of a picture that selects (a Sample's): begin, move, end at the pointer, or clear
        actions["picture.select"] = [this, pictureDone, number](const juce::var& a)
        {
            return pictureDone(editing->select(a["key"].toString(), number(a["x"]), number(a["y"]), a["phase"].toString()));
        };
        actions["picture.view"] = [this, pictureDone](const juce::var& a)
        {
            const auto d = [&a](const char* name, double otherwise) { return a[name].isVoid() ? otherwise : static_cast<double>(a[name]); };
            return pictureDone(editing->view(a["key"].toString(), d("from", 0.0), d("to", 1.0), static_cast<int>(a["columns"])));
        };
        // an outside address in the system's browser (About's link): only one on the app's own list (isOutsideAddress)
        actions["outside.open"] = [this, ok, no](const juce::var& a)
        {
            const auto address = a["address"].toString();
            if (! isOutsideAddress(address))
                return no("not an address CoolSynth opens: " + address);
            bool opened = false;
            if (openOutside)
                opened = openOutside(address);
            else if (juce::SystemStats::getEnvironmentVariable("COOLSYNTH_TEST_HOST", {}).isEmpty())
                opened = juce::URL(address).launchInDefaultBrowser();
            return ok(object({ { "opened", opened } }));
        };
        actions["sound.previous"] = [this, ok](const juce::var&) { synth.getInterfaceModel().stepSound(-1); return ok(); };
        actions["sound.next"] = [this, ok](const juce::var&) { synth.getInterfaceModel().stepSound(1); return ok(); };
        // the low row's Init and Revert (as the old panel's Play strip had them): one undo step each; Revert only while edited
        actions["sound.init"] = [this, ok](const juce::var&) { synth.loadInit(); return ok(); };
        actions["sound.revert"] = [this, ok](const juce::var&)
        {
            const bool edited = synth.dirtyInWork();
            if (edited)
                synth.getInterfaceModel().revertSound();
            return ok(object({ { "done", edited } }));
        };
        actions["note.on"] = [this, ok, note](const juce::var& a)
        {
            const int v = a.hasProperty("velocity") ? juce::jlimit(1, 127, static_cast<int>(a["velocity"])) : 100;
            synth.getKeyboardState().noteOn(1, note(a), static_cast<float>(v) / 127.0f);
            pageNotes.insert(note(a));
            return ok();
        };
        actions["note.off"] = [this, ok, note](const juce::var& a)
        {
            synth.getKeyboardState().noteOff(1, note(a), 0.5f);
            pageNotes.erase(note(a));
            return ok();
        };
        // a click on a key while the Chord's Learn listens (the keys topic's learn): its note into the chord, held, or out
        actions["chord.learnKey"] = [this, ok, no, note](const juce::var& a)
        {
            const int v = a.hasProperty("velocity") ? juce::jlimit(1, 127, static_cast<int>(a["velocity"])) : 100;
            return synth.toggleLearnKey(note(a), static_cast<float>(v) / 127.0f) ? ok() : no("Learn is not listening");
        };
        // the keys' octave (‹ › and Z, X: InterfaceModel::shiftOctave) and the wheels, sent as the old panel's
        // Pitch and Mod strips sent them (a bend, CC 1), so the keys topic's wheels follow
        actions["keys.octave"] = [this, ok](const juce::var& a)
        {
            synth.getInterfaceModel().shiftOctave(static_cast<int>(a["steps"]));
            return ok();
        };
        actions["wheel.pitch"] = [this, ok](const juce::var& a)
        {
            const float v = juce::jlimit(-1.0f, 1.0f, static_cast<float>(a["value"]));
            (void) synth.pushPanelMidi(juce::MidiMessage::pitchWheel(1, coolsynth::ui::keysRules::bendOf(v)));
            return ok();
        };
        actions["wheel.mod"] = [this, ok](const juce::var& a)
        {
            const float v = juce::jlimit(0.0f, 1.0f, static_cast<float>(a["value"]));
            (void) synth.pushPanelMidi(juce::MidiMessage::controllerEvent(1, 1, juce::roundToInt(v * 127.0f)));
            return ok();
        };
        actions["panic"] = [this, ok](const juce::var&)
        {
            for (const int n : pageNotes)
                synth.getKeyboardState().noteOff(1, n, 0.5f);
            pageNotes.clear();
            synth.releaseLearnKeys();
            synth.requestPanic();
            return ok();
        };
        actions["slot.setType"] = [this, ok, no](const juce::var& a)
        {
            const auto change = coolsynth::mcp::setSlotType(synth, a["slot"].toString(), a["type"].toString());
            return change.ok ? ok(object({ { "changed", change.changed }, { "words", change.words } })) : no(change.words);
        };
        // the Synth view page: a card's description, the card's ×, the view switch
        actions["slot.describe"] = [this](const juce::var& a) { return describeSlot(a["slot"].toString()); };
        // a setting's right-click menu (settingMenu::build), over the web view (showMenu); a click into the page closes it, as
        // the web view's own window takes the click and JUCE's menu does not see it
        actions["menu.show"] = [this](const juce::var& a) { return showMenu(a); };
        actions["menu.close"] = [](const juce::var&)
        {
            juce::PopupMenu::dismissAllActiveMenus();
            return object({ { "ok", true } });
        };
        // the Matrix's routes: a field set as the old panel's Matrix set it ({ key, field: source|via|curve|bypass, value }),
        // a route removed with routes::removeFrom's words on the hint line ({ key }), a route's menu ({ key, field, x, y, ... })
        actions["route.set"] = [this, ok, no](const juce::var& a)
        {
            namespace routes = coolsynth::ui::routes;
            const auto row = routeOf(a["key"].toString());
            const auto field = a["field"].toString();
            if (! row.has_value())
                return no("no route " + a["key"].toString());
            auto& routings = synth.getModRoutings();
            if (field == "bypass")
                routings.setBypass(*row, static_cast<bool>(a["value"]));
            else if (field == "source" || field == "via" || field == "curve")
                routes::choose(routings, *row, field == "source" ? routes::Field::source : field == "via" ? routes::Field::via : routes::Field::curve,
                               static_cast<int>(a["value"]));
            else
                return no("a route's fields: source, via, curve, bypass");
            lastSlow = 0.0; // the topic with the next tick
            return ok();
        };
        actions["route.remove"] = [this, ok, no](const juce::var& a)
        {
            const auto row = routeOf(a["key"].toString());
            if (! row.has_value())
                return no("no route " + a["key"].toString());
            notice(coolsynth::ui::routes::removeFrom(synth.getModRoutings(), { *row }), coolsynth::ui::undoNotice::milliseconds);
            lastSlow = 0.0;
            return ok();
        };
        actions["route.menu"] = [this](const juce::var& a) { return showRouteMenu(a); };
        // a modulator's tile dropped on a knob ({ source, id }): a route from the source to the setting as the old rack's drop
        // made it (addRoute), in the setting's layer, a master effect's in the layer in view; no box opens
        actions["route.add"] = [this, ok, no](const juce::var& a)
        {
            const auto id = a["id"].toString();
            const int source = static_cast<int>(a["source"]);
            // a layer's own setting in its layer; a setting of the sound's (a master effect's) in the layer the page
            // names, the tile's, else the layer in view
            const int layer = id.startsWith("pB.") ? 1 : id.startsWith("pA.") ? 0
                            : a.hasProperty("layer") ? (a["layer"].toString() == "B" ? 1 : 0) : synth.getViewState().layerInView();
            const auto row = addRoute(layer, source, id);
            if (! row.has_value())
                return no("source " + juce::String(source) + " can't modulate " + id);
            return ok(object({ { "key", coolsynth::ui::routes::keyOf(*row) } }));
        };
        // the settings a source can move in a layer ({ layer, source }), for a tile's drag to mark them: those whose
        // ModRoutings::reach is yes, as the old rack lit them; already, those it moves by a route of the player's, each
        // with the route's key; why, the reason of a refusal the player can act on (ModRoutings::refusal)
        actions["route.reach"] = [this, ok](const juce::var& a)
        {
            const int layer = a["layer"].toString() == "B" ? 1 : 0;
            const int source = static_cast<int>(a["source"]);
            auto& routings = synth.getModRoutings();
            juce::Array<juce::var> ids;
            auto* already = new juce::DynamicObject();
            auto* why = new juce::DynamicObject();
            const juce::var held[] { juce::var(already), juce::var(why) };
            if (source > 0)
                for (auto* p : synth.getParameters())
                    if (auto* q = dynamic_cast<juce::RangedAudioParameter*>(p))
                    {
                        const auto id = q->getParameterID();
                        if (routings.reach(layer, source, id) == coolsynth::ui::ModRoutings::Reach::yes)
                            ids.add(id);
                        else if (const auto r = routings.routed(layer, source, id))
                            already->setProperty(id, coolsynth::ui::routes::keyOf(*r));
                        else if (const auto words = routings.refusal(layer, source, id); words.isNotEmpty())
                            why->setProperty(id, words);
                    }
            return ok(object({ { "ids", ids }, { "already", held[0] }, { "why", held[1] } }));
        };
        // "+ Add modulator"'s pick ({ layer, key }): the source's tile shown in the layer until the next load, no route
        // made (ViewState keptTiles); the page chooses it
        actions["modulator.show"] = [this, ok, no](const juce::var& a)
        {
            namespace src = coolsynth::ui::sources;
            const int layer = a["layer"].toString() == "B" ? 1 : 0;
            const auto key = a["key"].toString();
            if (src::find(key) == nullptr)
                return no("no modulator " + key);
            const auto shown = tilesShown(synth, layer); // a load since the last look first lets the kept go
            bool addable = false;
            for (const auto& g : src::addableBesides(shown))
                addable = addable || g.keys.contains(key);
            if (! addable && ! shown.contains(key))
                return no("no modulator " + key);
            synth.getViewState().keptTiles.keys[static_cast<std::size_t>(layer)].insert(key);
            lastSlow = 0.0;
            return ok();
        };
        // a slot's right-click menu (SlotMenu.h slotMenu::of; { slot }: { head, rows }), and a row of it picked ({ slot, key }),
        // its notice on the page's hint line; a card dragged along its lane to place `to` (0 the first) among its kind's
        // slots (clip::move, as the old rack's drop)
        actions["slot.menu"] = [this](const juce::var& a) { return slotMenu(a["slot"].toString(), {}); };
        actions["slot.do"] = [this, no](const juce::var& a)
        {
            const auto key = a["key"].toString();
            return key.isEmpty() ? no("no row") : slotMenu(a["slot"].toString(), key);
        };
        actions["slot.move"] = [this, ok, no](const juce::var& a)
        {
            const auto spot = coolsynth::ui::clip::Spot::ofPrefix(a["slot"].toString());
            if (! spot.has_value() || ! spot->slot())
                return no("No slot " + a["slot"].toString());
            juce::String said;
            const bool moved = coolsynth::ui::clip::move(synth, *spot, static_cast<int>(a["to"]) + 1, said);
            lastSlow = 0.0;
            notice(said, 4000);
            return ok(object({ { "moved", moved }, { "words", said } }));
        };
        // the menu's MIDI learn stopped (the page's Escape), as the old panel's Escape: only the page's own learn
        actions["learn.cancel"] = [this, ok](const juce::var&)
        {
            const bool listening = learnToken != 0 && coolsynth::midi::ControllerSetup::instance().learningWith(learnToken);
            if (listening)
            {
                coolsynth::ui::settingMenu::stopLearning(synth, learnToken);
                notice({}, 1);
            }
            learnToken = 0;
            return ok(object({ { "stopped", listening } }));
        };
        // a macro's Rename… typed on the page (link.type's action): { id, text }, settingMenu::renameMacro, its notice
        actions["macro.rename"] = [this, ok, no](const juce::var& a)
        {
            namespace sm = coolsynth::ui::settingMenu;
            const int macro = sm::macroOf(a["id"].toString());
            if (macro < 0)
                return no("no macro " + a["id"].toString());
            notice(sm::renameMacro(synth, macro, a["text"].toString().trim().substring(0, sm::macroNameLength)), 4000);
            return ok();
        };
        actions["slot.clear"] = [this, ok, no](const juce::var& a)
        {
            // as the card's × (clip::clear): Clear, the slot's settings and the routings ending in it, one undo step
            const auto spot = coolsynth::ui::clip::Spot::ofPrefix(a["slot"].toString());
            if (! spot.has_value() || ! spot->slot())
                return no("No slot " + a["slot"].toString());
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(coolsynth::mcp::parameter(synth, spot->prefix() + ".type"));
            if (type == nullptr || type->getIndex() == 0)
                return ok(object({ { "cleared", false } }));
            const auto also = coolsynth::ui::clip::clear(synth, *spot);
            return ok(object({ { "cleared", true }, { "words", also } }));
        };
        actions["view.set"] = [this, ok, no](const juce::var& a)
        {
            // a card folded or opened by the player ({ card: its slot, folded }): its size in the view state as the old rack's
            // Fold and a click on a folded card kept it, per computer (2 folded; opened, its lane's rule again); it comes
            // alone
            namespace steps = coolsynth::ui::viewSteps;
            if (a.hasProperty("card"))
            {
                const auto key = cardKeyOf(a["card"].toString());
                if (key.isEmpty())
                    return no("No slot " + a["card"].toString());
                (void) steps::foldCard(synth, key, static_cast<bool>(a["folded"]));
                lastSlow = 0.0;
                return ok();
            }
            // the bar's Keys (only where the view differs; true shows them), Play and Synth, the Matrix (the tab 2, which
            // opens the editor too) and the picked layer while the Synth view shows: the view's steps. The pinned row is
            // always shown (1.0.0-rc.2's feedback): an older page's controls is ignored
            if (a.hasProperty("keys"))
                (void) steps::showKeys(synth, static_cast<bool>(a["keys"]));
            if (a.hasProperty("popupHints"))
                (void) steps::showPopupHints(synth, static_cast<bool>(a["popupHints"]));
            lastSlow = 0.0;
            if (a["view"].toString() == "matrix")
            {
                (void) steps::showTab(synth, 2);
                return ok();
            }
            if (a.hasProperty("view"))
                (void) steps::showPair(synth, a["view"].toString() == "synth");
            auto& view = synth.getViewState();
            if (a.hasProperty("layer") && view.lidOpen)
                if (const int layer = a["layer"].toString() == "B" ? 1 : 0; view.tab != layer && (layer == 0 || ! synth.getInterfaceModel().layerEmpty(1)))
                    (void) steps::showTab(synth, layer);
            return ok();
        };
        // the pop-up hint's words for the control under the pointer (interface/HintCard.h): { text, id, name, canType },
        // the hint line's text, its setting (none: a control that is no setting), its name, whether a Ctrl-click types
        actions["hint.card"] = [this, ok](const juce::var& a)
        {
            const auto id = a["id"].toString();
            auto* p = id.isNotEmpty() ? coolsynth::mcp::parameter(synth, id) : nullptr;
            juce::StringArray stops; // a choice's names, the knob's stops of a slot's setting (2 to 12), as the card shows them
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p))
            {
                stops = choice->choices;
                stops.removeRange(coolsynth::parameters::offeredChoices(*choice), stops.size()); // never a spare (1.0)
            }
            else if (p != nullptr && dynamic_cast<juce::AudioParameterInt*>(p) == nullptr)
                if (const int n = choiceSteps(id, *p); n >= 2 && n <= 12)
                    for (int k = 0; k < n; ++k)
                        stops.add(p->getText(static_cast<float>(k) / static_cast<float>(n - 1), 64));
            const auto served = servedSettings.find(id);
            const auto name = served != servedSettings.end() ? served->second.name : a["name"].toString();
            const auto c = coolsynth::ui::hintCardFor(a["text"].toString(), p, stops, name, static_cast<bool>(a["canType"]));
            if (c.empty())
                return ok();
            using Picture = coolsynth::ui::HintCard::Picture;
            juce::var picture;
            if (c.picture == Picture::unison)
            {
                juce::Array<juce::var> rows;
                for (int i = 0; i < c.pictureCount; ++i)
                    rows.add(coolsynth::ui::unisonRow(i, c.pictureCount));
                picture = object({ { "kind", "unison" }, { "rows", rows }, { "value", c.pictureValue }, { "words", c.pictureWords } });
            }
            else if (c.picture == Picture::mode)
            {
                juce::Array<juce::var> modes;
                for (int i = 0; i < c.modes.size(); ++i)
                    modes.add(object({ { "name", c.modes[i] }, { "curve", c.curves[i] } }));
                picture = object({ { "kind", "mode" }, { "modes", modes }, { "value", c.pictureValue } });
            }
            juce::Array<juce::var> notes, mods;
            for (const auto& n : c.notes)
                notes.add(n);
            for (const auto& m : c.modulators)
                mods.add(m);
            return ok(object({ { "title", c.title }, { "place", c.place }, { "value", c.value }, { "range", c.range }, { "notes", notes },
                               { "mods", mods }, { "gestures", c.gestures }, { "picture", picture }, { "says", c.says() } }));
        };
        actions["arp.setNote"] = [this, ok, no](const juce::var& a)
        {
            const int step = static_cast<int>(a["step"]);
            if (step < 1 || step > coolsynth::synth::maxArpSteps)
                return no("step 1 to " + juce::String(coolsynth::synth::maxArpSteps));
            synth.setArpStepNote(step - 1, { a.hasProperty("note") ? static_cast<int>(a["note"]) : -1, static_cast<int>(a["octave"]) });
            return ok();
        };
        // the scope: what it shows, asked of the engine (LiveState::askScope), as the old panel did: a chip's scope code from the
        // chain topic, the output's, or -1 the default (the layer in view's Amp); the layer in view with it; `locked` the
        // page's padlock, served back in the scope topic (the stage lens)
        actions["scope.show"] = [this, ok](const juce::var& a)
        {
            const int code = a.hasProperty("code") ? juce::jlimit(-1, sv3::liveScopeOutput, static_cast<int>(a["code"])) : -1;
            scopeLayer = a["layer"].toString() == "B" ? 1 : 0;
            scopeLocked = static_cast<bool>(a["locked"]);
            synth.getLiveState().askScope(code, scopeLayer);
            return ok();
        };
        actions["undo"] = [this, ok](const juce::var&) { return ok(object({ { "done", synth.undo() } })); };
        actions["redo"] = [this, ok](const juce::var&) { return ok(object({ { "done", synth.redo() } })); };
        actions["tempo.set"] = [this, ok, no](const juce::var& a)
        {
            if (! tempoSettable())
                return no("the tempo is the host's");
            synth.chooseAppTempo(static_cast<double>(a["bpm"]));
            return ok();
        };
        // "+ Layer B" (viewSteps::addLayerB, D647): the Init layer into layer B, one undo step, with its notice and its
        // tab
        actions["layer.add"] = [this, ok](const juce::var&)
        {
            if (! synth.getInterfaceModel().layerEmpty(1))
                return ok(object({ { "added", false } }));
            notice(coolsynth::ui::viewSteps::addLayerB(synth), 5000);
            (void) coolsynth::ui::viewSteps::showTab(synth, 1);
            lastSlow = 0.0;
            return ok(object({ { "added", true } }));
        };
        // the Layers card's Split in Split mode (D665, D673): the split note moves B's Key Low and A's Key High under it
        // together, one undo step, as the old panel's Split knob (mainKnobs::splitPlaces). { phase: "begin" } and
        // { phase: "end" } hold one gesture over both; { norm } (B's Key Low's own 0 to 1) moves them, in a gesture or
        // as a step of its own; { phase: "reset" } its default
        actions["layer.split"] = [this, ok, no](const juce::var& a)
        {
            namespace mk = coolsynth::ui::mainKnobs;
            const juce::String ids[] { mk::splitId(true), mk::splitHighId() };
            auto* bLow = coolsynth::mcp::parameter(synth, ids[0]);
            auto* aHigh = coolsynth::mcp::parameter(synth, ids[1]);
            if (bLow == nullptr || aHigh == nullptr)
                return no("no split");
            auto& model = synth.getInterfaceModel();
            const auto phase = a["phase"].toString();
            const auto begin = [&]
            {
                for (const auto& id : ids)
                    if (gestures.insert(id).second)
                        model.beginDrag(*coolsynth::mcp::parameter(synth, id));
            };
            const auto end = [&]
            {
                for (int i = 1; i >= 0; --i)
                    if (gestures.erase(ids[i]) > 0)
                        model.endDrag(*coolsynth::mcp::parameter(synth, ids[i]));
            };
            if (phase == "begin")
                begin();
            // { phase: "reset" }: a double-click, B's Key Low's default
            if (phase == "reset" || a.hasProperty("norm"))
            {
                const bool own = gestures.count(ids[0]) == 0;
                if (own)
                    begin();
                const auto places = mk::splitPlaces(*bLow, *aHigh, phase == "reset" ? bLow->getDefaultValue() : static_cast<float>(a["norm"]));
                model.dragTo(*bLow, places.bLow);
                model.dragTo(*aHigh, places.aHigh);
                if (own)
                    end();
            }
            if (phase == "end")
                end();
            return ok();
        };
        // Volume's fader over its whole travel (the setting volumeMaster's `over` and `moves`, InterfaceModel::travelOverOf):
        // the Master Volume to 0 dB, then the boost over it, as the old panel's Volume and the MiniLab's fader 4.
        // { phase: "begin" } and { phase: "end" } hold one gesture over both settings, one undo step; { norm } (the
        // place on the whole travel, 0 to 1) moves them, in that gesture or as a step of its own; { phase: "reset" }
        // (a double-click) puts 0 dB back with no boost
        actions["volume.travel"] = [this, ok, no](const juce::var& a)
        {
            namespace pids = coolsynth::parameters::ids;
            const juce::String ids[] { pids::volumeMaster, pids::masterBoost };
            if (coolsynth::mcp::parameter(synth, ids[0]) == nullptr || coolsynth::mcp::parameter(synth, ids[1]) == nullptr)
                return no("no volume");
            auto& model = synth.getInterfaceModel();
            const auto phase = a["phase"].toString();
            if (phase == "begin")
                for (const auto& id : ids)
                    if (gestures.insert(id).second)
                        model.beginDrag(*coolsynth::mcp::parameter(synth, id));
            if (phase == "reset")
                moveVolume(coolsynth::ui::InterfaceModel::masterResetPlace);
            else if (a.hasProperty("norm"))
                moveVolume(static_cast<float>(a["norm"]));
            if (phase == "end")
                for (int i = 1; i >= 0; --i)
                    if (gestures.erase(ids[i]) > 0)
                        model.endDrag(*coolsynth::mcp::parameter(synth, ids[i]));
            return ok();
        };
    }

    // ---- the sound browser (docs/design/screen.md, "The sound browser") ---------------------------------------
    /* The page's browser box and Save box: what they list and do is SoundCatalog's, as the old panel's browser and Save
       sound had it. The topic "browser" (sent while subscribed, slow) has the box's state and its rows, made again only when
       a part of them changed; the actions change it and the next tick sends it. */

    std::vector<int> LinkBridge::browserListed() const
    {
        std::vector<int> ids;
        for (const auto& s : browsing.source(browserFilter.tab))
            if (coolsynth::ui::catalog::passes(s, browserFilter))
                ids.push_back(s.id);
        return ids;
    }

    juce::var LinkBridge::browserRows()
    {
        namespace catalog = coolsynth::ui::catalog;
        // made again only when the list, the marks or the stars may have changed: the stars' file is looked at once
        const auto ratings = coolsynth::presets::Ratings::file();
        const auto& f = browserFilter;
        const auto rowsNow = juce::String(static_cast<int>(f.tab)) + "|" + f.search + "|" + f.room + "|" + f.kind + "|" + f.made + "|"
                             + juce::String(browsing.loadedIn(0)) + "|" + juce::String(browsing.loadedIn(1)) + "|" + juce::String(mineSerial) + "|"
                             + juce::String(ratings.getLastModificationTime().toMilliseconds()) + "|" + juce::String(ratings.getSize());
        if (rowsNow == rowsStamp)
            return rowsMade;
        rowsStamp = rowsNow;
        juce::Array<juce::var> rows;
        for (const int id : browserListed())
        {
            const auto* s = browsing.soundById(id);
            if (s == nullptr)
                continue;
            auto missing = missingSeen.find(id); // read from the disk once while the box is open
            if (missing == missingSeen.end())
                missing = missingSeen.emplace(id, catalog::missingOf(*s)).first;
            juce::Array<juce::var> pills;
            for (const auto& p : s->pills)
                pills.add(p);
            rows.add(object({ { "id", id }, { "name", s->name }, { "room", s->room }, { "kind", s->kind }, { "pills", pills },
                              { "stars", coolsynth::presets::Ratings::stars(s->ratingKey()) }, { "marks", browsing.marksOf(id) },
                              { "missing", missing->second } }));
        }
        rowsMade = rows;
        return rowsMade;
    }

    juce::var LinkBridge::browserState()
    {
        namespace catalog = coolsynth::ui::catalog;
        if (! browserOpen)
            return object({ { "open", false } });
        if (browsing.readMine())
            ++mineSerial;
        const auto& f = browserFilter;
        juce::Array<juce::var> filters;
        for (const auto& list : catalog::filterLists())
        {
            if (list.soundsOnly && f.tab != catalog::Tab::sounds)
                continue;
            juce::Array<juce::var> values;
            for (const auto& v : list.values)
                values.add(v);
            filters.add(object({ { "key", list.key }, { "name", list.name }, { "all", list.all }, { "values", values }, { "chosen", f.chosen(list.key) } }));
        }
        const int target = synth.getInterfaceModel().loadTarget();
        auto state = object({ { "open", true }, { "tab", samplesTab ? "samples" : f.tab == catalog::Tab::mine ? "mine" : "sounds" }, { "search", f.search },
                              { "into", target == 0 ? "A" : target == 1 ? "B" : "whole" }, { "filters", filters }, { "rows", browserRows() },
                              { "empty", f.tab == catalog::Tab::mine && browsing.mine().empty() },
                              { "loaded", browsing.loadedIn(browsing.shownLayer()) }, { "auditioning", browsing.previewing },
                              { "playing", browsing.phrasePlaying() }, { "preview", synth.previewOnPick() } });
        if (browserAsk.isObject())
            state.getDynamicObject()->setProperty("ask", browserAsk);
        // a card's browser whose slot is no longer a Sample or Grain card is the sound's again (the old panel's)
        if (forCard.has_value() && ! coolsynth::samples::cardOf(synth, *forCard).has_value())
        {
            forCard.reset();
            cardBefore.reset();
        }
        auto& into = *state.getDynamicObject();
        // the foot: from a card no Clear and no Load into (its own Undo only), the sound's Clear layer, Undo and the locks
        into.setProperty("card", forCard.has_value() ? juce::var(forCard->code()) : juce::var());
        into.setProperty("clearLayer", forCard.has_value() ? juce::var() : juce::var(coolsynth::ui::sampleTab::clearLayerOf(synth, samplesTab) == 1 ? "B" : "A"));
        const auto undo = undoWords(), locks = lockWords();
        into.setProperty("undo", undo.isNotEmpty() ? juce::var(undo) : juce::var());
        into.setProperty("locks", locks.isNotEmpty() ? juce::var(locks) : juce::var());
        if (samplesTab)
            addSamplesTab(into);
        return state;
    }

    void LinkBridge::becomeCards(coolsynth::samples::SlotRef slot)
    {
        namespace s = coolsynth::samples;
        forCard = slot;
        cardBefore = s::isEmptySlot(synth, slot) ? std::nullopt : s::playing(synth, slot);
    }

    juce::String LinkBridge::undoWords() const
    {
        // from a card: back to the sample its slot played when the browser became the card's, none when it was empty
        // (D442), once the slot plays another (before a pick it would name the sample loaded); else the edit a load
        // replaced, kept for one step (D225)
        if (forCard.has_value())
        {
            const auto now = coolsynth::samples::playing(synth, *forCard);
            const bool moved = cardBefore.has_value() && ! (now.has_value() && now->sameAs(*cardBefore));
            return moved ? "Undo: back to " + cardBefore->title() : juce::String();
        }
        return synth.hasEditRecall() ? "Undo: back to " + synth.editRecallName() + " (edited)" : juce::String();
    }

    juce::String LinkBridge::lockWords() const
    {
        // the locked settings, which a load keeps (WP14): "Locked: Cutoff, Glide"; "Cutoff (Ladder)" while the slot
        // holds another type (WP15 E7)
        juce::StringArray names;
        for (const auto& id : synth.lockedSettings())
            if (const auto name = synth.getInterfaceModel().lockedName(id); name.isNotEmpty())
                names.add(name);
        return names.isEmpty() ? juce::String() : "Locked: " + names.joinIntoString(", ");
    }

    juce::var LinkBridge::showSampleMenu(const juce::var& a, const coolsynth::samples::Choice& choice)
    {
        namespace st = coolsynth::ui::sampleTab;
        auto* place = menuPlace.getComponent();
        if (place == nullptr || ! place->isShowing())
            return object({ { "ok", false }, { "error", "no web view to open a menu over" } });
        const auto listed = st::listedCard(synth, forCard);
        std::weak_ptr<bool> living = alive;
        popupAt(a, *place, coolsynth::ui::menu::popupOf(st::rowMenu(synth, choice, listed)),
                           [this, living, choice, listed](int chosen)
                           {
                               if (living.expired())
                                   return;
                               (void) browsing.endAudition();
                               if (st::doRowPick(synth, choice, listed, chosen))
                                   ++samplesRead; // Recent has it first
                               lastSlow = 0.0;
                           });
        return object({ { "ok", true } });
    }

    /** A row's menu (catalog::rowMenu) as JUCE's PopupMenu where the page was right-clicked, as
        showMenu; Rename… and Delete… come back to the page as the topic's ask. */
    juce::var LinkBridge::showBrowserMenu(const juce::var& a)
    {
        namespace catalog = coolsynth::ui::catalog;
        const int id = a["id"];
        if (const auto* sample = sampleById(id))
            return showSampleMenu(a, *sample);
        const auto* s = browsing.soundById(id);
        auto* place = menuPlace.getComponent();
        if (s == nullptr)
            return object({ { "ok", false }, { "error", "no sound " + juce::String(id) } });
        if (place == nullptr || ! place->isShowing())
            return object({ { "ok", false }, { "error", "no web view to open a menu over" } });
        const auto name = s->name;
        std::weak_ptr<bool> living = alive;
        popupAt(a, *place, coolsynth::ui::menu::popupOf(catalog::rowMenu(synth.getInterfaceModel(), id, name)),
                           [this, living, id, name](int chosen)
                           {
                               if (living.expired())
                                   return;
                               const auto pick = catalog::doRowPick(browsing, synth.getInterfaceModel(), id, chosen);
                               if (pick == catalog::RowPick::rename)
                                   browserAsk = object({ { "what", "rename" }, { "id", id }, { "name", name } });
                               else if (pick == catalog::RowPick::remove)
                                   browserAsk = object({ { "what", "delete" }, { "id", id }, { "name", name }, { "bin", catalog::binName() } });
                               lastSlow = 0.0; // the page hears it with the next tick
                           });
        return object({ { "ok", true } });
    }

    void LinkBridge::addBrowser()
    {
        namespace catalog = coolsynth::ui::catalog;
        using Rate = Topic::Rate;
        const auto ok = [](juce::var extra = {})
        {
            if (! extra.isObject())
                extra = juce::var(new juce::DynamicObject());
            extra.getDynamicObject()->setProperty("ok", true);
            return extra;
        };
        const auto no = [](const juce::String& why) { return object({ { "ok", false }, { "error", why } }); };
        topics["browser"] = { Rate::slow, [this] { return browserState(); } };

        // { id } a Sample or Grain card's sample setting: the browser becomes that card's, on Samples (D442; the old
        // panel's Browser::showForCard); none, from the sound's name
        actions["browser.open"] = [this, ok, no](const juce::var& a)
        {
            if (const auto id = a["id"].toString(); id.isNotEmpty())
            {
                const auto slot = coolsynth::samples::slotOfSampleSetting(synth, id);
                if (! slot.has_value())
                    return no(id + " is no card's sample");
                (void) browsing.endAudition();
                becomeCards(*slot);
                samplesTab = true;
            }
            else
            {
                forCard.reset();
                cardBefore.reset();
            }
            synth.keepSoundForCancel(); // what Cancel puts back: the sound as the browser opened or became the card's
            browserOpen = true;
            browserAsk = juce::var();
            missingSeen.clear(); // an instrument installed meanwhile: read again
            rowsStamp.clear();
            return ok();
        };
        // the foot's Undo (the old panel browser's): an audition of an edited sound ended is that Undo; from a card the
        // slot's sample back as it was (D442); else the edit the last load replaced (D225)
        actions["browser.undo"] = [this, ok, no](const juce::var&)
        {
            if (undoWords().isEmpty())
                return no("nothing to undo here");
            const bool auditionOfEdit = browsing.previewing >= 0 && synth.previewKeeps() && synth.dirtyInWork();
            (void) browsing.endAudition();
            if (auditionOfEdit && ! forCard.has_value())
                return ok();
            if (forCard.has_value())
            {
                const auto target = coolsynth::samples::targetOfCard(synth, *forCard);
                if (target.has_value() && cardBefore.has_value())
                    (void) coolsynth::samples::apply(synth, *target, *cardBefore, false);
                ++samplesRead;
            }
            else
                (void) synth.restoreEditRecall();
            return ok();
        };
        actions["browser.close"] = [this, ok](const juce::var&)
        {
            if (browserOpen)
                browsing.close(); // the audition ended, Load into back to Whole (WP14)
            browserOpen = false;
            browserAsk = juce::var();
            forCard.reset();
            cardBefore.reset();
            return ok();
        };
        // the foot's Cancel (0.41.0): the audition ended, the sound as the browser opened or became the card's back as
        // one undo step (none when nothing changed), the box closed; Done is the × (browser.close)
        actions["browser.cancel"] = [this, ok](const juce::var& a)
        {
            if (browserOpen)
            {
                (void) browsing.endAudition();
                (void) synth.putBackKeptSound();
            }
            (void) act("browser.close", a);
            return ok();
        };
        // Escape: an audition ends first, else the box closes (as the old panel's browser did)
        actions["browser.escape"] = [this, ok](const juce::var& a)
        {
            if (browsing.endAudition())
                return ok(object({ { "closed", false } }));
            (void) act("browser.close", a);
            return ok(object({ { "closed", true } }));
        };
        // Enter: the auditioned sound kept as a pick, the box closed (D415)
        actions["browser.enter"] = [this, ok](const juce::var& a)
        {
            browsing.enter();
            (void) act("browser.close", a);
            return ok();
        };
        // Preview (D716): a picked sound plays its kind's phrase; { on }, this computer's choice
        actions["browser.preview"] = [this, ok, no](const juce::var& a)
        {
            if (! a["on"].isBool())
                return no("on is true or false");
            synth.choosePreviewOnPick(a["on"]);
            return ok();
        };
        actions["browser.tab"] = [this, ok, no](const juce::var& a)
        {
            const auto tab = a["tab"].toString();
            if (tab != "sounds" && tab != "mine" && tab != "samples")
                return no("no tab " + tab);
            (void) browsing.endAudition();
            samplesTab = tab == "samples";
            if (samplesTab)
                return ok();
            browserFilter.tab = tab == "mine" ? catalog::Tab::mine : catalog::Tab::sounds;
            return ok();
        };
        actions["browser.filter"] = [this, ok, no](const juce::var& a)
        {
            const auto key = a["key"].toString(), value = a["value"].toString();
            if (samplesTab)
            {
                // Source has no All row; Family's All is none chosen (as the old panel browser's columns)
                namespace s = coolsynth::samples;
                if (key == "source" && s::sources.contains(value))
                    sampleSource = value;
                else if (key == "family" && (value.isEmpty() || s::installedFamilies().contains(value)))
                    sampleFamily = value;
                else
                    return no("no filter " + key + " " + value);
                (void) browsing.endAudition();
                return ok();
            }
            const auto& lists = catalog::filterLists();
            const auto list = std::find_if(lists.begin(), lists.end(), [&key](const catalog::FilterList& l) { return l.key == key; });
            if (list == lists.end() || (value.isNotEmpty() && ! list->values.contains(value)))
                return no("no filter " + key + " " + value);
            (void) browsing.endAudition();
            (void) browserFilter.choose(key, value);
            return ok();
        };
        actions["browser.search"] = [this, ok](const juce::var& a)
        {
            const auto text = a["text"].toString().trim();
            if (text != browserFilter.search)
            {
                (void) browsing.endAudition();
                browserFilter.search = text;
            }
            return ok();
        };
        // the arrow keys: the row above or below the loaded one loaded (D389); { step }
        actions["browser.step"] = [this, ok](const juce::var& a)
        {
            if (samplesTab)
                return ok(object({ { "id", -1 } })); // the sounds' only
            const auto ids = browserListed();
            const auto at = std::find(ids.begin(), ids.end(), browsing.loadedIn(browsing.shownLayer()));
            const int now = at == ids.end() ? -1 : static_cast<int>(at - ids.begin());
            const int to = catalog::stepRow(now, static_cast<int>(a["step"]), static_cast<int>(ids.size()));
            if (to >= 0 && to != now)
                (void) browsing.load(ids[static_cast<std::size_t>(to)]);
            return ok(object({ { "id", to >= 0 ? ids[static_cast<std::size_t>(to)] : -1 } }));
        };
        // typing to jump (WP12): { key }, one character; the next row starting with what was typed loaded
        actions["browser.type"] = [this, ok](const juce::var& a)
        {
            const auto key = a["key"].toString();
            if (samplesTab || key.length() != 1 || browserTyping.add(key[0], false).isEmpty())
                return ok(object({ { "id", -1 } }));
            const auto ids = browserListed();
            const auto at = std::find(ids.begin(), ids.end(), browsing.loadedIn(browsing.shownLayer()));
            const int now = at == ids.end() ? -1 : static_cast<int>(at - ids.begin());
            const int to = browserTyping.find(static_cast<int>(ids.size()), now, [this, &ids](int i)
            {
                const auto* s = browsing.soundById(ids[static_cast<std::size_t>(i)]);
                return s != nullptr ? s->name : juce::String();
            });
            if (to >= 0 && to != now)
                (void) browsing.load(ids[static_cast<std::size_t>(to)]);
            return ok(object({ { "id", to >= 0 ? ids[static_cast<std::size_t>(to)] : -1 } }));
        };
        actions["browser.menu"] = [this](const juce::var& a) { return showBrowserMenu(a); };
        // a sample row's right-click menu, drawn by the page (sampleTab::rowMenu; { id }: { head, rows }, a row { key,
        // name, note, dim } or { rule }, its note the slot it fills or why it is dim), and a row of it picked ({ id, key })
        actions["sample.menu"] = [this, ok, no](const juce::var& a)
        {
            namespace st = coolsynth::ui::sampleTab;
            using Item = coolsynth::ui::menu::Item;
            const auto* choice = sampleById(static_cast<int>(a["id"]));
            if (choice == nullptr)
                return no("no sample " + a["id"].toString());
            const auto spec = st::rowMenu(synth, *choice, st::listedCard(synth, forCard));
            juce::Array<juce::var> rows;
            for (const auto& item : spec.columns.front().items)
            {
                if (item.kind == Item::Kind::separator)
                    rows.add(object({ { "rule", true } }));
                else if (item.kind == Item::Kind::row)
                    rows.add(object({ { "key", st::rowKey(item.id) }, { "name", item.text }, { "note", item.right }, { "dim", ! item.enabled } }));
            }
            return ok(object({ { "head", spec.head }, { "rows", rows } }));
        };
        actions["sample.do"] = [this, ok, no](const juce::var& a)
        {
            namespace st = coolsynth::ui::sampleTab;
            using Item = coolsynth::ui::menu::Item;
            const auto* found = sampleById(static_cast<int>(a["id"]));
            if (found == nullptr)
                return no("no sample " + a["id"].toString());
            const auto choice = *found; // a copy: a load reads the rows again
            const auto listed = st::listedCard(synth, forCard);
            const auto key = a["key"].toString();
            const int menuId = st::rowId(key);
            const auto spec = st::rowMenu(synth, choice, listed);
            const Item* row = nullptr;
            for (const auto& item : spec.columns.front().items)
                if (item.kind == Item::Kind::row && menuId != 0 && item.id == menuId)
                    row = &item;
            if (row == nullptr)
                return no("no row " + key);
            if (! row->enabled)
                return no(row->text + (row->right.isNotEmpty() ? ": " + row->right : juce::String()));
            (void) browsing.endAudition();
            const bool done = st::doRowPick(synth, choice, listed, menuId);
            if (done && key != "show")
                ++samplesRead; // Recent has it first
            lastSlow = 0.0;
            return ok(object({ { "done", done } }));
        };
        actions["browser.askCancel"] = [this, ok](const juce::var&)
        {
            browserAsk = juce::var();
            return ok();
        };

        // a click on a row: loaded at once as Load into says; the loaded sound's row does nothing (WP14); { id }
        actions["sound.load"] = [this, ok, no](const juce::var& a)
        {
            const int id = a["id"];
            if (const auto* choice = sampleById(id))
            {
                // a sample's row: into the slot the For words name, one undo step (samples::apply)
                const auto into = coolsynth::ui::sampleTab::target(synth, forCard);
                if (! into.has_value())
                    return no(coolsynth::ui::sampleTab::forTitle(synth, forCard));
                const auto picked = *choice; // the rows are read again on the change
                (void) browsing.endAudition();
                // from the sound's name the browser becomes the card the sample went into, with its own Undo (D442)
                if (! forCard.has_value())
                    becomeCards(into->slot);
                const bool loaded = coolsynth::samples::apply(synth, *into, picked);
                ++samplesRead; // Recent has it first
                return ok(object({ { "loaded", loaded } }));
            }
            if (browsing.soundById(id) == nullptr)
                return no("no sound " + a["id"].toString());
            if (forCard.has_value())
            {
                // a card's browser: the sound into the card's layer, and the browser is the sound's again (D442)
                (void) browsing.endAudition();
                synth.getInterfaceModel().setLoadTarget(forCard->layer);
                forCard.reset();
                cardBefore.reset();
            }
            return ok(object({ { "loaded", browsing.load(id) } }));
        };
        // Load into: { layer } -1 the whole sound, 0 A, 1 B
        actions["sound.loadInto"] = [this, ok](const juce::var& a)
        {
            (void) browsing.endAudition();
            synth.getInterfaceModel().setLoadTarget(juce::jlimit(-1, 1, static_cast<int>(a["layer"])));
            return ok();
        };
        actions["sound.audition"] = [this, ok, no](const juce::var& a)
        {
            if (const int id = a["id"]; sampleById(id) != nullptr)
            {
                // a sample's ▶ (as the old panel browser's): put in for the moment with no undo step, C3 for a
                // second; a second ▶ the slot's own back; on the sample the slot plays, the note alone
                if (id == browsing.previewing)
                    return ok(object({ { "ended", browsing.endAudition() } }));
                const auto into = coolsynth::ui::sampleTab::target(synth, forCard);
                if (! into.has_value())
                    return no(coolsynth::ui::sampleTab::forTitle(synth, forCard));
                const auto picked = *sampleById(id);
                const auto plays = coolsynth::samples::playing(synth, into->slot);
                if (browsing.previewing >= 0 || ! (plays.has_value() && plays->sameAs(picked)))
                {
                    synth.stopPhrase();
                    synth.keepSoundForPreview(); // the sound in work kept once
                    (void) coolsynth::samples::apply(synth, *into, picked, false);
                    browsing.previewing = id;
                }
                synth.playSampleNote();
                return ok();
            }
            const auto* s = browsing.soundById(static_cast<int>(a["id"]));
            if (s == nullptr)
                return no("no sound " + a["id"].toString());
            browsing.audition(*s, browsing.loadedIn(browsing.shownLayer()));
            return ok();
        };
        actions["sound.auditionEnd"] = [this, ok](const juce::var&) { return ok(object({ { "ended", browsing.endAudition() } })); };
        // a click on star { stars } of { id }: those stars, or none on the stars it has
        actions["sound.rate"] = [this, ok, no](const juce::var& a)
        {
            if (const auto* choice = sampleById(static_cast<int>(a["id"])))
                return ok(object({ { "stars", catalog::rate(choice->key(), juce::jlimit(1, coolsynth::presets::Ratings::maxStars, static_cast<int>(a["stars"]))) } }));
            const auto* s = browsing.soundById(static_cast<int>(a["id"]));
            if (s == nullptr)
                return no("no sound " + a["id"].toString());
            return ok(object({ { "stars", catalog::rate(s->ratingKey(), juce::jlimit(1, coolsynth::presets::Ratings::maxStars, static_cast<int>(a["stars"]))) } }));
        };
        // a saved sound's Rename, typed in its row: { id, name, replace }; a taken name asks Replace first
        actions["sound.rename"] = [this, ok, no](const juce::var& a)
        {
            using Result = coolsynth::ui::InterfaceModel::FileResult;
            const int id = a["id"];
            if (! coolsynth::ui::InterfaceModel::soundIsMine(id) || browsing.soundById(id) == nullptr)
                return no("no saved sound " + a["id"].toString());
            const auto result = synth.getInterfaceModel().renameSound(id, a["name"].toString(), static_cast<bool>(a["replace"]));
            if (result == Result::done)
            {
                browserAsk = juce::var();
                browsing.forgetMine();
            }
            return ok(object({ { "done", result == Result::done }, { "taken", result == Result::taken }, { "failed", result == Result::failed } }));
        };
        actions["sound.delete"] = [this, ok, no](const juce::var& a)
        {
            const int id = a["id"];
            if (! coolsynth::ui::InterfaceModel::soundIsMine(id) || browsing.soundById(id) == nullptr)
                return no("no saved sound " + a["id"].toString());
            (void) browsing.endAudition();
            browserAsk = juce::var();
            return ok(object({ { "done", synth.getInterfaceModel().deleteSound(id) } }));
        };
        actions["sound.setKind"] = [this, ok, no](const juce::var& a)
        {
            const int id = a["id"];
            const auto kind = a["kind"].toString();
            if (! coolsynth::ui::InterfaceModel::soundIsMine(id) || (kind.isNotEmpty() && ! coolsynth::presets::soundKinds().contains(kind)))
                return no("no saved sound or kind");
            const bool done = synth.getInterfaceModel().setSoundKind(id, kind);
            browsing.forgetMine();
            return ok(object({ { "done", done } }));
        };
        actions["sound.showInFolder"] = [this, ok](const juce::var& a) { synth.getInterfaceModel().showSoundInFolder(static_cast<int>(a["id"])); return ok(); };
        actions["mySounds.showFolder"] = [ok](const juce::var&) { catalog::showMySoundsFolder(); return ok(); };

        // Save (D417, D427): the box's start, the taken name while typing, the save and its Replace step
        actions["sound.saveStart"] = [this, ok](const juce::var&)
        {
            const auto start = catalog::saveStart(synth);
            juce::Array<juce::var> kinds;
            for (const auto& k : coolsynth::presets::soundKinds())
                kinds.add(k);
            return ok(object({ { "name", start.name }, { "kind", start.kind }, { "kinds", kinds }, { "ownTempo", start.ownTempo },
                               { "tempoApplies", start.tempoApplies }, { "tempoWords", catalog::ownTempoWords(start.tempo) } }));
        };
        actions["sound.nameTaken"] = [ok](const juce::var& a) { return ok(object({ { "taken", catalog::nameTaken(a["name"].toString()) } })); };
        actions["sound.save"] = [this, ok](const juce::var& a)
        {
            using Is = catalog::Saved::Is;
            const auto kind = a["kind"].toString();
            const auto result = catalog::save(synth, a["name"].toString(), coolsynth::presets::soundKinds().contains(kind) ? kind : juce::String(),
                                              static_cast<bool>(a["ownTempo"]), static_cast<bool>(a["replace"]));
            if (result.words.isNotEmpty())
                notice(result.words, 6000);
            if (result.is == Is::saved)
                browsing.forgetMine();
            const char* is = result.is == Is::saved ? "saved" : result.is == Is::replace ? "replace" : result.is == Is::notMoved ? "notMoved"
                             : result.is == Is::failed ? "failed" : "nothing";
            return ok(object({ { "is", is }, { "name", result.name }, { "words", result.words } }));
        };
    }

    // ---- MIDI controller setup (docs/design/screen.md, "MIDI controller setup") ------------------------------
    /* The page's box: its words, rows, the ready setups, the learned controls and the guided setup's flow are
       ControllerSetupCard's, as the old panel's card had them. The topic "controller" (slow) has its whole state; the actions
       change it and the next tick sends it. */

    void LinkBridge::openController()
    {
        guided.stop();
        controllerOpen = true;
        askReset = askLearned = false;
        presetChosen = coolsynth::ui::controllerCard::presetInUse();
        lastSlow = 0.0;
    }

    void LinkBridge::stopRowLearn()
    {
        if (rowLearnToken != 0 && coolsynth::midi::ControllerSetup::instance().learningWith(rowLearnToken))
            coolsynth::midi::ControllerSetup::instance().stopLearning(rowLearnToken);
        rowLearnToken = 0;
        rowLearnId = {};
        rowLearnHeard = {};
        lastSlow = 0.0;
    }

    /** A learned row's Learn (the old panel's LearnedList::learn): the next control moved takes the row, its range and
        its place kept, one undo step; a button heard is refused with a notice; a second click on the row cancels. */
    void LinkBridge::learnRow(const juce::String& id)
    {
        namespace card = coolsynth::ui::controllerCard;
        namespace cm = coolsynth::midi;
        const bool again = rowLearnId == id;
        stopRowLearn();
        if (again)
            return;
        juce::String moves = id;
        for (const auto& l : card::learnedLines(synth.getInterfaceModel()))
            if (l.id == id)
                moves = l.moves;
        std::weak_ptr<bool> living = alive;
        rowLearnId = id;
        rowLearnToken = cm::ControllerSetup::instance().learn(&synth.getControllerInput(), cm::ControllerSetup::Expect::turn,
            [this, living, id, moves](const cm::ControllerSetup::Heard& h)
            {
                if (living.expired() || rowLearnId != id)
                    return;
                rowLearnToken = 0;
                rowLearnId = {};
                rowLearnHeard = {};
                lastSlow = 0.0;
                if (h.button)
                {
                    notice(moves + " needs a knob, not a button. Click Learn to retry.", 6000);
                    return;
                }
                auto changed = cm::ControllerSetup::instance().map();
                changed.link(id, h.control, h.encoding); // its range and its row kept
                card::editMap(synth, "MIDI learn " + moves, std::move(changed));
            },
            [this, living, id](const juce::String& progress)
            {
                if (living.expired() || rowLearnId != id)
                    return;
                rowLearnHeard = card::progressWords(progress).upToFirstOccurrenceOf(". ", false, false);
                lastSlow = 0.0;
            });
    }

    void LinkBridge::closeController()
    {
        stopRowLearn();
        guided.stop();
        controllerOpen = false;
        askReset = askLearned = false;
        lastSlow = 0.0;
    }

    juce::var LinkBridge::controllerState()
    {
        namespace card = coolsynth::ui::controllerCard;
        if (! controllerOpen)
            return object({ { "open", false } });
        const auto& w = card::words();
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        auto& model = synth.getInterfaceModel();
        const auto words = object({ { "title", w.title }, { "guidedTitle", w.guidedTitle }, { "choose", w.choose }, { "load", w.load }, { "start", w.start },
                                    { "on", w.on }, { "off", w.off }, { "resetAll", w.resetAll }, { "remove", w.remove }, { "cancel", w.cancel },
                                    { "back", w.back }, { "skip", w.skip }, { "done", w.done }, { "learnedTitle", w.learnedTitle },
                                    { "learnedNone", w.learnedNone }, { "removeAllLearned", w.removeAllLearned }, { "controllerColumn", w.controllerColumn },
                                    { "movesColumn", w.movesColumn }, { "rangeColumn", w.rangeColumn }, { "learn", w.learn },
                                    { "lowest", w.lowest }, { "highest", w.highest } });
        juce::Array<juce::var> rows, presets, learned;
        for (const auto& r : card::rows(model, presetChosen, askReset))
            rows.add(object({ { "key", r.key }, { "label", r.label }, { "says", r.says }, { "column", r.column } }));
        for (const auto& p : coolsynth::midi::readyProfiles())
            presets.add(p.name);
        const auto lines = card::learnedLines(model);
        for (const auto& l : lines)
            learned.add(object({ { "id", l.id }, { "control", l.control }, { "moves", l.moves }, { "low", card::rangeText(synth, l.id, l.low) },
                                 { "high", card::rangeText(synth, l.id, l.high) }, { "turned", l.high < l.low },
                                 { "lowNorm", l.low }, { "highNorm", l.high } }));
        // a row's Learn listening: its row gone, the learn ends (the old panel's refresh)
        if (rowLearnId.isNotEmpty() && std::none_of(lines.begin(), lines.end(), [this](const card::Learned& l) { return l.id == rowLearnId; }))
            stopRowLearn();
        const int count = static_cast<int>(lines.size());
        auto state = object({ { "open", true }, { "words", words }, { "rows", rows }, { "driver", setup.miniLabDriverOn() }, { "presets", presets },
                              { "chosen", presetChosen }, { "askReset", askReset }, { "learned", learned },
                              { "learnedEmpty", card::learnedEmptyWords(card::Surface::page) },
                              { "askLearned", askLearned && count > 0 ? card::removeAllLearnedWords(count) : juce::String() },
                              { "listening", rowLearnId.isNotEmpty() ? object({ { "id", rowLearnId },
                                                                                { "words", rowLearnHeard.isNotEmpty() ? rowLearnHeard : w.listening } })
                                                                     : juce::var() } });
        if (guided.active())
        {
            const auto t = guided.texts();
            state.getDynamicObject()->setProperty("steps", object({ { "at", guided.at() }, { "count", guided.count() }, { "number", t[0] }, { "place", t[1] },
                                                                     { "how", t[2] }, { "current", t[3] }, { "heard", t[4] },
                                                                     { "waiting", guided.heard().isEmpty() } }));
        }
        return state;
    }

    // ---- Preferences, Audio and MIDI, a layer's menu, Clear layer, the Samples tab, Add files -------------------------
    /* docs/design/screen.md, "Preferences and About" and the three sections after it: what
       Preferences, the title bar's layer menu and the browser's Samples tab show and do, from the synth and
       src/interface (Preferences, LayerMenu, SampleTab, AddFiles, ViewSteps); the app's devices through the
       processor's audioDevices, which only the standalone sets. */

    bool LinkBridge::appKeys() const { return synth.isApp() && ! synth.inDaw(); }

    juce::var LinkBridge::prefsState() const
    {
        namespace P = coolsynth::ui::prefs;
        const bool app = appKeys();
        juce::Array<juce::var> cpu { P::cpuLoadWords(synth), P::cpuCoresWords() };
        juce::Array<juce::var> sizes;
        for (const int size : P::windowSizes)
            sizes.add(size);
        // Window size's "Too large here": the page's measured height against the main screen's free height
        int room = 0;
        if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            room = juce::roundToInt(screen->userBounds.getHeight());
        const int lit = P::windowSizeOf(synth.keptEditorScale());
        juce::Array<juce::var> tooLarge;
        for (const int size : P::windowSizesTooLarge(knownPageHeight(), room))
            tooLarge.add(size);
        return object({ { "app", app }, { "audio", app && synth.soundOutputWords ? juce::var(synth.soundOutputWords()) : juce::var() },
                        { "windowSize", lit > 0 ? juce::var(lit) : juce::var() }, { "windowSizes", sizes },
                        { "windowSizeSays", P::windowSizeWords(knownPageHeight(), room) }, { "windowSizesTooLarge", tooLarge },
                        { "valueArcs", synth.panelValueMarks() }, { "popupHints", synth.getViewState().popupHints },
                        { "controller", P::controllerWords(synth) },
                        { "keyboard", coolsynth::midi::ControllerSetup::instance().keyboardKeys() }, { "keyboardSays", P::keyboardWords(synth) },
                        { "multicore", synth.multiCore() }, { "quality", synth.highQuality() ? "high" : "standard" },
                        { "velocity", synth.velocityCurve() },
                        { "clock", app ? juce::var(synth.midiClockIn()) : juce::var() }, { "clockBpm", synth.followedClockTempo() },
                        { "theme", SynthAudioProcessor::panelThemeNames[static_cast<size_t>(synth.panelTheme())] },
                        { "mcp", synth.chooseMcpServer ? object({ { "on", synth.mcpServerOn && synth.mcpServerOn() }, { "says", P::mcpWords(synth) } })
                                                       : juce::var() },
                        { "says", object({ { "multicore", P::multicoreWords(synth) }, { "quality", P::qualityWords(synth) },
                                           { "velocity", P::curveWords(synth) }, { "clock", P::clockWords(synth) } }) },
                        { "cpu", cpu }, { "version", P::versionWords() } });
    }

    juce::var LinkBridge::audioState() const
    {
        auto* devices = synth.audioDevices ? synth.audioDevices() : nullptr;
        if (devices == nullptr)
            return object({ { "absent", true } });
        const auto setup = devices->getAudioDeviceSetup();
        juce::Array<juce::var> types, outputs, pairs, rates, buffers, inputs;
        for (auto* t : devices->getAvailableDeviceTypes())
            types.add(t->getTypeName());
        if (auto* type = devices->getCurrentDeviceTypeObject())
            for (const auto& name : type->getDeviceNames(false))
                outputs.add(name);
        auto* device = devices->getCurrentAudioDevice();
        if (device != nullptr)
        {
            for (const double r : device->getAvailableSampleRates())
                rates.add(r);
            for (const int b : device->getAvailableBufferSizes())
                buffers.add(b);
        }
        for (const auto& pair : coolsynth::standalone::outputPairs(device))
            pairs.add(object({ { "first", pair.first + 1 }, { "name", pair.name } }));
        for (const auto& d : juce::MidiInput::getAvailableDevices())
            inputs.add(object({ { "id", d.identifier }, { "name", d.name }, { "on", devices->isMidiInputDeviceEnabled(d.identifier) } }));
        return object({ { "type", devices->getCurrentAudioDeviceType() }, { "types", types }, { "output", setup.outputDeviceName }, { "outputs", outputs },
                        { "outputChannels", coolsynth::standalone::outputPairInUse(device) + 1 }, { "outputPairs", pairs },
                        { "rate", device != nullptr ? device->getCurrentSampleRate() : setup.sampleRate }, { "rates", rates },
                        { "buffer", device != nullptr ? device->getCurrentBufferSizeSamples() : setup.bufferSize }, { "buffers", buffers },
                        { "midiInputs", inputs }, { "midiChannel", synth.midiChannel() }, { "says", synth.soundOutputWords ? synth.soundOutputWords() : juce::String() } });
    }

    juce::var LinkBridge::layerMenuOf(const juce::String& letter, const juce::String& pick)
    {
        namespace lm = coolsynth::ui::layerMenu;
        using Item = coolsynth::ui::menu::Item;
        const auto no = [](const juce::String& why) { return object({ { "ok", false }, { "error", why } }); };
        if (letter != "A" && letter != "B")
            return no("no layer " + letter);
        const auto m = lm::of(synth, letter == "B" ? 1 : 0);
        // the slot menu's row shape, flat, each row with the head of its column
        const Item* picked = nullptr;
        juce::Array<juce::var> rows;
        for (const auto& column : m.spec.columns)
        {
            const auto head = column.head.isNotEmpty() ? column.head : m.spec.head;
            for (const auto& item : column.items)
            {
                if (item.kind == Item::Kind::separator)
                    rows.add(object({ { "rule", true }, { "head", head } }));
                else if (item.kind == Item::Kind::row)
                {
                    const auto key = lm::rowKey(m, item.id);
                    if (key == pick)
                        picked = &item;
                    rows.add(object({ { "key", key }, { "name", item.text }, { "dim", ! item.enabled }, { "note", item.right }, { "ticked", item.ticked },
                                      { "more", false }, { "rows", juce::Array<juce::var>() }, { "head", head } }));
                }
            }
        }
        if (pick.isEmpty())
            return object({ { "ok", true }, { "head", m.spec.head }, { "rows", rows } });
        if (picked == nullptr)
            return no("no row " + pick);
        if (! picked->enabled)
            return no(picked->text + (picked->right.isNotEmpty() ? ": " + picked->right : juce::String(" does nothing here")));
        const auto words = lm::pick(synth, m, picked->id);
        lastSlow = 0.0;
        if (words.isNotEmpty())
            notice(words, 4000);
        return object({ { "ok", true }, { "words", words } });
    }

    void LinkBridge::readSampleRows()
    {
        namespace st = coolsynth::ui::sampleTab;
        const auto card = st::listedCard(synth, forCard);
        // read from the disk again only when what they are made from changed (as the old panel browser's relist)
        const auto now = sampleSource + "|" + sampleFamily + "|" + browserFilter.search + "|" + juce::String(static_cast<int>(card)) + "|"
                         + juce::String(samplesRead);
        if (now == samplesStamp)
            return;
        samplesStamp = now;
        sampleRows.clear();
        for (auto& c : st::rowsOf(card, sampleSource))
            if (st::passes(c, sampleFamily, browserFilter.search))
            {
                const int id = sampleIds.of(c.key());
                sampleRows.emplace_back(id, std::move(c));
            }
    }

    const coolsynth::samples::Choice* LinkBridge::sampleById(int id)
    {
        if (! coolsynth::ui::sampleTab::Ids::isSample(id))
            return nullptr;
        readSampleRows(); // a filter changed since the topic was read
        for (const auto& [rowId, choice] : sampleRows)
            if (rowId == id)
                return &choice;
        return nullptr;
    }

    void LinkBridge::addSamplesTab(juce::DynamicObject& into)
    {
        namespace st = coolsynth::ui::sampleTab;
        namespace s = coolsynth::samples;
        readSampleRows();
        const juce::String letter = st::layerOf(synth, forCard) == 1 ? "B" : "A";
        const auto target = st::target(synth, forCard);
        const auto plays = target.has_value() ? s::playing(synth, target->slot) : std::nullopt;
        juce::Array<juce::var> rows;
        int loaded = -1;
        for (const auto& [id, c] : sampleRows)
        {
            const bool here = plays.has_value() && plays->sameAs(c);
            if (here)
                loaded = id;
            rows.add(object({ { "id", id }, { "name", c.name }, { "style", c.styleName }, { "family", c.family },
                              { "stars", coolsynth::presets::Ratings::stars(c.key()) }, { "marks", here ? letter : juce::String() }, { "missing", "" } }));
        }
        // the browser's two columns (the old panel's): Source without an All row, Family with its "All families"
        juce::Array<juce::var> sources, families;
        for (const auto& v : s::sources)
            sources.add(v);
        for (const auto& v : s::installedFamilies())
            families.add(v);
        juce::Array<juce::var> filters { object({ { "key", "source" }, { "name", "Source" }, { "all", juce::var() }, { "values", sources }, { "chosen", sampleSource } }),
                                         object({ { "key", "family" }, { "name", "Family" }, { "all", "All families" }, { "values", families }, { "chosen", sampleFamily } }) };
        into.setProperty("into", letter);
        into.setProperty("filters", filters);
        into.setProperty("rows", rows);
        into.setProperty("empty", rows.isEmpty());
        into.setProperty("loaded", loaded);
        into.setProperty("for", st::forTitle(synth, forCard));
        into.setProperty("forHint", st::clickWords(synth, forCard));
        into.setProperty("addFiles", st::addFilesOffered(sampleSource));
    }

    void LinkBridge::addPrefs()
    {
        using Rate = Topic::Rate;
        const auto ok = [](juce::var extra = {})
        {
            if (! extra.isObject())
                extra = juce::var(new juce::DynamicObject());
            extra.getDynamicObject()->setProperty("ok", true);
            return extra;
        };
        const auto no = [](const juce::String& why) { return object({ { "ok", false }, { "error", why } }); };
        topics["prefs"] = { Rate::slow, [this] { return prefsState(); } };
        topics["audio"] = { Rate::slow, [this] { return audioState(); } };

        // { key, value }: a row of Preferences chosen, as the old panel's Preferences card offered
        actions["prefs.set"] = [this, ok, no](const juce::var& a)
        {
            const auto key = a["key"].toString();
            const auto& v = a["value"];
            const bool number = v.isInt() || v.isInt64() || v.isDouble();
            const int n = number ? static_cast<int>(v) : -1;
            const bool whole = number && static_cast<double>(n) == static_cast<double>(v);
            const auto between = [whole, n](int low, int high) { return whole && n >= low && n <= high; };
            const auto& sizes = coolsynth::midi::ControllerSetup::keyboardSizes;
            if ((key == "clock" || key == "mcp") && ! appKeys())
                return no("the app's only");
            if (key == "keyboard" && whole && std::find(sizes.begin(), sizes.end(), n) != sizes.end())
                coolsynth::midi::ControllerSetup::instance().setKeyboardKeys(n);
            else if (key == "multicore" && v.isBool())
                synth.chooseMultiCore(v);
            else if (key == "quality" && (v.toString() == "standard" || v.toString() == "high"))
                synth.chooseHighQuality(v.toString() == "high");
            else if (key == "velocity" && between(SynthAudioProcessor::softCurve, SynthAudioProcessor::hardCurve))
                synth.chooseVelocityCurve(n);
            else if (key == "clock" && between(SynthAudioProcessor::clockOff, SynthAudioProcessor::clockTempoAndTransport))
                synth.chooseMidiClockIn(n);
            else if (key == "theme" && SynthAudioProcessor::panelThemeNumber(v.toString()) >= 0)
                synth.choosePanelTheme(SynthAudioProcessor::panelThemeNumber(v.toString())); // the saved number: its place in the list
            else if (key == "mcp" && v.isBool() && synth.chooseMcpServer)
                synth.chooseMcpServer(v);
            else if (key == "windowSize" && whole
                     && std::find(coolsynth::ui::prefs::windowSizes.begin(), coolsynth::ui::prefs::windowSizes.end(), n) != coolsynth::ui::prefs::windowSizes.end())
            {
                synth.chooseWindowSize(n);
                fitToWindowSize(menuPlace.getComponent()); // this window at it now, as the old panel's
            }
            else if (key == "valueArcs" && v.isBool())
                synth.choosePanelValueMarks(v);
            else if (key == "popupHints" && v.isBool())
                (void) coolsynth::ui::viewSteps::showPopupHints(synth, v); // the title bar's "?" sets the same value
            else if (! juce::StringArray { "keyboard", "multicore", "quality", "velocity", "clock", "theme", "mcp", "windowSize", "valueArcs", "popupHints" }.contains(key))
                return no("no setting " + key);
            else
                return no(key + " has no value " + v.toString());
            lastSlow = 0.0;
            return ok();
        };
        // Reset sound… after its ask (the page's): the default sound, layer B cleared, layer A in view
        actions["sound.reset"] = [this, ok](const juce::var&)
        {
            (void) browsing.endAudition();
            coolsynth::ui::viewSteps::resetSound(synth);
            lastSlow = 0.0;
            return ok();
        };

        // the app's devices: { type | output | outputChannels | rate | buffer }, each among the topic's lists; written as
        // JUCE's own window does. outputChannels: a pair's first channel, from 1. Another device or type starts on its
        // first pair, so one with fewer outputs is never silent; a rate or a buffer keeps the outputs in use, a pair or not.
        actions["audio.set"] = [this, ok, no](const juce::var& a)
        {
            auto* devices = synth.audioDevices ? synth.audioDevices() : nullptr;
            if (devices == nullptr)
                return no("the host's");
            std::optional<int> pair; // none: the outputs in use
            if (const auto type = a["type"]; ! type.isVoid())
            {
                if (type.toString() != devices->getCurrentAudioDeviceType())
                    pair = 0; // JUCE keeps each type's last setup, its pair too
                bool known = false;
                for (auto* t : devices->getAvailableDeviceTypes())
                    known = known || t->getTypeName() == type.toString();
                if (! known)
                    return no("no device type " + type.toString());
                devices->setCurrentAudioDeviceType(type.toString(), true);
            }
            auto setup = devices->getAudioDeviceSetup();
            auto* device = devices->getCurrentAudioDevice();
            if (const auto channels = a["outputChannels"]; ! channels.isVoid())
            {
                const auto pairs = coolsynth::standalone::outputPairs(device);
                const auto chosen = std::find_if(pairs.begin(), pairs.end(), [&channels](const auto& p) { return channels.equals(p.first + 1); });
                if (chosen == pairs.end())
                    return no("the device has no output pair from " + channels.toString());
                pair = chosen->first;
            }
            if (const auto output = a["output"]; ! output.isVoid())
            {
                auto* type = devices->getCurrentDeviceTypeObject();
                if (type == nullptr || ! type->getDeviceNames(false).contains(output.toString()))
                    return no("no device " + output.toString());
                if (output.toString() != setup.outputDeviceName)
                    pair = 0;
                setup.outputDeviceName = output.toString();
            }
            if (const auto rate = a["rate"]; ! rate.isVoid())
            {
                if (device == nullptr || ! device->getAvailableSampleRates().contains(static_cast<double>(rate)))
                    return no("the device has no rate " + rate.toString());
                setup.sampleRate = rate;
            }
            if (const auto buffer = a["buffer"]; ! buffer.isVoid())
            {
                if (device == nullptr || ! device->getAvailableBufferSizes().contains(static_cast<int>(buffer)))
                    return no("the device has no buffer of " + buffer.toString());
                setup.bufferSize = buffer;
            }
            if (const auto inUse = device != nullptr ? device->getActiveOutputChannels() : juce::BigInteger(); ! pair.has_value() && ! inUse.isZero())
            {
                setup.useDefaultOutputChannels = false; // set outright, as useOutputPair does
                setup.outputChannels = inUse;
            }
            else
                coolsynth::standalone::useOutputPair(setup, pair.value_or(0));
            if (const auto error = devices->setAudioDeviceSetup(setup, true); error.isNotEmpty())
                return no(error);
            if (synth.rememberAudioDevices)
                synth.rememberAudioDevices();
            lastSlow = 0.0;
            return ok();
        };
        // the app's MIDI inputs: { id, on } one of them, or { channel } the channel they play on, 0 Omni, 1 to 16
        actions["audio.midi"] = [this, ok, no](const juce::var& a)
        {
            auto* devices = synth.audioDevices ? synth.audioDevices() : nullptr;
            if (devices == nullptr)
                return no("the host's");
            if (const auto channel = a["channel"]; ! channel.isVoid())
            {
                const int n = static_cast<int>(channel);
                if (! (channel.isInt() || channel.isInt64() || channel.isDouble()) || ! channel.equals(n) || n < 0 || n > 16)
                    return no("no MIDI channel " + channel.toString());
                synth.chooseMidiChannel(n);
                lastSlow = 0.0;
                return ok();
            }
            const auto id = a["id"].toString();
            const auto inputs = juce::MidiInput::getAvailableDevices();
            if (std::none_of(inputs.begin(), inputs.end(), [&id](const juce::MidiDeviceInfo& d) { return d.identifier == id; }))
                return no("no MIDI input " + id);
            devices->setMidiInputDeviceEnabled(id, static_cast<bool>(a["on"]));
            if (synth.rememberAudioDevices)
                synth.rememberAudioDevices();
            lastSlow = 0.0;
            return ok();
        };

        // the computer keys, the app's (KEYS and HOLD, as on the old panel's hint line): { on }
        actions["keys.computer"] = [this, ok, no](const juce::var& a)
        {
            if (! appKeys())
                return no("the computer keys are the app's");
            const bool on = a["on"];
            synth.chooseComputerKeys(on);
            if (! on && typing != nullptr)
                typing->releaseAll(); // their notes let go, as the old panel's chooseComputerKeys did
            return ok();
        };
        actions["keys.hold"] = [this, ok, no](const juce::var& a)
        {
            if (! appKeys() || ! synth.computerKeysOn())
                return no("the computer keys are off");
            auto& model = synth.getInterfaceModel();
            if (static_cast<bool>(a["on"]) != model.holdOn())
                model.toggleHold();
            return ok();
        };

        // a layer's menu and a row of it: { layer } and { layer, key }
        actions["layer.menu"] = [this](const juce::var& a) { return layerMenuOf(a["layer"].toString(), {}); };
        actions["layer.do"] = [this, no](const juce::var& a)
        {
            const auto key = a["key"].toString();
            return key.isEmpty() ? no("no row") : layerMenuOf(a["layer"].toString(), key);
        };
        // Clear layer in the browser's foot: { layer }, one undo step (as the old panel browser's)
        actions["layer.clear"] = [this, ok, no](const juce::var& a)
        {
            const auto letter = a["layer"].toString();
            if (letter != "A" && letter != "B")
                return no("no layer " + letter);
            auto& model = synth.getInterfaceModel();
            const int layer = letter == "B" ? 1 : 0;
            if (model.layerEmpty(layer))
                return no("Layer " + letter + " is empty");
            (void) browsing.endAudition();
            model.clearLayer(layer);
            lastSlow = 0.0;
            return ok();
        };
        // Add files…: the app's own open window; what it added comes back as a notice, the rows read again
        actions["files.add"] = [this, ok](const juce::var&)
        {
            std::weak_ptr<bool> living = alive;
            coolsynth::ui::addFiles::choose([this, living](const juce::StringArray&, const juce::String& said)
            {
                if (living.expired())
                    return;
                ++samplesRead;
                notice(said, 6000);
                lastSlow = 0.0;
            });
            return ok();
        };
    }

    void LinkBridge::addController()
    {
        namespace card = coolsynth::ui::controllerCard;
        const auto ok = [](juce::var extra = {})
        {
            if (! extra.isObject())
                extra = juce::var(new juce::DynamicObject());
            extra.getDynamicObject()->setProperty("ok", true);
            return extra;
        };
        const auto no = [](const juce::String& why) { return object({ { "ok", false }, { "error", why } }); };
        topics["controller"] = { Topic::Rate::slow, [this] { return controllerState(); } };
        // the guided setup's flow tells the page at once, with the next tick
        guided.onStep = guided.onHeard = guided.onEnd = [this] { lastSlow = 0.0; };

        actions["controller.open"] = [this, ok](const juce::var&) { openController(); return ok(); };
        actions["controller.close"] = [this, ok](const juce::var&) { closeController(); return ok(); };
        // Escape: the guided setup back to the box first, else the box closes (as the old panel's card did)
        actions["controller.escape"] = [this, ok](const juce::var&)
        {
            if (guided.active())
            {
                guided.done();
                return ok(object({ { "closed", false } }));
            }
            closeController();
            return ok(object({ { "closed", true } }));
        };
        actions["controller.driver"] = [ok](const juce::var& a)
        {
            coolsynth::midi::ControllerSetup::instance().setMiniLabDriverOn(static_cast<bool>(a["on"]));
            return ok();
        };
        actions["controller.choose"] = [this, ok, no](const juce::var& a)
        {
            const int index = a["index"];
            if (index < -1 || index >= static_cast<int>(coolsynth::midi::readyProfiles().size()))
                return no("no ready setup " + a["index"].toString());
            presetChosen = index;
            return ok();
        };
        actions["controller.load"] = [this, ok](const juce::var&) { return ok(object({ { "loaded", card::loadPreset(presetChosen) } })); };
        // Reset asks first, in the box (D211)
        actions["controller.reset"] = [this, ok](const juce::var&) { askReset = true; return ok(); };
        actions["controller.reset.cancel"] = [this, ok](const juce::var&) { askReset = false; return ok(); };
        actions["controller.reset.remove"] = [this, ok](const juce::var&)
        {
            askReset = false;
            card::removeEverything();
            return ok();
        };
        // the learned controls: a row's ×, Remove all… asking first; each one undo step
        actions["controller.learned.remove"] = [this, ok, no](const juce::var& a)
        {
            const auto id = a["id"].toString();
            for (const auto& l : card::learnedLines(synth.getInterfaceModel()))
                if (l.id == id)
                {
                    if (rowLearnId == id)
                        stopRowLearn();
                    card::removeLearned(synth, id, l.moves);
                    return ok();
                }
            return no("no learned control " + id);
        };
        // a row's Learn, again to cancel (the old panel's row)
        actions["controller.learned.learn"] = [this, ok, no](const juce::var& a)
        {
            const auto id = a["id"].toString();
            const auto lines = card::learnedLines(synth.getInterfaceModel());
            if (std::none_of(lines.begin(), lines.end(), [&id](const card::Learned& l) { return l.id == id; }))
                return no("no learned control " + id);
            if (guided.active())
                return no("the guided setup is listening");
            learnRow(id);
            return ok(object({ { "listening", rowLearnId == id } }));
        };
        // a row's range { id, low, high, preview }: the ends 0 to 1 as the setting writes them; with preview only their
        // words (a drag going on), else written, one undo step (card::setRange). An end typed (lowText or highText, a
        // Ctrl-click's typing) is read in the setting's words in place of its number; the reply has both ends' numbers.
        actions["controller.learned.range"] = [this, ok, no](const juce::var& a)
        {
            const auto id = a["id"].toString();
            auto low = juce::jlimit(0.0f, 1.0f, static_cast<float>(a["low"])), high = juce::jlimit(0.0f, 1.0f, static_cast<float>(a["high"]));
            for (const auto& l : card::learnedLines(synth.getInterfaceModel()))
                if (l.id == id)
                {
                    if (a.hasProperty("lowText"))
                        low = card::rangeValue(synth, id, a["lowText"].toString(), low);
                    if (a.hasProperty("highText"))
                        high = card::rangeValue(synth, id, a["highText"].toString(), high);
                    if (! static_cast<bool>(a["preview"]))
                        (void) card::setRange(synth, id, l.moves, low, high);
                    return ok(object({ { "low", card::rangeText(synth, id, low) }, { "high", card::rangeText(synth, id, high) },
                                       { "lowNorm", low }, { "highNorm", high } }));
                }
            return no("no learned control " + id);
        };
        actions["controller.learned.removeAll"] = [this, ok](const juce::var&)
        {
            askLearned = ! coolsynth::midi::ControllerSetup::instance().map().settings.empty();
            return ok();
        };
        actions["controller.learned.removeAll.cancel"] = [this, ok](const juce::var&) { askLearned = false; return ok(); };
        actions["controller.learned.removeAll.remove"] = [this, ok](const juce::var&)
        {
            askLearned = false;
            stopRowLearn();
            return ok(object({ { "removed", card::removeAllLearned(synth) } }));
        };
        // the guided setup: Start…, Back, Skip, Done and Cancel (the setup put back as it was at Start)
        actions["controller.guided"] = [this, ok](const juce::var&)
        {
            askReset = askLearned = false;
            stopRowLearn();
            guided.start();
            return ok();
        };
        actions["controller.step.back"] = [this, ok](const juce::var&) { if (guided.active()) guided.back(); return ok(); };
        actions["controller.step.skip"] = [this, ok](const juce::var&) { if (guided.active()) guided.skip(); return ok(); };
        actions["controller.step.done"] = [this, ok](const juce::var&) { if (guided.active()) guided.done(); return ok(); };
        actions["controller.step.cancel"] = [this, ok](const juce::var&) { if (guided.active()) guided.cancel(); return ok(); };
    }

    juce::var LinkBridge::act(const juce::String& name, const juce::var& args)
    {
        const auto a = actions.find(name);
        if (a == actions.end())
            return object({ { "ok", false }, { "error", "no action " + name } });
        // the browser's, the sound's and the controller's topics with the next tick; a range's drag in progress changes
        // none, only its own words come back
        const bool preview = name == "controller.learned.range" && static_cast<bool>(args["preview"]);
        if ((name.startsWith("browser.") || name.startsWith("sound.") || name.startsWith("controller.")) && ! preview)
            lastSlow = 0.0;
        ++actionsDone; // what the slow topics read may have changed (stateStamp)
        return a->second(args);
    }

    std::array<double, 11> LinkBridge::stateStamp() const
    {
        // the recordings the screens' worker finished (counted while a card holds it): a card that waited for its
        // instrument or file is drawn at the next slow tick, not the next two-second pass
        const int recordings = recordingReads != nullptr ? coolsynth::ui::screens::readsDone() : 0;
        return { static_cast<double>(synth.parameterEpoch()), static_cast<double>(synth.structureEpoch()),
                 static_cast<double>(synth.getInterfaceModel().revision()), static_cast<double>(synth.undoRevision()),
                 static_cast<double>(synth.soundLoads()), static_cast<double>(coolsynth::midi::ControllerSetup::instance().revision()),
                 static_cast<double>(synth.tempoBpm()), synth.appTempo(), synth.followedClockTempo(), static_cast<double>(actionsDone),
                 static_cast<double>(recordings) };
    }

    void LinkBridge::resume()
    {
        // as if nothing had been sent: every watched value, idle word and hint, every topic whole (a patched one all its
        // entries), and the slow topics read at the next tick
        for (auto& [id, w] : watched)
            w.norm = w.over = -1.0f; // its value, idle words and hints with the next tick
        for (auto& [name, last] : subscribed)
            last = juce::var();
        sentEntries.clear();
        lastSlow = lastFullSlow = 0.0;
        tickOut = false;
        frameNew = frameAny;
    }

    // ---- the tick -------------------------------------------------------------------------------------------------------
    void LinkBridge::tick()
    {
        if (! ready)
            return;
        if (synth.getLiveState().readFor(reader, frame))
        {
            frameNew = frameAny = true;
            if (frame.scope.note >= 0)
                lastNote = frame.scope.note; // the lens names it while it rings out
        }
        // the page's learn taken over by another (another window's): its prompt goes, as the old panel's did
        if (learnToken != 0 && ! coolsynth::midi::ControllerSetup::instance().learningWith(learnToken))
        {
            learnToken = 0;
            notice({}, 1);
        }
        // a learned row's Learn taken over by another learn: its row is a row again
        if (rowLearnToken != 0 && ! coolsynth::midi::ControllerSetup::instance().learningWith(rowLearnToken))
            stopRowLearn();
        guided.tick(); // the guided setup's next step after a heard control's pause, another window's learn waited for
        synth.getInterfaceModel().followArp(); // the keys' Hold sustaining when the arp came on becomes the arp's Hold (0.43.0)
        const auto now = juce::Time::getMillisecondCounterHiRes();
        // a sound loaded from anywhere (the host's program, MCP's load_preset, a project) is drawn whole in the next
        // frame, as an action's is, not at the next quarter second: until then its pinned knobs were the sound's before
        if (const auto loads = synth.loadsMade(); loads != loadsSeen)
        {
            loadsSeen = loads;
            lastSlow = 0.0;
        }
        // a slow tick asked for at once (lastSlow 0: an action, a menu's pick, a load) reads everything
        const bool forced = lastSlow == 0.0, slow = now - lastSlow >= 250.0;
        // what the slow topics, the idle words and the hints are drawn from moved since the last slow tick that read them
        // (or two seconds went by: a file gone missing, a device, what no counter follows)
        bool stateMoved = false;
        if (slow)
        {
            lastSlow = now;
            if (const auto stamp = stateStamp(); forced || stamp != stampSeen || now - lastFullSlow >= 2000.0)
            {
                stampSeen = stamp;
                lastFullSlow = now;
                stateMoved = true;
                ++stateSerial;
            }
            if (auto types = stateMoved ? slotTypes() : typesSeen; types != typesSeen || synth.structureEpoch() != structureSeen)
            {
                // a type changed, a sound loaded, a layer copied or emptied (not a rename: the sound topic has the name):
                // the slots whose type changed, and the watched ids whose description is not what was sent, those alone
                // with their description now (a type's settings, a route's target); the rest stand as they are
                juce::Array<juce::var> slots, absent, present;
                for (const auto& [slot, type] : types)
                    if (const auto was = typesSeen.find(slot); was == typesSeen.end() || was->second != type)
                        slots.add(slot);
                typesSeen = std::move(types);
                structureSeen = synth.structureEpoch();
                // a description without its value and words: what differs only there goes as any value, with the next tick
                const auto shapeOf = [](const juce::var& d)
                {
                    auto c = d.clone();
                    if (auto* o = c.getDynamicObject())
                        for (const auto* k : { "norm", "value", "text", "short", "idle", "hint", "clickHint", "says" })
                            o->removeProperty(k);
                    return c;
                };
                auto* described = new juce::DynamicObject();
                for (auto& [id, w] : watched)
                {
                    auto d = describe(id);
                    const bool there = ! d["absent"];
                    (there ? present : absent).add(id);
                    if (sameData(d, w.described))
                        continue;
                    if (there && w.present && sameData(shapeOf(d), shapeOf(w.described)))
                    {
                        w.norm = -1.0f; // its value and words again with the next tick
                        w.described = d;
                        continue;
                    }
                    w.present = there;
                    w.norm = there ? static_cast<float>(d["norm"]) : -1.0f;
                    w.idle = there ? d["idle"].toString() : juce::String();
                    w.hint = there ? d["hint"].toString() : juce::String();
                    w.clickHint = there ? d["clickHint"].toString() : juce::String();
                    w.described = d;
                    described->setProperty(id, d);
                }
                emit("link.structure", object({ { "present", present }, { "absent", absent }, { "slots", slots }, { "described", juce::var(described) } }));
            }
        }
        // one tick on its way at a time: while the page has not handled the last (linkTaken) nothing is read or marked
        // sent, so the next tick carries the newest values and topics instead of a queue of older ones lining up in a
        // busy page. Four times a second one goes regardless, so a tick the web view dropped (hidden) stops nothing
        if (tickOut && ! slow)
            return;

        auto* values = new juce::DynamicObject();
        for (auto& [id, w] : watched)
        {
            auto* p = coolsynth::mcp::parameter(synth, id);
            if (p == nullptr || ! w.present)
                continue; // an absent one comes back by the structure event and a watch again
            const float norm = coolsynth::parameters::travelOf(*p, p->getValue()); // as valueOf sends it
            // Volume's boost moved: its text and hint with it, in the same tick as the boost's own value
            const auto overId = coolsynth::ui::InterfaceModel::travelOverOf(id).setting;
            auto* overP = overId.isEmpty() ? nullptr : coolsynth::mcp::parameter(synth, overId);
            const float over = overP != nullptr ? overP->getValue() : 0.0f;
            juce::String idle = w.idle, hint = w.hint, clickHint = w.clickHint, says;
            // the idle words and the hint (what moves it, a lock) again in a slow tick whose state moved, the hint with each
            // value too; a value is sent only in a tick that read its hints, so its words alone (says) go with it fresh. The
            // idle read once for both
            const bool again = (slow && stateMoved) || w.norm < 0.0f;
            if (again || norm != w.norm || over != w.over)
            {
                const auto idleNow = synth.getInterfaceModel().idleOf(id);
                if (again)
                    idle = idleNow.words();
                const auto hints = hintsOf(id, *p, idleNow.idle() ? idleNow.words() : juce::String());
                hint = hints.drag;
                clickHint = hints.click;
                says = hints.says;
            }
            if (norm == w.norm && over == w.over && idle == w.idle && hint == w.hint && clickHint == w.clickHint)
                continue;
            w.norm = norm;
            w.over = over;
            w.idle = idle;
            w.hint = hint;
            w.clickHint = clickHint;
            auto v = valueOf(id, *p, false);
            v.getDynamicObject()->setProperty("idle", idle);
            v.getDynamicObject()->setProperty("hint", hint);
            v.getDynamicObject()->setProperty("clickHint", clickHint);
            v.getDynamicObject()->setProperty("says", says);
            values->setProperty(id, v);
        }

        // a watched setting moved this tick, or a picture was edited: what is drawn from the settings (Rate::settings) is
        // read again
        const bool settingsMoved = ! values->getProperties().isEmpty() || drawnDue;
        drawnDue = false;
        auto* changed = new juce::DynamicObject();
        for (auto& [name, last] : subscribed)
        {
            const auto& topic = topics.at(name);
            // a live topic with each new record, compared and patched as any (in silence one silent record, then nothing)
            if (topic.rate == Topic::Rate::frame && ! frameNew && ! last.isVoid())
                continue;
            if (topic.rate == Topic::Rate::slow && (! slow || (topic.stamped && ! stateMoved)) && ! last.isVoid())
                continue;
            if (topic.rate == Topic::Rate::settings && ! settingsMoved && ! (slow && stateMoved) && ! last.isVoid())
                continue;
            if (topic.rate == Topic::Rate::tick && (name == "arp" || name == "arpPattern") && ! frameNew && ! slow)
                continue;
            // compared as data, not as written JSON (sameData); the last sent kept as a copy of its own (subscribe)
            const auto data = topic.read();
            if (sameData(data, last))
                continue;
            last = data.clone();
            // whole: a topic that is no patch, or a patched one with nothing on record (resume)
            if (! topic.patched || sentEntries.count(name) == 0)
            {
                if (topic.patched)
                    sentEntries[name] = entriesOf(last);
                changed->setProperty(name, data);
                continue;
            }
            // the entries changed and gone alone
            auto entries = entriesOf(last);
            auto& sent = sentEntries[name];
            auto* patch = new juce::DynamicObject();
            patch->setProperty("patch", true);
            juce::DynamicObject::Ptr gone = new juce::DynamicObject();
            // (an entry by "<field>/<key>"; a field that is no object of entries by its name alone, set whole; gone, its name
            // with no keys: the page takes the gone before the set)
            for (const auto& [where, entry] : entries)
                if (const auto s = sent.find(where); s == sent.end() || ! sameData(s->second, entry))
                {
                    if (! where.containsChar('/'))
                    {
                        patch->setProperty(where, data[juce::Identifier(where)]);
                        continue;
                    }
                    const auto field = where.upToFirstOccurrenceOf("/", false, false), key = where.fromFirstOccurrenceOf("/", false, false);
                    if (! patch->hasProperty(field) || ! patch->getProperty(field).isObject())
                        patch->setProperty(field, juce::var(new juce::DynamicObject()));
                    patch->getProperty(field).getDynamicObject()->setProperty(key, data[juce::Identifier(field)][juce::Identifier(key)]);
                }
            for (const auto& [where, entry] : sent)
                if (entries.count(where) == 0)
                {
                    const auto field = where.upToFirstOccurrenceOf("/", false, false);
                    if (! gone->hasProperty(field))
                        gone->setProperty(field, juce::Array<juce::var>());
                    if (where.containsChar('/'))
                        gone->getProperty(field).getArray()->add(where.fromFirstOccurrenceOf("/", false, false));
                }
            if (! gone->getProperties().isEmpty())
                patch->setProperty("gone", juce::var(gone.get()));
            sent = std::move(entries);
            changed->setProperty(name, juce::var(patch));
        }
        frameNew = false;

        const juce::var valuesVar(values), topicsVar(changed);
        if (values->getProperties().isEmpty() && changed->getProperties().isEmpty())
            return;
        emit("link.tick", object({ { "values", valuesVar }, { "topics", topicsVar } }));
        tickOut = true;
        ++ticksSent;
    }
}
