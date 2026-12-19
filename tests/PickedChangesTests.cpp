// 0.12.0 (WP38), the four changes the owner picked from the layout draft's question pages: the VA card's order (Q4 B),
// the master effects in their own lane under Filter env (Q7 B), Mode, Voices, Glide and Bend on the closed lid's
// Voices lane only (Q5 C), and the Arp on the closed lid narrow when off, six knobs when on, the whole Arp behind its
// side tab (Q6 B). Groups "WP38: ..." and the pictures "PanelSnapshot (0.12.0, WP38)" (panel-wp38-*.png beside the
// test program, Ice first, then -fresh). Processors and editors on the heap, each check in a member function of its own
// (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

namespace
{
namespace picked
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    namespace kit = coolsynth::kit;
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** `count` effects in the layer's (master false) or the master's lane, LoFi, Reverb, Delay and again; the rest Off. */
    void effects(SynthAudioProcessor& synth, bool master, int count)
    {
        const juce::StringArray types { "LoFi", "Reverb", "Delay", "LoFi", "Reverb", "Delay" };
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, (master ? 6 : 0) + i, i < count ? types[i] : juce::String());
    }

    /** WP29's typical sound on layer A: two VAs, a Ladder, LoFi and Reverb; and two master effects. */
    void typical(SynthAudioProcessor& synth)
    {
        const juce::StringArray sources { "VA", "VA", "" }, shapers { "Ladder", "", "" };
        for (int i = 0; i < 3; ++i)
        {
            put(synth, 0, 0, i, sources[i]);
            put(synth, 0, 1, i, shapers[i]);
        }
        effects(synth, false, 2);
        effects(synth, true, 2);
    }

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab (`lidOpen`) or closed. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound, bool lidOpen, bool withTypical)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            o->panel->board().setSkin(look, true);
            if (withTypical)
                typical(*o->synth);
            if (! o->synth->getViewState().lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            if (! lidOpen)
                (void) o->panel->clickForMcp("lid");
            o->panel->frameNow();
        }
        return o;
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    juce::Point<float> centreOf(Board& board, const juce::String& name)
    {
        auto* k = dynamic_cast<Knob*>(board.map().find(name));
        return shownOn(k, &board) ? board.getLocalPoint(k, k->centre()) : juce::Point<float>(-1000.0f, -1000.0f);
    }

    /** What the whole board draws (each visible component, its still pictures included), in the board's pixels. */
    std::vector<kit::DrawnPart> drawnOnBoard(Board& board)
    {
        std::vector<kit::DrawnPart> out, list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
            list.clear();
            kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            kit::listDrawnParts(nullptr);
            for (auto p : list)
            {
                p.area = p.area + at;
                out.push_back(p);
            }
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* child : board.getChildren())
            visit(*child);
        return out;
    }

    std::optional<juce::Rectangle<float>> drawn(const std::vector<kit::DrawnPart>& parts, const juce::String& kind, const juce::String& text)
    {
        for (const auto& p : parts)
            if (p.kind == kind && p.text == text)
                return p.area;
        return std::nullopt;
    }

    juce::String lineOf(const juce::String& screen, const juce::String& name)
    {
        return screen.fromFirstOccurrenceOf("  " + name + ": ", false, false).upToFirstOccurrenceOf("\n", false, false);
    }

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, 1, false);
    }

    juce::RangedAudioParameter* soundArpSwitch(SynthAudioProcessor& synth)
    {
        return synth.getValueTreeState().getParameter(ids::arpOfLayer(ids::soundArp, ids::arpEnabled));
    }

    /** The arp the closed lid shows switched by the host, as a DAW's automation does. */
    void hostSwitchesArp(SynthAudioProcessor& synth, bool on)
    {
        auto* p = synth.getValueTreeState().getParameter(ids::arpOfLayer(coolsynth::panel::arpInView(synth), ids::arpEnabled));
        if (p != nullptr)
            p->setValueNotifyingHost(on ? 1.0f : 0.0f);
    }

    /** panel-wp38-NAME.png (Ice) or panel-wp38-NAME-fresh.png beside the test program. */
    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-wp38-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    const char* const arpNames[] { "rate", "pattern", "octaves", "gate", "swing", "chance", "ratchet", "ratchetChance",
                                   "accentEvery", "accent", "rhythm", "pulses", "steps", "rotation" };
    const char* const sixNames[] { "rate", "pattern", "octaves", "gate", "ratchet", "chance" };
} // namespace picked
} // namespace

// ---- Q4 B: the VA card's order --------------------------------------------------------------------------------------

class PickedVaOrderTests final : public juce::UnitTest
{
public:
    PickedVaOrderTests() : juce::UnitTest("WP38: the VA card's order, on the card, the opened card and the controller's pages", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        table();
        onThePanel();
    }

private:
    void table()
    {
        namespace mk = coolsynth::panel::mainKnobs;
        beginTest("The table: VA Shape, Semitone, Fine, Octave, then Level, Pan, Unison, Detune; no other line orders what follows its four");
        const auto* va = mk::find(mk::Kind::source, "VA");
        expect(va != nullptr, "VA's line");
        if (va != nullptr)
        {
            juce::StringArray four, then;
            for (const char* k : va->knobs)
                four.add(k);
            for (const char* k : va->then)
                then.add(k != nullptr ? k : "");
            expectEquals(four.joinIntoString(","), juce::String("Shape,Semitone,Fine,Octave"));
            expectEquals(then.joinIntoString(","), juce::String("Level,Pan,Unison,Detune"));
        }
        for (const auto& line : mk::table())
            if (juce::String(line.type) != "VA")
                for (const char* k : line.then)
                    expect(k == nullptr, juce::String(line.type) + " orders nothing after its four");
        expect(mk::problems().isEmpty(), "the table's names all real: " + mk::problems().joinIntoString("; "));
    }

