// The editing review's bundle 5 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): seeing what the panel
// holds. E10, one layer in view: a tab opened takes the card pressed last, a controller's knobs and GLIDE with it, and the
// arp's sound-wide knobs say so (0.11.0: on the lid closed's Arp lane, the Notes card gone); E11, an off slot's knobs idle and its screen dim; E15, a folded card's "N more"
// with a dot for a hidden modulation and the changed settings in its hint, a chip that unfolds the modulator row, row
// labels that light as buttons; E16, Rename… in a macro's menu and a Free macro that turns. Group "Interface". The
// processors and the editor live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define SEEING_TEST_APART __declspec(noinline)
#else
 #define SEEING_TEST_APART
#endif

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;
    using coolsynth::ui::RoutingRow;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int src(sv3::ModSource s) { return static_cast<int>(s); }

    /** The editor on Supersaw with the lid open on layer A; null when it is no panel. */
    struct Open
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    Open openOnLayerA()
    {
        Open o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            o.panel->board().setShowingForTesting(true);
            if (! o.synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view ("lid" leads to view.editor)
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
        }
        return o;
    }

    void clearMovers(coolsynth::ui::ModRoutings& routings, const juce::String& id)
    {
        for (const auto& r : routings.movers(id))
            if (r.kind != RoutingRow::Kind::builtIn)
                routings.remove(r);
    }

    void setValue(juce::RangedAudioParameter& p, float v)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(v);
        p.endChangeGesture();
    }

    /** A name's line in the map, as read_screen prints it after "name: "; empty when the name is not there. */
    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    bool shownOnBoard(juce::Component* c, juce::Component* board)
    {
        bool shown = c != nullptr;
        for (auto* at = c; at != nullptr && at != board; at = at->getParentComponent())
            shown = shown && at->isVisible();
        return shown;
    }

    /** A part of the board pictured at 200 %, both looks, as panel-<name>.png and panel-<name>-ice.png. */
    bool picture(coolsynth::panel::Board& board, PanelEditor& panel, juce::Rectangle<int> area, const juce::String& name, const std::function<void()>& before = {})
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        bool ok = true;
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            if (before)
                before();
            auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 1 ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            ok = juce::PNGImageFormat().writeImageToStream(image, out) && ok;
        }
        board.setSkin(0, true);
        panel.frameNow();
        return ok;
    }

    juce::Rectangle<int> onBoard(coolsynth::panel::Board& board, juce::Component& c) { return board.getLocalArea(&c, c.getLocalBounds()); }

    const juce::String renameRow(juce::CharPointer_UTF8("Rename\xe2\x80\xa6"));
}

class EditingSeeingTests final : public juce::UnitTest
{
public:
    EditingSeeingTests() : juce::UnitTest("Editing (WP15 bundle 5): one layer in view, an off slot idle, folds that show, macros named", "Interface") {}