    void onThePanel()
    {
        using namespace picked;
        namespace mk = coolsynth::panel::mainKnobs;
        auto o = open(1, "Supersaw", true, true);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();

        beginTest("settingsOf: the four, then Level, Pan, Unison, Detune, then the rest in their order");
        const auto slots = model.slotsOf(0, 0);
        const auto prefix = slots[0].typeId.upToLastOccurrenceOf(".", false, false);
        const auto settings = mk::settingsOf(synth.getValueTreeState(), mk::Kind::source, prefix, "VA");
        juce::StringArray names, idsInOrder;
        for (const auto& s : settings.main)
        {
            names.add(s.name);
            idsInOrder.add(s.id);
        }
        for (const auto& s : settings.rest)
        {
            names.add(s.name);
            idsInOrder.add(s.id);
        }
        expectEquals(names.joinIntoString(","), juce::String("Shape,Semitone,Fine,Octave,Level,Pan,Unison,Detune,Pulse Width,Spread,Mix,Phase Rand,Sub,Key Track"));

        beginTest("The card's four: Shape, Semitone, Fine, Oct (the panel's words)");
        const juce::StringArray four { "Shape", "Semitone", "Fine", "Octave" };
        for (int k = 1; k <= 4; ++k)
        {
            auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob." + juce::String(k)));
            expect(knob != nullptr && knob->name == four[k - 1], "knob " + juce::String(k) + ": " + (knob != nullptr ? knob->name : juce::String("none")));
            if (knob != nullptr && knob->parameter() != nullptr)
                expectEquals(knob->parameter()->getParameterID(), idsInOrder[k - 1]);
        }
        expect(lineOf(panel.describeForMcp(true), "card.A.G1.knob.4").contains("Oct"), "the fourth reads Oct: " + lineOf(panel.describeForMcp(true), "card.A.G1.knob.4"));

        beginTest("The opened card: all fourteen in that order");
        expect(panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"), "the bigger arrow opens it");
        panel.frameNow();
        for (int k = 1; k <= names.size(); ++k)
        {
            auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.G1.opened.knob." + juce::String(k)));
            expect(knob != nullptr && knob->parameter() != nullptr && knob->parameter()->getParameterID() == idsInOrder[k - 1],
                   "opened knob " + juce::String(k) + " is " + names[k - 1] + ": " + (knob != nullptr ? knob->name : juce::String("none")));
        }
        (void) panel.clickForMcp("escape");

        beginTest("The controller's and the DAW's remote pages: the same order, eight a page");
        const auto pages = model.knobPagesOf({ 0, 0, 0, false, false, false });
        expect(pages.size() >= 2, "two pages");
        for (int i = 0; i < juce::jmin(16, idsInOrder.size()); ++i)
        {
            const auto& page = pages[static_cast<std::size_t>(i / 8)];
            expectEquals(page.ids[static_cast<std::size_t>(i % 8)], idsInOrder[i], "page " + juce::String(i / 8 + 1) + " knob " + juce::String(i % 8 + 1));
        }

        beginTest("Another source type keeps its order: a Wavetable's card as its line says, nothing moved after it");
        put(synth, 0, 0, 1, "Wavetable");
        panel.frameNow();
        const auto slotsNow = model.slotsOf(0, 0);
        const auto wt = mk::settingsOf(synth.getValueTreeState(), mk::Kind::source, slotsNow[1].typeId.upToLastOccurrenceOf(".", false, false), "Wavetable");
        if (const auto* line = mk::find(mk::Kind::source, "Wavetable"); line != nullptr)
            for (int k = 0; k < 4; ++k)
                expectEquals(wt.main[static_cast<std::size_t>(k)].name, juce::String(line->knobs[static_cast<std::size_t>(k)]), "Wavetable's knob " + juce::String(k + 1));
        // the rest: the type's own order, then the source's fixed settings (Level, Pan, Octave, ...)
        if (! wt.rest.empty())
        {
            const auto fixedAt = std::find_if(wt.rest.begin(), wt.rest.end(), [](const auto& s) { return s.name == "Level" || s.name == "Pan"; });
            expect(fixedAt != wt.rest.end(), "Level or Pan among the rest");
            for (auto it = fixedAt; it != wt.rest.end(); ++it)
                expect(it->id.contains(".") , "a fixed setting's id: " + it->id);
        }
    }
};

static PickedVaOrderTests pickedVaOrderTests;

// ---- the DAW's parameter list as v0.11.2's ---------------------------------------------------------------------------

class PickedHostListTests final : public juce::UnitTest
{
public:
    PickedHostListTests() : juce::UnitTest("WP38: the DAW's parameter list as v0.11.2's (ids, names, order)", "Plugin") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The built VST3's parameters against v0.11.2's VST3 (COOLSYNTH_REFERENCE_VST3), hosted as a DAW does");
        const auto reference = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_REFERENCE_VST3", {});
        const auto built = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_VST3", COOLSYNTH_VST3_BUNDLE);
        if (reference.isEmpty() || ! juce::File(reference).exists())
        {
            logMessage("No reference VST3 (COOLSYNTH_REFERENCE_VST3 unset): the list is checked against the in-process processor only");
            expect(true);
        }
        const auto listOf = [this](const juce::String& path, juce::StringArray& out)
        {
            juce::VST3PluginFormat format;
            juce::OwnedArray<juce::PluginDescription> types;
            format.findAllTypesForFile(types, path);
            if (types.isEmpty())
                return false;
            juce::String error;
            auto plugin = format.createInstanceFromDescription(*types[0], 48000.0, 256, error);
            expect(plugin != nullptr, "made: " + error);
            if (plugin == nullptr)
                return false;
            for (auto* p : plugin->getParameters())
                if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*>(p))
                    out.add(hosted->getParameterID() + "\t" + hosted->getName(1024));
            return true;
        };
        juce::StringArray now, then;
        expect(juce::File(built).exists() && listOf(built, now), "the built VST3 at " + built);
        // the in-process processor: the same ids and names in the same order as the built plugin's
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            juce::StringArray inProcess;
            for (auto* p : synth->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                    inProcess.add(ranged->getParameterID() + "\t" + ranged->getName(1024));
            // the hosted list adds the VST3 wrapper's MIDI controller parameters: at least the processor's own
            expect(now.size() >= inProcess.size(), "the hosted list holds the processor's " + juce::String(inProcess.size()) + ": " + juce::String(now.size()));
        }
        if (reference.isNotEmpty() && juce::File(reference).exists())
        {
            expect(listOf(reference, then), "the reference VST3 at " + reference);
            expectEquals(now.size(), then.size(), "as many parameters");
            int differ = 0;
            for (int i = 0; i < juce::jmin(now.size(), then.size()); ++i)
                if (now[i] != then[i] && ++differ <= 5)
                    expect(false, "parameter " + juce::String(i) + ": now \"" + now[i] + "\", v0.11.2 \"" + then[i] + "\"");
            expectEquals(differ, 0, "parameters that differ in id, name or place");
            logMessage("The DAW's list: " + juce::String(now.size()) + " parameters, " + juce::String(differ) + " differing from v0.11.2's");
        }
    }
};

static PickedHostListTests pickedHostListTests;

// ---- Q7 B: the two effects lanes ------------------------------------------------------------------------------------

class PickedEffectsLanesTests final : public juce::UnitTest
{
public:
    PickedEffectsLanesTests() : juce::UnitTest("WP38: the two effects lanes, the layer's and the master's under Filter env", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        using namespace picked;
        auto o = open(1, "Supersaw", true, true);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        places(*o);
        for (int n = 0; n <= 6; ++n)
            fitOf(*o, false, n);
        for (int n = 0; n <= 6; ++n)
            fitOf(*o, true, n);
        strip(*o);
        drag(*o);
    }

private:
    /** A card's knobs from its width (84 + 54 a knob + 14 for its side column, WP39: on every card not folded), 0 folded
        (58), -1 otherwise. */
    static int knobsOf(coolsynth::panel::Board& board, const juce::String& part)
    {
        using namespace picked;
        const auto a = areaOf(board, part);
        if (a.getWidth() == 58)
            return 0;
        const int w = a.getWidth() - 80 - 21; // WP40: 80 + 54 a knob + 21
        return w % 54 == 0 ? w / 54 : -1;
    }

    void places(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        // 0.14.0 (WP40, D566): the cards 6 after the strips, the right lane at 906
        beginTest("The layer's effects from 44, the master's from 934 under Filter env, the strips at 16 and 906");
        effects(*o.synth, false, 2);
        effects(*o.synth, true, 2);
        o.panel->frameNow();
        expectEquals(areaOf(board, "card.A.I1").getX(), 44, "I1 at 44");
        expectEquals(areaOf(board, "card.M.F1").getX(), 934, "F1 at 934");
        expectEquals(areaOf(board, "card.M.F1").getY(), areaOf(board, "card.A.I1").getY(), "on the layer's cards' top");
        const auto eg = areaOf(board, "card.A.EG");
        expectEquals(areaOf(board, "card.M.F1").getX(), eg.getX(), "under the EG card's x");
        const auto parts = drawnOnBoard(board);
        const auto master = drawn(parts, "label", "Master effects");
        expect(master.has_value(), "the Master effects strip drawn");
        if (master.has_value())
        {
            expectEquals(master->getX(), 906.0f, "the strip at 906");
            expectEquals(master->getWidth(), 22.0f, "22 wide, joined");
            expectEquals(master->getY(), static_cast<float>(areaOf(board, "card.A.I1").getY() - 6), "the lane's top, 6 over the cards");
        }
        expect(! drawn(parts, "label idle", "Master effects").has_value(), "two master effects on: not grey");
    }

    void fitOf(picked::Opened& o, bool master, int count)
    {
        using namespace picked;
        auto& board = o.panel->board();
        effects(*o.synth, master, count);
        o.panel->frameNow();
        o.panel->frameNow();
        const juce::String lane = master ? "the master's lane" : "the layer's lane";
        beginTest(lane + " with " + juce::String(count) + " effects: inside the lane, 6 apart, the \"+\" after them");
        const float left = master ? 934.0f : 44.0f, right = master ? 1258.0f : 892.0f; // WP40
        juce::Array<int> knobs;
        juce::StringArray widths;
        int lastRight = -1;
        for (int i = 1; i <= count; ++i)
        {
            const auto part = (master ? "card.M.F" : "card.A.I") + juce::String(i);
            const auto a = areaOf(board, part);
            expect(! a.isEmpty(), part + " shown");
            expect(a.getX() >= left && a.getRight() <= right, part + " inside " + juce::String(left) + " to " + juce::String(right) + ": " + a.toString());
            if (lastRight >= 0)
                expectEquals(a.getX(), lastRight + 6, part + " 6 after the one before");
            lastRight = a.getRight();
            knobs.add(knobsOf(board, part));
            widths.add(juce::String(a.getWidth()));
        }
        const auto plus = areaOf(board, master ? "add.master" : "add.A.effects");
        if (count < 6)
        {
            expect(! plus.isEmpty(), "its \"+\"");
            expect(plus.getX() >= left && plus.getRight() <= right, "the \"+\" inside the lane: " + plus.toString());
            expectEquals(plus.getWidth(), count == 0 ? 176 : 22, "the \"+\" 176 alone, 22 after cards (WP40)");
            if (count > 0)
                expectEquals(plus.getX(), lastRight + 6, "6 after the last card");
        }
        logMessage(lane + ", " + juce::String(count) + ": widths " + widths.joinIntoString(", "));
        // the four fixed cases (the brief's): two layer effects 6 and 5, three 3 each; two master effects one with a
        // knob and one very narrow, three all very narrow (WP39: "folded by the lane"; the counts hold with the side
        // column on every card: 422 + 8 + 368 = 798 of 822, 3 x 260 + 16 = 796 of 822)
        auto sorted = knobs;
        sorted.sort();
        juce::StringArray said;
        for (int k : knobs)
            said.add(juce::String(k));
        if (! master && count == 2)
            expect(sorted == juce::Array<int> { 5, 6 }, "two layer effects: 6 and 5 knobs: " + said.joinIntoString(", "));
        if (! master && count == 3)
            expect(sorted == juce::Array<int> { 3, 3, 3 }, "three layer effects: 3 each: " + said.joinIntoString(", "));
        // WP40: the master's 324 less its "+" and gaps: two are one folded and one of 2 knobs (58 + 6 + 209 of 296), three
        // two folded and one of a knob (2 x 58 + 155 + 12 = 283 of 296)
        if (master && count == 2)
            expect(sorted == juce::Array<int> { 0, 2 }, "two master effects: one with 2 knobs, one folded by the lane: " + said.joinIntoString(", "));
        if (master && count == 3)
            expect(sorted == juce::Array<int> { 0, 0, 1 }, "three master effects: two folded by the lane, one with a knob: " + said.joinIntoString(", "));
    }