    SEEING_TEST_APART void offSlotIdle()
    {
        beginTest("E11: an off slot's knobs go idle with \"slot off\" in the hint, its screen dims, the knobs still turn");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto* k = dynamic_cast<Knob*>(map.find("card.A.G1.knob.1"));
        expect(k != nullptr && k->parameter() != nullptr, "G1's first knob");
        if (k == nullptr || k->parameter() == nullptr)
            return;
        expect(! k->idle() && ! rack.screenDimmedOf(0, 0), "on: not idle, its screen lit");

        expect(o.panel->clickForMcp("card.A.G1.lamp").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.synth->getValueTreeState().getParameter("pA.g1.on")->getValue() < 0.5f, "G1 off");
        expectEquals(k->idleReason(), juce::String("slot off"));
        expect(k->hint().contains("idle: slot off"), k->hint());
        expect(lineOf(map, "card.A.G1.knob.1").contains("idle: slot off"), lineOf(map, "card.A.G1.knob.1"));
        expect(rack.screenDimmedOf(0, 0), "its screen dims");
        expect(! rack.screenDimmedOf(0, 3), "the Amp card's beside it stays lit");
        // a master effect's setting and a layer's own (Amp) are not the slot's
        expectEquals(o.synth->getInterfaceModel().idleReason("pA.g1.type"), juce::String(), "the slot's type is never idle");
        expectEquals(o.synth->getInterfaceModel().idleReason("pA.g1.on"), juce::String(), "nor its switch");
        expectEquals(o.synth->getInterfaceModel().idleReason("pA.g1.level"), juce::String("slot off"), "its level is the slot's");

        // still workable: the player sets it before switching on
        auto& p = *k->parameter();
        const float before = p.getValue();
        const float to = before < 0.5f ? before + 0.3f : before - 0.3f;
        k->setFromOutside(to);
        expect(std::abs(p.getValue() - before) > 0.1f, "the knob still turns");

        // the unfolded card's knobs as well. 0.11.0 repair: a side tab only on a card that hides settings, and Supersaw's
        // VA alone shows all 14; a VA in G2 while G1 is opened, G2 empty again after
        auto* g2Type = dynamic_cast<juce::AudioParameterChoice*>(o.synth->getValueTreeState().getParameter("pA.g2.type"));
        if (g2Type != nullptr)
            o.synth->getInterfaceModel().setSlotType(0, 0, 1, juce::jmax(0, g2Type->choices.indexOf("VA")));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("card.A.G1.grow").startsWith("Clicked")); // WP39: the bigger arrow (.more its alias)
        o.panel->frameNow();
        if (auto* more = dynamic_cast<Knob*>(map.find("card.A.G1.knob.5")))
            expectEquals(more->idleReason(), juce::String("slot off"), "an unfolded knob");
        else
            expect(false, "card.A.G1.knob.5 unfolded");
        rack.fold();
        if (g2Type != nullptr)
            o.synth->getInterfaceModel().setSlotType(0, 0, 1, 0);
        o.panel->frameNow();

        // the picture: G1 off beside the Amp card, the sources row
        expect(picture(board, *o.panel, onBoard(board, rack.row(0)), "slot-off"));