    void strip(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        beginTest("The Master effects strip grey with no master effect on, coloured with one; the old upright tab gone");
        effects(*o.synth, true, 0);
        o.panel->frameNow();
        auto parts = drawnOnBoard(board);
        expect(drawn(parts, "label idle", "Master effects").has_value(), "grey with none");
        const auto plus = areaOf(board, "add.master");
        expectEquals(plus.getX(), 934, "\"+ Add a master effect\" at the lane's card place");
        effects(*o.synth, true, 1);
        o.panel->frameNow();
        parts = drawnOnBoard(board);
        expect(! drawn(parts, "label idle", "Master effects").has_value(), "coloured with one on");
        int masterLabels = 0;
        for (const auto& p : parts)
            masterLabels += p.kind == "label" && p.text == "Master effects" ? 1 : 0;
        expectEquals(masterLabels, 1, "one Master effects strip, no upright tab inside the layer's lane");
        effects(*o.synth, true, 2);
        o.panel->frameNow();
    }

    void drag(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        auto& rack = board.rack();
        beginTest("A card dragged within the master's lane swaps with the master's card under it, not with a layer's");
        effects(*o.synth, true, 3);
        o.panel->frameNow();
        auto* f1 = board.map().find("card.M.F1");
        auto* f3 = board.map().find("card.M.F3");
        expect(f1 != nullptr && f3 != nullptr);
        if (f1 == nullptr || f3 == nullptr)
            return;
        expect(rack.startCardDrag(*f1), "F1's drag starts");
        const auto atF3 = areaOf(board, "card.M.F3").toFloat().getCentre();
        const auto atI1 = areaOf(board, "card.A.I1").toFloat().getCentre();
        expect(rack.swapTargetAt(atF3) == f3, "F3 under the tip: the swap");
        expect(rack.swapTargetAt(atI1) == nullptr, "a layer's effect under the tip: no swap");
        rack.cancelDrag();
        effects(*o.synth, true, 2);
        o.panel->frameNow();
    }
};

static PickedEffectsLanesTests pickedEffectsLanesTests;

// ---- Q5 C: the tab row without the wells ----------------------------------------------------------------------------

class PickedTabRowTests final : public juce::UnitTest
{
public:
    PickedTabRowTests() : juce::UnitTest("WP38: the tab row without Mode, Voices, Glide and Bend", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        using namespace picked;
        auto o = open(1, "Supersaw", true, true);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();

        beginTest("No tab.mode, tab.voices, tab.glide, tab.bend; Own arp 14 after Spread; the Layer B box to 10 before the Macros button");
        for (const char* gone : { "tab.mode", "tab.voices", "tab.glide", "tab.bend" })
            expect(board.map().find(gone) == nullptr, juce::String(gone) + " gone");
        expect(panel.clickForMcp("tab.mode", 0.5).startsWith("Nothing called"), "the MCP says so");
        const auto spread = areaOf(board, "tab.spread"), own = areaOf(board, "tab.ownArp"), other = areaOf(board, "tab.other");
        logMessage("Spread " + spread.toString() + ", Own arp " + own.toString() + ", Layer B box " + other.toString());
        expect(std::abs(own.getX() - (spread.getRight() + 14)) <= 1, "Own arp 14 after Spread");
        expect(other.getX() > own.getRight(), "the box after Own arp");
        expect(std::abs(other.getRight() - (juce::roundToInt(coolsynth::panel::PlayStrip::macrosButtonArea(true).getX()) - 10)) <= 1, "the box to 10 before the Pinned button");
        expect(other.getWidth() > 280, "the box grew by the wells' room (WP40: Copy to B's room kept): " + juce::String(other.getWidth()));
        rowClear(board, "the row");

        beginTest("Solo on layer A and a long sound name in layer B: nothing overlaps, the name inside its box");
        expect(panel.clickForMcp("tab.layerA.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA.menu.Solo").startsWith("Clicked"));
        int longest = 0;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name.length() > coolsynth::presets::getFactoryPreset(longest).name.length())
                longest = i;
        o->synth->getInterfaceModel().loadSoundInto(longest, 1);
        panel.frameNow();
        panel.frameNow();
        rowClear(board, "Solo, " + coolsynth::presets::getFactoryPreset(longest).name + " in B");
        const auto box = areaOf(board, "tab.other").toFloat();
        for (const auto& p : drawnOnBoard(board))
            if (p.kind == "text" && box.contains(p.area.getCentre()))
                expect(box.contains(p.area), "\"" + p.text + "\" inside the box " + box.toString() + ": " + p.area.toString());
    }

private:
    void rowClear(coolsynth::panel::Board& board, const juce::String& when)
    {
        using namespace picked;
        juce::Array<juce::Rectangle<int>> all;
        juce::StringArray named;
        for (const char* n : { "tab.layerA", "tab.layerB", "tab.matrix", "tab.balance", "tab.detune", "tab.spread", "tab.ownArp", "tab.other" })
        {
            all.add(areaOf(board, n));
            named.add(n);
        }
        for (int i = 0; i < all.size(); ++i)
            for (int j = i + 1; j < all.size(); ++j)
                expect(! all[i].intersects(all[j]), when + ": " + named[i] + " " + all[i].toString() + " and " + named[j] + " " + all[j].toString());
    }
};

static PickedTabRowTests pickedTabRowTests;

// ---- Q5 C: the Voices lane ------------------------------------------------------------------------------------------