        expect(o.panel->clickForMcp("card.A.G1.lamp").startsWith("Clicked"));
        o.panel->frameNow();
        expect(! k->idle() && ! rack.screenDimmedOf(0, 0), "on again: lit");
        o.editor.reset();
    }

    SEEING_TEST_APART void moreDot()
    {
        beginTest("E15: a folded card's \"N more\" carries a dot in the ring colour for a hidden modulation; its hint names the changed settings");        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& routings = o.synth->getModRoutings();
        // WP29: a card alone in its lane shows all its knobs; with G2 and G3 filled G1 shows fewer (WP36: two), the rest hidden
        for (int i = 1; i < 3; ++i)
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(o.synth->getValueTreeState().getParameter(o.synth->getInterfaceModel().slotsOf(0, 0)[static_cast<std::size_t>(i)].typeId)))
                o.synth->getInterfaceModel().setSlotType(0, 0, i, type->choices.indexOf("VA"));
        o.panel->frameNow();
        const auto view = rack.viewOf(0, 0);
        expect(view.settings.rest.size() >= 2, "G1 has more settings");
        if (view.settings.rest.size() < 2)
            return;
        // WP36 (0.11.1): at the 54 pitch three sources show 2 knobs each, so the side tab hides the last of the four too
        // (Detune and Level on a VA); the hidden settings are those past the knobs shown, as the card counts them
        int shown = 0;
        while (shownOnBoard(map.find("card.A.G1.knob." + juce::String(shown + 1)), &board))
            ++shown;
        std::vector<coolsynth::panel::mainKnobs::Setting> hidden;
        for (int k = shown; k < 4; ++k)
            if (view.settings.main[static_cast<std::size_t>(k)].id.isNotEmpty())
                hidden.push_back(view.settings.main[static_cast<std::size_t>(k)]);
        hidden.insert(hidden.end(), view.settings.rest.begin(), view.settings.rest.end());
        juce::StringArray hiddenNames;
        for (const auto& s : hidden)
            hiddenNames.add(s.name);
        logMessage("G1 shows " + juce::String(shown) + " knobs; hidden: " + hiddenNames.joinIntoString(", "));
        // the first hidden setting LFO 1 can reach, and another to move from its start; every hidden one's own
        // modulations cleared first (the sound's own move Detune)
        juce::String modId, modName, movedId, movedName;
        for (const auto& s : hidden)
        {
            if (s.id.isEmpty() || s.chooser)
                continue;
            clearMovers(routings, s.id);
            if (modId.isEmpty() && routings.reach(0, src(sv3::ModSource::lfo1), s.id) == coolsynth::ui::ModRoutings::Reach::yes)
            {
                modId = s.id;
                modName = s.name;
            }
            else if (movedId.isEmpty())
            {
                movedId = s.id;
                movedName = s.name;
            }
        }
        expect(modId.isNotEmpty() && movedId.isNotEmpty(), "a setting to modulate and one to move");
        if (modId.isEmpty() || movedId.isEmpty())
            return;
        o.panel->frameNow();
        // 0.11.0 (WP34): "N more" is the side tab card.A.G1.arrow, its dot card.A.G1.arrow.dot (".more" only an alias,
        // so the map's own lines are under the new names). 0.12.0 (WP39): the bigger arrow card.A.G1.grow, its dot
        // card.A.G1.grow.dot; ".arrow" and ".more" are aliases now, not in the map's own lines
        expect(! shownOnBoard(map.find("card.A.G1.grow.dot"), &board), "no dot with nothing hidden modulated");

        expect(routings.add(0, src(sv3::ModSource::lfo1), modId, 0.3f) >= 0);
        o.panel->frameNow();
        auto* dot = map.find("card.A.G1.grow.dot");
        expect(shownOnBoard(dot, &board), "the dot shows");
        expect(map.find("card.A.G1.arrow.dot") == dot, "the old name answers as the dot");
        expect(lineOf(map, "card.A.G1.grow.dot").contains("LFO 1") && lineOf(map, "card.A.G1.grow.dot").contains(modName), lineOf(map, "card.A.G1.grow.dot"));
        auto* more = map.find("card.A.G1.grow");
        expect(more != nullptr && more->getHelpText().contains("mod: " + modName), more != nullptr ? more->getHelpText() : juce::String("no bigger arrow"));
        expect(lineOf(map, "card.A.G1.grow").contains("modulated"), lineOf(map, "card.A.G1.grow"));

        // a hidden setting moved from its type's start: the hint names it
        auto* moved = o.synth->getValueTreeState().getParameter(movedId);
        const float start = moved->getDefaultValue();
        setValue(*moved, start < 0.5f ? start + 0.3f : start - 0.3f);
        o.panel->frameNow();
        expect(more != nullptr && more->getHelpText().contains("changed: ") && more->getHelpText().fromFirstOccurrenceOf("changed: ", false, false).contains(movedName),
               more != nullptr ? more->getHelpText() : juce::String());

        if (auto* card = map.find("card.A.G1"))
            expect(picture(board, *o.panel, onBoard(board, *card).expanded(6), "more-dot"));

        clearMovers(routings, modId);
        o.panel->frameNow();
        expect(! shownOnBoard(map.find("card.A.G1.grow.dot"), &board), "gone with the modulation");
        o.editor.reset();
    }

    SEEING_TEST_APART void chipUnfoldsRow()
    {
        beginTest("E15: a chip clicked with the modulator row folded unfolds the row; the effects keep their place");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& view = o.synth->getViewState();
        expect(o.panel->clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(view.modulatorRowFolded);
        expect(o.panel->clickForMcp("source.lfo1").startsWith("Clicked"));
        o.panel->frameNow();
        // 0.29.0 (item 11): a tile chooses while the card is hidden without showing it; the eye shows it
        expect(view.modulatorRowFolded, "the card stays hidden");
        expect(o.panel->clickForMcp("mods.eye").startsWith("Clicked"));
        o.panel->frameNow();
        expect(! view.modulatorRowFolded, "the eye shows the card");
        expect(board.rack().row(2).isVisible(), "the effects stay");
        expectEquals(view.selectedModulator, juce::String("lfo1"), "on LFO 1");
        o.editor.reset();
    }

    SEEING_TEST_APART void rowLabelsLight()
    {
        beginTest("E15: an upright row label lights as a button while the pointer is on it");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& map = board.map();
        for (const auto* labelName : { "rack.A.sources", "rack.A.filters", "rack.A.effects" })
        {
            auto* label = map.find(labelName);
            expect(label != nullptr, labelName);
            if (label == nullptr)
                continue;
            expect(! lineOf(map, labelName).contains("lit"), lineOf(map, labelName));
            board.pointAtForTesting(label);
            o.panel->frameNow();
            expect(lineOf(map, labelName).contains("button") && lineOf(map, labelName).contains("lit"), lineOf(map, labelName));
            board.pointAtForTesting(nullptr);
            o.panel->frameNow();
            expect(! lineOf(map, labelName).contains("lit"), "unlit when the pointer leaves");
        }
        auto* sources = map.find("rack.A.sources");
        if (sources != nullptr)
            expect(picture(board, *o.panel, onBoard(board, *sources).expanded(8), "row-label-lit", [&] { board.pointAtForTesting(sources); o.panel->frameNow(); }));
        board.pointAtForTesting(nullptr);
        o.editor.reset();
    }

    SEEING_TEST_APART void oneLayerInView()
    {
        beginTest("E10: opening a tab moves the card pressed last and a controller's knobs to that layer; GLIDE follows the tab");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& model = synth.getInterfaceModel();
        auto& map = o.panel->board().map();
        synth.copyLayer(0, 1); // B plays what A plays: the same cards
        o.panel->frameNow();
        const auto glideId = [&]
        {
            auto* k = dynamic_cast<Knob*>(map.find("glide"));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };

        // the same slot on the other layer: kept there
        expect(o.panel->clickForMcp("tab.layerB").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("card.B.P1").startsWith("Clicked"));
        o.panel->frameNow();
        expectEquals(model.knobsCard().layer, 1, "B's card pressed");
        expectEquals(glideId(), pv::voiceParameterId(pv::Part::b, "glide"), "GLIDE is B's");
        expect(o.panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        o.panel->frameNow();
        const auto onA = model.knobsCard();
        expect(onA.layer == 0 && onA.section == 1 && onA.slot == 0, "A's P1: " + juce::String(onA.layer) + " " + juce::String(onA.section) + " " + juce::String(onA.slot));
        expectEquals(glideId(), pv::voiceParameterId(pv::Part::a, "glide"), "GLIDE follows the tab");
        expect(map.find("card.A.P1") != nullptr && o.panel->board().rack().row(1).outlinedCard().isEmpty() == ! model.controllerSetUp(),
               "the outline on A's card when a controller is set up");

        // a slot the layer does not fill: its first filled card
        setValue(*synth.getValueTreeState().getParameter("pA.p1.type"), 0.0f); // A's P1 Off
        o.panel->frameNow();
        expect(o.panel->clickForMcp("tab.layerB").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("card.B.P1").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        o.panel->frameNow();
        const auto cards = model.cardsOf(0);
        expect(! cards.empty() && model.knobsCard() == cards.front(), "A's first filled card");

        // the Matrix tab leaves it where it is
        expect(o.panel->clickForMcp("tab.matrix").startsWith("Clicked"));
        o.panel->frameNow();
        expectEquals(model.knobsCard().layer, 0, "the Matrix keeps the layer");
        expect(o.panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        o.editor.reset();
    }

    SEEING_TEST_APART void notesSoundWide()
    {
        // 0.11.0 (WP34): the Notes card is gone; the arp's and chord's knobs are on the lid closed's Arp and Chord lanes
        // only, so the check moved there: with layer A's Own arp off the lanes are the sound's ("Sets both layers"), their
        // knobs the sound's settings; with it on, layer A's own. (PanelArpBoxTests walks the lanes' words in full.)
        beginTest("E10: the arp's knobs with Own arp off are the sound's, both layers (the Play view's Arp lane, 0.25.0)");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        namespace ids = coolsynth::parameters::ids;
        auto& map = o.panel->board().map();
        auto* own = o.synth->getValueTreeState().getParameter(ids::ownArpOf(0));
        expect(own != nullptr);
        if (own == nullptr)
            return;
        // 0.25.0 (D604): the lanes are the Play view's (were the closed lid's)
        if (! o.synth->getViewState().playOpen)
            expect(o.panel->clickForMcp("view.play").startsWith("Clicked"), "the Play view shown");
        o.synth->getInterfaceModel().setLoadLayer(0);
        setValue(*own, 0.0f);
        o.panel->frameNow();
        const auto boundId = [&map](const char* nameText)
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        expect(lineOf(map, "lane.arp").contains("Sets both layers"), lineOf(map, "lane.arp"));
        expectEquals(boundId("arp.rate"), juce::String(ids::arpOfLayer(ids::soundArp, ids::arpRateDivision)), "the Arp lane's Rate is the sound's");
        expectEquals(boundId("chord.type"), pv::soundChordParameterId("type"), "the Chord lane's Chord is the sound's");

        setValue(*own, 1.0f);
        o.panel->frameNow();
        expect(lineOf(map, "lane.arp").contains("Layer A's own arp"), lineOf(map, "lane.arp"));
        expectEquals(boundId("arp.rate"), juce::String(ids::arpOfLayer(0, ids::arpRateDivision)), "Own arp on: the layer's own Rate");
        setValue(*own, 0.0f);
        o.editor.reset();
    }

    SEEING_TEST_APART void renameMacro()
    {
        beginTest("E16: Rename in a macro's menu, kept with the sound, one undo step; an empty name gives the default back");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        auto& menu = board.menu();
        auto& box = board.smallBox();
        auto* k = dynamic_cast<Knob*>(map.find("macro.1"));
        expect(k != nullptr);
        if (k == nullptr)
            return;
        const auto nameBefore = synth.macroNames()[0];
        const auto shownBefore = k->name;

        expect(o.panel->clickForMcp("macro.1.menu").startsWith("Clicked"));
        expect(menu.showing() && map.find("macro.1.menu." + renameRow) != nullptr, "Rename in the macro's menu");
        expect(o.panel->clickForMcp("macro.1.menu." + renameRow).startsWith("Clicked"));
        expect(box.showing() && box.mode() == coolsynth::panel::SmallBox::Mode::rename, "the Rename box");
        expectEquals(box.getTitle(), juce::String("Rename macro"));
        expectEquals(box.field().getText(), shownBefore, "its name to start from");
        expect(o.panel->clickForMcp("rename.field", {}, "Grit").startsWith("Clicked"));
        expect(lineOf(map, "rename").contains("macro"), lineOf(map, "rename"));
        expect(o.panel->clickForMcp("rename.Rename").startsWith("Clicked"));
        o.panel->frameNow();
        expectEquals(synth.macroNames()[0], juce::String("Grit"));
        expectEquals(k->name, juce::String("Grit"), "the knob's name");
        expect(lineOf(map, "macro.1").contains("Grit"), lineOf(map, "macro.1"));
        expect(synth.getUndoLabel().contains("Rename Macro 1"), synth.getUndoLabel());
        expect(synth.isPatchDirty(), "the sound edited");

        // kept with the sound: the state's names
        {
            juce::MemoryBlock state;
            synth.getStateInformation(state);
            auto other = std::make_unique<SynthAudioProcessor>();
            other->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(other->macroNames()[0], juce::String("Grit"), "a project keeps it");
        }

        // one undo step, and back
        expect(synth.undo());
        o.panel->frameNow();
        expectEquals(synth.macroNames()[0], nameBefore, "undone");
        expect(synth.redo());
        o.panel->frameNow();
        expectEquals(synth.macroNames()[0], juce::String("Grit"), "redone");

        // the name's right click opens the same menu
        expect(o.panel->clickForMcp("macro.1.name.menu").startsWith("Clicked"));
        expect(menu.showing() && menu.spec().mapName == "macro.1.menu", menu.spec().mapName);
        // an empty name: the default back; a comma kept out of the saved list
        expect(o.panel->clickForMcp("macro.1.menu." + renameRow).startsWith("Clicked"));
        expect(o.panel->clickForMcp("rename.field", {}, " ").startsWith("Clicked"));
        expect(o.panel->clickForMcp("rename.Rename").startsWith("Clicked"));
        o.panel->frameNow();
        expect(synth.macroNames()[0].isEmpty(), "no name: " + synth.macroNames()[0]);
        expect(k->name != "Grit" && k->name.isNotEmpty(), "its default: " + k->name);
        synth.renameMacro(1, "Dirt, Grit");
        o.panel->frameNow();
        expectEquals(synth.macroNames()[1], juce::String("Dirt  Grit"), "no comma in a name");

        // the box on the macro as it opens, its name to start from, both looks
        const auto showBox = [&]
        {
            if (! box.showing())
            {
                (void) o.panel->clickForMcp("macro.1.menu");
                (void) o.panel->clickForMcp("macro.1.menu." + renameRow);
            }
        };
        showBox();
        const auto area = box.plateArea().getSmallestIntegerContainer().getUnion(onBoard(board, *k)).expanded(12);
        expect(picture(board, *o.panel, area, "macro-rename", showBox));
        box.cancel();
        o.editor.reset();
    }

    SEEING_TEST_APART void freeMacroTurns()
    {
        beginTest("E16: a Free macro's knob turns like any other, pale with \"not assigned\"");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        // 0.10.3 (WP31): a free 5 to 8 shows its default; Volume pinned on knob 7, knob 8's default steps back to Free
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 6);
        o.panel->frameNow();
        int free = -1;
        for (int m = 7; m >= 0; --m)
            if (synth.knobIsFree(m) && synth.knobTarget(m) == nullptr)
                free = m;
        expect(free >= 0, "a Free macro on Supersaw");
        if (free < 0)
            return;
        const auto macroName = "macro." + juce::String(free + 1);
        auto* k = dynamic_cast<Knob*>(map.find(macroName));
        expect(k != nullptr && k->name == "Free", "the Free knob");
        if (k == nullptr)
            return;
        expect(k->hasSetting(), "bound to its macro");
        auto* p = synth.getValueTreeState().getParameter(pv::macroParameterId(free + 1));
        const float before = p->getValue();
        const float to = before < 0.5f ? 0.8f : 0.2f;
        k->setFromOutside(to);
        o.panel->frameNow();
        expectWithinAbsoluteError(p->getValue(), to, 0.02f, "it turned");
        expectEquals(k->idleReason(), juce::String("not assigned"));
        expect(k->hint().startsWith("Free") && k->hint().contains("idle: not assigned"), k->hint());
        expect(lineOf(map, macroName).contains("Free") && lineOf(map, macroName).contains("not assigned"), lineOf(map, macroName));
        expect(o.panel->clickForMcp(macroName, 0.3).startsWith("Clicked"), "the MCP turns it");

        // the macro strip, the Free knob turned, both looks
        juce::Rectangle<int> strip;
        for (int m = 1; m <= 8; ++m)
            if (auto* each = map.find("macro." + juce::String(m)))
                strip = strip.isEmpty() ? onBoard(board, *each) : strip.getUnion(onBoard(board, *each));
        expect(picture(board, *o.panel, strip.expanded(8), "macro-free-turned"));
        o.editor.reset();
    }

    void runTest() override
    {
        offSlotIdle();
        moreDot();
        chipUnfoldsRow();
        rowLabelsLight();
        oneLayerInView();
        notesSoundWide();
        renameMacro();
        freeMacroTurns();
    }
};

static EditingSeeingTests editingSeeingTests;