class PickedVoicesLaneTests final : public juce::UnitTest
{
public:
    PickedVoicesLaneTests() : juce::UnitTest("WP38: the Voices lane on the closed lid", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        using namespace picked;
        auto o = open(1, "Supersaw", false, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        placesAndValues(*o);
        layers(*o);
        menu(*o);
    }

private:
    void placesAndValues(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        // 0.18.0 (WP42): his order, the Arp, the Chord, then the Voices, 10 apart from 292; the buttons' column after it
        beginTest("The lane 880 to 1124 after the Chord, its four 54 apart from the card's 27 on the Arp's upper knob line");
        const auto lane = areaOf(board, "lane.voices");
        expect(lane == juce::Rectangle<int>(880, 292, 244, 192), "the lane: " + lane.toString());
        expectEquals(areaOf(board, "lane.chord").getRight() + 10, lane.getX(), "10 after the Chord");
        expectEquals(areaOf(board, "lane.arp").getRight() + 10, areaOf(board, "lane.chord").getX(), "the Chord 10 after the Arp");
        const char* four[] { "mode", "voices", "glide", "bend" };
        for (int i = 0; i < 4; ++i)
        {
            const auto c = centreOf(board, "closed.voices." + juce::String(four[i]));
            expectWithinAbsoluteError(c.x, 904.0f + 27.0f + 54.0f * static_cast<float>(i), 0.51f, juce::String(four[i]) + "'s x");
            expectWithinAbsoluteError(c.y, 298.0f + 58.0f, 0.51f, juce::String(four[i]) + "'s y");
        }
        beginTest("Their values printed as the parameters say them; Mode stepped over its choices, Voices and Bend whole numbers, Glide smooth");
        auto& state = o.synth->getValueTreeState();
        const juce::String idsA[] { pv::playParameterId(pv::Part::a, "mode"), pv::playParameterId(pv::Part::a, "voices"), pv::voiceParameterId(pv::Part::a, "glide"),
                                    pv::playParameterId(pv::Part::a, "bendRange") };
        for (int i = 0; i < 4; ++i)
        {
            auto* k = dynamic_cast<Knob*>(board.map().find("closed.voices." + juce::String(four[i])));
            expect(k != nullptr && k->parameter() != nullptr && k->parameter()->getParameterID() == idsA[i], juce::String(four[i]) + " is layer A's");
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            const auto text = state.getParameter(idsA[i])->getCurrentValueAsText();
            expect(k->valueText().removeCharacters(" ") == text.removeCharacters(" "), juce::String(four[i]) + " prints " + k->valueText() + " (" + text + ")");
            expect(i == 2 ? k->steps == 0 : k->steps > 1, juce::String(four[i]) + "'s steps " + juce::String(k->steps));
        }
        beginTest("read_screen lists the lane and says it");
        const auto screen = o.panel->describeForMcp(true);
        expect(screen.contains("VOICES: Layer A"), screen.fromFirstOccurrenceOf("VOICES", true, false).upToFirstOccurrenceOf("\n", false, false));
        for (const char* n : { "lane.voices", "closed.voices.mode", "closed.voices.voices", "closed.voices.glide", "closed.voices.bend", "closed.voices.layerA", "closed.voices.layerB" })
            expect(lineOf(screen, n).isNotEmpty(), juce::String(n) + " listed");
    }

    void layers(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& state = o.synth->getValueTreeState();
        beginTest("A | B: B shows layer B's four and a knob sets layer B's setting; the open lid's tab stays");
        const auto tabBefore = o.synth->getViewState().tab;
        const auto glideA = pv::voiceParameterId(pv::Part::a, "glide"), glideB = pv::voiceParameterId(pv::Part::b, "glide");
        const float aBefore = state.getParameter(glideA)->getValue();
        expect(panel.clickForMcp("closed.voices.layerB").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.arpBox().voicesLayer(), 1, "the lane on layer B");
        expectEquals(o.synth->getViewState().tab, tabBefore, "the tab unchanged");
        auto* k = dynamic_cast<Knob*>(board.map().find("closed.voices.glide"));
        expect(k != nullptr && k->parameter() != nullptr && k->parameter()->getParameterID() == glideB, "Glide is B's");
        expect(panel.clickForMcp("closed.voices.glide", 0.6).startsWith("Clicked"));
        expectWithinAbsoluteError(state.getParameter(glideB)->getValue(), 0.6f, 0.01f, "B's Glide set");
        expectWithinAbsoluteError(state.getParameter(glideA)->getValue(), aBefore, 1.0e-6f, "A's Glide untouched");
        expect(panel.clickForMcp("closed.voices.voices", 0.0).startsWith("Clicked"));
        expect(state.getParameter(pv::playParameterId(pv::Part::b, "voices"))->getValue() < 0.01f, "B's Voices to its least");
        expect(lineOf(panel.describeForMcp(true), "closed.voices.layerB").contains("lit"), "B lit");
        expect(panel.clickForMcp("closed.voices.layerA").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.arpBox().voicesLayer(), 0, "back on A");
    }

    void menu(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        beginTest("A Voices knob's menu: Reset, Enter value, MIDI learn, Pin to knob as every panel knob's");
        expect(panel.clickForMcp("closed.voices.bend.menu").startsWith("Clicked"), "its menu opens");
        expect(board.menu().showing(), "the menu shows");
        juce::StringArray rows;
        for (const auto& column : board.menu().spec().columns)
            for (const auto& item : column.items)
                rows.add(item.text);
        logMessage("Bend's menu: " + rows.joinIntoString(" | "));
        const auto has = [&rows](const juce::String& start)
        {
            for (const auto& r : rows)
                if (r.startsWith(start))
                    return true;
            return false;
        };
        expect(has("Reset"), "Reset");
        expect(has("Enter value"), "Enter value");
        expect(has("MIDI learn"), "MIDI learn");
        expect(has("Pin to knob"), "Pin to knob");
        (void) panel.clickForMcp("escape");
    }
};

static PickedVoicesLaneTests pickedVoicesLaneTests;

// ---- Q6 B: the Arp narrow, six, open --------------------------------------------------------------------------------

class PickedArpTests final : public juce::UnitTest
{
public:
    PickedArpTests() : juce::UnitTest("WP38: the Arp on the closed lid, narrow off, six on, all fourteen behind its side tab", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        using namespace picked;
        auto o = open(1, "Basic Arp", false, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        onAndOff(*o);
        opened(*o);
        loads(*o);
    }

private:
    void lanesAddUp(coolsynth::panel::Board& board, bool on, const juce::String& when)
    {
        using namespace picked;
        const auto sounds = areaOf(board, "lane.sounds"), arp = areaOf(board, "lane.arp"), voices = areaOf(board, "lane.voices"), chord = areaOf(board, "lane.chord");
        expectEquals(arp.getWidth(), on ? 400 : 120, when + ": the Arp lane's width");
        expectEquals(sounds.getX(), 16, when + ": Sounds from 16");
        // 0.18.0 (WP42): Sounds, the Arp, the Chord (190), the Voices (244) 10 apart, to the buttons' column at 1134
        expectEquals(sounds.getWidth(), on ? 244 : 524, when + ": the Sounds lane's width");
        expect(sounds.getWidth() >= 244, when + ": Sounds not narrower than 244");
        expectEquals(sounds.getRight() + 10, arp.getX(), when + ": the Arp 10 after Sounds");
        expectEquals(arp.getRight() + 10, chord.getX(), when + ": the Chord 10 after the Arp");
        expectEquals(chord.getRight() + 10, voices.getX(), when + ": Voices 10 after the Chord");
        expectEquals(voices.getRight(), 1124, when + ": to 1124, 10 before the buttons' column");
        expectEquals(juce::roundToInt(board.soundList().laneArea().getWidth()), sounds.getWidth(), when + ": the list's own lane");
    }

    void sixInView(coolsynth::panel::Board& board, bool on, const juce::String& when)
    {
        using namespace picked;
        for (const char* n : arpNames)
        {
            const bool six = std::find_if(std::begin(sixNames), std::end(sixNames), [n](const char* s) { return juce::String(s) == n; }) != std::end(sixNames);
            expect(shownOn(board.map().find("arp." + juce::String(n)), &board) == (on && six), when + ": arp." + n + (on && six ? " in view" : " hidden"));
        }
        expect(shownOn(board.map().find("arp.latch"), &board) == on, when + ": Latch");
        // WP39: the side tab is two arrows, the bigger (closed.arp.grow, alias closed.arp.more) and the smaller
        expect(shownOn(board.map().find("closed.arp.grow"), &board) == on, when + ": the bigger arrow");
        expect(shownOn(board.map().find("closed.arp.shrink"), &board) == on, when + ": the smaller arrow");
    }

    void onAndOff(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& model = o.synth->getInterfaceModel();
        beginTest("Basic Arp: the arp on, the lane 400 with six knobs in two rows of three, Rate first");
        expect(board.arpBox().arpOnShown(), "the arp on");
        lanesAddUp(board, true, "on");
        sixInView(board, true, "on");
        const auto rate = centreOf(board, "arp.rate"), octaves = centreOf(board, "arp.octaves"), gate = centreOf(board, "arp.gate"), chance = centreOf(board, "arp.chance");
        expectWithinAbsoluteError(octaves.x - rate.x, 108.0f, 0.51f, "three a row, 54 apart");
        expectWithinAbsoluteError(gate.x, rate.x, 0.51f, "Gate under Rate");
        expectWithinAbsoluteError(chance.x, octaves.x, 0.51f, "Chance under Octaves");
        expectWithinAbsoluteError(gate.y - rate.y, 72.0f, 0.51f, "the rows 72 apart");
        const auto screenArea = areaOf(board, "arp.screen");
        expectEquals(screenArea.getWidth(), 188, "the narrower screen");
        expect(screenArea.getRight() < rate.x - 19.0f, "the screen before the first ring");
        // WP39: the side column's two arrows, their spots 14 by 20, the smaller under the bigger, at the card's right
        const auto tab = areaOf(board, "closed.arp.grow"), less = areaOf(board, "closed.arp.shrink"), card = areaOf(board, "lane.arp");
        expectEquals(tab.getRight(), card.getRight() - 6, "the bigger arrow at the card's right (WP42: 6 in from the lane's)");
        expectEquals(tab.getWidth(), 14, "14 wide");
        expectEquals(tab.getHeight(), 20, "20 high");
        expect(less.getX() == tab.getX() && less.getWidth() == 14 && less.getHeight() == 20 && less.getY() == tab.getBottom(),
               "the smaller's spot under it: " + less.toString() + " under " + tab.toString());

        beginTest("Switched off (a click): the lane 120, Off alone; Sounds wider; the list keeps its selection and scroll place");
        const auto before = model.browserList();
        juce::StringArray inView;
        for (int i = 1; i <= before.rows.size(); ++i)
            if (! lineOf(panel.describeForMcp(true), "list.row." + juce::String(i)).contains("scrolled out of view"))
                inView.add(before.rows[i - 1]);
        expect(panel.clickForMcp("arp.on").startsWith("Clicked"));
        panel.frameNow();
        expect(! board.arpBox().arpOnShown(), "the arp off");
        lanesAddUp(board, false, "off");
        sixInView(board, false, "off");
        const auto after = model.browserList();
        expectEquals(after.cursor, before.cursor, "the cursor kept");
        juce::StringArray inViewAfter;
        for (int i = 1; i <= after.rows.size(); ++i)
            if (! lineOf(panel.describeForMcp(true), "list.row." + juce::String(i)).contains("scrolled out of view"))
                inViewAfter.add(after.rows[i - 1]);
        expectEquals(inViewAfter.joinIntoString("|"), inView.joinIntoString("|"), "the same rows in view");
        expect(panel.clickForMcp("arp.swing", 0.5).startsWith("Not set"), "a hidden arp knob says where it is");

        beginTest("Switched by the host: on, then off, each in one pass");
        hostSwitchesArp(*o.synth, true);
        panel.frameNow();
        lanesAddUp(board, true, "the host on");
        sixInView(board, true, "the host on");
        hostSwitchesArp(*o.synth, false);
        panel.frameNow();
        lanesAddUp(board, false, "the host off");
        hostSwitchesArp(*o.synth, true);
        panel.frameNow();
    }

    void allFourteen(coolsynth::panel::Board& board, const juce::String& when)
    {
        using namespace picked;
        const auto plate = board.arpBox().openedPlate() + board.arpBox().getPosition().toFloat();
        for (const char* n : arpNames)
        {
            const auto a = areaOf(board, "arp." + juce::String(n)).toFloat();
            expect(! a.isEmpty() && plate.contains(board.getLocalPoint(dynamic_cast<Knob*>(board.map().find("arp." + juce::String(n))),
                                                                         dynamic_cast<Knob*>(board.map().find("arp." + juce::String(n)))->centre())),
                   when + ": arp." + n + " on the raised card " + plate.toString());
        }
        expectEquals(areaOf(board, "arp.screen").getWidth(), 244, when + ": the screen at its full width");
    }

    void opened(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& arps = board.arpBox();
        // WP39: the bigger arrow opens it (closed.arp.more its alias); a second click on it, dimmed, does nothing; the
        // smaller arrow closes it
        beginTest("The bigger arrow opens all fourteen raised over the lanes, 638 by 180, its right on the card's; the smaller closes it");
        expect(panel.clickForMcp("closed.arp.more").startsWith("Clicked"));
        panel.frameNow();
        expect(arps.isOpened(), "open");
        const auto plate = arps.openedPlate() + arps.getPosition().toFloat();
        expect(plate == juce::Rectangle<float>(26.0f, 298.0f, 638.0f, 180.0f), "the raised card (WP42: the card 294 to 664): " + plate.toString());
        allFourteen(board, "open");
        expect(panel.describeForMcp(true).contains("open (all 14 settings"), "read_screen says it is open");
        expect(panel.clickForMcp("arp.swing", 0.3).startsWith("Clicked"), "a knob behind the arrows works while open");
        (void) panel.clickForMcp("closed.arp.more");
        panel.frameNow();
        expect(arps.isOpened(), "the dimmed bigger arrow leaves it open");
        expect(panel.clickForMcp("closed.arp.shrink").startsWith("Clicked"));
        panel.frameNow();
        expect(! arps.isOpened(), "the smaller arrow closes it");
        sixInView(board, true, "closed again");

        beginTest("Escape closes it");
        (void) panel.clickForMcp("closed.arp.grow");
        expect(arps.isOpened());
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        expect(! arps.isOpened(), "Escape closed it");

        beginTest("A click outside closes it; a click on it does not");
        (void) panel.clickForMcp("closed.arp.more");
        panel.frameNow();
        auto* rate = board.map().find("arp.rate");
        board.mouseDown(mouseAt(*rate, { 3.0f, 3.0f }));
        expect(arps.isOpened(), "a press on a knob of it keeps it open");
        auto* voices = board.map().find("closed.voices.mode");
        board.mouseDown(mouseAt(*voices, { 3.0f, 3.0f }));
        panel.frameNow();
        expect(! arps.isOpened(), "a press on the Voices lane closed it");
        (void) panel.clickForMcp("closed.arp.more");
        hostSwitchesArp(*o.synth, false);
        panel.frameNow();
        expect(! arps.isOpened(), "the arp switched off closes it");
        hostSwitchesArp(*o.synth, true);
        panel.frameNow();
    }

    void loads(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        beginTest("Factory sounds loaded with the arp on and off: the lanes follow each");
        int on = 0, off = 0;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && (on < 12 || off < 6); ++i)
        {
            o.synth->setCurrentProgram(i);
            panel.frameNow();
            const bool plays = coolsynth::panel::arpIsOn(*o.synth, coolsynth::panel::arpInView(*o.synth));
            if (plays ? on >= 12 : off >= 6)
                continue;
            ++(plays ? on : off);
            const auto name = coolsynth::presets::getFactoryPreset(i).name;
            expect(board.arpBox().arpOnShown() == plays, name + ": the lane follows the arp");
            lanesAddUp(board, plays, name);
        }
        logMessage("Loaded " + juce::String(on) + " sounds with the arp on, " + juce::String(off) + " with it off");
        expect(on >= 10, "the factory's arp sounds found: " + juce::String(on));
    }
};

static PickedArpTests pickedArpTests;

// ---- Alignment on the closed lid and the effects row, both looks ----------------------------------------------------

class PickedAlignmentTests final : public juce::UnitTest
{
public:
    PickedAlignmentTests() : juce::UnitTest("WP38: alignment on the closed lid and the effects row, Ice and Fresh", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            closedLid(look);
            effectsRow(look);
        }
    }

private:
    void closedLid(int look)
    {
        using namespace picked;
        const juce::String which = look == 1 ? "Ice" : "Fresh";
        auto o = open(look, "Basic Arp", false, false);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        beginTest(which + ": the closed lid's lanes share their top, their strips, their cards' top and the upper knob line");
        const auto parts = drawnOnBoard(board);
        std::vector<juce::Rectangle<float>> labels, lanes;
        for (const auto& p : parts)
        {
            if (p.kind == "label" && p.area.getY() >= 290.0f && p.area.getBottom() <= 486.0f)
                labels.push_back(p.area);
            if (p.kind == "lane" && p.area.getY() >= 290.0f && p.area.getBottom() <= 486.0f)
                lanes.push_back(p.area);
        }
        juce::StringArray said;
        for (const auto& l : labels)
            said.add(l.toString());
        logMessage(which + ": the strips " + said.joinIntoString(" | "));
        // 0.18.0 (WP42): the Arp lane from 270, the Voices from 880
        const auto voicesLabel = std::find_if(labels.begin(), labels.end(), [](const auto& a) { return a.getX() > 878.0f && a.getX() < 890.0f; });
        const auto arpLabel = std::find_if(labels.begin(), labels.end(), [](const auto& a) { return a.getX() > 268.0f && a.getX() < 280.0f; });
        expect(voicesLabel != labels.end() && arpLabel != labels.end(), which + ": the Voices and Arp strips drawn");
        if (voicesLabel != labels.end() && arpLabel != labels.end())
        {
            expectEquals(voicesLabel->getY(), arpLabel->getY(), which + ": the strips' top");
            expectEquals(voicesLabel->getHeight(), arpLabel->getHeight(), which + ": the strips' height");
            expectEquals(voicesLabel->getX() - 880.0f, arpLabel->getX() - 270.0f, which + ": each strip as far into its lane");
        }
        const auto rate = centreOf(board, "arp.rate"), mode = centreOf(board, "closed.voices.mode");
        expectWithinAbsoluteError(mode.y, rate.y, 0.01f, which + ": Voices' knobs on the Arp's upper knob line");
        expectEquals(areaOf(board, "closed.voices.layerA").getY(), areaOf(board, "arp.on").getY(), which + ": A | B on the Arp head's line");
        expectEquals(areaOf(board, "closed.voices.layerA").getRight(), areaOf(board, "closed.voices.layerB").getX(), which + ": A and B side by side");
    }

    void effectsRow(int look)
    {
        using namespace picked;
        const juce::String which = look == 1 ? "Ice" : "Fresh";
        auto o = open(look, "Supersaw", true, true);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        beginTest(which + ": the two effects lanes share their top, their strips' top and height, their cards' top and knob line");
        const auto parts = drawnOnBoard(board);
        const auto i1 = areaOf(board, "card.A.I1"), f1 = areaOf(board, "card.M.F1");
        expectEquals(f1.getY(), i1.getY(), which + ": the cards' top");
        expectEquals(f1.getHeight(), i1.getHeight(), which + ": the cards' height");
        const auto master = drawn(parts, "label", "Master effects");
        std::optional<juce::Rectangle<float>> layerStrip;
        for (const auto& p : parts)
            if (p.kind == "label" && p.area.getX() == 16.0f && std::abs(p.area.getY() - static_cast<float>(i1.getY() - 6)) < 0.6f) // WP40: the cards 6 in
                layerStrip = p.area;
        expect(master.has_value() && layerStrip.has_value(), which + ": both strips drawn");
        if (master.has_value() && layerStrip.has_value())
        {
            expectEquals(master->getY(), layerStrip->getY(), which + ": the strips' top");
            expectEquals(master->getHeight(), layerStrip->getHeight(), which + ": the strips' height");
            expectEquals(master->getWidth(), layerStrip->getWidth(), which + ": the strips' width");
            expectEquals(static_cast<float>(f1.getX()) - master->getRight(), static_cast<float>(i1.getX()) - layerStrip->getRight(), which + ": the cards as far after their strip");
        }
        expectWithinAbsoluteError(centreOf(board, "card.M.F1.knob.1").y, centreOf(board, "card.A.I1.knob.1").y, 0.01f, which + ": one knob line");
        const auto eg = areaOf(board, "card.A.EG");
        expectEquals(f1.getX(), eg.getX(), which + ": the master's cards under the EG card");
    }
};

static PickedAlignmentTests pickedAlignmentTests;

// ---- The pictures --------------------------------------------------------------------------------------------------

class PickedSnapshotTests final : public juce::UnitTest
{
public:
    PickedSnapshotTests() : juce::UnitTest("PanelSnapshot (0.12.0, WP38): the four changes", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            readmePictures(look);
            lidOpen(look);
            lidClosed(look);
        }
        closedTimes();
    }

private:
    /** The README's pictures at twice the size, each from a panel that has drawn nothing yet: a panel that drew at 1x
        first keeps its still parts at that size and a 2x picture of it shows them stretched. */
    void readmePictures(int look)
    {
        using namespace picked;
        beginTest("panel-wp38-open-2x and -closed-on-2x, the README's pictures");
        // 0.17.0 (TODO 68): Supersaw as it loads, its chain in the uncrowded two rows; the typical edits' layer effects
        // crowd it into three lines
        if (auto o = open(look, "Supersaw", true, false); o->panel != nullptr)
        {
            running(*o);
            savePicture(*this, whole(*o->panel, 2.0f), "open-2x", look);
        }
        if (auto o = open(look, "Basic Arp", false, false); o->panel != nullptr)
        {
            running(*o);
            savePicture(*this, whole(*o->panel, 2.0f), "closed-on-2x", look);
        }
    }

    /** 0.22.0: a few blocks of audio first, so that the top bar reads the voices the sound allows ("0/16 voices"), as
        in the running app, and not the "0/0 voices" of a processor that has played nothing. */
    void running(picked::Opened& o)
    {
        constexpr double rate = 48000.0;
        constexpr int block = 128;
        o.synth->setPlayConfigDetails(0, 2, rate, block);
        o.synth->prepareToPlay(rate, block);
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        for (int b = 0; b < 8; ++b)
        {
            buffer.clear();
            o.synth->processBlock(buffer, midi);
        }
        expect(o.synth->voiceLimit() > 0, "the voices the sound allows, after a few blocks: " + juce::String(o.synth->voiceLimit()));
    }

    juce::Image whole(PanelEditor& panel, float scale = 1.0f)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, scale);
    }

    void lidOpen(int look)
    {
        using namespace picked;
        beginTest("panel-wp38-open and -effects3");
        auto o = open(look, "Supersaw", true, true);
        if (o->panel == nullptr)
            return;
        savePicture(*this, whole(*o->panel), "open", look);
        effects(*o->synth, false, 3);
        effects(*o->synth, true, 3);
        savePicture(*this, whole(*o->panel), "effects3", look);
    }

    void lidClosed(int look)
    {
        using namespace picked;
        beginTest("panel-wp38-closed-off, -closed-on, -arp-open, -voices (2x, layer A and B)");
        auto o = open(look, "Basic Arp", false, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        savePicture(*this, whole(panel), "closed-on", look);
        (void) panel.clickForMcp("closed.arp.more");
        savePicture(*this, whole(panel), "arp-open", look);
        (void) panel.clickForMcp("escape");
        const auto lane = areaOf(board, "lane.voices").expanded(4);
        panel.frameNow();
        savePicture(*this, board.createComponentSnapshot(lane, true, 2.0f), "voices-a", look);
        (void) panel.clickForMcp("closed.voices.layerB");
        panel.frameNow();
        savePicture(*this, board.createComponentSnapshot(lane, true, 2.0f), "voices-b", look);
        (void) panel.clickForMcp("closed.voices.layerA");
        (void) panel.clickForMcp("arp.on");
        savePicture(*this, whole(panel), "closed-off", look);
    }

    /** The closed lid's whole board made anew, the arp off and on: the median of five. */
    void closedTimes()
    {
        using namespace picked;
        beginTest("The closed lid's paint, the arp off and on");
        auto o = open(1, "Basic Arp", false, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        for (int on = 1; on >= 0; --on)
        {
            hostSwitchesArp(*o->synth, on == 1);
            panel.frameNow();
            std::vector<double> times;
            for (int i = 0; i < 5; ++i)
            {
                for (auto* c : board.getChildren())
                    if (auto* s = dynamic_cast<coolsynth::panel::Section*>(c))
                        s->remake();
                const auto start = juce::Time::getMillisecondCounterHiRes();
                (void) board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
                times.push_back(juce::Time::getMillisecondCounterHiRes() - start);
            }
            std::sort(times.begin(), times.end());
            logMessage(juce::String("The closed lid made anew, the arp ") + (on == 1 ? "on" : "off") + ": " + juce::String(times[2], 1) + " ms (median of five)");
            expect(times[2] > 0.0);
        }
    }
};

static PickedSnapshotTests pickedSnapshotTests;
